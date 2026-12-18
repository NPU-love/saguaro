// include/strata/sched/group_policy.hpp - the batch-group policy that lived in generate.cpp's main() (P4 item 1's
// third unit: the map's M10 - sched/'s first slice, R31's pure half; P4 item 1's fourth unit, PLAN-p4-unit-4:
// R31's auto-resolution, resolve_groups_auto, joined it - the section below says which is which).
//
// Moved from engines/qfn/src/program/generate.cpp (PLAN-p4-unit-3; ref/ARCH-saguaro.md's sched/ unit: the ranks,
// the admission, the StepPolicy): batch_groups_for (the Options -> batch_groups::Input adapter the --batch-groups /
// --batch-mtp resolution reads) and slots_in_windows (the --batch clamp to the slots whose windows hold at most
// kVerifyMaxT rows).  generate.cpp includes this and calls through; nothing here reads a device, a kernel or a
// clock - the two env reads, the arithmetic and the batch_groups library call are the whole of it - so the unit
// test runs on the CPU alone.
//
// The moved lambdas captured main()'s locals by [&]; the explicit state struct below is what the move carries
// (the map's section 4): Options and the stages are generate.cpp's file-local types, so the struct carries the
// fields the two bodies read or write by reference, plus the two values they read once (the stage count, the
// piped-MTP env flag) and the resolved --batch-mtp.  The bodies' statements, order and arguments are the moved
// ones; only the capture reads go through the struct (REPORT-p4-unit-3.md lists every rewritten line).
#pragma once

#include "strata/program/batch_groups.hpp"

namespace strata::sched {

/// The explicit state for the moved batch-group resolution: the Options fields, the layer split's stage count,
/// the piped-MTP env flag and the resolved --batch-mtp the two moved bodies read or write.  Built in main()
/// from the same locals the [&] captured; the references see every later mutation, as the capture did.
struct GroupPolicy {
    bool& batch_groups_set;    ///< Options o.batch_groups_set: --batch-groups was given (a number or auto)
    bool& batch_groups_auto;   ///< Options o.batch_groups_auto: ... as `auto`
    int& batch_groups;         ///< Options o.batch_groups: the number given (the auto's answer writes back to it)
    int& batch;                ///< Options o.batch: slots_in_windows clamps it in place and restores it
    int& adapt_async;          ///< Options o.adapt_async: --adapt-async 1
    int later_stages;          ///< (int) stages.size(): the layer split's stages after CUDA0 (0: no layer split)
    bool piped_mtp;            ///< piped_mtp_env: SAGUARO_PIPED_MTP=1
    const bool& batch_mtp;     ///< the resolved --batch-mtp (the local the two moved bodies read)
};

/// The batch_groups::Input the resolution runs with: the policy's fields, the caller's mtp_on, and the two env
/// reads that moved with it (SAGUARO_BATCH_MTP_SERIAL; SAGUARO_BATCH_GROUPS_NV_SERIAL off the HIP build, as the
/// moved body's own guard says).
strata::program::batch_groups::Result batch_groups_for(const GroupPolicy& st, bool mtp_on);

/// The most slots, up to n, whose windows hold at most kVerifyMaxT rows each: n itself up to that, more only as
/// pipelined groups on a layer split - the groups as resolved by batch_groups_for (a number given, auto, or the
/// default's one group for --adapt-async 1), dividing the slots, each at most kVerifyMaxT, all at most one
/// group's worth per stage.  (--batch-mtp: n, as before.)  st.batch is clamped through and restored, as the
/// moved lambda did to o.batch.
int slots_in_windows(const GroupPolicy& st, int n);

// P4 item 1's fourth unit (PLAN-p4-unit-4; the map's M10, R31's auto-resolution): resolve_groups_auto - the third
// R31 lambda, the --batch-groups auto answer's write-back and its one saying - moved here with the explicit state
// struct its [&] captures became.

/// The explicit state for the moved --batch-groups auto resolution: the policy the answer comes from, the resolved
/// --batch-mtp it reads, the Options fields it writes back or reads, and the said-once latch.  Built in main()
/// where the lambda was - after the groups_said declaration, which GroupPolicy's earlier construction point cannot
/// reach - so the references bind the same locals the [&] captured, seeing every later mutation, as the capture did.
struct GroupsAutoState {
    const GroupPolicy& policy;   ///< the GroupPolicy batch_groups_for runs over (built earlier in main())
    const bool& batch_mtp;       ///< the resolved --batch-mtp the resolution reads
    int& batch_groups;           ///< Options o.batch_groups: the auto's answer writes back to it
    int& batch;                  ///< Options o.batch: the said lines' slot count (read, never written)
    int& groups_said;            ///< the said-once latch (the second call, once the slots that fit are known, says nothing new)
};

/// --batch-groups auto's resolution and its one saying: the groups the policy resolves to, written back when the
/// answer came from auto, and said to stderr once (the latch) - a serial arm's wording or the plain one.
void resolve_groups_auto(const GroupsAutoState& st);

}  // namespace strata::sched