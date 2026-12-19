// @rule MEM-9
// @rule MEM-11
// @rule SCHED-11
// runtime/mem/tests/pressure_test.cpp - the p3-foreign-pressure CPU unit test (PLAN-migration P3 item 11;
// ref/ARCH-saguaro.md 2.1's `pressure` row + 5.3 + 5.7, ref/SPEC-saguaro.md MEM-9, MEM-10, MEM-11,
// SCHED-11; D-008, D-038).  No GPU, no CUDA, no engine: gpu::fake IS the card and the host, and the
// fake foreign process (grab_vram / release_vram) is the game-pressure case the plan names.
//
// What is pinned here, per the plan's step 4 ("a fake external process grabs VRAM: give order, regrow
// order, heartbeat reason, nothing in dedicated mode") and item A (the host give order):
//
//   * the pure decisions - foreign_device_bytes (card use - our own, clamped), device_pressure_want
//     (qe4's shrink restated on the card-use figure: the ask is how far a foreign process has taken
//     the free bytes UNDER the card's free reserve, capped by the bounded round, and ONLY while a
//     foreign process is on the card), pressure_answered (qe4's quarter rule: a give's bytes count as
//     answered when the card's use fell by at least a quarter of them - two unanswered rounds stop the
//     asking, the P125y c3 tug-of-war), the host bars (host_short_by / host_under_pressure: PSI some
//     avg10 over 10 or MemAvailable under the floor, the process's own pinned bytes counted IN the
//     floor check, unreadable never zero), and item A's compiled host give order (kHostGiveOrder:
//     expert_ram_tier -> park_idle_conversations -> kv_host_unpinned, read never retyped, with
//     host_give_plan's per-step amounts and short_by);
//   * the monitor over gpu::fake - the fake foreign process grabbing VRAM shows up as foreign use, the
//     monitor samples it (card use minus our own) and POSTS a PressureRequest; the serve loop's drain
//     runs it through Broker::external_pressure (give order: the table's ranks, K/V rank 3 before
//     experts rank 7) and, on the clear, Broker::regrow (K/V first, then experts - D-008);
//   * the heartbeat reason - kWaitReasonGame is "game" (the BWAIT the serve loop's heartbeats carry
//     while the table has given all it can and the game wins), and the exhaustion the reason names is
//     detectable (external_pressure gives less than asked when the table is dry);
//   * nothing in dedicated mode (MEM-11 / ARCH 5.7: the `pressure` thread is never started, beat posts
//     nothing, running() is false) and the thread posts in shared mode;
//   * item A step 3 - HostArena::set_pin_paused: while the host is short, a NEW K/V host chunk stays
//     PAGEABLE (no registration, the bounce ring in place) instead of adding to the pinned bytes, and
//     the take-back (set_pin_paused(false)) pins new chunks again.
//
// The give/regrow order through the table is broker_test's; this test pins that the PRESSURE path
// (gpu::fake foreign process -> monitor -> PressureRequest -> external_pressure / regrow) produces it,
// and the host half (item A) end to end.  The engine's own give (generate.cpp's foreign_pressure_step /
// foreign_host_tick) carries the same calls; the GPU build and the mortar game-pressure test are the
// manager's card, listed in the report.

#include "saguaro/mem/pressure.hpp"
#include "saguaro/mem/broker.hpp"
#include "saguaro/mem/host_arena.hpp"

#include "gpu_fake.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

using namespace saguaro::mem;
namespace gf = maya::gpu::fake;

namespace {

int checks = 0;
void check(bool ok, const char* label) {
    ++checks;
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", label);
        std::exit(1);
    }
}

constexpr uint64_t M = 1ull << 20;
constexpr uint64_t G = 1ull << 30;

// ---- the fake evictable (broker_test's, plus a release-order log so the give order is visible) ----

class FakeEvictable : public Evictable {
public:
    FakeEvictable(Owner owner, GiveRank rank) : owner_(owner), rank_(rank) {}

    Owner owner() const override { return owner_; }
    GiveRank rank() const override { return rank_; }
    size_t releasable(Where, int) const override { return releasable_; }
    double cost_per_byte() const override { return 1.0; }

    size_t release(Where, int, size_t want, QuietPoint) override {
        size_t got = want < releasable_ ? want : releasable_;
        releasable_ -= got;
        release_order().push_back(owner_);
        return got;
    }

    void offer(Where, int, size_t room) override {
        ++offers_;
        last_room_ = room;
        offer_order().push_back(owner_);
    }

    void set_releasable(size_t n) { releasable_ = n; }

    static std::vector<Owner>& release_order() {
        static std::vector<Owner> order;
        return order;
    }
    static void release_order_reset() { release_order().clear(); }
    static std::vector<Owner>& offer_order() {
        static std::vector<Owner> order;
        return order;
    }
    static void offer_order_reset() { offer_order().clear(); }

private:
    Owner owner_;
    GiveRank rank_;
    size_t releasable_ = 0;
    size_t offers_ = 0;
    size_t last_room_ = 0;
};

// ---- the gpu::fake-backed HostArena ops (host_arena_test's Recorder, trimmed to what item A needs) ----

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

struct Recorder {
    std::vector<std::pair<void*, int>> registered;
    HostArenaOps ops;
    Recorder() {
        Recorder* self = this;
        ops.alloc = [](size_t bytes, int) { return std::malloc(bytes == 0 ? 1 : bytes); };
        ops.free = [](void* p, size_t) { std::free(p); };
        ops.reg = [self](void* p, size_t bytes, int node) {
            const bool ok = gf::host_register(p, bytes, node) == gf::kSuccess;
            if (ok) self->registered.emplace_back(p, node);
            return ok;
        };
        ops.unreg = [](void* p) { return gf::host_unregister(p) == gf::kSuccess; };
        ops.log_once = [](const std::string&) {};
    }
};

gf::Config fake_card(uint64_t vram) {
    gf::Config c;
    c.device_count = 1;
    c.vram_bytes = vram;
    return c;
}

gf::Config fake_host(int nodes, uint64_t ttm_cap) {
    gf::Config c;
    c.device_count = 1;
    c.numa_nodes = nodes;
    c.node_bytes = 16ull << 30;
    c.pinned_cap_bytes = ttm_cap;
    return c;
}

}  // namespace

int main() {
    // ---- the pure decisions: the foreign figure and the bounded give-back ask ----------------------
    {
        DeviceUseFigures invalid;
        invalid.valid = false;
        check(foreign_device_bytes(invalid) == 0, "an unknown figure is not pressure");

        DeviceUseFigures ours;
        ours.valid = true;
        ours.card_used = 40 * M;
        ours.own_used = 40 * M;
        check(foreign_device_bytes(ours) == 0, "the card all ours: no foreign bytes");

        DeviceUseFigures taken;
        taken.valid = true;
        taken.card_used = 58 * M;   // 40 ours + 18 the game's
        taken.own_used = 40 * M;
        check(foreign_device_bytes(taken) == 18 * M, "foreign = card use - our own");

        DeviceUseFigures moved;   // a figure that moved under us never goes negative
        moved.valid = true;
        moved.card_used = 10 * M;
        moved.own_used = 40 * M;
        check(foreign_device_bytes(moved) == 0, "card use under our own clamps at 0");
    }

    {   // device_pressure_want: qe4's shrink restated - the ask is how far the free bytes are UNDER the
        // card's free reserve, capped by the bounded round, and ONLY while a foreign process is on it
        const uint64_t total = 64 * M;
        const uint64_t reserve = 24 * M;   // the engine keeps 24 MiB free (its working slack)

        DeviceUseFigures calm;   // free 40 MiB, above the reserve: the reserve stands
        calm.valid = true;
        calm.card_used = 24 * M;
        calm.own_used = 24 * M;
        check(device_pressure_want(calm, total, reserve, 256 * M) == 0, "free above the reserve: nothing asked");

        DeviceUseFigures ours_only;   // free 16 MiB under the reserve, but the card is ours: the planner's business
        ours_only.valid = true;
        ours_only.card_used = 48 * M;
        ours_only.own_used = 48 * M;
        check(device_pressure_want(ours_only, total, reserve, 256 * M) == 0, "no foreign process: nothing asked");

        DeviceUseFigures taken;   // free 16 MiB under the 24 MiB reserve, the game on the card
        taken.valid = true;
        taken.card_used = 48 * M;
        taken.own_used = 32 * M;   // 32 ours + 16 the game's
        check(device_pressure_want(taken, total, reserve, 256 * M) == 8 * M,
              "a foreign process under the reserve: the ask is the shortfall (reserve - free)");

        check(device_pressure_want(taken, total, reserve, 4 * M) == 4 * M, "the bounded round caps the ask");

        DeviceUseFigures at_reserve;   // free exactly the reserve: it stands, nothing asked
        at_reserve.valid = true;
        at_reserve.card_used = 40 * M;
        at_reserve.own_used = 24 * M;
        check(device_pressure_want(at_reserve, total, reserve, 256 * M) == 0, "free AT the reserve: the reserve stands");
    }

    {   // pressure_answered: qe4's quarter rule on the card-use figure - a give counts as answered when
        // the card's use fell by at least a quarter of it; two unanswered rounds stop the asking
        check(pressure_answered(0, 100, 100), "a zero ask is trivially answered");
        check(pressure_answered(8 * M, 48 * M, 40 * M), "the card's use fell by the whole give: answered");
        check(pressure_answered(8 * M, 48 * M, 46 * M), "the use fell by a quarter of the give: answered");
        check(!pressure_answered(8 * M, 48 * M, 47 * M), "the use fell by less than a quarter: not answered");
        check(!pressure_answered(8 * M, 48 * M, 50 * M), "the use ROSE (another hand took it back): not answered");
        check(kUnansweredRoundsToStop == 2, "two unanswered rounds stop the asking (the P125y c3 rule)");
    }

    // ---- the pure decisions: item A's host bars and the compiled host give order --------------------
    {
        HostUseFigures unreadable;   // every term nullopt: unknown is not pressure
        check(!host_under_pressure(unreadable), "all signals unreadable: unknown is not pressure");
        check(host_short_by(unreadable) == 0, "an unknown available is not a shortfall");

        HostUseFigures calm;
        calm.available = 8 * G;
        calm.psi_some10 = 1.0;
        check(!host_under_pressure(calm), "a calm host (available over the floor, PSI under the bar): no pressure");

        HostUseFigures low_ram;   // MemAvailable under the 2 GiB floor
        low_ram.available = 1 * G;
        low_ram.psi_some10 = 0.5;
        check(host_under_pressure(low_ram), "MemAvailable under the floor is pressure");
        check(host_short_by(low_ram) == 1 * G, "the shortfall is the floor minus the available");

        HostUseFigures stalled;   // PSI some avg10 over the bar, available fine
        stalled.available = 8 * G;
        stalled.psi_some10 = 10.1;
        check(host_under_pressure(stalled), "PSI some avg10 over the bar is pressure on its own");
        check(!host_under_pressure([] { HostUseFigures f; f.psi_some10 = 10.0; f.available = 8 * G; return f; }()),
              "the bar itself is not over it (the rule is > 10)");

        // the plan's item A rule: the process's own pinned bytes count IN the floor check - they cannot
        // swap, so a box whose available sits under the floor is under pressure however much is pinned
        HostUseFigures pinned;
        pinned.available = 1 * G;
        pinned.psi_some10 = 0.0;
        pinned.own_pinned = 6 * G;
        check(host_under_pressure(pinned), "pinned bytes do not credit back: available under the floor is pressure");
    }

    {   // item A's compiled give order - read, never retyped (the kGiveWayOrder pattern) - and the plan's
        // per-step amounts: kHostGiveOrder's three steps in order, and host_give_plan covering the want
        check(kHostGiveSteps == 3, "the host give order has the plan's three steps");
        check(std::string(kHostGiveOrder[0].id) == "expert_ram_tier", "step 1: the expert RAM tier gives way");
        check(std::string(kHostGiveOrder[1].id) == "park_idle_conversations", "step 2: idle conversations park to disk");
        check(std::string(kHostGiveOrder[2].id) == "kv_host_unpinned", "step 3: new K/V host copies go swappable");
        check(kHostGiveOrder[0].step == HostGiveStep::expert_ram_tier &&
                  kHostGiveOrder[1].step == HostGiveStep::park_idle_conversations &&
                  kHostGiveOrder[2].step == HostGiveStep::kv_host_unpinned,
              "the steps run cheapest and safest first");

        const uint64_t releasable[3] = {3 * G, 4 * G, 1 * G};
        HostGivePlan p = host_give_plan(5 * G, releasable);
        check(p.per[0] == 3 * G && p.per[1] == 2 * G && p.per[2] == 0,
              "the plan covers the want in order: the tier first, then the park, the unpin not reached");
        check(p.covered == 5 * G && p.short_by == 0, "the want is covered");

        HostGivePlan q = host_give_plan(10 * G, releasable);
        check(q.per[0] == 3 * G && q.per[1] == 4 * G && q.per[2] == 1 * G, "every step gives what it can");
        check(q.covered == 8 * G && q.short_by == 2 * G, "the rest is the pause path's (the game wins, never refused)");
    }

    // ---- the wait reasons (SCHED-11's heartbeats carry them) ---------------------------------------
    {
        check(std::string(kWaitReasonGame) == "game", "the heartbeat reason while the game holds the card is \"game\"");
        check(std::string(kWaitReasonCardInUse) == "card in use by another program",
              "D-038's unloaded clause carries the server's CARD_IN_USE reason");
    }

    // ---- the monitor over gpu::fake: the foreign process, the posted ask, the give and regrow -------
    {
        gf::configure(fake_card(64 * M));
        size_t free_b = 0, total_b = 0;
        check(gf::mem_get_info(&free_b, &total_b, 0) == gf::kSuccess && total_b == 64 * M, "the fake card is 64 MiB");

        // the serve loop's queue: the monitor posts, the drain runs the asks through the Broker
        std::vector<PressureRequest> posted;
        PressureMonitor::Config cfg;
        cfg.shared_mode = true;
        cfg.devices = 1;
        cfg.device_reserve = 24 * M;   // the engine keeps 24 MiB free
        cfg.step_bytes = 256 * M;      // the bounded round (not binding here)
        PressureMonitor::Samplers samplers;
        samplers.device = [](int dev) -> DeviceUseFigures {
            size_t f = 0, t = 0;
            if (gf::mem_get_info(&f, &t, dev) != gf::kSuccess) return DeviceUseFigures{};
            DeviceUseFigures fig;
            fig.dev = dev;
            fig.card_used = t - f;   // the whole card's use (ours + the game's)
            fig.own_used = 0;        // this test allocates nothing of its own on the card
            fig.valid = true;
            return fig;
        };
        samplers.card_total = [](int dev) -> uint64_t {
            size_t f = 0, t = 0;
            if (gf::mem_get_info(&f, &t, dev) != gf::kSuccess) return 0;
            return t;
        };
        PressureMonitor monitor(cfg, samplers, [&](const PressureRequest& r) { posted.push_back(r); });

        // the card is ours: a beat posts nothing
        monitor.beat();
        check(posted.empty(), "a card with no foreign process posts nothing");
        check(!monitor.device_pressed(0), "the card is not pressed");

        // the game grabs 48 MiB: free falls to 16 MiB, under the 24 MiB reserve - the ask is the 8 MiB shortfall
        gf::grab_vram(48 * M);
        check(gf::mem_get_info(&free_b, &total_b, 0) == gf::kSuccess && free_b == 16 * M, "the grab shows as used");
        monitor.beat();
        check(posted.size() == 1 && !posted[0].host && posted[0].dev == 0 && posted[0].want == 8 * M,
              "the monitor posts the device ask (the shortfall under the reserve)");
        check(monitor.device_pressed(0), "the card is pressed");
        check(monitor.last_foreign(0) == 48 * M, "the monitor reads the foreign figure off the card");
        check(monitor.pressure_seconds(0) >= 0.0, "the press carries its seconds");

        // the serve loop's drain: the table gives through its ranks (K/V rank 3 before experts rank 7)
        uint64_t free_now = 16 * M;
        Broker broker([&](Where, int) { return free_now; });
        FakeEvictable::release_order_reset();
        FakeEvictable kv(Owner::kv, 3);
        FakeEvictable experts(Owner::experts, 7);
        kv.set_releasable(100 * M);
        experts.set_releasable(100 * M);
        broker.add(&kv);
        broker.add(&experts);
        size_t given = 0;
        for (const auto& r : posted)
            if (!r.host && r.dev == 0) given += broker.external_pressure(Where::device, r.dev, r.want);
        check(given == 8 * M, "the table gave the whole ask");
        const std::vector<Owner>& rel = FakeEvictable::release_order();
        check(rel.size() == 1 && rel[0] == Owner::kv, "the give ran through the table's ranks (K/V rank 3 first)");

        // the game frees the card: the next beat posts the CLEAR, and the regrow is K/V first then experts
        posted.clear();
        gf::release_vram(48 * M);
        check(gf::mem_get_info(&free_b, &total_b, 0) == gf::kSuccess && free_b == 64 * M, "the give-back shows as free");
        monitor.beat();
        check(posted.size() == 1 && posted[0].want == 0, "the card ours again posts the clear");
        check(!monitor.device_pressed(0), "the press is over");

        free_now = 64 * M;   // the card's room is back
        FakeEvictable::offer_order_reset();
        broker.regrow();
        const std::vector<Owner>& order = FakeEvictable::offer_order();
        check(order.size() == 2 && order[0] == Owner::kv && order[1] == Owner::experts,
              "the regrow is K/V first, then experts (D-008)");
    }

    // ---- the exhaustion the heartbeat reason names: the table dry, the game wins --------------------
    {
        gf::configure(fake_card(64 * M));
        gf::grab_vram(48 * M);   // free 16 MiB, under the 24 MiB reserve: the ask is 8 MiB

        uint64_t free_now = 16 * M;
        Broker broker([&](Where, int) { return free_now; });
        FakeEvictable kv(Owner::kv, 3);
        FakeEvictable experts(Owner::experts, 7);
        kv.set_releasable(3 * M);     // the table is nearly dry
        experts.set_releasable(2 * M);
        broker.add(&kv);
        broker.add(&experts);

        const size_t want = 8 * M;
        const size_t given = broker.external_pressure(Where::device, 0, want);
        check(given == 5 * M && given < want, "the table gave all it can and is still short");
        // the serve loop reads `given < want` as the exhaustion and carries kWaitReasonGame on its
        // heartbeats (BWAIT game) - the reason the server's pause accounting keys on (cause="game")
        const bool exhausted = given < want;
        check(exhausted, "the shortfall is detectable (the serve loop's short_by)");
        check(std::string(kWaitReasonGame) == "game", "the exhaustion's heartbeat reason is \"game\" (the game wins)");
        gf::release_vram(48 * M);
    }

    // ---- nothing in dedicated mode (MEM-11 / ARCH 5.7: the `pressure` thread is never started) ------
    {
        gf::configure(fake_card(64 * M));
        gf::grab_vram(48 * M);   // the game holds the card

        std::vector<PressureRequest> posted;
        PressureMonitor::Config cfg;
        cfg.shared_mode = false;   // dedicated
        cfg.devices = 1;
        cfg.device_reserve = 24 * M;
        PressureMonitor::Samplers samplers;
        samplers.device = [](int dev) -> DeviceUseFigures {
            size_t f = 0, t = 0;
            if (gf::mem_get_info(&f, &t, dev) != gf::kSuccess) return DeviceUseFigures{};
            DeviceUseFigures fig;
            fig.dev = dev;
            fig.card_used = t - f;
            fig.own_used = 0;
            fig.valid = true;
            return fig;
        };
        // REVIEW N2: the FULL sampler set - with no card_total the ask is 0 whatever the mode and the
        // "posts nothing" check passes vacuously; the shared-mode monitor below runs the SAME samplers
        // and posts, so the dedicated silence below is the mode's, not the sampler's.
        samplers.card_total = [](int dev) -> uint64_t {
            size_t f = 0, t = 0;
            if (gf::mem_get_info(&f, &t, dev) != gf::kSuccess) return 0;
            return t;
        };
        samplers.host = [] {
            HostUseFigures f;
            f.available = 8 * G;   // roomy, calm: the host sampler cannot post either way
            f.psi_some10 = 1.0;
            return f;
        };
        PressureMonitor monitor(cfg, samplers, [&](const PressureRequest& r) { posted.push_back(r); });

        check(!monitor.start(), "dedicated mode never starts the `pressure` thread");
        check(!monitor.running(), "the thread is not running");
        monitor.beat();   // even a beat posts nothing: dedicated gives no foreign way back (the guard is
                          // in beat() itself, so the full sampler set above cannot post - REVIEW N2)
        check(posted.empty(), "dedicated mode posts nothing - foreign give-back is off");

        // the contrast that makes the check above non-vacuous: the same figures post in shared mode
        std::vector<PressureRequest> posted_shared;
        PressureMonitor::Config cfg_shared;
        cfg_shared.shared_mode = true;
        cfg_shared.devices = 1;
        cfg_shared.device_reserve = 24 * M;
        PressureMonitor monitor_shared(cfg_shared, samplers,
                                       [&](const PressureRequest& r) { posted_shared.push_back(r); });
        monitor_shared.beat();
        check(posted_shared.size() == 1 && !posted_shared[0].host && posted_shared[0].want == 8 * M,
              "the same samplers post in shared mode: the dedicated silence is the mode's");
        gf::release_vram(48 * M);
    }

    {   // shared mode starts the thread (the monitor posts on its own beat)
        gf::configure(fake_card(64 * M));
        std::vector<PressureRequest> posted;
        std::mutex m;
        PressureMonitor::Config cfg;
        cfg.shared_mode = true;
        cfg.devices = 0;   // no device sampling: the thread runs but posts nothing (the host sampler is null)
        PressureMonitor::Samplers samplers;
        PressureMonitor monitor(cfg, samplers, [&](const PressureRequest& r) {
            std::lock_guard<std::mutex> g(m);
            posted.push_back(r);
        });
        check(monitor.start(), "shared mode starts the `pressure` thread");
        check(monitor.running(), "the thread is running");
        monitor.stop();
        check(!monitor.running(), "stop() joins the thread");
    }

    {   // the host beat posts what the bars say (REVIEW N1: PSI alone is pressure - the state, the
        // enter line and the posted round agree; a stalled-but-roomy host gets the bounded round too)
        std::vector<PressureRequest> posted;
        PressureMonitor::Config cfg;
        cfg.shared_mode = true;
        cfg.devices = 0;              // device sampling off: the host only
        cfg.host_step_bytes = 64 * M;
        cfg.host_clear_after_s = 0.0; // the calm takes the host back at once (the beat cannot wait 30 s)
        PressureMonitor::Samplers samplers;
        // the monitor copies its samplers at construction: the figures live in this flag, not the lambda
        bool stalled = true;   // PSI some avg10 over the bar, available fine: stalled but roomy
        samplers.host = [&stalled] {
            HostUseFigures f;
            f.available = 8 * G;
            f.psi_some10 = stalled ? 10.1 : 1.0;
            return f;
        };
        PressureMonitor monitor(cfg, samplers, [&](const PressureRequest& r) { posted.push_back(r); });
        monitor.beat();
        check(posted.size() == 1 && posted[0].host && posted[0].want == 64 * M,
              "a PSI-only stall posts the floor-independent bounded round (N1: the beat posts what the bars say)");
        check(monitor.host_pressed(), "the host is pressed");
        // calm again: nothing posts, and the calm's clear posts the take-back
        posted.clear();
        stalled = false;
        monitor.beat();
        check(posted.size() == 1 && posted[0].want == 0, "the calm posts the take-back clear");
        check(!monitor.host_pressed(), "the host's press is over");
    }

    // ---- item A step 3: HostArena::set_pin_paused keeps NEW K/V host chunks pageable ----------------
    {
        gf::configure(fake_host(1, 0));   // one node, no TTM cap (pinning is allowed)
        check(gf::numa_node_count() == 1, "the fake host has one NUMA node");
        RejectBackend backend;
        Ledger ledger(backend);
        Recorder rec;
        HostArenaConfig cfg;
        cfg.chunk_bytes = 64 * M;
        cfg.bounce_ring_bytes = 4 * M;
        HostArena arena(&ledger, rec.ops, cfg);

        check(!arena.pin_paused(), "pinning is on by default");
        check(arena.ensure_ahead(0, 0) == 1, "the first chunk joins the arena");
        check(arena.registered_bytes(0) == 64 * M, "the first chunk is pinned (registered)");
        check(!arena.bouncing(), "nothing bounces while pinning stands");

        // the host is short of RAM: pause the pinning of NEW chunks
        arena.set_pin_paused(true);
        check(arena.pin_paused(), "set_pin_paused(true) is reflected");
        check(arena.ensure_ahead(0, 64 * M) == 1, "the paused chunk still joins the arena (pageable)");
        check(arena.registered_bytes(0) == 64 * M, "the paused chunk adds NO pinned bytes");
        check(arena.bouncing(), "the paused chunk stays pageable, staged through the bounce ring");

        // the pressure ends: new chunks pin again
        arena.set_pin_paused(false);
        check(!arena.pin_paused(), "set_pin_paused(false) is reflected (the take-back re-pins)");
        check(arena.ensure_ahead(0, 128 * M) == 1, "the resumed chunk joins the arena");
        check(arena.registered_bytes(0) == 128 * M, "the resumed chunk is pinned again");
    }

    std::printf("pressure_test: %d checks passed\n", checks);
    return 0;
}