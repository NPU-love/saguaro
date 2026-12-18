# REVIEW-RESULT.md - p4-unit-7 review

VERDICT: MERGE-WITH-NITS

Read-only review of `git diff d26ba0f25ea08ee8bdb973cb3a7ddd2e7e131d77..HEAD` (3 commits: 88d2af8fc6 the move,
2a571e3a3e the cleanup, 911c500fad the report; code 4 files +91/-15, plus the report) against
PLAN-p4-unit-7.md and REPORT-p4-unit-7.md, every load-bearing claim re-verified first-hand, CPU only (no GPU
binary, no engine, no nvidia-smi; the manager-owed GPU list is the section below - confirmed, not run).

The move is sound: R63's decode_turn (the serve loop's turn driver - one pump pass, then the drain loop while a
pipe is in flight, skipped when grouped - main()'s `[&]` lambda) moved verbatim out of generate.cpp into
engines/qfn/src/sched/ as strata::sched's group_policy with the explicit DecodeTurnState struct its three
captures became. Re-verified here:

- **Verbatim**: the base lambda (d26ba0f25e:engines/qfn/src/program/generate.cpp:19759-19765) re-extracted
  (the saved region scratch/p4/base_decode_turn_region.txt matches `git show d26ba0f25e`'s lines first-hand) and
  diffed against the moved body (engines/qfn/src/sched/group_policy.cpp:85-90): identical modulo exactly the
  disclosed rewrites - the four capture reads through `st.` (pump x2, grouped x1, pipe_inflight x1), the explicit
  `bool` return (the lambda's deduced type), the state-struct first parameter, the re-indent. The report's own
  script re-run here (scratch/p4/verbatim_check.py): VERBATIM OK rc 0; my own read of both regions agrees.
- **The state struct** (group_policy.hpp:124-129): three members in declaration order grouped, pump,
  pipe_inflight; the construction (generate.cpp:19762) aggregate-initializes in the same order. `const bool&
  grouped` binds main()'s `const bool grouped` (generate.cpp:7216 - const, declared once, never written after, so
  the reference sees exactly what the capture saw; grep over all `grouped` uses: every other line is a read or an
  unrelated name). The two std::function members hold copies of the pump (19422) / pipe_inflight (18921) closures
  - neither `auto` lambda is declared twice and there is no assignment to either name anywhere in generate.cpp
  (grep-verified: `pump =`/`pipe_inflight =` 0 hits), so the copies call the same code the capture called, one
  indirection later - behaviour identical by construction; the by-value std::function indirection is the series'
  first and is disclosed (report 7.4). Lifetime: the struct is const, built at the lambda's exact position
  (19758-19762, where the base had the 8-line lambda), all three locals declared above it in main()'s scope, the
  single consumer (24523) inside the serve loop nested in that scope - the struct outlives every call; the
  closures capture main()'s locals by reference and are called only within main()'s lifetime, exactly as the
  capture's calls were; no static-init issue (all inside main()). The header stays device-free (the new include is
  `<functional>`; nothing in it reads a device, a kernel or a clock).
- **The call site** (generate.cpp:24523, +1/-1): `if (!decode_turn())` -> `if (!strata::sched::decode_turn(decode_turn_state))`
  - the same statement, same position in the serve loop (park_tick/turn_tick/kv_verify_tick above it), same
  condition. decode_turn had exactly one caller pre-move (the base's two mentions: the definition 19760 + the
  call 24526 - grep-verified) and post-move only the 4 moved files mention the moved names tree-wide
  (`grep -rln` over engines/ serve/ tools/ tests/ runtime/ config/ docs/: exactly the hpp, cpp, test,
  generate.cpp), so no wrapper was needed - unlike unit-6's stage_quiet (disclosed, report 7.5). The qualified
  call cannot shadow (the free function is namespace-qualified; the lambda is gone).
- **generate.cpp compiles**: `-fsyntax-only` (the metal_compat stub method, scratch/p4/stub + CUDART_VERSION
  12060, full include set) rc 0, zero output, re-run here - the only compile gate for this TU on this host (the
  strata target is GPU-gated; the moved file itself is compiled CPU-only through strata_sched + group_policy_test,
  both of which built and ran here).
- **Tests re-run here (CPU only, one at a time)**: the report's fresh dir scratch/build-p4u7-post is current with
  HEAD (`ninja -n`: no work to do); `group_policy_test` alone rc 0 with exactly the three said-lines (the
  resolve_groups_auto arms' stderr, unchanged); `ctest --test-dir scratch/build-p4u7-post -j4` 128/131 - the two
  known host-env failures one for one (pool_tasks_test #101 Timeout, pool_cores_test #118 - the latter re-run
  standalone here, still fails: the known pair), the 4 GPU-gated skips (#112/#114/#115/#116), plus one extra
  failure, platform_numa_test #55, which **passes standalone** (re-run here, rc 0, "numa_test: ok") - a load
  flake under -j4 on this shared host, in no file the diff touches; the report's own three ctest logs (base/post/
  final) all show #55 Passed and the same 2-failure set, and the suite count is 131 in all of them. The 5 new
  test arms (group_policy_test.cpp:262-305, 3 scopes) traced against the moved body - every expectation correct:
  the no-pipe arm (pump1 + the drain loop's first inflight read, done), the grouped arm (the flag's write AFTER
  the construction seen through the reference - exactly the capture semantics - drain skipped, calls == {pump1}),
  the drain-loop arm (the exact sequence pump1, inflight, pump0, inflight with a pipe in flight once), and both
  failure arms (pump(true) failing ends the turn before the drain loop; pump(false) failing inside it ends it
  there). They call `decode_turn(st)` directly with fake callables - the moved function itself is exercised.
  Additive only: no test changed from answered to refused, no weakened assertion, the ctest suite count unchanged
  at 131; the new arms are build-invariant (no `#if`, no env read/write - grep over the new region: 0 hits, no
  pools; the file's env helpers are the pre-existing arms').
- **Launch-order check** (the plan's, as p4-unit-1 used): no launch-trace test exists in this tree (re-verified
  here: `grep -rl 'launch.trace|launch.order|kernel.order' tests/ engines/qfn/tests/ serve/ tools/` rc 1, 0
  matches - as p4-unit-1..6 found); the report's three substitute arms hold: (1) the moved body is three
  statements through the state struct - two `st.pump(...)`, one `st.pipe_inflight()`, one `st.grouped` read, zero
  cuda names (mechanical) - it cannot reorder a launch, and the callees (pump's body, which does the device work)
  are untouched at the same position with the same call graph (the same closures, injected); (2) the single
  consumer line is the same statement in the same position with the same condition; (3) no compile flag, kernel
  source or kernel-target input changed - the diff contains no CMake change at all (verified: the 4 code files
  are the hpp, the cpp, the test and generate.cpp; group_policy.cpp is already on the strata_sched target,
  engines/qfn/CMakeLists.txt:2085, and the test seat :2152-2158 from p4-unit-3), the moved code is in no kernel
  target by construction. G0's premise holds; the card-side confirmation is the manager's.
- **Merge simulations re-run here** (`git merge-tree --write-tree` at each active branch's CURRENT tip, plus a
  pre-move control at d26ba0f25e, conflict sets diffed - scratch/review_merge_sims.sh + scratch/review-p4u7/):
  **all 4 files this move touched merge CLEAN against all 6 tips** (zero conflict blocks in any of them); every
  branch's whole-tree conflict set is byte-identical to its control's - engine-refusals/delete-solo/layer-pause/
  rocm-pressure the 8-file settings/CMake/server/tools set, int-14d/p5-conv REVIEW-RESULT.md alone (the
  structural shared-file conflict), all pre-existing, matching the report's section 6 one for one. The zero-added-
  lines claim re-verified per branch (`git diff merge-base..branch | grep '^+.*decode_turn|^+.*DecodeTurnState'`:
  0 on all 6). **Two tips moved again since the report** (engine-refusals b394d0cb3c -> f164bd12f9, int-14d
  9c3dbe3a49 -> dc22ce06f7 - the review-N5 pattern the report itself discloses for four tips): the new commits
  touch only FIX-REPORT.md / REVIEW-RESULT.md / tools/test_delete_engine_refusals.py (engine-refusals) and
  REVIEW-RESULT.md (int-14d) - generate.cpp and sched/ untouched on both, so the collision conclusions stand;
  the merged generate.cpp at engine-refusals' new tip sanity-checked first-hand: 32,278 lines (the report's
  figure), 0 conflict markers, the struct + the qualified call present, the old lambda gone.
- **Behaviour with the feature OFF unchanged**: there is no feature switch - the moved code is the always-on
  path, and the move is behaviour-identical by construction (the moved body over the same three locals through
  the struct; the reference-vs-capture equivalence for `grouped` and the never-reassigned-closure equivalence for
  the two callables above). No locks, no threads, no stdout writes in the moved code (three statements reading
  nothing but the struct); no nested-lock surface.
- **Generated files / secrets / paths**: serve/qfn_engine.py + engines/qfn/serve/server.py + engines/qfn/serve/
  0-line diffs (re-verified, `git diff --stat` over them is empty - tools/saguaro/extract_qfn_engine.py not
  owed); no generated file in the diff; no out-of-repo paths and no secrets in the code diff (all 4 code files
  read in full); the source-text pins grep re-run here: no file in serve/ tools/ tests/ runtime/
  engines/qfn/tests/ names the moved names (rc 1).
- **sample/ strike re-verified**: the device-line counts over the four regions' current ranges (the report's grep
  pattern `cuda|CUDA|Cuda|\.dev\b|device|Device`) are exact - R34 (9700-10370): 38, R48 (15760-16131): 23, R60
  (18732-19340): 13, R88 (7634-7699): 8 - every region device-coupled, sample/ has no movable slice, so the
  plan's binding behaviour-identical + launch-order requirements could not be met there.
- **Line counts / commit hygiene**: generate.cpp 31,274 -> 31,271 (wc -l, exact); the hpp 113 -> 134, the cpp 83
  -> 93, the test 260 -> 308 (the report's figures; the files lack EOF newlines, so wc -l reads one lower -
  consistent); the move commit's numstat +24/-3, +6/-9, +10/-0, +51/-3 = +91/-15 over 4 files, exactly as the
  report says; 3 commits with named-path adds only (the move the 4 files, the cleanup the hpp, the report
  REPORT-p4-unit-7.md), no attribution trailers (grep: 0 hits), no git add -A footprint, no stash. The cleanup
  commit is one word in the hpp header comment (stage_quiet_of -> stage_quiet - the p4-unit-6 review's N1,
  correctly kept out of the move commit by the plan's "separate from any cleanup" rule); the move commit 88d2af8fc6
  is pure (its hpp diff carries no part of that fix - verified per-commit).
- **EOF newlines**: the three sched files still end without a trailing newline (verified: last bytes 'd' and
  '}') - the pre-existing state preserved, as disclosed (report 7.9; unit-6's review N4, next-cleanup).

## Plan conformance

The PLAN names no numbered items and no PLAN-UPDATE / RCA; its requirements, each as a row:

| # | plan requirement | status |
|---|---|---|
| 1 | Base: p4-unit-6 | done (88d2af8fc6's parent is d26ba0f25e - the base; verified) |
| 2 | Read REPORT-p4-unit-6.md + REVIEW-RESULT.md on the p4-unit-6 branch and REPORT-p4-split-map.md first | done (the report's header cites all three; the map + report read via `git show saguaro/q1-p4-split-map`, copies in scratch/ - scratch/P4-SPLIT-MAP.md, scratch/REPORT-p4-split-map.md, both present) |
| 3 | Take the next unit the split map rates lowest-collision - sample/ (M9) or sched/ (M10) per the map | done with a disclosed deviation (report 7.2): sample/ (M9) is the lower-collision unit but has no device-free movable slice (counts re-verified here, exact: 38/23/13/8 - every region fails the plan's binding launch-order/behaviour-identical requirements); sched/ (M10) R63's decode_turn taken - within the plan's own "sample/ or sched/ per the map" wording, the same choice p4-unit-3/4/5/6's reports made and unit-6's review accepted (its N3) |
| 4 | Move it the same way: a verbatim move commit with an explicit state struct for the captured locals, separate from any cleanup | done (88d2af8fc6 - DecodeTurnState struct, the three `[&]` captures: the const flag by reference as the capture had it, the two closures as std::function members by value, disclosed 7.4; the body re-diffed verbatim here against the base extract: clean modulo the disclosed rewrites; the move commit is pure - the one-word comment fix sits in the separate cleanup commit 2a571e3a3e) |
| 5 | Behaviour identical: build, ctest | done, re-run here (the fresh dir current with HEAD per `ninja -n`; group_policy_test rc 0 with exactly the three said-lines; ctest -j4 with the known env pair one for one + the 4 GPU-gated skips - my run's extra #55 failure is a load flake that passes standalone and touches no diff file; generate.cpp -fsyntax-only rc 0 zero output; zero warnings in the report's build logs, re-grepped: 0) |
| 6 | The launch-order check p4-unit-1 used | done as far as the tree allows (no launch-trace test exists - re-verified, 0 matches; the report's three substitute arms hold, above) |
| 7 | REPORT: regions moved, lines, expected conflicts per active branch | done (911c500fad - sections 1-2 regions/lines, section 6 per-branch conflicts; all re-verified here: the line counts exact, the conflict sets match one for one at the current tips, zero added lines mentioning the moved names on all 6 branches, the merged-output sanity checks hold) |

Deviations, both disclosed and neither a missing item: the unit choice (row 3 above) and the report's tracking
status (the plan's "untracked" note vs the run instruction's "write and commit it" - committed per the
instruction, force-added past the shared info/exclude, the house way; the plan's line naming
REPORT-p4-unit-6.md is a stale template reference, disclosed 7.1; the p4-unit-6 review's N2 accepted the same).
No test weakened (additive +5 checks, suite count unchanged at 131, nothing answered -> refused). No FIX-FIRST
trigger.

## Findings (nits, none blocking)

- **N1** (info, the review-N5 pattern again): two active-branch tips moved again after the report was written -
  engine-refusals b394d0cb3c -> f164bd12f9 (the round-2 review + its FIX-REPORT/N1/N2 commits: FIX-REPORT.md,
  REVIEW-RESULT.md, tools/test_delete_engine_refusals.py) and int-14d 9c3dbe3a49 -> dc22ce06f7 (REVIEW-RESULT.md
  alone); neither touches generate.cpp or sched/, and my re-simulation at the new tips confirms the report's
  conclusions unchanged (clean merges of all 4 files, conflict sets identical to the controls). No action owed.
- **N2** (info): my ctest run showed one failure the report's runs do not - platform_numa_test #55 - which passes
  standalone (re-run here, rc 0) and is in no file the diff touches: a load flake under -j4 on this shared host,
  not a regression. The report's 129/131 stands for its runs; the known env pair (#101 Timeout + #118) is
  confirmed one for one.
- **N3** (disclosed, report 7.4): the series' first callable-carrying state struct - the two closures held by
  value as std::function members. Behaviour identical (neither lambda is ever reassigned - re-verified: no
  assignment to either name anywhere in generate.cpp, each declared once at 18921/19422 - so the copies call the
  same code the capture called); the indirection is new to the series and disclosed. Accepted.
- **N4** (disclosed, report 7.5): the call site is rewritten (1 line) rather than zero-diff as unit-6's was -
  decode_turn has exactly one caller and no std::function consumer, so the qualified call replaces the lambda
  call inline with the same statement and condition. Accepted.
- **N5** (disclosed, report 7.9; unit-6's review N4): the three sched files' pre-existing missing EOF newlines
  preserved as-is (verified: all three still end without a trailing newline; 826 files tree-wide lack it - a
  dedicated pass is the right vehicle, next-cleanup).

## GPU work owed to the manager (listed, none run here - no GPU, no engine, no nvidia-smi)

1. The `strata` target's real builds with the moved file: CUDA (nvcc), HIP (hipcc), Metal (macOS - none on this
   host; the file list is UNCHANGED this move - no new file, group_policy.cpp is on the Metal host list from
   p4-unit-3), the gfx906-HIP-compat arm, Windows clang-cl (decode_turn is plain C++20 + `<functional>`, no
   intrinsics; the new test arms are build-invariant - no `#if`, no env read, no pools).
2. G0 on the CUDA/HIP arms (G1 not owed - no numerics, no kernel change, no behaviour path changed: the moved
   code is the always-on path).
3. group_policy_test on a HIP build (the 5 new arms build-invariant; only the pre-existing #else guard arms'
   checks are build-dependent, unchanged from p4-unit-3/4/5/6).
4. The host-env pair's card-side status (pool_tasks_test Timeout + pool_cores_test - this host's known pair, one
   for one across p4-unit-3/4/5/6/7's baselines and post-moves).

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md is absent from this worktree - verified: no plans/
directory, `find` finds no SPEC-saguaro.md; the move touches no spec rule - no env read moved, no GPU, no
numerics, no public API change, the env-ban surface unchanged; tools/review_lint.py present, run on this file:
OK).

REVIEW-RESULT.md the only file written and committed (named-path add - the file is tracked from the p4-unit-5
review commit; never git add -A); no code edited; no GPU, no engine, no nvidia-smi; no path outside the
worktree; relative paths only; no cd, no git stash, no pkill -f/pgrep -f; the plan's named checks run one at a
time, outputs under scratch/ (the report's own scratch/p4/ and scratch/build-p4u7-post dirs re-used; my own
simulations + merged outputs under scratch/review-p4u7/, the script scratch/review_merge_sims.sh); no
sub-agents; no questions asked; no Co-Authored-By / Claude-Session / Assisted-by lines.