// include/strata/program/grow_wait.hpp - 1.3.11 (grow-or-wait-1311): what a decoding slot does when its context
// grow found no room (generate.cpp's slot_grow_or_end and slot_yarn).
//
// Ken's binding rule: a conversation within --max-context is never refused for memory - the engine makes room
// (the expert cache gives way, idle conversations park) or the answer WAITS.  1.3.10 ended such a slot
// (slot_end's "ram" / "vram"), and the driver turned that into a 503 AFTER the answer was already streaming
// (serve/qfn_engine.py's raise_bad_finish).  This header is the decision, pure (no GPU, no clock, no engine
// state): given the fit's answer and which memory failed, the slot Runs, WAITS, or ends with `length` (truly
// at --max-context / the slot budget - its end is kept).
#pragma once

#include <cstdint>

namespace strata::program::grow_wait {

/// The fit's answer (generate.cpp's slot_fit): Ready, NoRoom, or Busy (a card's cache could give but is busy -
/// the caller tries again when it is quiet).
enum class Fit { Ready = 0, NoRoom = 1, Busy = 2 };

/// What the slot does now.
enum class Verdict { Run, Wait, EndLength };

/// The wait's pace: a waiting slot's next retry - and the give-way run that rides it - is due this many ms after
/// the last (the pump ticks far faster than device work is worth repeating; the watchdog's beat rides the retry).
constexpr int64_t kRetryMs = 500;

/// The decision.  `ram` / `vram`: which memory the failed grow was short of (the engine's own flags after the
/// fit).  A memory short (RAM or VRAM) is never an end: the slot waits, the give-way runs, the window retries.
inline Verdict decide(Fit fit, bool ram, bool vram) {
    if (fit == Fit::Ready) return Verdict::Run;
    if (fit == Fit::Busy) return Verdict::Wait;
    if (!ram && !vram) return Verdict::EndLength;   // the slot budget: keeps its end ("length"), as 1.3.10
    return Verdict::Wait;   // 1.3.11: a conversation within --max-context is never ended for memory
}

}  // namespace strata::program::grow_wait