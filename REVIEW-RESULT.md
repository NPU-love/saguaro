# REVIEW-RESULT - mu-3-mac-pressure (MU-3: the Mac pressure samplers into PressureMonitor)

FIX-FIRST

Read-only review of `git diff dc22ce06f7880da28aa3752859bd76b80ba3e1f0..HEAD` (5 commits, 7 files,
+884/-5) against PLAN-mu-3-mac-pressure.md and REPORT-mu-3-mac-pressure.md, and against the
references the plan names as binding: ref/DESIGN-metal-unify.md 4 ("macOS pressure") + 6 (MU-3
row), ref/PLAN-migration.md P3 item 19, ref/SPEC-saguaro.md MEM-9 / MEM-10 / MEM-11 / MEM-14.
(Run brief's plans/arch-next/SPEC-saguaro.md is absent from this worktree; ref/SPEC-saguaro.md is
the tree's SPEC and is what I checked.)

Two things make this FIX-FIRST, not a nit class:

1. A correctness bug in the new decision path (F1 below): the 10 s normal hold can be skipped
   entirely - the CLEAR posts on the first normal sample after a warn that lasted over 10 s, which
   is the give-worked-and-pressure-persisted case, and exactly what item 19's card check
   ("regrow after 10 s normal, no warn storm over 10 min") would catch on the Mac.
2. A required item of the plan's binding reference (ref/PLAN-migration.md item 19: "Deletes
   Window::pressure_tick and mem_pressure (W:3323-3380)") was deferred by the coder (F2). Per the
   review brief's binding conformance rule, a deferred item is FIX-FIRST whatever the reason; the
   reason is real (MU-2 is not merged, the Metal tree cannot be built here to verify a deletion)
   but the sequencing call is the manager's, not the review's.

## Findings by severity

### HIGH

**F1 - `beat_mac` computes `since_ms` before the return-to-normal reset: the first normal beat
after a >10 s warn can post the CLEAR immediately, skipping the 10 s hold.**
`runtime/mem/include/saguaro/mem/pressure.hpp:479` computes `since_ms` from `mac_t_`, then
`pressure.hpp:481-482` resets `mac_was_ = 0, mac_t_ = now` ("the regrow's wait starts now"), and
`pressure.hpp:485` passes the STALE `since_ms` into `mac_pressure_step`. The code this restates
does the opposite order: `engines/qfn/metal/src/engine/window.cpp:3357` resets `press_t_ = t` and
`:3359` computes `t - press_t_` (= 0) on the transition beat, so the original hold is measured from
the return to normal; here the first normal beat measures from the LAST GIVE during the warn.
The trigger is the common path, not an edge: when a give works (the share rises), every further
warn beat is counted-suppressed (`mac_pressure.hpp:109`) and `mac_t_` is NOT advanced
(`pressure.hpp:490-492` updates it only in the give branch), so after 10+ s of persistent warn the
stale `since_ms` exceeds `hold_ms` and the first normal sample with `room > 0` posts the CLEAR with
zero seconds of normal. Reproduced (CPU-only, scratch): `scratch/review_hold_repro.cpp` - warn 18%
at t=1 s (give), warn 23% at t=4/7/10 s (counted, suppressed), normal 26% at t=13 s ->
`mem.pressure_mac_clear` posts at t=13 s (log `seconds=12.0`, measured from enter, not from the
return to normal); window.cpp's order regrows at ~t=24 s. This deviates from SPEC MEM-14 ("10 s
normal plus the 1.3.4 hysteresis -> regrow"), DESIGN-metal-unify 4 ("CLEAR comes after 10 s
normal") and beat_mac's own comment at `pressure.hpp:482`. The seat misses it because sequence A
ends the warn 1 s after the last give (`runtime/mem/tests/mac_pressure_test.cpp:269-271, 296-297`),
where stale and correct readings coincide. Fix: compute `since_ms` after the level==0 transition
(or pass 0 on the transition beat), and add the test case: counted-suppressed warn lasting >10 s,
then one normal sample - nothing posts, and the CLEAR comes only `hold_ms` of normal later.

### MEDIUM

**F2 - the plan's binding reference requires deleting `Window::pressure_tick` and `mem_pressure`;
the coder deferred it.** ref/PLAN-migration.md:230-233 (item 19): "Deletes Window::pressure_tick
and mem_pressure (W:3323-3380)"; ref/DESIGN-metal-unify.md:396's Deleted column says the same.
REPORT §4.2 defers with reasons (the Metal tree cannot be built on this host; the replacement's
other halves - MU-2's unified Evictables, the serve loop's `Where::unified` drain - are not merged,
so deleting would break the Mac build unverifiably). The dependency argument is sound (item 19's
own Deps are "MU-2, item 11", and MU-2 is not on this base), but per the review brief a required
item deferred by the coder is FIX-FIRST whatever the reason given, and the call belongs to the
manager: either the deletion moves to the MU-2/integration wiring explicitly (the report's open
question 1) or the item stays open. Not silently passable.

### NITS

**N1 - `mac_pct_ = -1` pins the counted rule shut the other way.** If a give happens while `pct`
is unreadable, `mac_pct_` records -1 (`pressure.hpp:490`), and every later readable warn sample has
`pct > -1` -> counted-suppressed (`mac_pressure.hpp:109`) until `pct` is unreadable again. Same
shape as window.cpp's `press_pct_` (faithful), and the report's open question 4 covers the floor
pin but not this one; a Mac observation would settle whether `kern.memorystatus_level` is ever
unreadable while the level sysctl answers. Non-blocking.

**N2 - the report is committed with `git add -f` against the shared repo's info/exclude** (REPORT
lines 7-10, disclosed, int-14d precedent cited). The manager keeps or drops the tracking; nothing
in the diff depends on it.

**N3 - the enter log line fires once per press** (`pressure.hpp:494-500`, gated on `!mac_pressed_`)
where window.cpp logged every give; a re-enter after a CLEAR logs again, so the sequence stays
visible. Cosmetic, arguably better; noted only.

## What I verified (beyond reading the diff)

- **Scope**: `git diff --stat dc22ce0..HEAD` = the 7 named files only. `serve/qfn_engine.py` and
  every generated file untouched (the rule does not arise); `engines/qfn/metal/` untouched (the
  deletion is deferred, F2); no conflict markers, no secrets, no out-of-repo paths in code (the one
  `/opt` mention is the REPORT's prose about the host venv).
- **Feature OFF unchanged**: `Samplers::mac` defaults to null and `beat_at` adds exactly one
  `if (samplers_.mac)` call (`pressure.hpp:334`); `beat()`'s refactor to `beat_at(now)` keeps the
  shared-mode guard and the device/host order (`pressure.hpp:320-335`); the added `Config::mac`
  field is trailing with defaults. `pressure_test` re-run by me: 74 checks passed against the
  changed header.
- **Tests exercise the change**: `mac_pressure_test` re-run by me: 45 checks passed (the plan's
  three recorded sequences, the pure table's grid, `mac_regrow_fits`, dedicated silence, null
  sampler). The one test change in history, 416d6c4fb5, touches only mac_pressure.hpp comments
  (7+/7-, no test file): no assertion weakened, no test turned from answered to refused. F1 shows
  the seat's one blind spot (sequence A's warn ends 1 s after the last give).
- **Locks / threads / stdout**: no new lock, no nested acquire, no new thread; `beat_mac` logs via
  the existing `log_sink_` like the device/host beats - no stdout interleaving surface.
- **Adapter shape**: Apple API calls only in `runtime/mem/platform/mac/mac_pressure.cpp`,
  `__APPLE__`-gated, declared Apple-gated, CMake target APPLE-gated (`CMakeLists.txt:290-305`) -
  the Linux build never compiles it; matches the plan's "thin adapter" rule. The six reads match
  DESIGN 4's named readers plus `hw.memsize` / `iogpu.wired_limit_mb` (the report discloses the
  two extras and why).
- **CPU-only, the plan's named modules, one at a time**: `CUDA_VISIBLE_DEVICES=` empty and
  `TMPDIR=$PWD/scratch` for every run; rebuilt and ran `mac_pressure_test` (45 passed) then
  `pressure_test` (74 passed); logs `scratch/review_build_mac.log`,
  `scratch/review_build_pressure.log`. No CUDA/HIP binary, no engine, no nvidia-smi.

## GPU tests owed to the manager (none run here)

- The Mac card check item 19 names, listed in REPORT §5.4/§6: `memory_pressure -S -l warn` 60 s
  then `-l critical` 30 s during a 2-chat decode - give amounts (1.5 GB per warn, half the pool at
  critical), heartbeats continue, **regrow after 10 s normal**, no warn storm over the next 10 min.
  Needs a physical Mac; F1 must be fixed first or the "regrow after 10 s normal" leg fails.
- The Mac build's checks REPORT §5.1-5.3 (adapter compile, the six reads, the engine wiring with
  MU-2). Nothing on this host's Linux cards.

## Plan conformance

| # | Item (source) | State |
|---|---|---|
| 1 | PressureMonitor gets a Mac sampler source: pressure level, footprint, wired limit (plan; DESIGN 4) | done - c52f0f498d (mac_pressure.hpp's MacUseFigures; pressure.hpp's Samplers::mac) |
| 2 | The Metal tree's pressure_step settings become its config (plan; DESIGN 4) | done - c52f0f498d (MacPressureConfig = kPressureStep/kPressureHold/2 s window; pinned at mac_pressure_test.cpp:150-155) |
| 3 | Feeds external_pressure / regrow like the Linux samplers (plan; DESIGN 4; MEM-9) | done - c52f0f498d (Where::unified asks; CLEAR -> Broker::regrow; orders pinned at mac_pressure_test.cpp:275-321) |
| 4 | Pure logic, sampler interface, Mac adapter mechanical with Apple calls only there (plan) | done - c52f0f498d + 11faa3424e (adapter + APPLE-gated target) |
| 5 | Decisions shared and unit-tested in ctest with recorded Mac-like sequences: rising, a game starting, falling -> regrow (plan) | done - 15245cff82 (45 checks; re-run passed at this review) - but see F1: the hold is not exercised past 1 s |
| 6 | mu-5-mac-facts' mac_facts.hpp if merged, else plain inputs, said so (plan) | done - not merged on this base; inputs plain; disclosed REPORT §4.1 |
| 7 | REPORT lists what the Mac build must check (plan) | done - 7230180c57 (REPORT §5) |
| 8 | CPU host build + ctest, no card runs (plan) | done - REPORT §3; re-verified here |
| 9 | REPORT-mu-3-mac-pressure.md committed (plan) | done - 7230180c57 |
| 10 | ref/PLAN-migration.md item 19: "Deletes Window::pressure_tick and mem_pressure (W:3323-3380)" | missing - deferred by the coder (REPORT §4.2); binding rule: deferred is FIX-FIRST; to the manager (F2) |
| 11 | item 19's card check (Mac, memory_pressure during a 2-chat decode) | not run here by design (needs a physical Mac; the plan says Metal cannot be built here); owed to the Mac gate, listed in REPORT §5.4/§6 - and blocked on F1 |

Rules checked: MEM-9, MEM-10, MEM-11, MEM-14, VER-6 (ref/SPEC-saguaro.md).

REVIEW-RESULT.md is the only file written and committed (named-path add; the F1 repro lives under
scratch/, untracked). No code edited, no GPU, no engine, no nvidia-smi, no path outside the
worktree, no sub-agents, relative paths only, no cd .., no stash, no add -A, no attribution lines.