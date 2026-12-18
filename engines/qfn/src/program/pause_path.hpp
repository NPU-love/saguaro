// engines/qfn/src/program/pause_path.hpp - p3-pause-engine (PLAN-migration P3 item 4; wave C):
// the PAUSE half of the grow path's tail - what happens when the broker answers `needs_pause`
// (p3-grow-path's BWAIT placeholder), instead of the slot only holding and retrying.  SPEC LIFE-8,
// LIFE-9, SCHED-9, SCHED-9a, MEM-7 steps (8)/(9), DRAFT-3; ref/ARCH-saguaro.md 1.2 + 5.4;
// DECISIONS D-001, D-030, D-032.  Header-only and pure like its neighbours (grow_path.hpp,
// displace.hpp): no device, no engine state beyond what the caller hands in, so the CPU test
// (engines/qfn/tests/core/pause_path_test.cpp) drives it with FAKE park/restore hooks.
//
// The decision chain when a grow/admit lands on kWaitMemory (the Broker walked free bytes and the
// table's ranks 1..7 and still came up short - needs_pause):
//   1. sched::pick_victim   (SCHED-9, MEM-7 step (8)): a running conversation of strictly LOWER
//                           base rank pauses.  Inert in P3 - everyone runs at config::kDefaultRank
//                           (5) - but decided and tested here, and live the moment ranks arrive.
//   2. sched::deadlock_break (SCHED-9a, MEM-7 step (9), D-030): every grower blocked, one shared
//                           rank, the table exhausted -> the most recently admitted grower pauses.
//   3. neither: kHold - the wait stands (BWAIT memory, SCHED-11's visible wait), and the slot
//                      retries at the next settle exactly as p3-grow-path step 1 left it.
// The table-first order is the caller's by construction: on_wait is called ONLY on the broker's
// needs_pause, i.e. after free bytes and ranks 1..7 are spent (displace.hpp leaves table_exhausted
// to the caller; this is where it is wired).
//
// The pause itself (LIFE-8): the victim is deferred to the NEXT STEP BOUNDARY - no window of it in
// flight - where its VRAM window + host copy go through the store's park path (generate.cpp's
// park_body, the SAME path idle conversations take) with its drafter state (DRAFT-3), while its
// BSlot fields (x, p, produced, draft, sampler state) stay in engine memory.  One protocol line
// `BPAUSE <slot> <cause> <bytes>` (ARCH 1.2; the serve side keeps the slot record - Q8) and one
// log line `sched.pause{conv, by, bytes, cause}` (+ `sched.deadlock_break{...}` with both
// conversations' sizes for a break, ARCH 5.4).  The cause vocabulary is the serve side's
// (serve/qfn_engine.py _pause_line): "memory" for a displacement, "deadlock_break" for the break.
#pragma once

#include "saguaro/sched/displace.hpp"   // saguaro::sched::pick_victim, deadlock_break, ConvState, DisplaceInput

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace strata::program {

// Why a conversation paused - the BPAUSE cause and the sched.pause cause field.  The two names are
// the serve side's vocabulary (serve/qfn_engine.py _pause_line: memory, game, ..., deadlock_break);
// a displacement pause is a preemption for memory (LIFE-8), the equal-rank break says its own name
// (ARCH 5.4 logs it as sched.deadlock_break).
enum class PauseCause {
    kMemory,         // SCHED-9 / MEM-7 step (8): a lower-base-rank conversation gave way
    kDeadlockBreak,  // SCHED-9a / MEM-7 step (9) / D-030: the equal-rank deadlock break
};

inline const char* pause_cause_name(PauseCause c) {
    return c == PauseCause::kDeadlockBreak ? "deadlock_break" : "memory";
}

// One tracked conversation, as displacement and the pause path see it.  `held` is the conversation's
// bytes per device/host in the caller's fixed order (the displace ConvState's held_bytes; the pause
// event sizes them with held_total).  P3 runs every conversation at config::kDefaultRank (5), so
// pick_victim is inert and only the break is live in production (displace.hpp).
struct PauseConv {
    int slot = -1;                       // the engine's batch slot; it STAYS the conversation's
                                         // across the pause (Q8: BPAUSE does not free the slot)
    int id = -1;
    int base_rank = saguaro::config::kDefaultRank;
    double admitted_at = 0.0;            // seconds; SCHED-9's tie-break reads it
    std::vector<std::uint64_t> held;     // bytes held, per device/host, fixed order
    bool growing = false;                // wants more memory (ARCH 5.4)
    bool blocked = false;                // its growth is blocked (the broker answered needs_pause)
};

// A conversation that has paused (LIFE-8's PAUSED): no VRAM claim, its state through the park path,
// its slot reserved (Q8), its request still waiting with heartbeats (SCHED-11).
struct PausedRecord {
    int slot = -1;
    int id = -1;
    int base_rank = saguaro::config::kDefaultRank;
    double admitted_at = 0.0;
    double paused_at = 0.0;              // seconds, the caller's clock, when the pause ran
    std::uint64_t bytes = 0;             // what the park path took (the BPAUSE line's bytes)
    PauseCause cause = PauseCause::kMemory;
    int by = -1;                         // the conversation it gave way to (the grower)
};

// What on_wait landed on.
enum class WaitAction {
    kPauseRequested,  // a victim was picked (SCHED-9 or SCHED-9a): the pause is DEFERRED to the
                      // next step boundary - run_boundary() runs it; the grower keeps waiting
                      // (BWAIT memory) until the victim's bytes are freed
    kHold,            // nobody may be displaced (a lone blocked grower, no lower rank, no
                      // deadlock): the wait stands, retried at the next settle (SCHED-11)
};

// The engine's face to the pause mechanism.  park/restore are the store's paths (generate.cpp's
// park_body and the restore a saved conversation takes); emit_line is the protocol writer
// (strata::platform::protocol_printf - the line-protocol report: the pause lines go through it);
// log_line is the stderr house logger; now_s is the caller's clock (the test drives it).
struct PauseHooks {
    // LIFE-8's park: the victim's VRAM window + host copy through the park path, its drafter state
    // with it (DRAFT-3).  The BSlot fields (x, p, produced, draft, sampler state) stay in engine
    // memory - the hook must not touch them.  True = parked; false = refused (KEEP the slot, the
    // pause is retried at the next boundary - the park path's own room rules).
    std::function<bool(int slot)> park;
    // The protocol line (BPAUSE / BRESUME), one complete line without the newline.
    std::function<void(std::string_view)> emit_line;
    // The structured log line (sched.pause / sched.deadlock_break / sched.resume), the house shape.
    std::function<void(std::string_view)> log_line;
    // Seconds, monotonic (the resume grace and paused_ms read it).  Default: steady_clock.
    std::function<double()> now_s;
};

class PausePath {
public:
    PausePath(PauseHooks hooks) : hooks_(std::move(hooks)) {
        if (!hooks_.park || !hooks_.emit_line || !hooks_.log_line)
            throw std::invalid_argument("strata::program::PausePath: park, emit_line and log_line "
                                        "are required (the pause lines go through the protocol writer)");
        if (!hooks_.now_s) {
            hooks_.now_s = [] {
                return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
            };
        }
    }

    // ---- the active table (the engine keeps it beside its slots) -------------------------------------

    // Track a running conversation (admission / resume re-track it).  Keyed by id; re-tracking an
    // id replaces its row.
    void track(const PauseConv& c) {
        for (PauseConv& e : convs_) {
            if (e.id == c.id) { e = c; return; }
        }
        convs_.push_back(c);
    }

    // The growth flags of one conversation (the engine sets them from the slot's BWAIT state:
    // growing = it wants more; blocked = the broker answered needs_pause for it).
    void set_growth(int conv, bool growing, bool blocked) {
        if (PauseConv* e = find_mut(conv)) { e->growing = growing; e->blocked = blocked; }
    }

    // Drop a conversation for good (its turn ended - BDONE/BRE; a pause that ends here never counts
    // a BRESUME, the serve side pops its record on the same lines).  No lines: the turn is over.
    void forget(int conv) {
        std::erase_if(convs_, [conv](const PauseConv& e) { return e.id == conv; });
        std::erase_if(paused_, [conv](const PausedRecord& p) { return p.id == conv; });
        resumed_at_.erase(conv);
    }

    // ---- step 1: the broker said needs_pause - who gives way (SCHED-9, then SCHED-9a) ---------------

    // Called when the grow/admit glue (GrowPath) lands on kWaitMemory - the Broker walked free
    // bytes and the table's ranks 1..7 and came up short (needs_pause).  The table-first order is
    // this call's contract: DisplaceInput.table_exhausted is TRUE here by construction (displace.hpp
    // leaves the check to the caller; this is where it is wired).  First the victim pick (MEM-7
    // step (8), SCHED-9: strictly lower base rank - inert in P3, everyone is rank 5), then the
    // deadlock break (step (9), SCHED-9a / D-030).  A pick is DEFERRED: run_boundary() runs the
    // park at the next step boundary, where no window of the victim is in flight.  Neither fires:
    // kHold - the BWAIT memory wait stands (SCHED-11), retried at the next settle.
    WaitAction on_wait(int grower) {
        const double now = hooks_.now_s();
        const std::vector<saguaro::sched::ConvState> view = displace_view();
        saguaro::sched::DisplaceInput in;
        in.convs = view;
        in.grower = grower;
        in.table_exhausted = true;   // the broker's needs_pause IS the table-exhausted fact
        in.now = now;
        if (const auto victim = saguaro::sched::pick_victim(in)) {
            pending_ = Pending{.id = *victim, .cause = PauseCause::kMemory, .by = grower};
            return WaitAction::kPauseRequested;
        }
        if (const auto ev = saguaro::sched::deadlock_break(in)) {
            pending_ = Pending{.id = ev->paused, .cause = PauseCause::kDeadlockBreak, .by = ev->waiting};
            pending_break_ = *ev;
            return WaitAction::kPauseRequested;
        }
        return WaitAction::kHold;
    }

    // Run the deferred pause at the next step boundary (the engine calls it from the settle, where
    // no window is in flight - ARCH 2.3's quiet point for the decode set).  No pending pause: false,
    // nothing runs.  The park hook refuses (no room for the capture): false, the pause stays pending
    // and is retried at the next boundary (the slot is KEPT - the park path's own rule).  On success
    // the victim leaves the active table (LIFE-8: a paused conversation is not in it until it
    // resumes), its slot stays reserved (Q8), and the lines go out:
    //   BPAUSE <slot> <cause> <bytes>          (ARCH 1.2, through the protocol writer)
    //   sched.pause{conv, by, bytes, cause}    (ARCH 5.4)
    //   sched.deadlock_break{paused, paused_bytes, waiting, waiting_bytes}   (a break only)
    bool run_boundary() {
        if (!pending_) return false;
        const PauseConv* v = find(pending_->id);
        if (v == nullptr) { pending_.reset(); return false; }   // it ended meanwhile: nothing to pause
        const int slot = v->slot;
        if (!hooks_.park(slot)) return false;   // refused: KEEP the slot, retry at the next boundary
        const std::uint64_t bytes = held_sum(*v);
        PausedRecord rec;
        rec.slot = slot;
        rec.id = v->id;
        rec.base_rank = v->base_rank;
        rec.admitted_at = v->admitted_at;
        rec.paused_at = hooks_.now_s();
        rec.bytes = bytes;
        rec.cause = pending_->cause;
        rec.by = pending_->by;
        paused_.push_back(rec);
        const int victim_id = rec.id;
        std::erase_if(convs_, [victim_id](const PauseConv& e) { return e.id == victim_id; });
        emit_line("BPAUSE " + std::to_string(slot) + " " + pause_cause_name(rec.cause) + " " +
                  std::to_string(bytes));
        log_line("sched.pause{conv=" + std::to_string(rec.id) + ",by=" + std::to_string(rec.by) +
                 ",bytes=" + std::to_string(bytes) + ",cause=" + pause_cause_name(rec.cause) + "}");
        if (rec.cause == PauseCause::kDeadlockBreak) {
            log_line("sched.deadlock_break{paused=" + std::to_string(pending_break_.paused) +
                     ",paused_bytes=" + std::to_string(pending_break_.paused_bytes) +
                     ",waiting=" + std::to_string(pending_break_.waiting) +
                     ",waiting_bytes=" + std::to_string(pending_break_.waiting_bytes) + "}");
        }
        pending_.reset();
        pending_break_ = saguaro::sched::DeadlockBreakEvent{};
        return true;
    }

    // ---- views (the engine's logs, /metrics and its own ordering read them) --------------------------

    const std::vector<PausedRecord>& paused() const { return paused_; }
    bool is_paused(int conv) const {
        for (const PausedRecord& p : paused_)
            if (p.id == conv) return true;
        return false;
    }
    const PauseConv* find(int conv) const {
        for (const PauseConv& e : convs_)
            if (e.id == conv) return &e;
        return nullptr;
    }
    PauseConv* find_mut(int conv) {
        for (PauseConv& e : convs_)
            if (e.id == conv) return &e;
        return nullptr;
    }
    size_t active_count() const { return convs_.size(); }

private:
    struct Pending {
        int id = -1;
        PauseCause cause = PauseCause::kMemory;
        int by = -1;
    };

    static std::uint64_t held_sum(const PauseConv& c) {
        std::uint64_t total = 0;
        for (std::uint64_t b : c.held) total += b;
        return total;
    }

    // The active table as displacement sees it (saguaro::sched::ConvState): every row is running -
    // a paused conversation is not in the table until it resumes (LIFE-8/9).
    std::vector<saguaro::sched::ConvState> displace_view() const {
        std::vector<saguaro::sched::ConvState> view;
        view.reserve(convs_.size());
        for (const PauseConv& e : convs_) {
            saguaro::sched::ConvState c;
            c.id = e.id;
            c.base_rank = e.base_rank;
            c.admitted_at = e.admitted_at;
            c.resumed_at = resumed_at_of(e.id);
            c.growing = e.growing;
            c.blocked = e.blocked;
            c.held_bytes = e.held;
            view.push_back(std::move(c));
        }
        return view;
    }

    // The last resume's time per conversation (LIFE-9's grace reads it through DisplaceInput.now);
    // negative = never resumed.  Step 2's resume fills it; until then every conversation reads
    // "never resumed" (no grace), which is exactly P3's shape today.
    double resumed_at_of(int conv) const {
        auto it = resumed_at_.find(conv);
        return it == resumed_at_.end() ? -1.0 : it->second;
    }

    void emit_line(std::string_view line) const { hooks_.emit_line(line); }
    void log_line(std::string_view line) const { hooks_.log_line(line); }

    PauseHooks hooks_;
    std::vector<PauseConv> convs_;
    std::vector<PausedRecord> paused_;
    std::optional<Pending> pending_;
    saguaro::sched::DeadlockBreakEvent pending_break_;
    std::map<int, double> resumed_at_;
};

}  // namespace strata::program