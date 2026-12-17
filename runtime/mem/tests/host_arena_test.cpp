// runtime/mem/tests/host_arena_test.cpp - the p3-host-arena CPU unit test (1.4 P3 item 7;
// ref/ARCH-saguaro.md 5.6 + 2.4, ref/SPEC-saguaro.md CTX-3a, MEM-1, PERF-9).
//
// The whole HostArena runs against gpu::fake - no GPU, no CUDA, no engine (the ledger_test /
// kv_ctx_guarantee_test pattern).  gpu::fake supplies exactly the two host facts the arena is
// written against (ARCH 15's L1 line: "memory with capacity, NUMA nodes, TTM limit"): per-NUMA-node
// host RAM and the TTM-style pinned cap (Config::pinned_cap_bytes).  The arena's HostArenaOps are
// wired to the fake: a chunk is ordinary memory the arena allocates, `reg` is the fake's
// host_register (the DMA pin - it enforces the node's RAM and the TTM cap and records the node),
// and the test counts the fake's register calls with gpu::fake::register_count().
//
// What is pinned here, per the plan's item 3:
//   * per-node placement: a chunk asked for on node k is registered on node k (host_node_of);
//   * the TTM bound: registered (pinned) bytes never pass Config::pinned_cap_bytes;
//   * the bounce past it: past the cap the arena stops pinning, the chunk stays pageable, the
//     bounce ring is put in place and the trade is logged ONCE - and growth still sub-allocates;
//   * no register call inside alloc(): the fake's register count does not move across alloc() -
//     cudaHostRegister never runs on the step path (PERF-9, ARCH 2.4).
#include "saguaro/mem/host_arena.hpp"

#include "gpu_fake.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

using namespace saguaro::mem;

namespace {

int checks = 0;
void check(bool ok, const char* label) {
    ++checks;
    if (!ok) { std::fprintf(stderr, "FAIL: %s\n", label); std::exit(1); }
}

// The Ledger's backend is never touched by note_alloc / note_free (observe-only accounting), so a
// backend that refuses everything satisfies the Ledger's constructor and proves the arena never
// routes an allocation through it (MEM-1: the arena makes no raw call, the Ledger records).
class RejectBackend : public Backend {
public:
    BackendError alloc_device(int, size_t, void** p) override { *p = nullptr; return BackendError::unsupported; }
    BackendError free_device(void*) override { return BackendError::unsupported; }
    BackendError alloc_host(size_t, bool, void** p) override { *p = nullptr; return BackendError::unsupported; }
    BackendError free_host(void*) override { return BackendError::unsupported; }
    BackendError register_host(void*, size_t) override { return BackendError::unsupported; }
    BackendError unregister_host(void*) override { return BackendError::unsupported; }
    BackendError mem_get_info(int, size_t* f, size_t* t) override { *f = 0; *t = 0; return BackendError::unsupported; }
    const char* name() const override { return "reject"; }
};

// The gpu::fake-backed ops.  `registered` records every successful host_register (chunk, node) so
// the placement checks can read the node back through gpu::fake's host_node_of; `logs` collects the
// arena's one-shot bounce notice.  Outlives the arena in main(), so the captures are safe.
struct Recorder {
    std::vector<std::pair<void*, int>> registered;
    std::vector<std::string> logs;
    HostArenaOps ops;
    Recorder() {
        Recorder* self = this;
        ops.alloc = [](size_t bytes, int) { return std::malloc(bytes == 0 ? 1 : bytes); };
        ops.free = [](void* p, size_t) { std::free(p); };
        ops.reg = [self](void* p, size_t bytes, int node) {
            const bool ok = maya::gpu::fake::host_register(p, bytes, node) == maya::gpu::fake::kSuccess;
            if (ok) self->registered.emplace_back(p, node);
            return ok;
        };
        ops.unreg = [](void* p) { return maya::gpu::fake::host_unregister(p) == maya::gpu::fake::kSuccess; };
        ops.log_once = [self](const std::string& msg) { self->logs.push_back(msg); };
    }
};

constexpr size_t MIB = 1ull << 20;
constexpr size_t CHUNK = 64 * MIB;   // the tests' chunk (the default is 1 GiB; checked below without allocating)

maya::gpu::fake::Config fake_cfg(int nodes, size_t ttm_cap) {
    maya::gpu::fake::Config c;
    c.device_count = 1;
    c.numa_nodes = nodes;
    c.node_bytes = 16ull << 30;          // per-node RAM: generous, so the node cap is not the binding limit
    c.pinned_cap_bytes = ttm_cap;        // the TTM-style pinned cap (0: no limit)
    return c;
}

}  // namespace

int main() {
    // ---- the shipped default is a 1 GiB chunk per NUMA node (ARCH 5.6), checked without allocating
    {
        HostArenaConfig d;
        check(d.chunk_bytes == kHostArenaChunkBytes && kHostArenaChunkBytes == (1ull << 30),
              "the default chunk is 1 GiB (ARCH 5.6)");
        check(d.mode == HostArenaMode::shared, "shared mode is the default (lazy, one chunk ahead)");
    }

    // ---- per-node placement: a chunk asked for on node k is registered on node k (CTX-3a)
    {
        maya::gpu::fake::configure(fake_cfg(2, 0));   // two nodes, no TTM cap
        check(maya::gpu::fake::numa_node_count() == 2, "the fake has two NUMA nodes");
        RejectBackend backend;
        Ledger ledger(backend);
        Recorder rec;
        HostArenaConfig cfg;
        cfg.chunk_bytes = CHUNK;
        HostArena arena(&ledger, rec.ops, cfg);

        check(arena.ensure_ahead(0, 0) == 1, "shared mode registers one chunk past the watermark");
        check(arena.ensure_ahead(1, 0) == 1, "the other node gets its own chunk");
        check(arena.registered_bytes(0) == CHUNK && arena.registered_bytes(1) == CHUNK,
              "each node holds its own registered chunk");
        // every registration landed on the node it was asked for (read back through the fake)
        bool on_node = true;
        for (const auto& [p, node] : rec.registered)
            if (maya::gpu::fake::host_node_of(p) != node) on_node = false;
        check(on_node && rec.registered.size() == 2, "each chunk is registered on its own NUMA node");
        // growth sub-allocates from the node's own chunk, on either node
        check(arena.alloc(4096, 0, 7) != nullptr && arena.alloc(4096, 1, 8) != nullptr,
              "alloc serves both nodes from their registered chunks");
    }

    // ---- the TTM bound and the bounce past it (CTX-3a, ARCH 5.6): pinned bytes never pass the cap;
    //      past it the chunk stays pageable, the bounce ring is put in place, logged ONCE, and growth
    //      still sub-allocates.
    {
        // cap 160 MiB = 2.5 chunks of 64 MiB: chunks 0 and 1 pin, chunk 2 is refused -> bounces
        maya::gpu::fake::configure(fake_cfg(1, 160 * MIB));
        RejectBackend backend;
        Ledger ledger(backend);
        Recorder rec;
        HostArenaConfig cfg;
        cfg.chunk_bytes = CHUNK;
        cfg.bounce_ring_bytes = 4 * MIB;
        HostArena arena(&ledger, rec.ops, cfg);

        check(arena.ensure_ahead(0, 0) == 1 && arena.ensure_ahead(0, CHUNK) == 1,
              "two chunks pin inside the TTM cap");
        check(arena.registered_bytes(0) == 2 * CHUNK, "two 64 MiB chunks are pinned (128 MiB)");
        check(!arena.bouncing(), "inside the cap nothing bounces");
        check(maya::gpu::fake::pinned_bytes() == 2 * CHUNK, "the fake sees 128 MiB pinned");

        // the third chunk would pass the cap (128 + 64 > 160): the registration is refused, the chunk
        // stays pageable, the bounce ring goes in, the trade is logged once
        check(arena.ensure_ahead(0, 2 * CHUNK) == 1, "the refused chunk still joins the arena (pageable)");
        check(arena.bouncing(), "past the TTM cap the arena bounces (pageable + bounce ring)");
        check(arena.registered_bytes(0) == 2 * CHUNK, "the bound holds: registered bytes stay at 128 MiB");
        check(maya::gpu::fake::pinned_bytes() <= 160 * MIB, "the fake's pinned total never passes the TTM cap");
        check(arena.bounce_ring_bytes() == 4 * MIB, "the pinned bounce ring is in place past the cap");
        check(rec.logs.size() == 1, "the bounce trade is logged once");
        // growth still sub-allocates past the cap (from the registered chunks first, then the pageable one)
        check(arena.alloc(CHUNK / 4, 0, 3) != nullptr, "growth sub-allocates past the TTM cap");
        // ... and it is still logged once after more growth and more ensure_ahead calls
        (void) arena.ensure_ahead(0, 3 * CHUNK);
        check(arena.alloc(CHUNK / 4, 0, 3) != nullptr && rec.logs.size() == 1,
              "further growth past the cap stays silent (logged once)");
    }

    // ---- no register call inside alloc() (PERF-9, ARCH 2.4): the fake's register count moves across
    //      ensure_ahead() but NEVER across alloc().  This is the rule the whole job exists for.
    {
        maya::gpu::fake::configure(fake_cfg(1, 0));
        RejectBackend backend;
        Ledger ledger(backend);
        Recorder rec;
        HostArenaConfig cfg;
        cfg.chunk_bytes = CHUNK;
        HostArena arena(&ledger, rec.ops, cfg);

        const uint64_t before = maya::gpu::fake::register_count();
        check(arena.ensure_ahead(0, 0) == 1, "ensure_ahead registers a chunk");
        const uint64_t after_ensure = maya::gpu::fake::register_count();
        check(after_ensure == before + 1, "ensure_ahead made exactly one registration (off the step)");

        // the decode path's growth: many sub-allocations, none of them registers
        for (int i = 0; i < 48; ++i)
            if (arena.alloc(MIB, 0, 11) == nullptr) { check(false, "alloc served 48 MiB from the registered chunk"); }
        const uint64_t after_alloc = maya::gpu::fake::register_count();
        check(after_alloc == after_ensure, "alloc() made NO registration - cudaHostRegister never runs on the step path");
        check(arena.reg_calls() == 1, "the arena's own registration counter agrees (one, from ensure_ahead)");
    }

    // ---- dedicated mode (MEM-11): ensure_all registers every chunk at load; growth then only
    //      sub-allocates and nothing is ever registered again.
    {
        maya::gpu::fake::configure(fake_cfg(1, 0));
        RejectBackend backend;
        Ledger ledger(backend);
        Recorder rec;
        HostArenaConfig cfg;
        cfg.chunk_bytes = CHUNK;
        cfg.mode = HostArenaMode::dedicated;
        HostArena arena(&ledger, rec.ops, cfg);

        check(arena.ensure_all(0, 4 * CHUNK) == 4, "dedicated mode registers all four chunks at load");
        const uint64_t at_load = maya::gpu::fake::register_count();
        check(arena.registered_bytes(0) == 4 * CHUNK, "all 256 MiB are pinned at load");
        for (int i = 0; i < 64; ++i)
            if (arena.alloc(MIB, 0, 5) == nullptr) { check(false, "dedicated growth sub-allocates"); }
        check(maya::gpu::fake::register_count() == at_load, "dedicated growth registers nothing (all at load)");
    }

    // ---- the Ledger sees the bytes under Owner::kv on the node, per conversation (MEM-1, CTX-3a):
    //      a sub-allocation charges kv+conv on that node's row; release gives it back; retag moves it.
    {
        maya::gpu::fake::configure(fake_cfg(1, 0));
        RejectBackend backend;
        Ledger ledger(backend);
        Recorder rec;
        HostArenaConfig cfg;
        cfg.chunk_bytes = CHUNK;
        HostArena arena(&ledger, rec.ops, cfg);
        (void) arena.ensure_ahead(0, 0);

        const uint64_t kv0 = ledger.bytes(Owner::kv, Where::host_pinned, 0);
        void* a = arena.alloc(MIB, 0, 42);
        check(a != nullptr, "the arena sub-allocated");
        check(ledger.bytes(Owner::kv, Where::host_pinned, 0) == kv0 + MIB,
              "the sub-allocation is charged to Owner::kv on the node's row");
        check(arena.conv_bytes(42) == MIB, "the conversation's bytes are tracked");
        // the conversation row shows in the table under conv 42
        bool conv_row = false;
        for (const DeviceTable& v : ledger.table().views)
            for (const OwnerRow& r : v.owners)
                if (r.owner == Owner::kv && r.conv == 42 && r.current == MIB) conv_row = true;
        check(conv_row, "the per-conversation K/V row (kv/conv) is in the ledger table");
        arena.release(a);
        check(ledger.bytes(Owner::kv, Where::host_pinned, 0) == kv0, "release gives the bytes back");
        check(arena.conv_bytes(42) == 0, "the conversation's row empties");
        // retag moves a live sub-allocation to another conversation (the dedicated give-way's move)
        void* b = arena.alloc(MIB, 0, 1);
        check(arena.retag(b, 2), "retag moves the sub-allocation");
        check(arena.conv_bytes(1) == 0 && arena.conv_bytes(2) == MIB, "retag moved the bytes to the new conversation");
    }

    std::printf("host_arena_test: %d checks OK\n", checks);
    return 0;
}