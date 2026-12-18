# REVIEW-RESULT.md - p4-unit-6 review

VERDICT: MERGE-WITH-NITS

Read-only review of `git diff 8906fc9a3aa9202252ab6f9074ce5ea28f58517c..HEAD` (2 commits: 34ea2bb086 the move,
11e345250b the report; 5 files +288/-5) against PLAN-p4-unit-6.md and REPORT-p4-unit-6.md, every claim
re-verified first-hand, CPU only (no GPU binary, no engine, no nvidia-smi; the manager-owed GPU list is the
section below - confirmed, not run).

The move is sound: R61's quiet predicate (stage_quiet - the predicate the pump hands slot_yarn /
slot_grow_or_end as their quiet question, main()'s `[&]` lambda) moved verbatim out of generate.cpp into
engines/qfn/src/sched/ as strata::sched's group_policy with the explicit StageQuietState struct its three
captures became. Re-verified here:

- **Verbatim**: the base lambda (8906fc9a3a:engines/qfn/src/program/generate.cpp:19389-19391) re-extracted and
  diffed against the moved body (engines/qfn/src/sched/group_policy.cpp:79-81): identical modulo exactly the
  disclosed rewrites - the three capture reads through `st.` (conc_serving x1, in_prompt_read x1, stage_group
  x2), the explicit `bool` return (the lambda's deduced type), the state-struct first parameter, the re-indent.
  The report's own script is scratch/p4/check_verbatim_sq.py; the base 3 lines are saved in scratch/p4/base_sq_lambda.txt.
- **The state struct** (group_policy.hpp:104-108): three `const&` members in the order conc_serving,
  in_prompt_read, stage_group; the construction (generate.cpp:19393) aggregate-initializes in the same order.
  All three locals are declared above the construction point in the same scope - conc_serving at :19385,
  in_prompt_read at :16696, stage_group at :18893 (grep-verified) - so the references bind the same objects the
  `[&]` capture did and see every later write (the flags' in the admission/solo paths, the table's in the pump)
  live, exactly as the capture did; stage_group is referenced as the vector object, so in-place element writes
  (the pump's) are seen and no reallocation concern exists. The struct is declared before the std::function
  (:19393 before :19394), so it is destroyed after the wrapper - no lifetime hazard; all inside main(), no
  static-init issue. The header stays device- and pool-free (no new include; <cstddef>/<vector> from p4-unit-5).
- **The wrapper** (generate.cpp:19394-19396): `const std::function<bool(size_t)> stage_quiet = [&](size_t k)`
  keeps the original capture mode and name/type; the two consumer lines (:19610/:19611, `slot_yarn(b, need,
  stage_quiet)` / `slot_grow_or_end(b, need, stage_quiet)`) are untouched - grep-verified, the smallest
  collision surface of any unit's move. The qualified call `strata::sched::stage_quiet(stage_quiet_state, k)`
  cannot shadow (the free function is namespace-qualified; the local lambda has a different signature).
- **generate.cpp compiles**: `-fsyntax-only` (the metal_compat stub method, scratch/p4/stub + CUDART_VERSION
  12060) rc 0, zero output, re-run here - the only compile gate for this TU on this host (the strata target is
  GPU-gated, generate.cpp is not in the CPU-only build).
- **Tests re-run here (CPU only, one at a time)**: the report's fresh dir scratch/build-p4u6-new is current
  with HEAD (`ninja: no work to do`); `group_policy_test` alone rc 0 with exactly the three said-lines
  (resolve_groups_auto arms, unchanged); `ctest --test-dir scratch/build-p4u6-new -j4` **129/131** - the 2
  failures the known host-env pair one for one (pool_tasks_test #101 Timeout, pool_cores_test #118), the 4
  GPU-gated skips (#112/#114/#115/#116), matching the report's baseline and post-move runs exactly.
- **The 5 new test arms** (group_policy_test.cpp:241-257) traced against the moved expression - every
  expectation correct: the truth-table arm (group{-1,0,-1}: k=0 quiet, k=1 not - group on it, k=2 quiet), the
  bounds arm (k=3 past the table: not quiet), both flag arms (conc=true -> not quiet; read=true -> not quiet),
  and the live-reference arm (conc/read written after the construction seen through the references without a
  rebuild, and group[1] 0 -> -1 - a real element write - flipping stage 1 to quiet). Additive only: no test
  changed from answered to refused, no weakened assertion, the ctest suite count unchanged at 131; the arms are
  build-invariant (no `#if`, no env read, no pools - traced).
- **Launch-order check** (the plan's, as p4-unit-1 used): no launch-trace test exists in this tree (re-verified,
  0 matches - as p4-unit-1/2/3/4/5 did); the report's three substitute arms hold: (1) the moved body is one
  boolean expression - two flag reads, a size compare, a vector index read, zero cuda names (mechanical), it
  cannot reorder a launch; (2) the 2 consumer lines are untouched (above); (3) no compile flag, kernel source or
  kernel-target input changed - the diff contains no CMake change at all (verified: the 4 files are the hpp, the
  cpp, the test and generate.cpp only), the moved code is in no kernel target by construction. G0's premise
  holds at its strongest; the card-side confirmation is the manager's.
- **Merge simulations re-run here** (`git merge-tree --write-tree HEAD <branch>` at each branch's CURRENT tip -
  all seven tips match the report's exactly: pregrow be862213df, pause-engine 5b194aeeb2, int-p3c de328141d3,
  p5-conv-identity 4403d8b297, kernel-registry cbe2a44b0c, turbo cc29acaaf1, exact-verify 9432360618): the 4
  files this move touched appear in **zero** conflict lists against all 7 tips (generate.cpp auto-merges
  everywhere); the whole-tree conflict sets match the report's section 6 table one for one (the pregrow/pause
  set; int-p3c's extra settings files; p5-conv-identity/p6-turbo/p6-exact-verify's REVIEW-RESULT.md alone;
  kernel-registry's + metal/CMakeLists.txt) - all pre-existing, none this move's. The zero-added-lines claim
  re-verified per branch: `git diff merge-base..branch | grep '^+.*stage_quiet\|StageQuietState'` = 0 on all 7.
- **Behaviour with the feature OFF unchanged**: there is no feature switch - the moved code is the always-on
  path, and the move is behaviour-identical by construction (the wrapper's body is the moved expression over the
  same three locals through the references; the reference-vs-capture equivalence above). No locks, no threads,
  no stdout writes in the moved code (the expression reads nothing but the three locals); no nested-lock surface.
- **Generated files / secrets / paths**: serve/qfn_engine.py + engines/qfn/serve/server.py 0-line diffs
  (re-verified, `git diff` over them is empty - tools/saguaro/extract_qfn_engine.py not owed); no generated file
  in the diff; no out-of-repo paths and no secrets in the code diff (the 4 files read in full); the source-text
  pins grep re-run here: no file in serve/ tools/ tests/ engines/qfn/tests/ runtime/ names the moved names (rc 1;
  the `pin.stage_quiet` field is strata::program::vlen_pause::In's - vlen_pause.hpp, computed inline from
  stage_group at generate.cpp:19516, untouched - a different thing, as the report says).
- **sample/ strike re-verified**: the device-line counts over the four regions' current ranges (the report's
  grep pattern) are exact - R34 (9700-10370): 38, R48 (15760-16131): 23, R60 (18732-19340): 13, R88
  (7634-7699): 8 - every region device-coupled, sample/ has no movable slice, so the plan's binding
  behaviour-identical + launch-order requirements could not be met there.
- **Commit hygiene**: 2 commits, named-path adds only (34ea2bb086 adds exactly the 4 changed files,
  11e345250b exactly REPORT-p4-unit-6.md), no attribution lines (trailers grep: 0 hits), no git add -A
  footprint, no stash.

## Plan conformance

The PLAN names no numbered items and no PLAN-UPDATE / RCA; its requirements, each as a row:

| # | plan requirement | status |
|---|---|---|
| 1 | Read REPORT-p4-unit-5.md + REVIEW-RESULT.md on the p4-unit-5 branch and REPORT-p4-split-map.md first | done (11e345250b - the report's header cites all three; the map + report read via `git show saguaro/q1-p4-split-map`, copies in scratch/p4/) |
| 2 | Take the next unit the split map rates lowest-collision - sample/ (M9) or sched/ (M10) per the map | done with a disclosed deviation (report 7.2): sample/ (M9) is lower-collision but has no device-free movable slice (counts re-verified here, exact: 38/23/13/8 - every region fails the plan's binding launch-order/behaviour-identical requirements); sched/ (M10) R61's stage_quiet taken - the same choice p4-unit-3's review accepted (its N4), p4-unit-4's confirmed (its N1) and p4-unit-5's open question 2 carried |
| 3 | Move it the same way: a verbatim move commit with an explicit state struct for the captured locals, separate from any cleanup | done (34ea2bb086 - StageQuietState struct, the three `[&]` captures as const refs; the body re-diffed verbatim here against 8906fc9a3a: clean modulo the disclosed rewrites; the move commit touches the definition site only, no cleanup mixed in) |
| 4 | Behaviour identical: build, ctest | done, re-run here (fresh dir current with HEAD; group_policy_test rc 0; ctest 129/131 - the known env pair one for one with the baseline, 4 GPU-gated skips; generate.cpp syntax check rc 0) |
| 5 | The launch-order check p4-unit-1 used | done as far as the tree allows (no launch-trace test exists - re-verified, 0 matches; the report's three substitute arms hold, above) |
| 6 | REPORT-p4-unit-6.md: regions moved, lines, expected conflicts per active branch | done (11e345250b - sections 1-2 regions/lines, section 6 per-branch conflicts; all re-verified here: tips match, conflict sets match one for one, zero added lines mentioning the moved names on all 7 branches) |

Deviations, both disclosed and neither a missing item: the report's tracking status (the plan's "untracked" note
vs the run instruction's "write and commit it" - committed per the instruction, force-added past the shared
info/exclude, the house way; p4-unit-5's review N2 accepted the same) and the unit choice (row 2 above). No test
weakened (additive +5 checks, suite count unchanged at 131, nothing answered -> refused). No FIX-FIRST trigger.

## Findings (nits, none blocking)

- **N1** (nit, next-cleanup): the header block comment in engines/qfn/include/strata/sched/group_policy.hpp:5
  says "stage_quiet_of, joined it" - the function is `stage_quiet` (group_policy.hpp:111, group_policy.cpp:79),
  no `stage_quiet_of` exists anywhere in the tree (grep). Comment naming mismatch only; the test's and cpp's
  comments name it correctly.
- **N2** (disclosed, report 7.1): the report committed against the plan's "untracked" note - the house way
  (REPORT-p4-unit-1/2/3/4/5.md precedents; p4-unit-5's review N2 accepted the same), all three content pieces
  present and re-verified (row 6).
- **N3** (disclosed, report 7.2): the unit choice sched/ (M10) over sample/ (M9) the map rates
  lowest-collision - sample/ has no movable slice at all (re-verified here, the counts exact), so M9 could not
  satisfy the plan's binding requirements; precedent unit-3 N4 / unit-4 N1 / unit-5 open question 2.
- **N4** (disclosed, report 7.8): the three sched files' pre-existing missing EOF newlines preserved as-is
  (verified: hpp/cpp/test all end without a trailing newline - the "\ No newline" markers in the diff); the
  edits were inserted before the closing namespace line / final brace. p4-unit-4's review N4 pattern,
  next-cleanup.
- **N5** (disclosed, report 7.9): p5-conv-identity's tip moved again during the unit (0b62a8ef71 ->
  4403d8b297, FIX-REPORT.md only - docs/driver-side); re-simulated here at the new tip: REVIEW-RESULT.md alone
  conflicts (structural - every unit's review overwrites the shared file), generate.cpp auto-merges; the
  branch's N1 Turbo-carry (the unqualified `Turbo tb;` / `turbo_key(tb, key, val);`) stands for whoever merges
  that branch.

## GPU work owed to the manager (listed, none run here - no GPU, no engine, no nvidia-smi)

1. The `strata` target's real builds with the moved file: CUDA (nvcc), HIP (hipcc), Metal (macOS - none on this
   host; the file list is UNCHANGED this move - no new file, group_policy.cpp is on the Metal host list from
   p4-unit-3), the gfx906-HIP-compat arm, Windows clang-cl (stage_quiet is plain C++20, no intrinsics; the new
   test arms are build-invariant).
2. G0 on the CUDA/HIP arms (G1 not owed - no numerics, no kernel change, no behaviour path changed: the moved
   code is the always-on path).
3. group_policy_test on a HIP build (the 5 new arms build-invariant; only the pre-existing #else guard arm's
   one check is build-dependent, unchanged from p4-unit-3/4/5).
4. The host-env pair's card-side status (pool_tasks_test Timeout + pool_cores_test - this host's known pair,
   one for one across p4-unit-3/4/5/6's baselines and post-moves).

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md is absent from this worktree and the entire git
history - `git log --all` finds no commit touching it; the move touches no spec rule - no env read moved, no
GPU, no numerics, no public API change, the env-ban surface unchanged; tools/review_lint.py present, run on
this file: OK).

REVIEW-RESULT.md the only file written and committed (named-path add - the file is tracked from the p4-unit-5
review commit; never git add -A); no code edited; no GPU, no engine, no nvidia-smi; no path outside the
worktree; relative paths only; no cd, no git stash, no pkill -f/pgrep -f; the plan's named checks run one at a
time, outputs under scratch/ (the report's own scratch/p4/ and scratch/build-p4u6-* dirs re-used, nothing new
written outside scratch/); no sub-agents; no questions asked; no Co-Authored-By / Claude-Session / Assisted-by lines.