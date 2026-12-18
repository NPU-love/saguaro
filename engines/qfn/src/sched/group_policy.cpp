// src/sched/group_policy.cpp - the batch-group policy (P4 item 1's third unit, PLAN-p4-unit-3; the map's M10,
// sched/'s first slice): generate.cpp's main() R31 pure half moved here (include/strata/sched/group_policy.hpp).
// CPU only: no model, no GPU, no device.  The bodies are the moved ones with the capture reads going through the
// explicit state struct (REPORT-p4-unit-3.md lists every rewritten line); the test pins the moved behaviour.

#include "strata/sched/group_policy.hpp"

#include "strata/kernels/verify_kernels.hpp"   // kVerifyMaxT: the window's row cap the clamp reads

#include <cstdlib>   // std::getenv (the two env reads that moved with batch_groups_for)

namespace strata::sched {

strata::program::batch_groups::Result batch_groups_for(const GroupPolicy& st, bool mtp_on) {
    strata::program::batch_groups::Input bin;
    bin.set = st.batch_groups_set;
    bin.auto_given = st.batch_groups_auto;
    bin.given = st.batch_groups;
    bin.batch = st.batch;
    bin.later_stages = st.later_stages;
    bin.batch_mtp = mtp_on;
    bin.adapt_async = st.adapt_async != 0;
    { const char* ms = std::getenv("SAGUARO_BATCH_MTP_SERIAL"); bin.mtp_serial = ms != nullptr && ms[0] != '\0' && ms[0] != '0'; }
#if !defined(SAGUARO_USE_HIP)
    { const char* nv = std::getenv("SAGUARO_BATCH_GROUPS_NV_SERIAL"); bin.nv_serial_faster = nv == nullptr || nv[0] != '0'; }   // PROPOSED 0.2.1 default (NVIDIA, 2 cards)
#endif
    bin.piped_mtp = st.piped_mtp;
    return strata::program::batch_groups::resolve(bin);
}

// The most slots, up to n, whose windows hold at most kVerifyMaxT rows each: n itself up to that, more only as
// pipelined groups on a layer split - the groups as resolved below (a number given, auto, or the default's one
// group for --adapt-async 1), dividing the slots, each at most kVerifyMaxT, all at most one group's worth per
// stage.  (--batch-mtp: n, as before.)
int slots_in_windows(const GroupPolicy& st, int n) {
    const int cap = strata::kernels::kVerifyMaxT;
    if (st.batch_mtp || n <= cap) return n;
    const int asked = st.batch;
    for (; n > cap; --n) {
        st.batch = n;
        const int gr = batch_groups_for(st, st.batch_mtp).groups;
        if (st.later_stages > 0 && gr > 1 && n % gr == 0 && n / gr <= cap && n <= cap * (st.later_stages + 1))
            break;
    }
    st.batch = asked;
    return n;
}

}  // namespace strata::sched