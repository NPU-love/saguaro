// runtime/mem/unified_drain.hpp - the unified pool's drain (MU-2, PLAN-mu-2-mac-drain; 1.4 P3;
// ref/DESIGN-metal-unify.md 6's MU-2 row: "the arena as `experts` Evictable rank 7 on unified
// (release = give_way ..., offer = grow_back to target)"; ref/SPEC-saguaro.md MEM-9; D-008, D-046).
//
// MU-3 (mac_pressure.hpp) gave PressureMonitor the Mac sampler and the decision table: a warn /
// critical posts a give ask on Where::unified, the 10 s hold + the 1.3.4 hysteresis post the CLEAR.
// This file is the OTHER half the Mac needed - the DRAIN and the two GATES the Mac's 12-19 interim
// measurement added (INPUT, arena-regrowth A/B, saguaro/q1-mac-arena-fill 711ae3251):
//
//   * the arena is the table's rank-7 Evictable on the unified pool (UnifiedArenaEvictable): the
//     give runs through Broker::external_pressure(Where::unified, 0, want) at a quiet point and the
//     CLEAR through Broker::regrow() (K/V first, then experts - D-008), the one mechanism (MEM-9);
//   * GATE 1 - skip when available is high: macOS's pressure level lags its own count by seconds
//     (the give at 46% available freed 0.00 - the level was stale), and wears the arena down on
//     warns that no longer match the memory (16.1 -> 9.3 GB in one growth cycle). A give is
//     skipped while the sampler's share (kern.memorystatus_level, %) stands at or above
//     cfg.skip_pct (default kUnifiedGiveSkipPct: the warns the M2 Max measured land at 8-23%, so
//     30% says the level lags and the arena keeps its fill - the acceptance's "the arena holds
//     its fill on a 32 GB Mac"). An unknown share (-1) never skips: unknown is not the gate's
//     business (the monitor's own hysteresis stands).
//   * GATE 2 - hysteresis on a dry give: when the last give freed NOTHING (the arena is at its
//     least layout, give_way has no slots left to retire), asking again only flogs it - the drain
//     suppresses further gives until the pressure clears (the CLEAR resets it; the device path's
//     two-round rule, pressure.hpp's kUnansweredRoundsToStop, is the sibling: a give that is not
//     answered is not asked again until the state changes).
//
// Header-only and pure like the rest of runtime/mem (ARCH 0's library rule): the ops are injected -
// the engine (generate.cpp's foreign_unified_tick) wires them to the Metal arena's give_way /
// grow_back through the Broker, the CPU test (runtime/mem/tests/unified_drain_test.cpp) wires them
// to a fake arena on gpu::fake's unified pool - and the drain runs on the serve thread at the
// quiet point, never on the pressure thread (ARCH 2.1: the pressure thread posts, it never acts).
#pragma once

#include "saguaro/mem/evictable.hpp"
#include "saguaro/mem/pressure.hpp"

#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <string_view>

namespace saguaro::mem {

// ---- the arena as the table's rank-7 Evictable (DESIGN-metal-unify 6's MU-2 row) ------------------------

// The rank of the compiled table's expert step, READ from config::kGiveWayOrder and never retyped
// (D-002; evict_experts.cpp's give_rank_of is the engine's copy of this read). 0 when the id is not
// in the table - a rank the Broker never walks (ranks 1..7), so the evictable would never give.
inline GiveRank unified_arena_rank() {
    for (size_t i = 0; i < kGiveWaySteps; ++i) {
        if (std::strcmp(config::kGiveWayOrder[i].id, "expert_vram_cache") == 0)
            return static_cast<GiveRank>(config::kGiveWayOrder[i].rank);
    }
    return 0;
}

// The streamed expert arena on a unified machine (Metal) as an Evictable: owner experts, rank 7
// (expert_vram_cache - the arena IS the expert store there), releasable on Where::unified only.
// The ops are the engine's seams (window_arena_give / window_arena_grow / window_unified_used) or,
// in the CPU test, a fake arena over gpu::fake's one pool:
//   give(want): retire slots until `want` bytes were given (give_way, by_size - stream.h:75-77's
//               rule: an idle arena macOS compressed is mostly not resident); returns what was freed;
//   grow(room): revive the retired slots while `room` allows (grow_back's fits lambda - the engine
//               bounds it by the footprint cap, pressure_regrow_fits);
//   mapped():   the arena's bytes in use now (the critical give's basis, as the sampler's pool_used).
class UnifiedArenaEvictable : public Evictable {
public:
    struct Ops {
        std::function<size_t(size_t)> give;
        std::function<void(size_t)> grow;
        std::function<size_t()> mapped;
    };

    explicit UnifiedArenaEvictable(Ops ops) : ops_(std::move(ops)) {}

    Owner owner() const override { return Owner::experts; }
    GiveRank rank() const override { return unified_arena_rank(); }
    double cost_per_byte() const override { return 1.0; }   // breaks ties inside a rank only (MEM-7)

    size_t releasable(Where where, int) const override {
        if (where != Where::unified || !ops_.mapped) return 0;
        return ops_.mapped();
    }

    size_t release(Where where, int, size_t want, QuietPoint) override {
        if (where != Where::unified || want == 0 || !ops_.give) return 0;
        const size_t got = ops_.give(want);
        return got < want ? got : want;
    }

    void offer(Where where, int, size_t room) override {
        if (where != Where::unified || room == 0 || !ops_.grow) return;
        ops_.grow(room);
    }

private:
    Ops ops_;
};

// ---- the gated drain (the two gates above) -----------------------------------------------------------------

// The share at or above which a give ask is skipped (gate 1): the M2 Max's warns measured at 8-23%
// available, the stale 46% one freed nothing - 30% separates "macOS is short" from "the level lags".
inline constexpr double kUnifiedGiveSkipPct = 30.0;

class UnifiedGiveDrain {
public:
    struct Config {
        double skip_pct = kUnifiedGiveSkipPct;   // gate 1's bar (the % of the RAM available)
    };

    // give(want): the ask through the Broker (external_pressure on Where::unified), bytes given;
    // regrow(): the CLEAR through the Broker (regrow: K/V first, then experts - D-008);
    // pct(): the share of the RAM available now (%, -1 unknown) - gate 1's figure, read at the quiet
    // point (the ask's beat sampled it up to a second earlier; the level lags, so the fresh figure
    // is the honest one); log(): the house logger's sink (the test captures the lines).
    struct Ops {
        std::function<size_t(size_t)> give;
        std::function<void()> regrow;
        std::function<double()> pct;
        std::function<void(std::string_view)> log;
    };

    UnifiedGiveDrain(Ops ops) : ops_(std::move(ops)) {}
    UnifiedGiveDrain(Ops ops, Config cfg) : ops_(std::move(ops)), cfg_(cfg) {}

    // One posted ask. Returns the bytes the arena gave (0: a CLEAR, or a gate skipped it). Asks the
    // queue holds before a CLEAR are stale (the drains' REVIEW N3 rule - generate.cpp's ticks drop
    // them; run() would apply them and the regrow would take them straight back, churn either way).
    size_t run(const PressureRequest& r) {
        if (r.host || r.where != Where::unified) return 0;   // not the unified pool's ask
        if (r.want == 0) {
            if (ops_.regrow) ops_.regrow();
            ++clears_;
            const uint64_t given = given_;
            suppressed_ = false;   // gate 2 resets with the pressure: the arena may answer again
            log("mem.unified_clear{given=" + std::to_string(given) + ",asks=" + std::to_string(asks_) +
                ",skipped_high=" + std::to_string(skipped_high_) + ",skipped_dry=" + std::to_string(skipped_dry_) +
                ",note=the pressure cleared: the regrow is K/V first, then experts}");
            return 0;
        }
        ++asks_;
        if (suppressed_) {   // gate 2: the last give freed nothing - the arena is at its least
            ++skipped_dry_;
            return 0;
        }
        const double p = ops_.pct ? ops_.pct() : -1.0;
        if (p >= cfg_.skip_pct) {   // gate 1: the level lags; available is high - the arena keeps its fill
            ++skipped_high_;
            if (!high_said_) {
                high_said_ = true;
                log("mem.unified_skip{available_pct=" + fmt(p) + ",bar=" + fmt(cfg_.skip_pct) +
                    ",note=macOS's level lags its own count; the arena is not worn down while the share stands high}");
            }
            return 0;
        }
        high_said_ = false;
        const size_t freed = ops_.give ? ops_.give(r.want) : 0;
        if (freed == 0) {   // gate 2: nothing came back - the arena has nothing left to give
            suppressed_ = true;
            log("mem.unified_dry{want=" + std::to_string(r.want) +
                ",note=the arena gave nothing back; it is not asked again until the pressure clears}");
            return 0;
        }
        given_ += freed;
        log("mem.unified_give{want=" + std::to_string(r.want) + ",freed=" + std::to_string(freed) + "}");
        return freed;
    }

    // ---- the state the log and the test read -----------------------------------------------------------
    bool suppressed() const { return suppressed_; }
    uint64_t given() const { return given_; }
    uint64_t asks() const { return asks_; }
    uint64_t skipped_high() const { return skipped_high_; }
    uint64_t skipped_dry() const { return skipped_dry_; }
    uint64_t clears() const { return clears_; }

private:
    static std::string fmt(double v) {
        char b[32];
        std::snprintf(b, sizeof b, "%.0f", v);
        return b;
    }

    void log(std::string_view line) const {
        if (ops_.log) {
            ops_.log(line);
        } else {
            const std::string s(line);
            std::fprintf(stderr, "%s\n", s.c_str());
        }
    }

    Ops ops_;
    Config cfg_;
    bool suppressed_ = false;   // gate 2's state: the last give freed nothing
    bool high_said_ = false;    // gate 1's skip said once per stand (the log's one-line-per-event shape)
    uint64_t given_ = 0;
    uint64_t asks_ = 0;
    uint64_t skipped_high_ = 0;
    uint64_t skipped_dry_ = 0;
    uint64_t clears_ = 0;
};

}  // namespace saguaro::mem