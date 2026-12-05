// tests/glm_restore_test.cpp - the restore worker (src/program/glm_restore.hpp): the disk read of a saved
// conversation on a thread of its own (QFN's restore path ported - the admission's setup thread,
// generate.cpp:19123-19172, and q36's fetch_beside), the request waits for its own read while the pool
// serves the others and the caller's own work goes on.  No GPU, no model: the reads are file reads, and
// the worker's read is handed in as a function (a gated one here) so the rules are pinned without timing.
#include "../src/program/glm_restore.hpp"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <thread>

using maya::program::restore::Fetch;
using maya::program::restore::Pool;
using maya::program::restore::read_file;

static int g_fail = 0;
#define EXPECT(cond, msg, ...)                                                                    \
    do {                                                                                          \
        if (!(cond)) {                                                                            \
            std::fprintf(stderr, "FAIL [%s:%d]: " msg "\n", __FILE__, __LINE__, ##__VA_ARGS__);   \
            ++g_fail;                                                                             \
        }                                                                                         \
    } while (0)

namespace fs = std::filesystem;
static int g_seq = 0;
static fs::path g_dir;

/// a file with `bytes` in the test's folder (created once, removed at the end): its path
static std::string write_file(const std::string& name, const std::vector<uint8_t>& bytes) {
    const fs::path p = g_dir / ("glm-restore-test-" + std::to_string(++g_seq) + "-" + name);
    std::ofstream f(p, std::ios::binary | std::ios::trunc);
    if (!bytes.empty()) f.write((const char*) bytes.data(), (std::streamsize) bytes.size());
    return p.string();
}

/// a gate the test holds: the reader handed to the pool waits on it, so a read's landing is the test's
/// to time - and the read itself is pinned to run on the worker's thread, not the caller's
struct Gate {
    std::mutex mu;
    std::condition_variable cv;
    bool open = false;
    void release() {
        {
            std::lock_guard<std::mutex> lk(mu);
            open = true;
        }
        cv.notify_all();
    }
    void await_open() {
        std::unique_lock<std::mutex> lk(mu);
        cv.wait(lk, [&] { return open; });
    }
};

static void test_read_file() {
    const std::vector<uint8_t> bytes = {7, 8, 9, 1, 2, 3};
    const std::string path = write_file("plain", bytes);
    std::vector<uint8_t> out;
    std::string err;
    EXPECT(read_file(path, out, err), "a file reads whole");
    EXPECT(out == bytes, "the bytes are the file's");
    EXPECT(err.empty(), "a read that worked says nothing");
    err.clear();
    EXPECT(!read_file(g_dir.string() + "/no-such-file-here", out, err), "a missing file does not read");
    EXPECT(err.rfind("cannot read ", 0) == 0, "a missing file says cannot read: %s", err.c_str());
    const std::string empty = write_file("empty", {});
    err.clear();
    EXPECT(!read_file(empty, out, err), "an empty file does not read");
    EXPECT(err.find(" is empty") != std::string::npos, "an empty file says so: %s", err.c_str());
}

static void test_post_and_wait() {
    const std::vector<uint8_t> bytes = {4, 5, 6};
    const std::string path = write_file("post", bytes);
    Pool p;
    const auto f = p.post(path);
    p.wait(f);
    EXPECT(Pool::done(f), "the read landed");
    EXPECT(f->ok, "the read worked");
    EXPECT(f->bytes == bytes, "the bytes are the file's, on the worker's side of the wait");
    EXPECT(f->secs >= 0.0, "the read says how long it took");
    EXPECT(f->path == path, "the read names its file");
    const auto reaped = p.reap();
    EXPECT(reaped.size() == 1 && reaped[0] == f, "a waited-for read is reaped like any other (the wait does not reap)");
}

static void test_read_runs_on_the_worker() {
    // (the rule the whole port rests on: the read runs on the worker's thread and not the caller's - the
    //  caller posts and goes on with its own work while the read is in flight, and the request waits for
    //  its own read alone)
    Gate g;
    std::atomic<long long> reader_thread{0};
    const std::vector<uint8_t> known = {9, 9, 9, 9};
    Pool p;
    p.set_reader([&](const std::string&, std::vector<uint8_t>& out, std::string& err) {
        reader_thread.store((long long) std::hash<std::thread::id>{}(std::this_thread::get_id()));
        g.await_open();   // (held: the read cannot land until the test lets it)
        out = known;
        err.clear();
        return true;
    });
    const std::string path = write_file("gated", {1});
    const auto f = p.post(path);
    EXPECT(!Pool::done(f), "a gated read has not landed");
    long long work = 0;
    for (int i = 0; i < 100000; ++i) ++work;   // (the caller's own work - the other conversations' rounds)
    EXPECT(work == 100000, "the caller went on while the read was in flight");
    EXPECT(!Pool::done(f), "... and the read was still its own to wait for");
    const auto main_thread = (long long) std::hash<std::thread::id>{}(std::this_thread::get_id());
    g.release();
    p.wait(f);
    EXPECT(Pool::done(f) && f->ok && f->bytes == known, "the gated read landed with the reader's bytes");
    EXPECT(reader_thread.load() != 0 && reader_thread.load() != main_thread,
           "the read ran on the worker's thread, not the caller's");
}

static void test_wait_names_one_read() {
    Gate g;
    Pool p;
    p.set_reader([&](const std::string& path, std::vector<uint8_t>& out, std::string& err) {
        if (path.find("gate") != std::string::npos) g.await_open();
        out = {2};
        err.clear();
        return true;
    });
    const std::string a = write_file("plain-a", {1});
    const std::string b = write_file("gate-b", {1});
    const auto fa = p.post(a);   // (first in line: it lands on its own)
    const auto fb = p.post(b);   // (behind it: gated)
    p.wait(fa);
    EXPECT(Pool::done(fa), "the first read landed");
    EXPECT(!Pool::done(fb), "... and the wait named the first read, not the one behind it");
    g.release();
    p.wait(fb);
    EXPECT(Pool::done(fb), "the gated read landed once its gate opened");
}

static void test_in_flight_and_reap() {
    Gate g;
    Pool p;
    p.set_reader([&](const std::string&, std::vector<uint8_t>& out, std::string& err) {
        g.await_open();
        out = {3};
        err.clear();
        return true;
    });
    const std::string path = write_file("reap", {1});
    const auto f = p.post(path);
    EXPECT(p.in_flight(path), "a posted read is in flight");
    EXPECT(p.queued() >= 1, "... and queued");
    g.release();
    // (the worker lands it; until the serve thread reaps, it is still the request's: in flight)
    p.wait(f);
    EXPECT(p.in_flight(path), "a landed-but-unreaped read is still in flight (a second post would read it twice)");
    const auto done = p.reap();
    EXPECT(done.size() == 1 && done[0] == f, "reap takes the landed read out");
    EXPECT(!p.in_flight(path), "... and it is no longer in flight");
    EXPECT(p.reap().empty(), "a second reap is empty");
}

static void test_reap_order_and_flush() {
    Pool p;
    std::vector<std::shared_ptr<Fetch>> fs;
    std::vector<std::vector<uint8_t>> contents;
    for (int i = 0; i < 3; ++i) {
        contents.push_back({(uint8_t) (10 + i)});
        fs.push_back(p.post(write_file("order", contents.back())));
    }
    p.flush();
    for (const auto& f : fs)
        EXPECT(Pool::done(f), "every posted read landed");
    const auto reaped = p.reap();
    EXPECT(reaped.size() == 3, "all three reaped");
    EXPECT(p.queued() == 0, "the pool is empty once they are reaped");
    for (size_t i = 0; i < reaped.size() && i < 3; ++i) {
        EXPECT(reaped[i] == fs[i], "the reads reaped in the order they were posted");
        EXPECT(reaped[i]->bytes == contents[i], "... with their own bytes");
    }
}

static void test_failure_propagates() {
    Pool p;
    const std::string missing = (g_dir / "no-such-file").string();
    const auto f = p.post(missing);
    p.wait(f);
    EXPECT(!f->ok, "a missing file's read fails");
    EXPECT(f->err.rfind("cannot read ", 0) == 0, "... and says cannot read: %s", f->err.c_str());
    EXPECT(f->bytes.empty(), "... and lands no bytes");
    const auto reaped = p.reap();
    EXPECT(reaped.size() == 1 && reaped[0] == f, "the failed read is reaped like a worked one (its slot drops)");
}

static void test_notify_fires_on_the_worker() {
    Pool p;
    std::atomic<bool> fired{false};
    std::atomic<long long> notify_thread{0};
    p.set_notify([&] {
        notify_thread.store((long long) std::hash<std::thread::id>{}(std::this_thread::get_id()));
        fired.store(true);
    });
    const std::string path = write_file("notify", {1});
    const auto f = p.post(path);
    p.wait(f);
    // (the notify runs right after the landing - the wait may wake a hair before it, so it is waited for)
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (!fired.load() && std::chrono::steady_clock::now() < deadline)
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    EXPECT(fired.load(), "the notify fired when the read landed");
    const auto main_thread = (long long) std::hash<std::thread::id>{}(std::this_thread::get_id());
    EXPECT(notify_thread.load() != main_thread, "... on the worker's thread (the engine posts its event from it)");
}

static void test_destructor_drains() {
    const std::string path = write_file("drain", {1});
    std::shared_ptr<Fetch> f;
    {
        Pool p;
        f = p.post(path);
        // (no wait: the destructor drains - a read asked for is a read that lands - then joins)
    }
    EXPECT(Pool::done(f) && f->ok, "the engine's end let the read land");
}

static void test_find_names_the_read_in_flight() {
    Gate g;
    Pool p;
    p.set_reader([&](const std::string&, std::vector<uint8_t>& out, std::string& err) {
        g.await_open();
        out = {4};
        err.clear();
        return true;
    });
    const std::string path = write_file("find", {1});
    const auto f = p.post(path);
    const auto found = p.find(path);
    EXPECT(found == f, "the read in flight for a path is the one posted for it");
    EXPECT(p.in_flight(path), "... and in flight says so");
    EXPECT(p.find(g_dir.string() + "/nope") == nullptr, "a path with no read is not in flight");
    g.release();
    p.wait(f);
    EXPECT(p.find(path) == f, "... a landed-but-unreaped read is still the one in flight");
    p.reap();
    EXPECT(p.find(path) == nullptr, "... and once reaped it is no one's");
}

static void test_wait_any() {
    Gate g;
    Pool p;
    p.set_reader([&](const std::string&, std::vector<uint8_t>& out, std::string& err) {
        g.await_open();
        out = {5};
        err.clear();
        return true;
    });
    const std::string path = write_file("waitany", {1});
    const auto f = p.post(path);
    EXPECT(!p.wait_any(30), "with the read gated, wait_any times out (the loop re-polls its input)");
    g.release();
    EXPECT(p.wait_any(10000), "... and returns once the read lands");
    EXPECT(Pool::done(f), "... the read that landed is the one posted");
}

int main() {
    std::error_code ec;
    g_dir = fs::current_path() / "glm_restore_test-tmp";
    fs::remove_all(g_dir, ec);
    fs::create_directories(g_dir, ec);
    if (!fs::is_directory(g_dir)) {
        std::fprintf(stderr, "FAIL: cannot create %s\n", g_dir.string().c_str());
        return 1;
    }
test_read_file();
test_post_and_wait();
test_read_runs_on_the_worker();
test_wait_names_one_read();
test_in_flight_and_reap();
test_reap_order_and_flush();
    test_failure_propagates();
    test_notify_fires_on_the_worker();
    test_destructor_drains();
    test_find_names_the_read_in_flight();
    test_wait_any();
    fs::remove_all(g_dir, ec);
    if (g_fail == 0) std::printf("glm_restore_test: ok\n");
    else std::fprintf(stderr, "glm_restore_test: %d failure(s)\n", g_fail);
    return g_fail == 0 ? 0 : 1;
}