# FIX-REPORT.md - mu-3-mac-pressure: the second-pass REVIEW-RESULT.md's findings, answered

Base: saguaro/q1-mu-3-mac-pressure at 918ee13608 (the second review's tip). Responds to the
second-pass REVIEW-RESULT.md (FIX-FIRST on F2 alone). One code fix committed (F2, 1a20908c4f); the
three carried nits are dispositioned below, none silently passed. Environment for every run:
CPU-only - `CUDA_VISIBLE_DEVICES=` empty, `TMPDIR=$PWD/scratch`, logs and scratch binaries under
scratch/, the plan's named test modules one at a time; no CUDA/HIP binary, no engine, no
nvidia-smi, no path outside the worktree, no sub-agents.

## F2 (MEDIUM, the sole FIX-FIRST cause) - item 19's required deletion: FIXED, done on this branch (1a20908c4f)

What the review requires: ref/PLAN-migration.md:232-233 (item 19) and ref/DESIGN-metal-unify.md:396's
Deleted column require deleting `Window::pressure_tick` and `mem_pressure` (W:3323-3380); the first
round deferred the item and the second review's binding rule makes a coder-deferred required item
FIX-FIRST whatever the reason, with the sequencing call ("either the deletion moves explicitly to the
MU-2/integration wiring ... or the item is done on this branch") ruled the manager's.

The decision, made here because this run is unattended: the item is DONE on this branch. The review
re-verified both deferral reasons (MU-2's halves absent - `Where::unified` nowhere in serve/; the
Metal tree unbuildable on this Linux host) and still ruled the deferral itself FIX-FIRST, so
deferring a third time is not an option; of the review's two outcomes, only "the item is done on
this branch" closes the finding without a manager ruling.

What changed (commit 1a20908c4f, 2 files, +2/-68):
- `engines/qfn/metal/src/engine/window.cpp` - deleted, in whole: the `pressure_tick()` declaration
  and the four `press_t_` / `press_was_` / `press_pct_` / `press_floor_` members (old W:236-240);
  the `MemPressure` struct and the `mem_pressure()` reader with its comment (old W:3319-3339); the
  `pressure_tick()` definition with its M2 Max comment block (old W:3342-3380); and the
  `pressure_tick()` call at the top of `kv_fit` (old W:3450). Kept: `mac_avail_now` (arena_regrow
  uses it), `proc_mem` (kv_room's lines use it), `kv_mem`, and every `sysctlbyname` reader beside
  the deleted one (6 uses remain).
- `engines/qfn/metal/src/engine/arena_budget.h` - the `pressure_step` header comment no longer
  names the deleted function (it now points at PressureMonitor's Mac sampler, runtime/mem's
  mac_pressure.hpp). The table itself stays: `arena_budget_test.cpp` still drives
  `pressure_step`/`pressure_regrow_fits`, and mac_pressure.hpp restates it as this branch's pure
  decision code.

Verification (the Metal tree cannot be built on this Linux host - the plan says so - so the
deletion is verified reference-free plus a CPU-only regression):
- No dangling reference: grep over `engines/qfn/metal` for `pressure_tick`, `mem_pressure`,
  `MemPressure`, `press_was_`, `press_t_`, `press_pct_`, `press_floor_` finds nothing but the
  updated arena_budget.h comment. The diff is pure whole-function deletions (no edited line inside
  any kept function); the anonymous namespace and every brace balance is untouched.
- `mac_pressure_test`: built (scratch/f2_build_mac.log, rc 0), ctest Passed, 52 checks passed.
- `pressure_test` (regression): built (scratch/f2_build_pressure.log, rc 0), ctest Passed, 74
  checks passed - the same counts as before the fix.

Consequence recorded for the manager (the review's reason (a), now a fact rather than a reason):
the Mac give/regrow path lives only in PressureMonitor from this commit. `Where::unified` is not on
this base, so the monitor's posted asks have no drain, and no give happens on a Mac until the
MU-2/integration wiring lands - which is exactly the sequencing item 19's Deps ("MU-2, item 11")
already name. The deletion also removes the QFN engine's `SAGUARO_METAL_PRESSURE=0` off-switch
(mac_pressure.cpp:14 already records that the switch is not ported: the pressure thread runs in the
host); `src/metal/glm_metal.cpp` keeps its own copy and the switch, so `serve/env_switches.py`'s
entry stays valid. Docs left to the wiring: docs/SETTINGS.md:300 and docs/METAL.md:90 still
describe the Qwen engine reading the switch; SETTINGS.md's table is partly generated
(tools/gen_settings_doc.py), so the wording belongs to the MU-2 integration, not this deletion.

## N1 - `mac_pct_ = -1` pins the counted rule shut while pct stays readable: NO ACTION (carried)

`mac_pct_ = f.pct` recording -1 on an unreadable share stays the faithful restatement of the
reference's unconditional `press_pct_ = mp.pct` (old W:3358) and of arena_budget.h:171's `counted`
rule, which this commit leaves untouched. Changing it here would be an unverifiable deviation from
the binding table for a case whose premise (kern.memorystatus_level unreadable while the level
sysctl answers) is exactly what a Mac observation would settle. The observation named in REPORT §7
open question 4 (the floor pin) covers this pin too - one Mac look answers both.

## N2 - the report files' `git add -f` against the shared repo's info/exclude: NO ACTION (carried)

The tracking status is the manager's call (REPORT's preamble, disclosed; int-14d precedent), and
nothing in the diff depends on it. This file is tracked already (21fa3b1a21), so this round's
rewrite commits with a plain named-path add - no `-f` needed, and none used.

## N3 - the enter log line fires once per press: NO ACTION (carried)

Cosmetic, and the review's own word is "arguably better" (a re-enter after a CLEAR logs again, so
the sequence stays visible). No change.

## Tests run (CPU-only, the plan's named modules, one at a time)

| Run | Result | Log |
|---|---|---|
| build mac_pressure_test (ninja, scratch/build) | rc 0 | scratch/f2_build_mac.log |
| ctest mac_pressure_test | Passed - 52 checks | scratch/f2_ctest_mac.log |
| build + ctest pressure_test (regression) | rc 0 / Passed - 74 checks | scratch/f2_build_pressure.log, scratch/f2_ctest_pressure.log |

The deletion itself is in engines/qfn/metal, which no Linux target compiles (the Metal engine builds
on macOS only), so no further host test touches it.

## GPU / Mac tests owed to the manager (none run here - the cards serve other work)

- The Mac build's checks, now carrying the deletion (REPORT §5.1-5.3): the Metal tree compiles after
  1a20908c4f (window.cpp/arena_budget.h changed - the host verification above is grep-only), the
  adapter compiles on macOS, and the six reads answer (incl. `iogpu.wired_limit_mb` 0 when unset).
- Item 19's card check (REPORT §5.4/§6), unblocked by the F1 fix: `memory_pressure -S -l warn` 60 s
  then `-l critical` 30 s during a 2-chat decode - give amounts (1.5 GB per warn, half the pool at
  critical), heartbeats continue, regrow after 10 s normal, no warn storm over the next 10 min.
  Needs a physical Mac; note it can only pass end-to-end once the MU-2/integration wiring drains the
  monitor's asks (F2's consequence above).
- Nothing else: no CUDA/HIP test binary, no engine, no nvidia-smi was run or needed.

## Rules

No GPU, no engine, no nvidia-smi; no path outside the worktree (every command relative; scratch/
for every temp file and log); no cd, no stash, no add -A (named-path adds only), no pkill/pgrep -f;
no sub-agents; the plan's named test modules one at a time; serve/qfn_engine.py and every generated
file untouched; no attribution lines. Commits this round: 1a20908c4f (the F2 deletion), then this
report.