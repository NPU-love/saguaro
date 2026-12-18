VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT - p4-unit-5

Reviewed `git diff e21c0c1adbab6fb262542ad549431e0f953f0c09..HEAD` (2 commits: `4185c9968f` the move,
`86b7c80da9` the report; 6 files, +301/-12 - the 5 code files +78/-12 and REPORT-p4-unit-5.md) against
PLAN-p4-unit-5.md and REPORT-p4-unit-5.md. CPU only - no GPU binary, engine or nvidia-smi run; the
manager-owed GPU list is confirmed below, not run.

The move is sound. `prompt_pool_of` (the map's R38 first anchor - the layer split's prompt-path pool choice,
main()'s `[&]` lambda) left main() verbatim modulo exactly the disclosed capture-read rewrites (re-diffed here
mechanically with the report's own script: clean; the base line re-extracted from e21c0c1adb:11777 and compared
by hand: identical text), the `PromptPoolState` struct is built at the lambda's exact position so every scope that
saw the lambda sees the struct (the 6 call sites are the same statements in the same positions with the same
conditions - only the callee's qualification changed; the base had exactly those 6 call sites, verified),
behaviour is unchanged on every path (there is no feature switch - the moved code is the always-on path), and the
5 new test arms really exercise the moved code (the fallback arm and the live-reference arm both traced against
the moved body; the ExpertPool cores constructor's "one unpinned worker each" claim verified against pool.cpp's
code). No correctness bug found. The five findings: one report-accuracy correction (N1 - the conflict table
understates pre-existing conflicts on three branches; the move's own merge-safety conclusion holds, re-verified
here), and four disclosed items or observations on branch state. None blocks the merge.

## Findings (by severity)

**N1 - REPORT section 6's conflict table is wrong on 3 of the 7 rows: engines/qfn/CMakeLists.txt (one of the 5
files this move touched) conflicts against p3-mem-thread-pregrow, p3-pause-engine and int-p3c, and the
whole-tree conflict lists for those rows are incomplete (report-accuracy correction, not a move defect -
re-simulated here, all pre-existing, none touching this move's hunks).** REPORT section 6 claims "all 5 files
this move touched merge CLEAN against all 7 tips - zero conflict blocks in any of them" and lists REVIEW-RESULT.md
alone as the whole-tree conflict for those three rows. Re-simulated here at the branches' current tips (which
match the report's exactly - be862213df / 5b194aeeb2 / de328141d3; git 2.47.3, `git merge-tree --write-tree`,
same merge-base 8136ddd990 as at e21c0c1adb): the pregrow and pause-engine rows conflict on CMakeLists.txt
(top), engines/qfn/CMakeLists.txt, serve/server.py, tools/test_gen_tuning_table.py and REVIEW-RESULT.md; the
int-p3c row additionally on config/settings.toml, tools/settings_schema.py and tools/test_settings_schema.py -
so engines/qfn/CMakeLists.txt is NOT clean against those three branches. Two mitigating facts, both verified
first-hand here: (a) every one of those conflicts is pre-existing - the identical conflict set appears at
e21c0c1adb (the p4-unit-4 tip) WITHOUT this move, so this move neither adds nor resolves any conflict; (b) the
conflict hunks miss this move's lines - in the merged engines/qfn/CMakeLists.txt the conflict blocks sit at
~1032/~1307 (pregrow; the strata_engine source list and the strata target's link line) and ~1050/~1326 (int-p3c),
while this move's test-seat change lands at ~2223-2227 and merges cleanly (the int-p3c merged tree carries
`target_link_libraries(group_policy_test PRIVATE strata_kernels_cpu)` at 2227 with 0 markers; its merged
generate.cpp is 32,278 lines, 0 markers, the 6 qualified call sites present, the old lambda gone - the report's
own sanity numbers re-verified). The other four rows re-simulated clean-match: p6-kernel-registry (REVIEW-RESULT.md
+ engines/qfn/metal/CMakeLists.txt, both pre-existing as the report says), p5-conv-identity, p6-turbo,
p6-exact-verify (REVIEW-RESULT.md alone each). The move's merge-safety conclusion therefore holds; the section 6
table must be read as superseded by this correction, and the manager should expect the listed pre-existing
conflicts when merging pregrow / pause-engine / int-p3c (they exist with or without this unit). Zero added lines
mentioning prompt_pool_of / PromptPoolState / prompt_pool_state across all 7 branches' diffs - re-verified, 0 for
each.

**N2 - the report is committed, the plan said "untracked" (nit, house precedent, disclosed).** Commit
`86b7c80da9` adds REPORT-p4-unit-5.md (223 lines, the only file in it). The plan's note said untracked; the
report discloses the deviation (REPORT section 7 item 1) with the house precedent: REPORT-p4-unit-1/2/3/4.md are
all tracked, force-added past the shared info/exclude (unit-4's review accepted the same at its N2). All three
required content pieces are present (regions moved + lines: sections 1-2; expected conflicts per branch: section
6 - see N1 for the correction). The tracking status is the only deviation; nothing required is absent.

**N3 - unit choice: sched/ (M10) taken, not sample/ (M9), the map's lower-collision unit (disclosed deviation,
reviewed and accepted).** PLAN-p4-unit-5.md:4-7 scopes "sample/ or sched/ per the map" and names "the next unit
the split map rates lowest-collision". The report (section 1) took sched/ because sample/ has no movable slice.
Re-verified here first-hand at the base file (scratch/review/base_generate.cpp, from e21c0c1adb): the device-line
counts over each region's range are exactly the report's (R34 9700-10370: 38, R48 15760-16131: 23, R60
18732-19340: 13, R88 7634-7699: 8 - every region device-coupled, failing the plan's own binding "behaviour
identical (build, ctest, the launch-order check p4-unit-1 used)"), and the anchors sit where the report says at
the post-move coordinates (vram_line 15895, mtp_on 15939, stage_verifier 18732, routed_cudaMalloc 7639,
graphs_stale 9720, run_head 9772 - each confirmed by grep in the HEAD file; the four below the move point carry
the move's net +4 lines, the three above carry none, exactly as the report's map-offset arithmetic says). The
map's rows cited check out against the scratch copy (R38 :200 - prompt_pool_of 11922 / init_prompt_paths 11923 /
own_fits 11963; M9 :328; M10 :329). Both candidates are plan-named; the report's choice is the only one
satisfying all of the plan's binding requirements, exactly the choice p4-unit-3's review accepted (its N4) and
p4-unit-4's review confirmed (its N1).

**N4 - the three sched files' missing EOF newlines preserved as-is (nit, pre-existing, next cleanup).**
group_policy.hpp / group_policy.cpp / group_policy_test.cpp all end without a trailing newline - pre-existing
from p4-unit-3's commits (the no-newline markers sit on unchanged context in this diff, verified), and adding one
would be an out-of-scope change. Disclosed (REPORT section 7 item 6); the p4-unit-4 review's N4 is the house
flag. A next-cleanup item.

**N5 - p5-conv-identity's tip moved again during the unit (observation, confirmed at the new tip, not a defect).**
The report (section 6/7 item 7) measured the branch at 3b3f7a5ef8 after it moved from 80e7e48b9a (docs only).
Re-simulated here at 3b3f7a5ef8 (the current tip): REVIEW-RESULT.md is the only conflict - the row holds at the
new tip - and the branch's N1 Turbo-carry stands as disclosed. Noted for the manager so the next unit's per-branch
table is measured at fresh tips (the p4-unit-4 review's N3 pattern, now twice).

## Verification (everything re-run first-hand, CPU only, one at a time)

- Verbatim: `python3 scratch/p4/check_verbatim_ppo.py` re-run rc 0 "clean"; the base lambda re-extracted from
  e21c0c1adb:11777 and compared by hand against the moved body (group_policy.cpp:72-74): identical modulo the
  4 disclosed rewrites (signature + 3 capture reads + re-indent).
- Call sites: the base file has exactly 6 call sites (11791/11800/18846/18847/20767/20768) + the lambda
  definition + one comment mention; the HEAD file has exactly the 6 qualified calls (11795/11804/18850/18851/
  20771/20772), same statements, same conditions, same positions (diff read hunk by hunk); nothing else in
  generate.cpp changed (+11/-7: the 4-line pointer comment + the struct construction at 11781 + the 6 call
  lines).
- Struct binding/lifetime: `const strata::sched::PromptPoolState prompt_pool_state{prompt_pool, pool}` built at
  the lambda's exact position (11781); aggregate-init order matches the struct's declaration order
  (group_policy.hpp:83-85: prompt_pool then pool); `prompt_pool` declared one line above (11776) and its later
  push_backs are seen through the reference as the capture saw them; `pool` is main()'s 8309 declaration - an awk
  scan of 8290-11790 finds no other `ExpertPool pool` declaration (no shadow); the struct's scope is the lambda's
  former scope (all 6 call sites were inside it at the base, including the two `[&]` lambdas at 18850/20771).
- Types: the forward declaration `namespace strata::kernels::cpu { class ExpertPool; }` (group_policy.hpp:25)
  matches pool.hpp:183's `class ExpertPool` (class, not struct - no MSVC C4099 class/struct mismatch) and is
  prefill.hpp:30's exact shape; the explicit return type `strata::kernels::cpu::ExpertPool*` equals the lambda's
  deduced type; the struct's `const std::vector<...>&` binds main()'s non-const vector legally; `.cpp` needs no
  new include (address-of and operator[] over an incomplete type - verified by the build).
- CMake: strata_kernels_cpu is defined at CMakeLists.txt:2368 (below the test seat at :2154) - the forward target
  name resolves at generate time; `cmake --build scratch/build-p4u5-new` re-run: "ninja: no work to do" (the
  fresh build dir is current with HEAD); the only CMake change in the diff is the one PRIVATE link line on the
  test executable (engine library, kernel targets, file lists, flags all untouched).
- Tests re-run (the plan-named checks, one at a time): `group_policy_test` alone rc 0 "OK" with exactly the
  three stderr said-lines the report describes and nothing from the new arms; `ctest -j4` on the fresh dir
  **129/131** - the 2 failures the report's known host-env pair one for one (pool_tasks_test #101 Timeout
  180.15 s, pool_cores_test #118), the 4 GPU-gated skips #112/#114/#115/#116; the neighbours
  `ctest -R 'group_policy_test|batch_groups_test|registry_test|draft_glue_test'` 4/4 (#50-52, #85).
- generate.cpp syntax check re-run (the metal_compat stub + CUDART_VERSION 12060 - p4-unit-1/2/3/4's method,
  scratch/p4/stub): rc 0, zero output - the only compile gate for this TU on this host (the strata target is
  GPU-gated).
- Test quality: the 5 new checks traced against the moved body - every expectation correct (empty list: any index
  answers the engine's pool; the live-reference arm: before the push the engine answers, one push and stage 0
  answers while stage 1 falls back, two pushes and stage 1 answers while stage 2 == size falls back - the exact
  semantics of the moved ternary); check count verified (30 `check(` occurrences - 1 definition = 29 in source,
  the #else HIP arm's 1 excluded on this non-HIP build = 28 compiled - the report's counts exact; +5 over
  unit-4's 24); the arms' env state clean (SAGUARO_POOL_SPIN_US set before the pools construct - the knob is read
  at construction, pool.cpp:929 - and unset after; the two batch names untouched); the ExpertPool cores
  constructor's behaviour verified against pool.cpp:926-935/954-967 (empty cores -> n_ = max(1, 0) = 1 worker,
  pin requested but core -1 -> unpinned - "one unpinned worker each" exact; destructors join). No test weakened:
  additive +5 checks, the ctest suite's count unchanged at 131, nothing answered -> refused.
- Launch-order check: no launch-trace test exists in this tree (re-verified: grep over tests/, engines/qfn/tests/,
  serve/, tools/ -> 0 matches, rc 1 - as p4-unit-1/2/3/4 re-verified). The report's three substitute arms hold:
  the moved body is one ternary (a size_t compare, a vector index, an address-of) with zero cuda names; the 6
  reference lines are the same statements with the same conditions; no compile flag, kernel source or
  kernel-target input changed (the only CMake change is the test's PRIVATE link of an existing library - G0's
  premise holds; the card-side confirmation is the manager's).
- Pins: no source text in serve/, tools/, tests/, engines/qfn/tests/, runtime/ names prompt_pool_of /
  PromptPoolState / prompt_pool_state (grep rc 1 - re-verified). tools/test_repeatable_switches.py's surface:
  the test's new `env_put("SAGUARO_POOL_SPIN_US", "0")` adds no new switch name (already read under
  engines/qfn/src by pool.cpp:755/929 - verified; already classified NEUTRAL in the tool). No env read moved with
  the code (prompt_pool_of reads none), so the env-ban surface is unchanged.
- Generated files: serve/qfn_engine.py and engines/qfn/serve/server.py 0-line diffs (neither is in the diff's
  6 files); no generated file in the diff; tools/saguaro/extract_qfn_engine.py not owed.
- Paths/secrets: no out-of-repo paths and no secrets in the code diff (all 5 files read in full).
- Commit hygiene: 2 commits; `4185c9968f` adds exactly the 5 changed code files, `86b7c80da9` adds exactly
  REPORT-p4-unit-5.md; no git add -A footprint; no Co-Authored-By / Claude-Session / Assisted-by lines (grep over
  both commits' bodies: 0); no stash.
- Branch state: all 7 branch tips match the report's section 6 exactly; merge simulations re-run for all 7 (the
  corrections are N1).

## GPU work owed to the manager (confirmed listed in REPORT section 5, none run here)

1. The `strata` target's real builds with the moved file: CUDA (nvcc), HIP (hipcc), Metal (macOS - the file list
   is UNCHANGED this move, group_policy.cpp already on the Metal host list from p4-unit-3), the gfx906-HIP-compat
   arm, Windows clang-cl (prompt_pool_of is plain C++20, no intrinsics; the new test arms use the file's
   existing `_WIN32`-guarded `_putenv_s`/`setenv` pair and the ExpertPool cores constructor, which the Windows CI
   already builds for pool_tasks_test/pool_cores_test).
2. G0 on the CUDA/HIP arms (G1 not owed - no numerics, no kernel change).
3. group_policy_test on a HIP build: the 5 new arms are build-invariant (no `#if`, no env read in the moved code;
   the ExpertPool cores constructor is the same library code on every build) - only the pre-existing #else guard
   arm's one check is build-dependent, unchanged from p4-unit-3/4.
4. The host-env pair's card-side status (pool_tasks_test Timeout + pool_cores_test - this host's known pair, one
   for one across p4-unit-3/4/5's baselines and post-moves, re-confirmed here).

## Plan conformance

PLAN-p4-unit-5.md's numbered requirements (the plan names no PLAN-UPDATE / RCA, so none is binding beyond it):

| # | PLAN item | status |
|---|---|---|
| 1 | Read REPORT-p4-unit-4.md + REVIEW-RESULT.md on the p4-unit-4 branch, and REPORT-p4-split-map.md | done - REVIEW-RESULT.md at e21c0c1adb is the unit-4 review (verified: its VERDICT line); REPORT-p4-unit-4.md present in the worktree; the split-map report read via git show (the branch is not in this history - disclosed, REPORT section 7 item 5; scratch copies match the map's rows cited) |
| 2 | Take the next unit the split map rates lowest-collision against the active branches - sample/ or sched/ per the map | done - with the disclosed deviation N3: sched/ (M10) taken, sample/ (M9) struck (no device-free movable slice - re-verified first-hand here, counts and anchors exact; both candidates are plan-named; the unit-3/unit-4 review precedent). Not a skip: a unit WAS moved this unit |
| 3 | Move it the same way: a verbatim move commit (explicit state struct for the captured locals), separate from any cleanup | done - commit 4185c9968f: the PromptPoolState struct for the lambda's two captures, the body verbatim (re-diffed clean here), no cleanup mixed in (the only non-move text is the pointer comment + the disclosed call-site qualifications) |
| 4 | Behaviour identical (build, ctest, the launch-order check p4-unit-1 used) | done - build re-run (fresh dir current with HEAD, "no work to do"), ctest re-run 129/131 the same set one for one, generate.cpp syntax check rc 0; the launch-order check does not exist in this tree (re-verified, 0 matches - as four prior units found) and the report's three substitute arms hold (section above) |
| 5 | REPORT-p4-unit-5.md: regions moved, lines, expected conflicts per active branch | done - all three pieces present; the conflict table's "clean" claims are corrected by N1 (the conflicts are pre-existing and miss the move's hunks; the move's merge-safety conclusion holds, re-simulated here at all 7 tips); the plan's "untracked" note vs the committed status is the disclosed deviation N2 (house way) |

No required item is absent; the two deviations (rows 2 and 5) are both disclosed by the report with justification
and house precedent, and both were re-verified first-hand here. No test changed from answered to refused/fails;
no assertion weakened (additive +5 checks, suite count unchanged at 131).

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md is absent from this worktree and from the entire git
history - verified with git log --all; the move touches no spec rule: no env read moved, no GPU, no numerics, no
public API change; tools/review_lint.py present, run on this file: OK).

## This review's own run

REVIEW-RESULT.md the only file written and committed (named-path add - the file is tracked from the p4-unit-3
review commit; never git add -A); no code edited; no GPU, no engine, no nvidia-smi; no path outside the worktree
(git's own check-ignore/common-dir resolution excepted); relative paths only; no cd, no git stash, no pkill -f /
pgrep -f; the plan's named checks run one at a time, outputs under scratch/review/ and scratch/review-mt-kr.txt
(both under scratch/, untracked); no sub-agents; no questions asked; no Co-Authored-By / Claude-Session /
Assisted-by lines.