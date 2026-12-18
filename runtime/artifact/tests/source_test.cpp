// runtime/artifact/tests/source_test.cpp - the artifact::Source CPU unit test (PLAN-migration P8 item 3;
// ref/ARCH-saguaro.md section 11).  No GPU, no CUDA, no engine, no model files: every GGUF is a tiny
// synthetic fixture written here (the gguf_fixture.hpp pattern - a header, metadata, a tensor directory and
// patterned payloads), and the bytes GgufSource reads are checked against the pattern the fixture wrote.
//
// It covers GgufSource (single shard and split, multi-shard), the open() factory's GGUF sniff, and
// files_identity().  QfnSource and the parity-with-the-engine's-reader proof are qfn_source_test.cpp.
#include "saguaro/artifact/source.hpp"
#include "saguaro/artifact/gguf_source.hpp"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

namespace fs = std::filesystem;
using namespace saguaro::artifact;

namespace {

int g_checks = 0;
int g_fail = 0;
void check(bool ok, const std::string& what) {
    ++g_checks;
    if (!ok) {
        std::fprintf(stderr, "  FAIL: %s\n", what.c_str());
        ++g_fail;
    }
}

struct TempDir {
    fs::path path;
    TempDir() {
        // The house temp root is $TMPDIR (the suite runs with TMPDIR=scratch, so fixtures stay inside the
        // worktree).  Resolved against the cwd when relative, created if missing, and never the system /tmp:
        // fs::temp_directory_path() throws on a relative TMPDIR under a build-dir cwd, and a fixture must not
        // leave the tree whatever way the test was launched.
        fs::path root;
        for (const char* var : {"TMPDIR", "TEMP", "TMP"}) {
            const char* v = std::getenv(var);
            if (v != nullptr && *v != '\0') {
                root = fs::path(v);
                break;
            }
        }
        if (root.empty()) root = fs::current_path();
        if (root.is_relative()) root = fs::current_path() / root;
        std::error_code ignored;
        fs::create_directories(root, ignored);
        path = root / ("artifact-source-test-" +
                       std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        fs::create_directories(path);
    }
    ~TempDir() {
        std::error_code ignored;
        fs::remove_all(path, ignored);
    }
};

// ---- a tiny synthetic GGUF v3 writer (the engines/qfn/tests/core/gguf_fixture.hpp pattern, self-contained)

struct Kv {
    std::string key;
    uint32_t type = 8;   // GGUF value type: 8 string, 2 u16, 5 i32, 6 f32
    std::string s;
    uint64_t u = 0;
    float f = 0;
};
inline Kv kv_str(const std::string& k, const std::string& v) { return Kv{k, 8, v, 0, 0}; }
inline Kv kv_u16(const std::string& k, uint64_t v) { return Kv{k, 2, "", v, 0}; }
inline Kv kv_i32(const std::string& k, uint64_t v) { return Kv{k, 5, "", v, 0}; }

struct Tensor {
    std::string name;
    std::vector<uint64_t> shape;
    uint32_t type = 0;   // 0 F32, 1 F16
    uint8_t seed = 1;
};

inline uint8_t pattern(uint8_t seed, uint64_t i) {
    return (uint8_t) ((seed * 131u + i * 7u + i / 4093u) & 0xffu);
}

// The payload bytes of a tensor of this type/shape (F32: 4 B/elem, F16: 2 B/elem), whole blocks only.
inline uint64_t payload_bytes(const Tensor& t) {
    uint64_t elems = 1;
    for (uint64_t d : t.shape) elems *= d;
    return elems * (t.type == 0 ? 4 : 2);
}

struct Written {
    uint64_t data_start = 0;
    std::vector<uint64_t> offsets;   // per tensor, from data_start
    uint64_t size = 0;
};

inline Written write_gguf(const fs::path& path, const std::vector<Kv>& kv, const std::vector<Tensor>& ts) {
    std::vector<uint8_t> b;
    auto put = [&](const void* p, size_t n) { b.insert(b.end(), (const uint8_t*) p, (const uint8_t*) p + n); };
    auto put32 = [&](uint32_t v) { put(&v, 4); };
    auto put64 = [&](uint64_t v) { put(&v, 8); };
    auto puts = [&](const std::string& s) { put64(s.size()); put(s.data(), s.size()); };
    put32(0x46554747u);   // magic
    put32(3);             // version
    put64(ts.size());
    put64(kv.size());
    for (const auto& k : kv) {
        puts(k.key);
        put32(k.type);
        if (k.type == 8) puts(k.s);
        else if (k.type == 2) { const uint16_t v = (uint16_t) k.u; put(&v, 2); }
        else if (k.type == 5) { const int32_t v = (int32_t) k.u; put(&v, 4); }
        else if (k.type == 6) put(&k.f, 4);
        else throw std::runtime_error("fixture: unsupported metadata type");
    }
    Written w;
    std::vector<uint64_t> bytes;
    uint64_t at = 0;
    for (const auto& t : ts) {
        puts(t.name);
        put32((uint32_t) t.shape.size());
        for (uint64_t d : t.shape) put64(d);
        put32(t.type);
        put64(at);
        w.offsets.push_back(at);
        bytes.push_back(payload_bytes(t));
        at = (at + bytes.back() + 31) / 32 * 32;
    }
    w.data_start = (b.size() + 31) / 32 * 32;
    b.resize((size_t) w.data_start, 0);
    for (size_t i = 0; i < ts.size(); ++i) {
        b.resize((size_t) (w.data_start + w.offsets[i]), 0);
        for (uint64_t j = 0; j < bytes[i]; ++j) b.push_back(pattern(ts[i].seed, j));
    }
    w.size = b.size();
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    f.write((const char*) b.data(), (std::streamsize) b.size());
    if (!f) throw std::runtime_error("fixture: cannot write " + path.string());
    return w;
}

// The bytes the fixture wrote for tensor i, for the read-back check.
std::vector<uint8_t> expected_bytes(const Tensor& t) {
    const uint64_t n = payload_bytes(t);
    std::vector<uint8_t> out((size_t) n);
    for (uint64_t j = 0; j < n; ++j) out[(size_t) j] = pattern(t.seed, j);
    return out;
}

// ---- GgufSource over a single shard

void test_single_shard(const fs::path& dir) {
    std::fprintf(stderr, "single shard:\n");
    const std::vector<Tensor> ts = {
        {"blk.0.attn_q.weight", {64, 8}, 0, 1},   // F32
        {"blk.0.ffn_gate.weight", {32}, 1, 2},    // F16
    };
    const Written w = write_gguf(dir / "single.gguf", {kv_str("general.architecture", "test")}, ts);
    (void) w;

    std::string err;
    auto src = GgufSource::create(dir / "single.gguf", err);
    check(src != nullptr, "create succeeds");
    if (!src) return;
    check(std::strcmp(src->kind(), "gguf") == 0, "kind is gguf");

    const std::vector<TensorRef> refs = src->tensors();
    check(refs.size() == 2, "two tensors listed");
    check(refs[0].name == "blk.0.attn_q.weight", "first name");
    check(refs[0].type == 0, "first type F32");
    check(refs[0].type_name == "F32", "first type_name");
    check(refs[0].shape.size() == 2 && refs[0].shape[0] == 64 && refs[0].shape[1] == 8, "first shape");
    check(refs[0].bytes == 64 * 8 * 4, "first byte count");
    check(refs[1].name == "blk.0.ffn_gate.weight" && refs[1].type == 1 && refs[1].bytes == 32 * 2, "second tensor");
    check(refs[0].file == (dir / "single.gguf").string(), "file is the shard path");

    const TensorRef* f = src->find("blk.0.attn_q.weight");
    check(f != nullptr && f->name == refs[0].name, "find locates the tensor");
    check(src->find("no.such.tensor") == nullptr, "find misses an unknown name");

    // read: the whole payload of each tensor, byte for byte against the pattern
    for (size_t i = 0; i < 2; ++i) {
        const std::vector<uint8_t> want = expected_bytes(ts[i]);
        std::vector<uint8_t> got(want.size());
        check(src->read(refs[i], 0, got.data(), got.size()), "read of " + refs[i].name);
        check(got == want, "read bytes match the fixture pattern (" + refs[i].name + ")");
        // a sub-range
        std::vector<uint8_t> sub(16);
        check(src->read(refs[i], 32, sub.data(), sub.size()), "sub-range read");
        bool sub_ok = true;
        for (size_t j = 0; j < sub.size(); ++j) sub_ok = sub_ok && sub[j] == want[32 + j];
        check(sub_ok, "sub-range bytes");
    }
    // read by name
    std::vector<uint8_t> byname(64 * 8 * 4);
    check(src->read("blk.0.attn_q.weight", 0, byname.data(), byname.size()), "read by name");
    check(byname == expected_bytes(ts[0]), "read-by-name bytes");

    // out-of-range and unknown reads refuse
    std::vector<uint8_t> tmp(16);
    check(!src->read(refs[0], refs[0].bytes, tmp.data(), tmp.size()), "read at the end refuses");
    check(!src->read(refs[0], 0, tmp.data(), refs[0].bytes + 1), "read past the end refuses");
    check(!src->read("no.such.tensor", 0, tmp.data(), tmp.size()), "read of an unknown tensor refuses");
    check(!src->error().empty(), "a refused read sets error()");

    // map: the payload sits at base + file_offset and matches
    MappedView mv;
    check(src->map(refs[0], mv), "map succeeds");
    check(mv.size == refs[0].bytes, "mapped size is the payload");
    check(mv.file_offset == w.data_start + refs[0].offset, "mapped file_offset is data_start + offset");
    const std::vector<uint8_t> want0 = expected_bytes(ts[0]);
    bool map_ok = true;
    for (size_t j = 0; j < want0.size(); ++j) map_ok = map_ok && *mv.at(j) == want0[j];
    check(map_ok, "mapped bytes match the fixture pattern");

    // identity: deterministic
    uint64_t id1 = 0, id2 = 0;
    check(src->identity(id1, err), "identity succeeds");
    check(src->identity(id2, err), "identity again");
    check(id1 == id2 && id1 != 0, "identity is stable");
}

// ---- GgufSource over a split model (two shards)

void test_split(const fs::path& dir) {
    std::fprintf(stderr, "split model:\n");
    const Tensor a0{"blk.0.a", {64}, 0, 10}, a1{"blk.0.b", {32}, 1, 11};
    const Tensor a2{"blk.1.a", {64}, 0, 12}, a3{"blk.1.b", {32}, 1, 13};
    // shard i (0-based) declares split.no = i; the file number is 1-based (the gguf_split_test convention)
    const std::vector<Kv> head = {kv_str("general.architecture", "test"), kv_u16("split.no", 0),
                                  kv_u16("split.count", 2), kv_i32("split.tensors.count", 4)};
    const std::vector<Kv> tail = {kv_u16("split.no", 1), kv_u16("split.count", 2),
                                  kv_i32("split.tensors.count", 4)};
    write_gguf(dir / "model-00001-of-00002.gguf", head, {a0, a1});
    write_gguf(dir / "model-00002-of-00002.gguf", tail, {a2, a3});

    std::string err;
    // opening EITHER shard opens the whole model
    auto src = GgufSource::create(dir / "model-00002-of-00002.gguf", err);
    check(src != nullptr, "create from shard 2 succeeds");
    if (!src) return;
    const std::vector<TensorRef> refs = src->tensors();
    check(refs.size() == 4, "all four tensors across both shards");
    const char* want_names[4] = {"blk.0.a", "blk.0.b", "blk.1.a", "blk.1.b"};
    bool order_ok = refs.size() == 4;
    for (size_t i = 0; i < refs.size() && order_ok; ++i) order_ok = refs[i].name == want_names[i];
    check(order_ok, "tensors list in shard order");
    check(refs[0].file == (dir / "model-00001-of-00002.gguf").string(), "shard-1 tensors name shard 1");
    check(refs[2].file == (dir / "model-00002-of-00002.gguf").string(), "shard-2 tensors name shard 2");

    // a tensor from each shard reads back its own pattern
    const Tensor ts[4] = {a0, a1, a2, a3};
    for (size_t i = 0; i < 4; ++i) {
        std::vector<uint8_t> got(payload_bytes(ts[i]));
        check(src->read(refs[i], 0, got.data(), got.size()), "read " + refs[i].name);
        check(got == expected_bytes(ts[i]), "split read bytes match (" + refs[i].name + ")");
    }
    // a missing shard is an error, not a partial model
    fs::remove(dir / "model-00002-of-00002.gguf");
    auto bad = GgufSource::create(dir / "model-00001-of-00002.gguf", err);
    check(bad == nullptr, "a missing shard refuses the model");
    check(!err.empty(), "the missing-shard error says so");
}

// ---- the open() factory's sniff

void test_open_sniff(const fs::path& dir) {
    std::fprintf(stderr, "open() sniff:\n");
    const std::vector<Tensor> ts = {{"blk.0.w", {64}, 0, 1}};
    write_gguf(dir / "sniff.gguf", {kv_str("general.architecture", "test")}, ts);

    std::string err;
    auto src = open(dir / "sniff.gguf", err);
    check(src != nullptr, "open() reads a GGUF");
    check(src && std::strcmp(src->kind(), "gguf") == 0, "open() gives a GgufSource");

    // a non-GGUF file refuses with the magic named
    {
        std::ofstream f(dir / "notgguf.bin", std::ios::binary);
        f.write("RIFFxxxx", 8);
    }
    err.clear();
    check(open(dir / "notgguf.bin", err) == nullptr, "open() refuses a non-GGUF");
    check(err.find("not a GGUF") != std::string::npos, "the refusal names the bad magic");

    // a missing path refuses
    err.clear();
    check(open(dir / "missing.gguf", err) == nullptr, "open() refuses a missing path");
    check(!err.empty(), "the missing-path refusal has a message");

    // a directory is a QFN pack folder only with an index.txt; this one has none, so it is not an artifact
    err.clear();
    check(open(dir, err) == nullptr, "open() refuses a directory with no index.txt");
    check(err.find("not a QFN pack folder") != std::string::npos, "the directory refusal says why");
}

// ---- files_identity

void test_files_identity(const fs::path& dir) {
    std::fprintf(stderr, "files_identity:\n");
    {
        std::ofstream f(dir / "a.bin", std::ios::binary);
        const std::vector<uint8_t> b(4096);
        f.write((const char*) b.data(), (std::streamsize) b.size());
    }
    {
        std::ofstream f(dir / "b.bin", std::ios::binary);
        const std::vector<uint8_t> b(4096, 0xAB);
        f.write((const char*) b.data(), (std::streamsize) b.size());
    }
    std::string err;
    uint64_t id_a = 0, id_a2 = 0, id_b = 0, id_none = 0;
    check(files_identity({(dir / "a.bin").string()}, id_a, err), "identity of one file");
    check(files_identity({(dir / "a.bin").string()}, id_a2, err), "identity again");
    check(id_a == id_a2 && id_a != 0, "identity is stable");
    check(files_identity({(dir / "b.bin").string()}, id_b, err), "identity of another file");
    check(id_a != id_b, "different bytes give a different identity");
    // content, not location: the same bytes under another path keep the identity
    fs::copy_file(dir / "a.bin", dir / "a_copy.bin");
    uint64_t id_copy = 0;
    check(files_identity({(dir / "a_copy.bin").string()}, id_copy, err), "identity of the copy");
    check(id_copy == id_a, "the copy keeps the identity (content, not location)");
    // a missing file is an error, not a zero
    check(!files_identity({(dir / "gone.bin").string()}, id_none, err), "a missing file refuses");
    check(!err.empty(), "the missing-file refusal has a message");
    // order matters
    uint64_t id_ab = 0, id_ba = 0;
    check(files_identity({(dir / "a.bin").string(), (dir / "b.bin").string()}, id_ab, err), "identity of a,b");
    check(files_identity({(dir / "b.bin").string(), (dir / "a.bin").string()}, id_ba, err), "identity of b,a");
    check(id_ab != id_ba, "the file order is part of the identity");
}

}  // namespace

int main() {
    try {
        TempDir dir;
        test_single_shard(dir.path);
        test_split(dir.path);
        test_open_sniff(dir.path);
        test_files_identity(dir.path);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "artifact source_test threw: %s\n", e.what());
        return 1;
    }
    if (g_fail != 0) {
        std::fprintf(stderr, "artifact source_test: %d of %d checks FAILED\n", g_fail, g_checks);
        return 1;
    }
    std::printf("artifact source_test: %d checks OK\n", g_checks);
    return 0;
}