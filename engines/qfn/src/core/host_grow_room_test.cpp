// paul-oom-140b6: include/strata/core/host_grow_room.hpp - the reserve a K/V host-copy grow may not pin into,
// the expert RAM tier's GPU-registered share, and the host's guaranteed context, on the 1.4.0-beta.6 Paul
// gate's own numbers (ref-paul-oom-140b6/server.log).  A fake tier reproduces the "gave 0.00 GiB back"
// condition: relieve_ram gives only the bytes outside the registered prefix (expert_source.cpp,
// relieve_ram_floor's give(complement_pin_limit_) with allow_unpin false).
#include "strata/core/host_grow_room.hpp"

#include <cstdio>
#include <cstdlib>

using namespace strata::core::host_grow;

namespace {
int checks = 0;
void check(bool ok, const char* label) {
    ++checks;
    if (!ok) { std::fprintf(stderr, "FAIL: %s\n", label); std::exit(1); }
}
constexpr uint64_t GI = 1ull << 30;
constexpr uint64_t MI = 1ull << 20;
uint64_t gib(double g) { return (uint64_t) (g * (double) GI); }

// The tier as the K/V grow's relief sees it: `resident` bytes, the hottest `registered` of them GPU-registered.
// give() is relieve_ram_floor(bytes, 0, nullptr, /*allow_unpin=*/false): only the unregistered tail goes.
struct FakeTier {
    uint64_t resident, registered, given = 0;
    uint64_t giveable() const { return resident - registered - given; }
    uint64_t give(uint64_t ask) {
        const uint64_t g = std::min(ask, giveable());
        given += g;
        return g;
    }
};

// The pre-fix registration share (generate.cpp, P124e): max(gib * 0.5, gib - max_context x 15.4 KiB - 2.0).
double old_register_gib(double budget_gib, double max_context) {
    const double kv_gib = max_context * 15.4 * 1024.0 / (double) GI;
    return std::max(budget_gib * 0.5, budget_gib - kv_gib - 2.0);
}
}  // namespace

int main() {
    // Paul (P40, 31.25 GiB RAM, --resident-budget-gib 8, --max-context 1048576).  The log's facts:
    //   "the expert RAM tier registers its hottest 4.0 of 8.0 GiB"; "resident 5.69 GiB, pinned 4.00 GiB";
    //   "22.69 GiB of pinned K/V for the sessions at that context"; "host RAM plan: ... 18.49 GiB available".
    const uint64_t mem_total = gib(31.25);
    const uint64_t reserve = reserve_bytes(mem_total);
    check(reserve == 4 * GI, "D-019: max(4 GiB, 10 %) of 31.25 GiB is the 4 GiB floor");
    check(reserve_bytes(gib(96)) == gib(9.6), "D-019: mortar's 96 GiB keeps 10 % (9.6 GiB)");

    {   // 1. the 0-give condition, reproduced with the pre-fix registration
        const double reg = old_register_gib(8.0, 1048576.0);
        check(reg == 4.0, "the old formula registers half the budget whatever the K/V needs (4.0 of 8.0)");
        FakeTier t{gib(5.69), gib(reg)};
        // the log: "gave 1.69 GiB back (2.35 asked)", then "gave 0.00 GiB back (0.70 asked)" ... "(6.48 asked)"
        const uint64_t first = t.give(gib(2.35));
        check(first == gib(5.69) - gib(4.0), "first ask: only the 1.69 GiB outside the registration goes");
        check(t.give(gib(0.70)) == 0 && t.give(gib(6.48)) == 0, "every later ask: 0.00 back - the tier is at its "
                                                                 "registered floor, not empty");
    }
    {   // 2. the fix: the registration fits beside the K/V growth to --max-context and the reserve
        const uint64_t avail = gib(18.49), reserved = gib(22.69), backed = gib(0.77);
        const uint64_t cap = tier_register_cap(8 * GI, avail, reserved - backed, reserve);
        check(cap == 0, "Paul: 18.49 GiB cannot hold 21.92 GiB of K/V growth + 4 GiB: register nothing");
        FakeTier t{gib(5.69), cap};
        check(t.give(gib(2.35)) == gib(2.35) && t.give(gib(6.48)) == gib(5.69) - gib(2.35),
              "with nothing registered every tier byte gives way to the growing copy");
        // a big box keeps its registration: 90 GiB available, 11 GiB of growth, 9.6 GiB reserve -> the whole budget
        check(tier_register_cap(8 * GI, gib(90), gib(11), gib(9.6)) == 8 * GI, "a roomy box registers the budget");
        // in between: what the growth and the reserve leave
        check(tier_register_cap(8 * GI, gib(20), gib(14), 4 * GI) == 2 * GI, "the registration is what is left");
        check(tier_register_cap(8 * GI, std::nullopt, 0, 4 * GI) == 0, "unknown RAM: register nothing");
    }
    {   // 3. the grow gate: the last grows before the kill would have been refused, the early ones pass
        const uint64_t step = gib(0.03);
        // "the host copy grows by 0.03 GiB with 3.55 GiB of RAM available" - 30 s later the OOM killer
        const Verdict late = judge(gib(3.55), step, reserve);
        check(!late.fits && late.short_by == step + reserve - gib(3.55), "3.55 GiB left: refused, short by 0.48 GiB");
        check(judge(gib(10.02), step, reserve).fits, "10.02 GiB left (the run's first grows): fits");
        check(judge(gib(4.03), step, reserve).fits && !judge(gib(4.02), step, reserve).fits,
              "the line is exactly the reserve plus the step");
        check(judge(std::nullopt, step, reserve).fits, "no RAM reading: not judged (as before)");
        check(ask(gib(3.55), step, reserve) == step + reserve - gib(3.55), "the ask is the shortfall under the reserve");
        check(ask(gib(10), step, reserve) == 0, "no ask while the reserve stands");
    }
    {   // 4. the guarantee at load: what the tier really frees for a grow, not its resident size
        const uint64_t ctx = 1048576, reserved = gib(22.69), backed = gib(0.80);
        const uint64_t avail = 12388458496ull;   // mem.pressure_host_enter{...available=12388458496} at the load's end
        const uint64_t old_cells = guaranteed_cells(avail, gib(1.69), backed, reserved, ctx, reserve);
        const uint64_t new_cells = guaranteed_cells(avail, gib(5.69), backed, reserved, ctx, reserve);
        check(old_cells < new_cells, "registering nothing lets the guarantee count the whole tier");
        // (11.54 + 1.69 + 0.80 - 4) GiB / (22.69 GiB / 1M) = 463K cells - below the 612,866 the card line printed
        check(old_cells > 450000 && old_cells < 470000, "pre-fix tier: the host held ~463K, not 612,866");
        check(guaranteed_cells(avail, gib(5.69), backed, reserved, ctx, reserve) <= ctx, "capped at the context");
        check(guaranteed_cells(gib(2), 0, 0, reserved, ctx, reserve) == 0, "under the reserve: nothing guaranteed");
        check(guaranteed_cells(std::nullopt, 0, 0, reserved, ctx, reserve) == ctx, "unknown RAM: not judged");
        check(guaranteed_cells(avail, 0, 0, 0, ctx, reserve) == ctx, "no streamed copy: not judged");
        std::printf("Paul host guarantee: %llu cells with the old registration, %llu with the fix (card line 612866)\n",
                    (unsigned long long) old_cells, (unsigned long long) new_cells);
    }
    (void) MI;
    std::printf("host_grow_room_test: %d checks passed\n", checks);
    return 0;
}
