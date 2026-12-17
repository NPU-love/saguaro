// engines/qfn/tests/core/evict_experts_test.cpp - p3-evict-experts: the expert VRAM cache as an Evictable
// (MEM-7 rank 7, `expert_vram_cache`) on gpu::fake - the p1-gpu-fake expert-cache pattern: the fake IS the
// card (cudaGetDeviceCount answers 1, cudaMalloc / cuMem* land on its capacity-accounted memory), so this
// runs with no GPU and no CUDA toolkit.  The three properties PLAN-p3-evict-experts step 3 names:
//
//   1. releasable never cuts the staging ring (MEM-8: the floor is the ring the expert stream needs, not
//      the old fixed `give_floor = 128`; a full ring releases nothing and giving stops at it).
//   2. coldest-first order (MEM-7 rank 7): the coldest expert gives way and a hotter one is moved to keep.
//   3. release / offer round trip keeps the bytes (D-008's regrow maps the given chunks back).
//
// Build: the evict_experts_test CMake target (engines/qfn/src/program/evict_experts.cpp + the fake's
// expert_cache.cpp + vmm.cpp beside it), or by hand with -Isrc/gpu/fake/compat -Isrc/gpu/fake
// -Iengines/qfn/include -Iruntime/mem/include -Iinclude -Iengines/qfn/src/program over this file,
// evict_experts.cpp, expert_cache.cpp, vmm.cpp, gpu_fake.cpp, cuda_compat.cpp and -pthread.
#include "evict_experts.hpp"

#include "gpu_fake.hpp"

#include <cuda_runtime.h>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace {

int checks = 0;
void check(bool ok, const char* what) {
    ++checks;
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

constexpr int64_t kSlots = 32, kLayers = 2, kExpert = 16, kBlob = 2ll << 20;   // 1 slot == 1 VMM chunk

void open_vmm(strata::core::ExpertCache& c, std::string& err) {
    strata::core::ExpertCache::set_vmm(true);   // the give path's caches are opened in VMM (generate.cpp)
    err.clear();
    if (!c.open(kSlots, kLayers, kExpert, kBlob, err)) {
        std::fprintf(stderr, "FAIL: open: %s\n", err.c_str());
        std::exit(1);
    }
}

std::vector<int32_t> residency() { return std::vector<int32_t>((size_t) (kLayers * kExpert), -1); }
std::vector<float> heat() { return std::vector<float>((size_t) (kLayers * kExpert), 0.0f); }

}  // namespace

int main() {
    int n = 0;
    if (cudaGetDeviceCount(&n) != cudaSuccess || n == 0) {
        std::puts("no device: skipped");
        return 77;
    }

    // ---- 1. releasable never cuts the staging ring (MEM-8) ------------------------------------------
    {
        strata::core::ExpertCache c;
        std::string err;
        open_vmm(c, err);
        check(c.vmm_range() != nullptr, "the cache is in VMM");
        strata::core::VmmRange* r = c.vmm_range();

        std::vector<int32_t> res = residency();
        std::vector<float> h = heat();
        std::vector<std::pair<int32_t, int32_t>> prof;
        strata::program::VramPlumbing plumb;   // every hook null: a no-op give

        strata::program::ExpertVramEvictable ev(c, 0, /*staging_slots*/ 8, kExpert, 0, kLayers, &res, &h, &prof, plumb);
        check(ev.owner() == saguaro::mem::Owner::experts, "the ledger tag is Owner::experts");
        check(ev.rank() == 7, "the rank is expert_vram_cache's (7), read from the table");
        // The kept experts above the ring: slots [8, 32) = 24 * 2 MiB.
        check(ev.releasable(saguaro::mem::Where::device, 0) == (size_t) ((kSlots - 8) * kBlob),
              "releasable is the bytes above the staging ring");

        // A ring the whole size of the cache: nothing is releasable.
        strata::program::ExpertVramEvictable full(c, 0, kSlots, kExpert, 0, kLayers, &res, &h, &prof, plumb);
        check(full.releasable(saguaro::mem::Where::device, 0) == 0, "a full staging ring releases nothing");

        // Give all the way down: the band stops AT the ring, releasable reaches 0 and never underflows,
        // and the ring's chunks are never unmapped.
        const size_t given = ev.release(saguaro::mem::Where::device, 0, (size_t) 1 << 40,
                                        saguaro::mem::QuietPoint::decode_step_end);
        check(given == (size_t) ((kSlots - 8) * kBlob), "the give freed everything above the ring");
        check(ev.give_lo() == 8, "the give band stopped at the staging ring");
        check(ev.releasable(saguaro::mem::Where::device, 0) == 0, "releasable is 0 at the ring, never below");
        bool ring_intact = true, band_gone = true;
        for (int64_t s = 0; s < kSlots; ++s) {
            const bool mapped = r->mapped(s);   // 1 slot == 1 chunk: chunk s is slot s
            if (s < 8) ring_intact = ring_intact && mapped;
            else band_gone = band_gone && !mapped;
        }
        check(ring_intact, "the staging ring's chunks were never cut");
        check(band_gone, "the band above the ring was given");
        c.close();
    }

    // ---- 2. coldest-first order (MEM-7 rank 7) ------------------------------------------------------
    {
        strata::core::ExpertCache c;
        std::string err;
        open_vmm(c, err);
        std::vector<int32_t> res = residency();
        std::vector<float> h = heat();
        std::vector<std::pair<int32_t, int32_t>> prof;

        // A HOT expert at the boundary slot (15, just below the give band's top) and a COLD expert in the
        // loan region [top, lend_lo): the give must give way the coldest and move the hotter to keep it.
        const int32_t hot = 0, cold = 1;   // expert indices (layer 0)
        res[(size_t) hot] = 15;            // hot at slot 15
        res[(size_t) cold] = 20;           // cold at slot 20, inside [16, 32)
        h[(size_t) hot] = 100.0f;          // hot
        h[(size_t) cold] = 1.0f;           // cold

        std::vector<std::pair<int64_t, int64_t>> evicted;
        strata::program::VramPlumbing plumb;
        plumb.evicted = [&](int64_t l, int64_t e) { evicted.emplace_back(l, e); };
        plumb.synced = [] { return true; };
        plumb.residency_uploaded = [] { return true; };
        plumb.blob_bytes = [](int64_t) { return kBlob; };
        int64_t loan_lo = kSlots;
        plumb.loan_lo = [&loan_lo] { return loan_lo; };
        plumb.log = [](std::string) {};

        strata::program::ExpertVramEvictable ev(c, 0, /*staging_slots*/ 0, kExpert, 0, kLayers, &res, &h, &prof, plumb);
        ev.set_top(16);   // the loan reaches down to slot 16: the give band's top

        const size_t given = ev.release(saguaro::mem::Where::device, 0, (size_t) kBlob,
                                        saguaro::mem::QuietPoint::decode_step_end);
        check(given == (size_t) kBlob, "one chunk given");
        check(evicted.size() == 1, "exactly one expert gave way");
        check(!evicted.empty() && evicted[0].first == 0 && evicted[0].second == cold,
              "the COLDEST expert gave way (coldest first)");
        check(res[(size_t) cold] == strata::core::kNotResident, "the cold expert is gone from the cache");
        check(res[(size_t) hot] == 20, "the hotter expert was moved into the cold one's slot to stay");
        c.close();
    }

    // ---- 3. release / offer round trip keeps the bytes (D-008) --------------------------------------
    {
        strata::core::ExpertCache c;
        std::string err;
        open_vmm(c, err);
        strata::core::VmmRange* r = c.vmm_range();
        const int64_t mapped0 = r->mapped_count();
        check(mapped0 == kSlots, "every chunk is mapped at open");

        std::vector<int32_t> res = residency();
        std::vector<float> h = heat();
        std::vector<std::pair<int32_t, int32_t>> prof;

        // A chunk queue: what the give frees, the offer maps back (the engine's slot budget is this queue).
        std::vector<strata::core::VmmChunk> q;
        strata::program::VramPlumbing plumb;
        plumb.chunk_give = [&](int, strata::core::VmmChunk hh) { q.push_back(hh); };
        plumb.chunk_take = [&](int, int64_t want) {
            std::vector<strata::core::VmmChunk> out;
            for (int64_t i = 0; i < want && !q.empty(); ++i) { out.push_back(q.back()); q.pop_back(); }
            return out;
        };
        plumb.synced = [] { return true; };
        plumb.residency_uploaded = [] { return true; };
        plumb.blob_bytes = [](int64_t) { return kBlob; };
        plumb.log = [](std::string) {};

        strata::program::ExpertVramEvictable ev(c, 0, /*staging_slots*/ 0, kExpert, 0, kLayers, &res, &h, &prof, plumb);

        const size_t give_b = (size_t) (8 * kBlob);
        check(ev.release(saguaro::mem::Where::device, 0, give_b, saguaro::mem::QuietPoint::decode_step_end) == give_b,
              "8 chunks given");
        check(r->mapped_count() == mapped0 - 8, "8 chunks came back to the driver");
        check((int64_t) q.size() == 8, "the 8 chunks are the budget's to hand back");

        ev.offer(saguaro::mem::Where::device, 0, give_b);
        check(r->mapped_count() == mapped0, "the round trip kept the bytes");
        check(q.empty(), "the budget handed every chunk back");
        c.close();
    }

    std::printf("evict_experts_test: PASS (%d checks)\n", checks);
    return 0;
}