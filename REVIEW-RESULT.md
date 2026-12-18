VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT - p4-unit-4

Reviewed `git diff 763461417dcb41c14596773cac1414d4ad005c6b..HEAD` (2 commits: `3447e0182f` the move,
`f182240726` the report; 5 files, +379/-23) against PLAN-p4-unit-4.md and REPORT-p4-unit-4.md. CPU only - no GPU
binary, engine or nvidia-smi run; the manager-owed GPU list is confirmed below, not run.

The move is sound. `resolve_groups_auto` (R31's auto-resolution - the third R31 lambda) left main() verbatim
modulo exactly the disclosed capture-read rewrites (re-diffed here mechanically: clean), the `GroupsAutoState`
reference struct is provably equivalent to the `[&]` capture (the lifetime answer p4-unit-3's open question 2
needed: the auto's state is its OWN struct built where the lambda was, after the `groups_said` declaration -
GroupPolicy untouched at its earlier construction point, main()'s declaration order unchanged by one line),
behaviour is unchanged on every path (there is no feature switch - the moved code is the always-on path), and the
three new test arms really exercise the moved code (every expectation traced against `resolve`'s logic). No
correctness bug found. The five findings are all disclosed by the report or are observations on branch state
since the report; none blocks the merge.

## Findings (by severity - all nits/observations, none blocking)

**N1 - unit choice: sched/ (M10) taken, not sample/ (M9), the map's lower-collision unit (disclosed deviation,
reviewed and accepted).** PLAN-p4-unit-4.md:4-5 scopes "sample/ or sched/ per the map" and names "the next unit
the split map rates lowest-collision". The report (REPORT section 1) took sched/ because sample/ has no movable
slice: every one of its regions is device-coupled and would fail the plan's own binding "behaviour identical
(build, ctest, the launch-order check p4-unit-1 used)". Spot-checked here at the base file (scratch/review/
base_generate.cpp, from 763461417d): the anchors exist where the report says (R34 - `run_head` :9785,
`put_input` :9811, `res_put` :10184 returning `cudaError_t`; R48 - `vram_line` :15904, `mtp_on` :15948,
`slot_state` :15957, `sample` :16012; R60 - `stage_verifier` :18741, `fl_verdict` :18976, `pm_verdict` :19056,
`pm_collect` :19290; R88 - `routed_cudaMalloc` + `cudaGetLastError` inside 7634-7681), and device-name counts
over each region's range are non-zero (26 / 10 / 14 over R34 9785-10300, R48 15904-16100, R60 18741-19400 -
the report's 35/15/17 use a wider pattern; same conclusion: all device-coupled). Both candidates are
plan-named; the report's choice is the only one satisfying all of the plan's binding requirements, exactly the
choice p4-unit-3's review accepted at its N4, with the same justification. The per-branch re-rating at the
seven tips is documented (REPORT section 1.1) and its core claims re-verified here (see Verification).

**N2 - the report is committed, the plan said "untracked" (nit, house precedent).** Commit `f182240726` adds
REPORT-p4-unit-4.md (278 lines, the only file in it). The plan's note said untracked; the report discloses the
deviation (REPORT section 7 item 6) with the house precedent: REPORT-p4-unit-1/2/3.md are all tracked,
force-added past the same shared info/exclude (the `REPORT-p4-unit-4.md` entry at line 1783 re-verified here via
git's own `check-ignore --no-index` resolution; unit-1's at 1725, as its report claims). All three required
content pieces are present and re-verified (regions moved + lines: REPORT section 2 table; expected conflicts
per branch: section 6, all five simulations re-run here - see Verification). The tracking status is the only
deviation; nothing required is absent.

**N3 - p5-conv-identity's tip moved after the report was written (observation, conflict table unchanged).**
The report (section 1.1/6) measured the branch at `8bb967ed0e`; its current tip is `8760c5dcab` ("the driver
follows the engine's placement...", landed after the report commit). The new commit touches 21 files - serve/,
wire/, docs/, models/ only: NOT generate.cpp, not the header, not the library, not the test, not any CMake
file. REPORT section 6's row for p5-conv-identity (clean, rc 0) therefore still holds at the new tip - the
merge simulation re-run here at `8760c5dcab` is clean (rc 0, zero conflict markers) - and the branch's N1 carry
(unqualified `Turbo tb;` / `turbo_key(...)`, ~13,800 lines from this move) stands as disclosed. The report was
exact at report time (the p4-unit-2 review's N1 was the same class); noted for the manager so the next unit's
per-branch table is measured at fresh tips.

**N4 - the three sched files' missing EOF newlines preserved as-is (nit, pre-existing, next cleanup).**
group_policy.hpp / group_policy.cpp / group_policy_test.cpp all end without a trailing newline - pre-existing
from p4-unit-3's commits (the no-newline markers sit on unchanged context lines in this diff, verified), and
adding one would be an out-of-scope change. Disclosed (REPORT section 7 item 5); the p6-exact-verify review's
analogous nit is the house flag. A next-cleanup item.

**N5 - the 4-line block comment (base generate.cpp:6970-6973) stayed in generate.cpp (disclosed, accepted).**
REPORT section 2.1 / open question 3: unlike p4-unit-3's doc comment (which sat above the lambda and moved),
this one sits above the STAYING `int groups_said = 0;` (generate.cpp:6974) and documents the latch + block
whose contract is visible at the call sites; the moved function's contract is documented in the header
(group_policy.hpp:49-66). The new 4-line pointer comment (:6975-6978) bridges main() to the moved code. The
placement is the right call for the verbatim standard; nothing owed.

## Verification performed by this review (CPU only, plan-named tests, one at a time)

- **Verbatim re-check (own script, scratch/review/verbatim_check.py):** the base lambda extracted from
  763461417d (generate.cpp:6975-6992) plus exactly the disclosed rewrites - the `batch_groups_for` call
  de-qualified + `st.policy`/`st.batch_mtp`, `o.batch_groups` x1 write, `groups_said` x2 (latch read + write),
  `o.batch` x6 reads (two per said branch; the script's 7th `o.batch` substring hit is the `o.batch_groups`
  write) - re-indented -4, equals the new body (group_policy.cpp:50-67) byte-for-byte: **clean, 16 body lines +
  signature/brace = the reported 18**. The base had exactly two call sites (:6993, :7213) - verified - and both
  are rewritten in place with the same statements, conditions and comment (diff reviewed hunk by hunk:
  generate.cpp +7/-20 = the 4-line pointer comment + the struct construction + the 2 call lines, nothing
  else; 31,278 -> 31,265 lines, counted).
- **State-struct equivalence:** aggregate-init order matches the declaration order (group_policy.hpp:56-62:
  policy, batch_mtp, batch_groups, batch, groups_said vs generate.cpp:6979's initializer - the same order).
  The struct is built AFTER the `groups_said` declaration (:6974) - the lifetime answer to p4-unit-3's open
  question 2: the auto's state is its own struct, GroupPolicy stays at its earlier construction point
  (:6904-6905, needed by the validation block at :6913 before the latch exists), main()'s declaration order
  unchanged. `batch_mtp` (local `bool`, :6893) rides as `const bool&` - the only writes are :6893/:6895/:6899/
  :6925, all before the construction point (grep-verified), so the reference sees every mutation exactly as the
  capture did. No reassignment of `o` (local `Options`, :3288) or `group_policy` between the construction point
  and the second call site (range scan :6979-7213: none); the `o.batch`/`o.batch_groups` writes in range (4:
  the carve's `o.batch = 0` / `o.batch = fit` / the post-call `o.batch_groups = 1` and one more) are seen
  through the references live, as the capture saw them. All referenced locals outlive both call sites (main()'s
  scope) - no lifetime hazard, no static-init-order issue (runtime local, no statics).
- **Build:** fresh CPU-only configure (scratch/review/build, tests=ON; no nvcc/hipcc on this host - verified)
  rc 0 + full build **rc 0, 325/325 steps, zero warnings** - the report's numbers, one for one. group_policy.cpp
  compiled (it is in the build log; libstrata_sched.a + group_policy_test built). generate.cpp is NOT in this
  build (0 log mentions - the CPU-only build has no strata target), so the syntax gate is its only compile
  coverage on this host, as in p4-unit-1/2/3: the report's command re-run here (`-std=c++20 -fsyntax-only`,
  the metal_compat stub + `CUDART_VERSION 12060`): **rc 0, zero output**.
- **ctest re-run (full, -j4):** **129/131** - `group_policy_test` #52 OK, `batch_groups_test` #85 OK (the pure
  `resolve` library the moved code calls), `registry_test` #51 / `draft_glue_test` #50 OK; the 2 failures are
  `pool_tasks_test` (Timeout) + `pool_cores_test` (Failed) - this host's known env pair, one for one with the
  report's baseline; 4 GPU-gated skips (expert_multi_test, native_hadamard_test, tq_cpu_parity, tq_cpu_parity_avx2),
  not run. `group_policy_test` alone: **rc 0**, with exactly the three stderr said-lines the report describes
  (AdaptAsync wording, plain 2-groups wording, BatchMtp wording - the new arms' outputs).
- **Test quality:** all 3 new arms traced against `resolve`'s logic (batch_groups.hpp:51-68) - arm 1
  (group_policy_test.cpp:163-174): `defaulted` false (`later_stages` 0) -> `from_auto` false -> early return,
  write-back and latch untouched, `batch` read-never-written - expectations correct; arm 2 (:175-191):
  `defaulted` true, `would_be = auto_groups(1, 4) = 2`, the TwoCardsSerialFaster arm is excluded by
  `!in.adapt_async` on every build (HIP: `nv_serial_faster` never read -> false; non-HIP: true but adapt=1
  excludes it) -> AdaptAsync, groups 1, written back + latched, second call says nothing new - expectations
  correct and build-invariant as claimed; arm 3 (:192-210): `mtp` true excludes the nv arm via `!in.batch_mtp`
  on every build, first call pipelines 2 groups (`mtp_dropped` true), `SAGUARO_BATCH_MTP_SERIAL=1` between the
  calls -> BatchMtp, 1 group, re-said (the latch's differ path) - expectations correct. Env state is clean: both
  env names unset at main's start (:54-55), arm 3 unsets/puts/unsets around itself. 23 of 24 source checks
  compile on this non-HIP build (the `#else` guard arm's one excluded) - the report's count exact. **No test
  weakened:** the change is additive (+3 arms, +7 checks), the suite count is unchanged at 131, every prior arm
  byte-identical, nothing answered -> refused.
- **CMake / no-new-files:** no CMake file in the diff (verified); `strata_sched` (CMakeLists.txt:2085-2092,
  its `${_strata_gpu_runtime_target}` link) and the `group_policy_test` seat (:2150-2155) are p4-unit-3's; the
  move commit adds no new file (all 4 files are modifications - the smaller conflict surface than unit-3's
  move, as claimed). `group_policy.cpp`'s new `#include <cstdio>` is the moved body's `std::fprintf`/`stderr`.
- **Merge simulations re-run here at the branches' CURRENT tips:** generate.cpp clean (`git merge-file` rc 0,
  zero conflict blocks) against all five branches that touch it - int-p3c (merge-base 8136ddd990, as the report
  says), p3-mem-thread-pregrow (be862213df), p3-pause-engine (5b194aeeb2), p5-conv-identity (8760c5dcab - see
  N3), p6-exact-verify (9432360618). The merged int-p3c output sanity-checked: both qualified call sites
  present, the struct construction present, the old lambda gone (0 matches). p6-kernel-registry / p6-turbo: no
  overlap with any file this move touched (the kr "generate" grep hit is the substring in
  `kernel_targets_generated.cmake`). The report's section 1.2 claim re-verified: **zero added lines mentioning
  `resolve_groups_auto`/`groups_said`** across all five generate.cpp-touching branches' diffs.
- **Map citations:** the scratch/p4/P4-SPLIT-MAP.md copy is byte-identical to
  `saguaro/q1-p4-split-map:docs/dev/P4-SPLIT-MAP.md` (branch tip ff9a1f0e84); the R31 row (:184: 7014-7200,
  P3 column "-", `batch_groups_for`/`slots_in_windows`/`slot_drop`/`bslot_ss`) and M10's row (:329: R31 named
  first; the call-sites-move-now / grow-waits-for-Wave-4 note) back the report's unit choice; R31 is now
  three-quarters spent as the report says (the pure half + the auto-resolution have a home; `slot_drop`/
  `bslot_ss` and the main()-flow blocks remain).
- **No source-text pins / env-ban surface:** grep rc 1 for `resolve_groups_auto`/`GroupsAutoState`/`groups_said`
  over serve/ tools/ tests/ engines/qfn/tests/ runtime/ (re-verified); the moved names exist in exactly the
  four moved files. No env read moved - the two `getenv` reads are inside `batch_groups_for`
  (group_policy.cpp:24/:26), untouched from p4-unit-3 - so `tools/test_repeatable_switches.py`'s recursive SRC
  scan surface is unchanged, as the report claims (hand-check, not a plan-named module, not run).
- **Launch-order check:** no launch-trace test exists in this tree (re-verified: 0 matches over tests/,
  engines/qfn/tests/, serve/, tools/), as p4-unit-1/2/3 found. The report's three substitute arms hold: the
  moved body is `batch_groups_for` (the pure adapter) + the latch's two early returns + three `fprintf(stderr)`
  branches - zero cuda/device/kernel/clock names (read + diffed); the 2 reference lines are the same statements
  with the same conditions (diff reviewed); no compile flag, kernel source or CMake input changed at all - G0's
  premise at its strongest. The card-side G0 confirmation is the manager's.
- **Brief checks:** no locks, no threads added; the stderr writes are the moved statements at the moved call
  path (single-threaded main() up to that point - no interleaving change); behaviour with the feature off is
  unchanged by construction (no feature switch exists - the moved code is the always-on path, bodies verbatim);
  serve/qfn_engine.py and engines/qfn/serve/server.py 0-line diffs (the extract tool not owed), no generated
  file in the diff; no paths outside the repo in the code diff (0 hits) and no secrets; commit hygiene clean -
  2 commits, named-path adds only (4 files + 1 file, no `git add -A` footprint), no Co-Authored-By/
  Claude-Session/Assisted-by trailers (grep rc 1 over both commit bodies); no stash, no `pkill -f`/`pgrep -f`.
  The one outside path in the run was git's own `check-ignore`/`git-common-dir` resolution of the exclude line
  (a linked worktree - `.git` is a gitdir file; disclosed in REPORT section 8), as in the prior units.

## GPU work owed to the manager (confirmed listed in REPORT section 5, none run here)

1. The `strata` target's real builds with the moved file: CUDA (nvcc), HIP (hipcc - the arm exercising the
   `strata_sched` -> `strata_hip_runtime` link; the moved function carries no `#if` and no env read, so its
   view is build-invariant), Metal (macOS - compile-unverified on this host; the file list is UNCHANGED this
   move, group_policy.cpp is already on the Metal host list from p4-unit-3), the gfx906-HIP-compat arm,
   Windows clang-cl (`resolve_groups_auto` is plain C++20 + cstdio; the new test arms use the file's existing
   `_WIN32`-guarded `_putenv_s`/`setenv` pair).
2. G0 (build-identical: `.text`/`.rodata` + kernel list equal) on the CUDA and HIP arms - this move changes no
   CMake file at all, so every kernel TU's inputs are byte-identical by construction; G1 not owed (no behaviour
   path changed) unless the manager wants the belt-and-braces run.
3. `group_policy_test` on a HIP build (its `#else` guard arm; the 7 new arms are build-invariant by design).
4. The pre-existing host-env failures (pool_tasks_test timeout, pool_cores_test) are this container's
   NUMA/CPU-pool environment, shown pre-move by the coder and re-confirmed here; a card host should see them
   green or not at all.

## Plan conformance

PLAN-p4-unit-4.md carries no numbered items (one paragraph); its requirements are the rows below. No
PLAN-UPDATE or RCA file is named by the plan.

| # | Requirement (PLAN-p4-unit-4.md) | Status |
|---|---|---|
| 1 | Base: p4-unit-3 | done - `3447e0182f`'s parent is `763461417d`, p4-unit-3's reviewed tip (the report names it) |
| 2 | Read REPORT-p4-unit-3.md and REVIEW-RESULT.md on the p4-unit-3 branch (what moved, nits) and REPORT-p4-split-map.md | done - the report builds on unit-3's open question 2 (the lifetime answer, section 2.2), its section 6 (the N1 carry, re-disclosed) and its review's N4 (the sample/ strike, section 1); the map + its report were read via `git show` (the branch is not in this history - REPORT open question 4) and the scratch/p4/ copies are byte-identical to the branch's, re-verified here |
| 3 | Take the next unit the split map rates lowest-collision against the seven named branches - sample/ or sched/ per the map | done with a disclosed deviation (finding N1) - sched/ (M10) R31's auto-resolution taken; sample/ (M9) is the lower-collision unit but has no device-free slice (spot-verified above), so moving it would break the plan's binding behaviour-identical + launch-order requirement; both are plan-named candidates and the p4-unit-3 review accepted the same choice at its N4 |
| 4 | Move it the same way: a verbatim move commit (explicit state struct for the captured locals), separate from any cleanup | done - `3447e0182f` (4 files, no new files, no CMake change): verbatim clean under mechanical diff + the explicit `GroupsAutoState` state struct; no cleanup commit was needed (the move forced none) and none is mixed in |
| 5 | Behaviour identical (build, ctest, the launch-order check p4-unit-1 used) | done - fresh build rc 0 (325/325, zero warnings) + ctest 129/131 (the pre-existing env pair only) + syntax gate rc 0, all re-run here; the launch-order check: no launch-trace test exists (re-verified 0 matches), the report's three substitute arms hold (above) |
| 6 | REPORT-p4-unit-4.md untracked: regions moved, lines, expected conflicts per active branch | done with a disclosed deviation (finding N2) - committed as `f182240726` per house precedent (unit-1/2/3 reports tracked past the same info/exclude; the line-1783 entry verified via git's own check-ignore resolution); all three content pieces present (REPORT sections 2 and 6) and their claims re-verified |

No required item is absent or put off by the coder; the two deviations are disclosed in the report with precedent
and justification, and both were re-verified above. No test weakened (group_policy_test is additive, +7 checks;
the suite count is unchanged at 131; nothing answered -> refused).

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md is absent from this worktree and from git history;
the move touches no spec rule - the env-ban surface is unchanged, no env read moved, and no flag/protocol/
config/wire surface; the p4-split-map re-review's precedent line).

This file is the only one written; nothing else edited or committed.