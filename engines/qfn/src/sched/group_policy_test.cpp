// src/sched/group_policy_test.cpp - P4 item 1's third unit: the batch-group policy moved out of generate.cpp's
// main() (include/strata/sched/group_policy.hpp - the map's R31 pure half: batch_groups_for, slots_in_windows).
// CPU only: no model, no GPU, no device.  The bodies moved with their capture reads going through the explicit
// state struct, so the test pins the moved behaviour: the Input the policy builds (the two env reads that moved
// with it, the mtp_on parameter, the adapt_async read), and the clamp's mutate-and-restore of st.batch.
#include "strata/sched/group_policy.hpp"

#include <cstdio>
#include <cstdlib>

using namespace strata::sched;

namespace {
int g_fail = 0;
void check(bool ok, const char* what) {
    if (!ok) { std::fprintf(stderr, "FAIL: %s\n", what); ++g_fail; }
}

// the env set/unset pair (arch_defaults_test.cpp's shape, Windows included)
void env_unset(const char* k) {
#if defined(_WIN32)
    _putenv_s(k, "");
#else
    unsetenv(k);
#endif
}
void env_put(const char* k, const char* v) {
#if defined(_WIN32)
    _putenv_s(k, v);
#else
    setenv(k, v, 1);
#endif
}

// the locals a GroupPolicy is built over (the struct carries them by reference, as the [&] captured them)
struct Ctx {
    bool set = false;
    bool auto_given = false;
    int given = 1;
    int batch = 0;
    int adapt = 0;
    int later = 0;
    bool piped = false;
    bool mtp = false;
};
GroupPolicy policy_of(Ctx& c) {
    return GroupPolicy{c.set, c.auto_given, c.given, c.batch, c.adapt, c.later, c.piped, c.mtp};
}
}  // namespace

int main() {
    env_unset("SAGUARO_BATCH_MTP_SERIAL");
    env_unset("SAGUARO_BATCH_GROUPS_NV_SERIAL");
    {   // batch_groups_for: the default policy resolves the default (one group, not from auto, serial None)
        Ctx c;
        GroupPolicy p = policy_of(c);
        const auto r = batch_groups_for(p, false);
        check(r.groups == 1 && !r.from_auto && r.would_be == 1, "the default policy resolves one group, not from auto");
        check(r.serial == strata::program::batch_groups::Serial::None && !r.mtp_dropped,
              "the default policy's serial is None and nothing is dropped");
    }
    {   // the mtp_on parameter flows into the Input (st.batch_mtp stays false here): SAGUARO_BATCH_MTP_SERIAL=1
        // turns the default pipeline's --batch-mtp into the serial-windows answer (BatchMtp, one group)
        Ctx c;
        c.auto_given = true;
        c.batch = 4;
        c.later = 1;   // a two-GPU split: the default would pipeline two groups of two
        GroupPolicy p = policy_of(c);
        check(!c.mtp, "the state's batch_mtp is false - the parameter is what the arm reads");
        env_put("SAGUARO_BATCH_MTP_SERIAL", "1");
        const auto r = batch_groups_for(p, true);
        check(r.from_auto && r.would_be == 2 && r.groups == 1, "SAGUARO_BATCH_MTP_SERIAL=1 keeps --batch-mtp on one group");
        check(r.serial == strata::program::batch_groups::Serial::BatchMtp, "the serial arm is BatchMtp");
        env_unset("SAGUARO_BATCH_MTP_SERIAL");
        const auto r2 = batch_groups_for(p, true);   // the same state, the env read gone: the pipeline wins
        check(r2.groups == 2 && r2.serial == strata::program::batch_groups::Serial::None && r2.mtp_dropped,
              "without the env the default pipelines two groups and --batch-mtp is dropped");
    }
    {   // the adapt_async read: --adapt-async 1 gives the serial-windows answer whatever the nv default says
        Ctx c;
        c.auto_given = true;
        c.batch = 4;
        c.later = 1;
        c.adapt = 1;
        GroupPolicy p = policy_of(c);
        const auto r = batch_groups_for(p, false);
        check(r.serial == strata::program::batch_groups::Serial::AdaptAsync && r.groups == 1,
              "adapt_async 1 resolves to the AdaptAsync serial arm, one group");
    }
#if !defined(SAGUARO_USE_HIP)
    {   // SAGUARO_BATCH_GROUPS_NV_SERIAL: the read that moved under the moved body's own HIP guard - unset, the
        // PROPOSED default (nv serial faster) answers on a two-card split; =0 keeps the pipeline
        Ctx c;
        c.auto_given = true;
        c.batch = 4;
        c.later = 1;
        GroupPolicy p = policy_of(c);
        const auto r = batch_groups_for(p, false);
        check(r.serial == strata::program::batch_groups::Serial::TwoCardsSerialFaster && r.groups == 1,
              "the nv default (env unset) is the TwoCardsSerialFaster arm, one group");
        env_put("SAGUARO_BATCH_GROUPS_NV_SERIAL", "0");
        const auto r2 = batch_groups_for(p, false);
        check(r2.serial == strata::program::batch_groups::Serial::None && r2.groups == 2,
              "SAGUARO_BATCH_GROUPS_NV_SERIAL=0 keeps the two groups pipelined");
        env_unset("SAGUARO_BATCH_GROUPS_NV_SERIAL");
    }
#else
    {   // the HIP build never reads SAGUARO_BATCH_GROUPS_NV_SERIAL (the moved body's guard): the env cannot
        // answer, and the two-card split stays pipelined
        Ctx c;
        c.auto_given = true;
        c.batch = 4;
        c.later = 1;
        GroupPolicy p = policy_of(c);
        env_put("SAGUARO_BATCH_GROUPS_NV_SERIAL", "0");
        const auto r = batch_groups_for(p, false);
        check(r.serial == strata::program::batch_groups::Serial::None && r.groups == 2,
              "the HIP build ignores SAGUARO_BATCH_GROUPS_NV_SERIAL (the guard excludes the read)");
        env_unset("SAGUARO_BATCH_GROUPS_NV_SERIAL");
    }
#endif
    {   // slots_in_windows: a count the window holds goes on as asked, and st.batch is untouched
        Ctx c;
        c.batch = 16;
        GroupPolicy p = policy_of(c);
        check(slots_in_windows(p, 5) == 5 && c.batch == 16, "n at or under kVerifyMaxT goes on as asked");
    }
    {   // slots_in_windows: --batch-mtp on, the ask goes on as asked (the moved lambda's early return)
        Ctx c;
        c.batch = 16;
        c.mtp = true;
        GroupPolicy p = policy_of(c);
        check(slots_in_windows(p, 16) == 16 && c.batch == 16, "with --batch-mtp the ask goes on as asked");
    }
    {   // slots_in_windows: no layer split, the ask clamps down to kVerifyMaxT and st.batch is restored
        Ctx c;
        c.batch = 16;   // the groups resolve to one (no split): the loop walks down to the cap
        GroupPolicy p = policy_of(c);
        check(slots_in_windows(p, 16) == 8, "without a layer split the ask clamps to kVerifyMaxT (8)");
        check(c.batch == 16, "st.batch is restored to what it was asked with");
    }
    {   // slots_in_windows: a layer split's pipelined groups hold the ask when they divide it (2 groups of 8)
        Ctx c;
        c.auto_given = true;
        c.batch = 16;
        c.later = 2;
        GroupPolicy p = policy_of(c);
        check(slots_in_windows(p, 16) == 16 && c.batch == 16,
              "a split whose groups divide the ask holds it (16 slots in 2 groups of 8)");
    }
    {   // slots_in_windows: a split whose groups do not divide the ask walks down to one that does (13 -> 12,
        // three groups of four - auto_groups(2, 12) is 3), and st.batch is restored
        Ctx c;
        c.auto_given = true;
        c.batch = 13;
        c.later = 2;
        GroupPolicy p = policy_of(c);
        check(slots_in_windows(p, 13) == 12, "the ask walks down to the nearest count the split's groups hold");
        check(c.batch == 13, "st.batch is restored to what it was asked with");
    }
    if (g_fail == 0) std::printf("group_policy_test: OK\n");
    return g_fail == 0 ? 0 : 1;
}