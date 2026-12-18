// runtime/mem/tests/mem_worker_test.cpp - the p3-mem-thread-pregrow CPU unit test (1.4 P3 item 7;
// ref/ARCH-saguaro.md 2.1's `mem` row + 2.2 + 2.3 + 2.4; ref/SPEC-saguaro.md PERF-9, OBS-3).
//
// The whole `mem` worker runs against gpu::fake - no GPU, no CUDA, no engine (the host_arena_test /
// ledger_test pattern).  gpu::fake supplies the host memory the arena's chunks come from and counts
// the registration calls, so the test can prove the DMA pin ran on the worker's thread and never on
// the caller's.
//
// What is pinned here, per the plan's item 4:
//   * jobs run OFF the caller's thread - the handler records the thread it ran on and it is never
//     the poster's (ARCH 2.1: the `mem` thread owns the backing work);
//   * completions come BACK to the serve loop - the worker posts them, the caller drains them;
//   * the stall counter moves ONLY when the watermark is crossed - a post under the watermark is not
//     a stall (the backing is ahead, the ask keeps it ahead), and only a row whose window does not
//     fit what is backed counts (ARCH 2.4: "a stall waits on `mem` (counted
//     saguaro_grow_stall_total; target 0)");
//   * shutdown DRAINS - every job already posted runs before the thread joins, so a shutdown never
//     loses a back the step asked for;
//   * a full queue drops rather than blocking the step (ARCH 2.4's "<= 0.2 us per row": post() never
//     waits on the worker, and the watermark posts again at the next step);
//   * the arena's ensure runs on the worker's thread (ARCH 5.6) - the fake's register_count moves
//     and the registration's thread is the worker's, never the caller's.
#include "saguaro/mem/host_arena.hpp"
#include "saguaro/mem/mem_worker.hpp"

#include "gpu_fake.hpp"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <vector>

using namespace saguaro::mem;

namespace {

int checks = 0;
void check(bool ok, const char* label) {
    ++checks;
    if (!ok) { std::fprintf(stderr, "FAIL: %s\n", label); std::exit(1); }
}

// Spin until `pred` holds, or give up.  The worker is a real thread, so the test waits on it rather
// than sleeping a fixed time.
template <class P>
bool wait_for(P pred, int ms = 5000) {
    const auto t0 = std::chrono::steady_clock::now();
    while (!pred()) {
        if (std::chrono::steady_clock::now() - t0 > std::chrono::milliseconds(ms)) return false;
        std::this_thread::yield();
    }
    return true;
}

// The Ledger's backend is never touched by note_alloc / note_free (observe-only accounting), so a
// backend that refuses everything satisfies the Ledger's constructor (the host_arena_test pattern).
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

// A worker whose handler just counts and echoes the job back, and records the thread it ran on.
struct CountingWorker {
    std::atomic<int> ran{0};
    std::atomic<std::thread::id> thread{};
    MemWorker::Handler handler() {
        CountingWorker* self = this;
        return [self](const Job& j) {
            self->thread.store(std::this_thread::get_id());
            ++self->ran;
            return Completion{j.kind, j.conv, true, j.cells, j.seq};
        };
    }
};

Job back_job(ConvId conv, int64_t cells) {
    Job j;
    j.kind = JobKind::back;
    j.conv = conv;
    j.cells = cells;
    return j;
}

}  // namespace

int main() {
    const std::thread::id caller = std::this_thread::get_id();

    // ---- jobs run OFF the caller's thread, and completions come back to it -----------------------
    {
        CountingWorker cw;
        MemWorker w(cw.handler(), /*depth=*/64);
        check(w.running(), "the worker is running after it is built");
        check(cw.thread.load() == caller || cw.thread.load() == std::thread::id{},
              "nothing has run yet (the queue was empty)");

        const bool posted = w.post(back_job(11, 4096));
        check(posted, "post() accepted the job");
        check(wait_for([&] { return cw.ran.load() == 1; }), "the job ran");
        check(cw.thread.load() != caller, "the job ran on the WORKER's thread, not the caller's");

        Completion out[8];
        const size_t n = w.drain(out, 8);
        check(n == 1, "exactly one completion came back to the serve loop");
        check(n == 1 && out[0].kind == JobKind::back && out[0].conv == 11 && out[0].ok &&
                      out[0].done == 4096,
              "the completion carries the job's identity and what was done");
        check(w.drain(out, 8) == 0, "draining again is empty (non-blocking)");

        check(w.posted() == 1 && w.done() == 1 && w.dropped() == 0, "the worker's counters agree");
    }

    // ---- the stall counter moves ONLY when the watermark is crossed ------------------------------
    {
        CountingWorker cw;
        MemWorker w(cw.handler(), /*depth=*/64);
        PregrowGate gate(&w, /*watermark_cells=*/4096);

        // Steady state: the backing is far past the watermark and the window fits.  One compare, no
        // post, no stall (ARCH 2.4: "The only per-row costs are the comparisons").
        GrowthCheck r = gate.check(1, Where::device, 0, /*pos=*/0, /*window=*/100, /*backed_hi=*/100000);
        check(r == GrowthCheck::kBacked, "steady state: the row is backed, nothing posted");
        check(gate.posts() == 0, "steady state: no back job posted");
        check(gate.grow_stall_total() == 0, "steady state: no stall counted");

        // Under the watermark but the window still fits: the ask goes out, the step still runs.
        // A POST is not a stall - the backing is ahead, this keeps it ahead.
        r = gate.check(1, Where::device, 0, /*pos=*/99000, /*window=*/100, /*backed_hi=*/100000);
        check(r == GrowthCheck::kPosted, "under the watermark: a back job was posted");
        check(gate.posts() == 1, "under the watermark: exactly one post");
        check(gate.grow_stall_total() == 0, "under the watermark: still NO stall (the backing is ahead)");
        check(wait_for([&] { return cw.ran.load() == 1; }), "the posted back job ran on the worker");

        // The window does not fit what is backed: THIS is the stall, and it is counted.
        r = gate.check(1, Where::device, 0, /*pos=*/99950, /*window=*/100, /*backed_hi=*/100000);
        check(r == GrowthCheck::kStall, "the window does not fit: the step WAITS");
        check(gate.grow_stall_total() == 1, "the window does not fit: the stall is counted once");
        check(gate.posts() == 2, "the stall still asked for more backing (the ask is not the stall)");

        // A row past the watermark again: no post, and the counter did not move again.
        r = gate.check(1, Where::device, 0, /*pos=*/0, /*window=*/100, /*backed_hi=*/100000);
        check(r == GrowthCheck::kBacked, "back to steady state: backed, no post");
        check(gate.grow_stall_total() == 1, "the stall counter did not move for a backed row");

        // A null worker: the compare and the stall figure still work, nothing is posted.
        PregrowGate alone(nullptr, 4096);
        const GrowthCheck a = alone.check(2, Where::device, 0, 0, 100, 100000);
        check(a == GrowthCheck::kBacked, "no worker attached: a backed row is still backed");
        const GrowthCheck s = alone.check(2, Where::device, 0, 99990, 100, 100000);
        check(s == GrowthCheck::kStall, "no worker attached: a row that does not fit still stalls");
        check(alone.posts() == 0, "no worker attached: nothing is posted");
        check(alone.grow_stall_total() == 1, "no worker attached: the stall still counts");
    }

    // ---- a full queue drops rather than blocking the step ----------------------------------------
    {
        // A handler that never finishes: the queue fills, and post() must keep returning.
        std::atomic<bool> release{false};
        std::atomic<int> entered{0};
        MemWorker w([&](const Job& j) {
            ++entered;
            while (!release.load()) std::this_thread::yield();
            return Completion{j.kind, j.conv, true, j.cells, j.seq};
        },
                    /*depth=*/4);
        check(w.post(back_job(1, 1)), "the first job was posted");
        check(wait_for([&] { return entered.load() == 1; }), "the first job took the worker");
        for (int i = 0; i < 4; ++i) check(w.post(back_job(1, 1)), "the queue takes its bound");
        check(!w.post(back_job(1, 1)), "a FULL queue refuses rather than blocking the step");
        check(w.dropped() == 1, "the refused post is counted as dropped");
        release.store(true);
    }

    // ---- shutdown DRAINS: every job already posted runs before the thread joins ------------------
    {
        std::atomic<int> ran{0};
        std::vector<Completion> seen;
        {
            MemWorker w([&](const Job& j) {
                ++ran;
                return Completion{j.kind, j.conv, true, j.cells, j.seq};
            },
                        /*depth=*/256);
            for (int i = 0; i < 200; ++i) w.post(back_job(static_cast<ConvId>(i), i));
            check(w.posted() == 200, "all 200 jobs were posted");
            w.stop();   // drains: the thread does not join until the queue is empty
            check(ran.load() == 200, "shutdown DRAINED: all 200 posted jobs ran before the join");
            check(!w.running(), "the worker is stopped after stop()");
            Completion out[256];
            const size_t n = w.drain(out, 256);
            check(n == 200, "the drained jobs' completions survived the shutdown");
            seen.assign(out, out + n);
            check(!w.post(back_job(1, 1)), "a stopped worker refuses new jobs");
        }
        // The completions are the caller's now: every job's identity came back.
        bool all = seen.size() == 200;
        for (const Completion& c : seen)
            if (!c.ok || c.kind != JobKind::back) all = false;
        check(all, "every completion came back ok and of the job's kind");
    }

    // ---- the arena's ensure runs on the WORKER's thread (ARCH 5.6; gpu::fake) --------------------
    {
        maya::gpu::fake::Config fc;
        fc.device_count = 1;
        fc.numa_nodes = 1;
        fc.node_bytes = 1ull << 30;
        fc.pinned_cap_bytes = 0;
        maya::gpu::fake::configure(fc);

        RejectBackend backend;
        Ledger ledger(backend);
        HostArenaConfig ac;
        ac.chunk_bytes = 16ull << 20;   // small enough to allocate in a test
        ac.mode = HostArenaMode::shared;
        HostArenaOps ops;
        ops.alloc = [](size_t bytes, int) { return std::malloc(bytes == 0 ? 1 : bytes); };
        ops.free = [](void* p, size_t) { std::free(p); };
        ops.reg = [](void* p, size_t bytes, int node) {
            return maya::gpu::fake::host_register(p, bytes, node) == maya::gpu::fake::kSuccess;
        };
        ops.unreg = [](void* p) { return maya::gpu::fake::host_unregister(p) == maya::gpu::fake::kSuccess; };
        HostArena arena(&ledger, std::move(ops), ac);

        std::atomic<std::thread::id> ensure_thread{};
        std::atomic<int> ensures{0};
        MemWorker w([&](const Job& j) {
            if (j.kind == JobKind::arena_ensure) {
                ensure_thread.store(std::this_thread::get_id());
                ++ensures;
                if (j.ptr != nullptr && j.grain > 0) {
                    // the range shape, PIECES mode
                    const HostArena::RangeEnsure r = arena.ensure_ahead(j.ptr, j.bytes, j.grain);
                    const bool ok = r == HostArena::RangeEnsure::registered ||
                                    r == HostArena::RangeEnsure::already;
                    return Completion{j.kind, j.conv, ok, ok ? (int64_t) j.bytes : 0, j.seq};
                }
                // the chunk shape: keep `node` registered past its watermark
                const int added = arena.ensure_ahead(j.node, j.bytes);
                return Completion{j.kind, j.conv, added > 0, added, j.seq};
            }
            return Completion{j.kind, j.conv, false, 0, j.seq};
        },
                    /*depth=*/16);

        const uint64_t before = maya::gpu::fake::register_count();
        check(before == 0, "the fake has registered nothing yet");

        // The chunk shape: keep node 0 registered one chunk past its watermark.
        const Job j = arena_ensure_chunk_job(/*node=*/0, /*backed_bytes=*/0, /*conv=*/5);
        check(w.post(j), "the arena-ensure job was posted");
        check(wait_for([&] { return arena.chunk_count(0) >= 1; }), "the arena took a chunk for node 0");
        check(ensure_thread.load() != caller, "HostArena::ensure_ahead ran on the WORKER's thread");
        check(maya::gpu::fake::register_count() > before, "the DMA registration happened (off the step)");

        Completion out[4];
        check(w.drain(out, 4) == 1, "the arena's ensure posted its completion back");
        check(out[0].kind == JobKind::arena_ensure && out[0].conv == 5 && out[0].ok,
              "the completion is the arena's and says what it did");

        // The range shape, PIECES mode: the safe range shape the builder exists for.  Wait on the
        // arena's own recorded prefix, not on the handler's counter (which moves before the work).
        std::vector<uint8_t> range(64 * 1024, 0);
        arena.adopt_range(0, range.data(), range.size());
        const Job rj = arena_ensure_range_job(range.data(), range.size(), /*grain=*/4096, /*conv=*/6);
        check(w.post(rj), "the range-shape ensure job was posted");
        check(wait_for([&] { return arena.adopted_registered(range.data()) == range.size(); }),
              "the range shape registered the whole adopted extent");
        check(ensure_thread.load() != caller, "the range shape also ran on the worker's thread");
        check(arena.is_backed(range.data(), range.size()),
              "the adopted range's registration is now ahead of need (is_backed says so)");
    }

    std::printf("mem_worker_test: %d checks passed\n", checks);
    return 0;
}