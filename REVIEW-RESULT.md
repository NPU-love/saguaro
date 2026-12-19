# REVIEW-RESULT - mu-3-mac-pressure (MU-3: the Mac pressure samplers into PressureMonitor) - second pass

FIX-FIRST

Second-pass read-only review of `git diff dc22ce06f7880da28aa3752859bd76b80ba3e1f0..HEAD` (8 commits:
the 5 MU-3 commits, the first review e57319c474, the F1 fix 6bc92badf3, FIX-REPORT.md 21fa3b1a21;
9 files +1189/-175, the code surface 6 files in CMakeLists.txt + runtime/mem) against
PLAN-mu-3-mac-pressure.md, REPORT-mu-3-mac-pressure.md and FIX-REPORT.md, and against the references
the plan names as binding: ref/DESIGN-metal-unify.md 4 ("macOS pressure") + 6 (MU-3 row),
ref/PLAN-migration.md P3 item 19, ref/SPEC-saguaro.md MEM-9 / MEM-10 / MEM-11 / MEM-14. (The run
brief's plans/arch-next/SPEC-saguaro.md is absent from this worktree; ref/SPEC-saguaro.md is the
tree's SPEC and is what I checked.)

The first review (e57319c474) was FIX-FIRST on two causes. F1 (the skipped 10 s normal hold) is
FIXED in 6bc92badf3 and I verified the fix and its new test independently (F1 section below). F2 -
item 19's required deletion of `Window::pressure_tick` / `mem_pressure`, deferred by the coder
(REPORT §4.2) and escalated to the manager (FIX-REPORT §F2) - is still deferred. Per the review
brief's binding conformance rule a required item deferred by the coder is FIX-FIRST whatever the
reason given, so this review is FIX-FIRST on F2 alone: the code work from the first review is done
and verified, and the one open cause is the manager's sequencing call - either the deletion moves
explicitly to the MU-2/integration wiring (the coder's disposition, recorded so it is not passed
silently) or the item is done on this branch.

## Findings by severity

### MEDIUM (the sole FIX-FIRST cause)

**F2 - ref/PLAN-migration.md item 19's required deletion is deferred; the brief's binding rule makes
that FIX-FIRST whatever the reason.** ref/PLAN-migration.md:232-233 (item 19): "Deletes
Window::pressure_tick and mem_pressure (W:3323-3380)"; ref/DESIGN-metal-unify.md:396's Deleted
column says the same. The deletion is not done: `engines/qfn/metal/src/engine/window.cpp:3323`
(`mem_pressure`) and `:3352` (`pressure_tick`) are untouched on this branch. REPORT §4.2 defers
with reasons, FIX-REPORT §F2 re-checks them on this tree and escalates. The reasons are real and I
re-verified both: (a) item 19's own Deps are "MU-2, item 11" and MU-2's halves are not on this base
- `Where::unified` appears nowhere in serve/ (no drain for the monitor's asks), so deleting
`pressure_tick` would leave the Mac pressure path with no give and no regrow consumer until the
MU-2/integration wiring lands; (b) the Metal tree cannot be built on this Linux host (the plan says
so), so the deletion could not be compile-verified here. But the review brief is explicit: a
required item missing or "deferred" by the coder is FIX-FIRST, never a merge verdict, whatever the
reason - and the sequencing call belongs to the manager, not the review. The item is explicitly
open, not silently passed (REPORT §4.2 / §7 question 1 / §5.3; FIX-REPORT §F2's disposition moves
it to the MU-2/integration wiring), which is the right shape - but the verdict per the rule is
FIX-FIRST until the manager rules on it. To the manager.

### FIXED since the first review (verified)

**F1 (was HIGH) - the first normal beat after a >10 s warn posted the CLEAR immediately, skipping
the 10 s hold: fixed in 6bc92badf3, fix verified.** `beat_mac` now resets on the return-to-normal
transition first (`runtime/mem/include/saguaro/mem/pressure.hpp:479-482`, `mac_t_ = now`) and
computes `since_ms` AFTER (`pressure.hpp:488`), so on the transition beat the hold measures from
the RETURN, not from the last give - the reference's own order: window.cpp:3357 resets
`press_t_ = t` and :3359 computes `t - press_t_` (= 0) on the transition beat. Every other beat is
unchanged (the reset only fires on a level==0 beat whose `mac_was_ != 0`; the give branch still
advances `mac_t_` after the step, `pressure.hpp:496`; the CLEAR branch's `mac_t_ = now`,
`pressure.hpp:515`, matches window.cpp:3373's "the next look in 10 s"). I verified the fix three
ways, CPU-only:
- The new test block (`runtime/mem/tests/mac_pressure_test.cpp:329-374`, 7 checks: the warn give,
  the counted-suppressed beats, the first normal sample at 12 s posting nothing, the hold beats,
  the CLEAR only at 11 s of normal after the return) passes on HEAD: `mac_pressure_test: 52 checks
  passed` (45 + 7).
- The block catches the regression: I compiled the current test against the pre-fix header
  (`git show e57319c474:...pressure.hpp` overlaid into scratch/r2_oldinc, first include;
  mac_pressure.hpp confirmed unchanged since e57319c474 so the fix is tested in isolation) and it
  exits 1 with exactly the new block's label - "FAIL: the first normal sample after a >10 s warn
  posts nothing (the hold is not skipped)" (scratch/r2_oldinc_run.log). Sequences A/B pass on the
  old header, confirming the first review's point that the old seat's blind spot (sequence A's warn
  ends 1 s after its last give, mac_pressure_test.cpp:269-271) is now closed by the new block.
- Regression: `pressure_test` rebuilt against the changed header, 74 checks passed - the same count
  as before the fix.
Against SPEC MEM-14 ("10 s normal plus the 1.3.4 hysteresis -> regrow"), DESIGN-metal-unify 4
("CLEAR comes after 10 s normal") and item 19's card check ("regrow after 10 s normal"). The fix
unblocks the "regrow after 10 s normal" leg of the owed Mac card check.

### NITS (carried from the first review; FIX-REPORT dispositions them, no code impact)

**N1 - `mac_pct_ = -1` pins the counted rule shut while `pct` stays readable** (`pressure.hpp:494`
records -1 on an unreadable share; every later readable warn then counts as "share rose" and is
suppressed, `mac_pressure.hpp:109`). Faithful to window.cpp's `press_pct_ = mp.pct` (W:3358,
unconditional); FIX-REPORT extends REPORT open question 4's Mac observation to cover this pin.
Non-blocking.

**N2 - the report files are committed with `git add -f` against the shared repo's info/exclude**
(REPORT lines 7-10, FIX-REPORT §N2, both disclosed, int-14d precedent cited; the run brief's
"commit it" wins). The tracking status is the manager's call; nothing in the diff depends on it.
(REVIEW-RESULT.md itself is tracked, so this review needs no -f.)

**N3 - the enter log line fires once per press** (`pressure.hpp:497`, gated on `!mac_pressed_`)
where window.cpp logged every give; a re-enter after a CLEAR logs again, so the sequence stays
visible. Cosmetic, arguably better; noted only.

## What I verified (beyond reading the diff)

- **The fix's behaviour surface**: the only semantic change of 6bc92badf3 is the transition beat's
  `since_ms` (0 instead of time-since-last-give); on every other beat the value is identical (the
  reset cannot fire on a level>0 beat, and the floor capture at `pressure.hpp:483` keeps its order
  relative to the reset). The thread body is untouched (`pressure.hpp:291-302`: `beat()` ->
  `beat_at(now)`, the `mu_`/`cv_` wait unchanged); `beat_mac` takes no lock, so no nested acquire of
  the non-reentrant `mu_` arises; logs go through the existing `log()` sink (`pressure.hpp:522-529`)
  - no new stdout interleaving surface.
- **Feature OFF unchanged**: `Samplers::mac` defaults to null and `beat_at` adds exactly one
  guarded call (`pressure.hpp:334`); `beat()`'s refactor keeps the shared-mode guard, the device
  loop order and the host beat (`pressure.hpp:320-335`); `Config::mac` is a trailing field with
  defaults (`pressure.hpp:259-266`). `pressure_test` re-run by me: 74 passed.
- **Scope**: `git diff --name-only dc22ce0..HEAD` = the 9 files (6 code + REPORT/REVIEW-RESULT/
  FIX-REPORT). `serve/qfn_engine.py` and every generated file untouched; `engines/qfn/metal/`
  untouched (the deletion is F2's open item); no conflict markers; no secrets; no out-of-repo paths
  in the code files (the `/opt` mentions are the reports' prose about the host venv).
- **Tests really exercise the change, nothing weakened**: `mac_pressure_test` re-run by me: 52
  checks passed (the config pin, the pure table's give/regrow grid incl. the boundaries,
  `mac_regrow_fits`, the three recorded sequences, the broker ranks for the drain and the regrow
  order, the F1 block, dedicated silence, the null sampler). `pressure_test`: 74 passed. The only
  test-history change, 416d6c4fb5, is comment-only (7+/7- in mac_pressure.hpp, no non-comment line,
  no test file touched): no assertion weakened, no test turned from answered to refused. 6bc92badf3
  adds a block (47+/0- in the test file). 21fa3b1a21 touches FIX-REPORT.md only.
- **Adapter shape**: Apple API calls only in `runtime/mem/platform/mac/mac_pressure.cpp`,
  `__APPLE__`-gated (`:20`, `:76`), declared Apple-gated (`mac_pressure_mac.hpp:10`), CMake target
  APPLE-gated (`CMakeLists.txt:290-305`) and the test seat beside pressure_test
  (`CMakeLists.txt:2514-2528`) - the Linux build never compiles the adapter. The six reads match
  DESIGN 4's four named readers plus `hw.memsize` / `iogpu.wired_limit_mb` (the report discloses the
  two extras and why).
- **CPU-only, the plan's named modules, one at a time**: `CUDA_VISIBLE_DEVICES=` empty and
  `TMPDIR=$PWD/scratch` for every run; built and ran `mac_pressure_test` (52 passed) then
  `pressure_test` (74 passed); logs `scratch/r2_build_mac.log`, `scratch/r2_ctest_mac.log`,
  `scratch/r2_build_pressure.log`, `scratch/r2_ctest_pressure.log`, and the pre-fix overlay check
  `scratch/r2_oldinc_build.log` / `scratch/r2_oldinc_run.log`. No CUDA/HIP binary, no engine, no
  nvidia-smi.

## GPU / Mac tests owed to the manager (none run here)

- Item 19's card check, listed in REPORT §5.4/§6 and now UNBLOCKED by the F1 fix:
  `memory_pressure -S -l warn` 60 s then `-l critical` 30 s during a 2-chat decode - give amounts
  (1.5 GB per warn, half the pool at critical), heartbeats continue, **regrow after 10 s normal**
  (the leg F1 broke), no warn storm over the next 10 min. Needs a physical Mac; nothing in this
  branch runs on the Linux cards.
- The Mac build's checks REPORT §5.1-5.3: the adapter compiles on macOS, the six reads answer
  (incl. `iogpu.wired_limit_mb` 0 when unset), the engine wiring with MU-2 - which carries F2's
  deletion.
- Nothing else: no CUDA/HIP test binary, no engine, no nvidia-smi is owed on this host.

## Plan conformance

| # | Item (source) | State |
|---|---|---|
| 1 | PressureMonitor gets a Mac sampler source: pressure level, footprint, wired limit (plan; DESIGN 4) | done - c52f0f498d (mac_pressure.hpp's MacUseFigures; pressure.hpp's Samplers::mac) |
| 2 | The Metal tree's pressure_step settings become its config (plan; DESIGN 4) | done - c52f0f498d (MacPressureConfig = kPressureStep/kPressureHold/2 s window; pinned at mac_pressure_test.cpp:150-155) |
| 3 | Feeds external_pressure / regrow like the Linux samplers (plan; DESIGN 4; MEM-9) | done - c52f0f498d (Where::unified asks; CLEAR -> Broker::regrow; orders pinned at mac_pressure_test.cpp:275-321) |
| 4 | Pure logic, sampler interface, Mac adapter mechanical with Apple calls only there (plan) | done - c52f0f498d + 11faa3424e (adapter + APPLE-gated target) |
| 5 | Decisions shared and unit-tested in ctest with recorded Mac-like sequences: rising, a game starting, falling -> regrow (plan) | done - 15245cff82, plus the first review's F1 case in 6bc92badf3 (52 checks; re-run passed at this review; the new block fails on the pre-fix header - verified) |
| 6 | mu-5-mac-facts' mac_facts.hpp if merged, else plain inputs, said so (plan) | done - not merged on this base; inputs plain; disclosed REPORT §4.1 |
| 7 | REPORT lists what the Mac build must check (plan) | done - 7230180c57 (REPORT §5) |
| 8 | CPU host build + ctest, no card runs (plan) | done - REPORT §3; re-verified here |
| 9 | REPORT-mu-3-mac-pressure.md committed (plan) | done - 7230180c57 |
| 10 | ref/PLAN-migration.md item 19: "Deletes Window::pressure_tick and mem_pressure (W:3323-3380)" (binding ref the plan names; DESIGN 6's Deleted column) | missing - deferred by the coder (REPORT §4.2), escalated to the manager (FIX-REPORT §F2); binding rule: deferred is FIX-FIRST whatever the reason; the sole FIX-FIRST cause, to the manager (F2) |
| 11 | item 19's card check (Mac, memory_pressure during a 2-chat decode) | not run here by design (needs a physical Mac; the plan says Metal cannot be built here, no card runs); owed to the Mac gate, listed in REPORT §5.4/§6 - unblocked by the F1 fix |

Rules checked: MEM-9, MEM-10, MEM-11, MEM-14, VER-6 (ref/SPEC-saguaro.md; the brief's
plans/arch-next/SPEC-saguaro.md is absent from this worktree).

REVIEW-RESULT.md is the only file written and committed (named-path add; the pre-fix overlay check
lives under scratch/, untracked). No code edited, no GPU, no engine, no nvidia-smi, no path outside
the worktree, no sub-agents, relative paths only, no cd .., no stash, no add -A, no attribution
lines.