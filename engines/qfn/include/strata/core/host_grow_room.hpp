#pragma once
// host_grow_room.hpp - paul-oom-140b6: the host RAM a streamed conversation's K/V host copy may take, and the
// context the host can really hold.  Pure arithmetic over the load's and the grow's facts (no CUDA, no
// allocation), unit-tested on a CPU (host_grow_room_test.cpp).
//
// The 1.4.0-beta.6 Paul gate: the copy kept pinning past every give-way (layer.cpp's host_make_room only
// logged "the expert RAM tier gave 0.00 GiB back") because Linux accepts a pin while any RAM is left - the
// first refusal was the OOM killer.  Three rules here:
//   * the reserve a grow may not pin into is D-019's host reserve, max(4 GiB, 10 %) of min(MemTotal, cgroup)
//     (the planner's kReserveFloorBytes rule, the same 4 GiB kv_ctx_guarantee.hpp keeps) - not a new constant;
//   * the expert RAM tier's GPU-registered share can never be given to a growing copy (relieve_ram skips the
//     registration), so it is sized from what the K/V growth to --max-context leaves, never from a fixed share
//     of the budget;
//   * the host's guaranteed context counts only what can really be freed for the copy.

#include <algorithm>
#include <cstdint>
#include <optional>

namespace strata::core::host_grow {

inline constexpr uint64_t kGiB = 1ull << 30;
inline constexpr uint64_t kReserveFloorBytes = 4ull * kGiB;   // D-019: max(4 GiB, 10 %)

/// D-019's host reserve for a machine whose RAM limit (min(MemTotal, cgroup)) is `limit`.
inline uint64_t reserve_bytes(uint64_t limit) { return std::max(kReserveFloorBytes, limit / 10); }

/// What a grow of `bytes` asks the give-way table for so that the reserve stays free (0: it already is).
inline uint64_t ask(std::optional<uint64_t> available, uint64_t bytes, uint64_t reserve) {
    if (!available || bytes == 0) return 0;
    return *available >= bytes + reserve ? 0 : bytes + reserve - *available;
}

/// The verdict after the give-way answered: pinning `bytes` with `available` left must keep the reserve.
/// Unknown RAM (no reading) cannot be judged and passes, as before this rule.
struct Verdict {
    bool fits = true;
    uint64_t short_by = 0;   ///< the bytes missing under the reserve when it does not fit
};
inline Verdict judge(std::optional<uint64_t> available, uint64_t bytes, uint64_t reserve) {
    Verdict v;
    if (!available || bytes == 0) return v;
    if (*available >= bytes + reserve) return v;
    v.fits = false;
    v.short_by = bytes + reserve - *available;
    return v;
}

/// The expert RAM tier's GPU-registered share (SAGUARO_PARTIAL_PIN_GIB).  A registered page cannot be given to
/// a growing K/V copy, so the registration must fit BESIDE the copies grown to --max-context and the reserve:
///   cap = min(budget, available - kv_growth - reserve), 0 when nothing is left (the tier then serves from
///   page-locked, unregistered RAM - its GPU copies go through the CPU, slower - and every byte of it can give way).
/// `available`: the RAM the box has before the tier fills; `kv_growth`: the copies' whole-context bytes not
/// pinned yet (reserved - backed).  Unknown RAM: register nothing (nothing can be proven beside it).
inline uint64_t tier_register_cap(uint64_t budget, std::optional<uint64_t> available, uint64_t kv_growth,
                                  uint64_t reserve) {
    if (!available) return 0;
    const uint64_t need = kv_growth + reserve;
    if (*available <= need) return 0;
    return std::min(budget, *available - need);
}

/// The context the host RAM guarantees for the session holders, at load:
///   room  = available + giveable + backed - reserve      (what the copies can stand on: the RAM free now, what
///                                                         the give-way can really free for a grow, and what the
///                                                         copies already pin)
///   cells = room / per_cell,  per_cell = ceil(reserved / max_context)   (every holder grows with its conversation)
/// capped at max_context.  `giveable` must be what the grow's give-way really frees (the tier's unregistered
/// bytes, the park pool's idle blocks) - never the registered share.  Unknown RAM: max_context (not judged; the
/// caller prints no host bound then).
inline uint64_t guaranteed_cells(std::optional<uint64_t> available, uint64_t giveable, uint64_t backed,
                                 uint64_t reserved, uint64_t max_context, uint64_t reserve) {
    if (!available || max_context == 0 || reserved == 0) return max_context;
    const uint64_t have = *available + giveable + backed;
    const uint64_t room = have > reserve ? have - reserve : 0;
    const uint64_t per_cell = (reserved + max_context - 1) / max_context;
    return std::min(max_context, room / per_cell);
}

}  // namespace strata::core::host_grow
