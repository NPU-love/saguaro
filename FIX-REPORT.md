# FIX-REPORT.md - mu-3-mac-pressure: REVIEW-RESULT.md's findings, answered

Base: saguaro/q1-mu-3-mac-pressure at e57319c474 (the review's tip). Responds to REVIEW-RESULT.md
(FIX-FIRST). One code fix committed (F1, 6bc92badf3); F2 and the three nits are dispositioned below
with reasons, none silently passed. Environment for every run: CPU-only - `CUDA_VISIBLE_DEVICES=`
empty, `TMPDIR=$PWD/scratch`, logs and scratch binaries under scratch/, the plan's named test
modules one at a time; no CUDA/HIP binary, no engine, no nvidia-smi, no path outside the worktree.

## F1 (HIGH) - the first normal beat after a >10 s warn could post the CLEAR immediately: FIXED

What the review found: `beat_mac` computed `since_ms` from `mac_t_` BEFORE the return-to-normal
reset (`mac_was_ = 0, mac_t_ = now`), then passed the stale `since_ms` into `mac_pressure_step`.
With a give that works, every further warn beat is counted-suppressed and `mac_t_` is not advanced,
so after 10+ s of persistent warn the first normal sample with `room > 0` posted the CLEAR with
zero seconds of normal - skipping the 10 s hold (MEM-14, DESIGN-metal-unify 4, and item 19's
card check's "regrow after 10 s normal" leg). window.cpp's order is the opposite: it resets
`press_t_ = t` first (W:3357) and computes `t - press_t_` = 0 on the transition beat (W:3359).

What changed (commit 6bc92badf3):
- `runtime/mem/include/saguaro/mem/pressure.hpp` - `beat_mac` now computes `since_ms` AFTER the
  level==0 transition reset (the window.cpp:3357-3359 order), with a comment naming the order and
  the finding. On the transition beat the hold measures from the RETURN, not from the last give;
  every other beat's `since_ms` is unchanged (the give branch still advances `mac_t_` after the
  step, and the reset only fires on a beat whose level is 0, i.e. the grow path).
- `runtime/mem/tests/mac_pressure_test.cpp` - the review's named case added as a new block
  (7 checks, 45 -> 52): warn 18% at t=1 s (give), warn 23% at t=4/7/10 s (counted-suppressed,
  `mac_t_` frozen at the give - 12 s of them, over the hold), the FIRST normal sample at t=13 s
  posts nothing and the press stands, a normal beat inside the hold posts nothing, and the CLEAR
  posts only at t=24 s - 11 s of normal after the return, the share a step above the 18% floor.

Verification (all CPU-only, logs/binaries under scratch/):
- The review's repro (`scratch/review_hold_repro.cpp`) rebuilt against the pre-fix header from
  git (`scratch/review_hold_repro_pre`): `BUG: CLEAR posted at t=13 s, 0 s of normal` - the bug
  reproduces on this tree. Against the fixed header (`scratch/review_hold_repro_post`):
  `ok: no CLEAR on the first normal beat`.
- The new test block proves it catches the regression: compiled against the PRE-fix pressure.hpp
  (HEAD~1's copy, overlaid into scratch/oldinc) it exits 1 with exactly the new block's label
  (`FAIL: the first normal sample after a >10 s warn posts nothing (the hold is not skipped)`,
  clear line `seconds=12.0` measured from enter); the overlay was removed after the check.
- `mac_pressure_test`: built (scratch/fix_build_mac.log, rc 0), ctest Passed
  (scratch/fix_ctest_mac.log), 52 checks passed.
- `pressure_test` (regression - pressure.hpp changed): built
  (scratch/fix_build_pressure.log, rc 0), ctest Passed (scratch/fix_ctest_pressure.log), 74
  checks passed - the same count as before the fix.

## F2 (MEDIUM) - item 19's required deletion of Window::pressure_tick / mem_pressure: NOT CHANGED, to the manager

What the review requires: ref/PLAN-migration.md item 19 ("Deletes Window::pressure_tick and
mem_pressure (W:3323-3380)") is a required item deferred by the coder (REPORT §4.2); per the
review brief a deferred item is FIX-FIRST whatever the reason, but the review itself rules the
sequencing call is the MANAGER's ("either the deletion moves to the MU-2/integration wiring
explicitly ... or the item stays open. Not silently passable").

Why no deletion here:
- The dependency argument is real and re-checked on this tree: item 19's own Deps are "MU-2, item
  11", and MU-2's halves are NOT on this base - `Where::unified` appears nowhere in serve/ (no
  drain for the monitor's asks), so deleting `pressure_tick` would leave the Mac pressure path
  with no give and no regrow until the MU-2/integration wiring lands.
- The Metal tree cannot be built on this Linux host (the plan says so), so a deletion could not be
  compile-verified here, and `engines/qfn/metal/` is out of this branch's verified surface (the
  review verified it untouched).
- The item is already explicitly open, not silently passed: REPORT §4.2 (the deferral with the
  reason), REPORT §7 open question 1 (who wires the sampler and does the deletion - the manager
  sequences it with MU-2), and REPORT §5.3 already lists the deletion as part of the Mac build's
  wiring check.

Disposition: the item stays open and moves to the MU-2/integration wiring explicitly, per the
review's first option; the manager's call, recorded here so it is not passed silently. No code
changed for F2.

## N1 - `mac_pct_ = -1` pins the counted rule shut while pct stays readable: NOT CHANGED

`mac_pct_ = f.pct` recording -1 on an unreadable share is the faithful restatement of window.cpp's
`press_pct_ = mp.pct` (W:3358, unconditional) - the review calls it "same shape ... (faithful)".
Changing it here would be an unverifiable deviation from the binding reference for a case whose
premise (kern.memorystatus_level unreadable while the level sysctl answers) is exactly what a Mac
observation would settle. Disposition: no code change; the observation named in REPORT §7 open
question 4 (the floor pin) is extended to cover this pin too - one Mac look answers both.

## N2 - the report's `git add -f` against the shared repo's info/exclude: NO ACTION

The tracking status is the manager's call (REPORT's preamble, disclosed; int-14d precedent), and
nothing in the diff depends on it. Same disposition applies to THIS file: FIX-REPORT.md is listed
in the shared repo's info/exclude (line 43), so it is committed with `git add -f` per this run
brief's "commit it" - disclosed here, the REPORT's own precedent.

## N3 - the enter log fires once per press: NO ACTION

Cosmetic, and the review's own word is "arguably better" (a re-enter after a CLEAR logs again, so
the sequence stays visible). No change.

## Tests run (CPU-only, the plan's named modules, one at a time)

| Run | Result | Log |
|---|---|---|
| repro pre-fix header (g++, scratch) | BUG reproduced (CLEAR at t=13 s, 0 s of normal) | scratch/fix_repro_pre.log |
| repro post-fix header (g++, scratch) | ok: no CLEAR on the first normal beat | scratch/fix_repro_post.log |
| new test block vs pre-fix header (scratch overlay, git HEAD~1's pressure.hpp) | rc 1, FAILS with the new block's label (catches the regression) | scratch/fix_oldinc_test.log (overlay removed after) |
| build mac_pressure_test (ninja) | rc 0 | scratch/fix_build_mac.log |
| ctest mac_pressure_test | Passed - 52 checks | scratch/fix_ctest_mac.log |
| build + ctest pressure_test (regression) | rc 0 / Passed - 74 checks | scratch/fix_build_pressure.log, scratch/fix_ctest_pressure.log |

## GPU / Mac tests owed to the manager (none run here - the cards serve other work)

- Item 19's card check (REPORT §5.4/§6), now UNBLOCKED by the F1 fix: `memory_pressure -S -l warn`
  60 s then `-l critical` 30 s during a 2-chat decode - give amounts (1.5 GB per warn, half the
  pool at critical), heartbeats continue, **regrow after 10 s normal** (the leg F1 broke), no warn
  storm over the next 10 min. Needs a physical Mac; nothing in this fix runs on the Linux cards.
- The Mac build's checks (REPORT §5.1-5.3): the adapter compiles on macOS, the six reads answer,
  the engine wiring (which carries F2's deletion) with MU-2.
- Nothing else: no CUDA/HIP test binary, no engine, no nvidia-smi was run or needed.

## Rules

No GPU, no engine, no nvidia-smi; no path outside the worktree (every command relative; scratch/
for every temp file and log); no cd, no stash, no add -A (named-path adds only), no pkill/pgrep -f;
no sub-agents; the plan's named test modules one at a time; serve/qfn_engine.py and every
generated file untouched (the fix is two files in runtime/mem); no attribution lines; commits:
6bc92badf3 (the F1 fix + test), then this report.