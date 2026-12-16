# FIX-REPORT - p1-behaviour-tests-a (pass 3, over the third-pass REVIEW-RESULT)

The pass-3 review (7bd2c4d0db, verdict FIX-FIRST) re-verified everything an unattended coder run can do: all
convertible pins converted and running real code, the pass-1 and pass-2 fixes confirmed (N1), all 11 named
modules re-run one at a time CPU-only with counts matching REPORT section 3 exactly, product code
byte-identical, and no code defect anywhere in the diff. The FIX-FIRST verdict rests on F1' alone - the same
manager decision the second pass owed, which no PLAN-UPDATE or DECISIONS entry has settled since. This pass
fixed the one finding that is coder work (N4, the stale header and count arithmetic), re-verified F1's ground
facts from the tree, and maps every finding below to what changed or why not. The previous FIX-REPORTs are in
git history at a83f195477 (pass 2) and f350a8ba9a (pass 1); this file replaces the former for the current
review.

Commits this pass: `b047b3ca68` (N4 - the REPORT counts), and this FIX-REPORT itself.

## F1' (major, the FIX-FIRST driver) - deferred rows lack the required PLAN-UPDATE: NOT FIXED by this pass; a manager decision, as the review itself states

The review: "The fix is one manager decision, stated in 'What the fix needs'" - either a Ken PLAN-UPDATE or
the green-light of the bench-pipeline harness, and "Everything an unattended coder run can do is done and
re-verified here; the remaining gap is exactly the manager decision." Neither path is a coder act, and this
pass re-verified the ground facts from the tree rather than taking them on trust:

- The three pins are still getsource pins: tools/test_bench.py:1114 (test_compare_uses_this_builds_builder_not_the_others,
  over maya.bench_compare's source), tools/test_bench.py:1176 (test_the_plain_bench_wires_it_and_removes_the_folder,
  over maya.bench's source), tools/test_maya_bench_compare.py:74 (test_compare_gives_every_session_a_fresh_folder,
  over maya.bench_compare's source). No PLAN-UPDATE file exists in the tree, and ref/DECISIONS.md carries no
  entry for this job (its D-025 is PERF-7/ARCH 18 pointer-table binding, unrelated).
- The harness alternative's risk is real, on this box: bench() (saguaro.py:7656) and bench_compare()
  (saguaro.py:7886) sit in a 15,455-line file and call MB.machine_quiet (saguaro.py:7711),
  S.gpus()/S.amd_gpus()/S.intel_gpus() (saguaro.py:7745), MB.run_session (saguaro.py:7765, 7936),
  MB.LearnedState (saguaro.py:7916) and MB.summarize (saguaro.py:7769, 7957). The card-enumeration and
  quiet-check paths read this machine's card state; the cards serve other work and this run is barred from GPU
  load, so a missed mock among the ~15 module-level ones the review counts is a real GPU probe - the risk the
  review calls "genuine, not convenience". Building and running that harness un-green-lit is exactly what the
  review withholds ("as its own job"), so this pass did not build it.
- Scope is unsettled: rows 45-47's subject (saguaro.py) sits at the repo root, neither serve/ nor tools/, so
  whether they are even in -a's scope is the PLAN-UPDATE's to settle - converting them without that decision
  risks doing -b's or another job's work.
- tools/test_maya_bench_compare.py is not among the plan's named test modules (REPORT section 3), so a
  converted row 47 could not be run and verified within this run's own constraint to run only the named
  modules.

**For the manager** (the review's "What the fix needs", unchanged): record either (1) the Ken PLAN-UPDATE
moving rows 45-47 (settling their scope), the lints-by-design (rows 3, 34, 35, 49, 53 - onto the P1 items
9/11 lint machinery) and the engine-side pins (rows 1, 2, 6-17, 23-26, 33, 39-41, 48, 51-52, 54 - onto -b /
P1 item 8) explicitly, which also confirms the subject reading of item 2's "(the serve/ and tools/ ones)"; or
(2) the green-light of the bench-pipeline harness (mocked run_session / LearnedState / summarize-record over
saguaro.py's bench()/bench_compare(), every card-touching path mocked - S.gpus(), MB.machine_quiet above) as
its own job. With either decision recorded, the review's own verdict is MERGE: "there is no code defect left
in the diff."

## N4 (nit) - stale tools/ header and the row-52 method-count arithmetic: FIXED, `b047b3ca68`

- What changed (REPORT-p1-behaviour-tests-a.md, docs only):
  - The tools/ table header's 25 -> 28, matching its 28 rows (the review: stale since the first commit - it
    said 24 when it carried 27; the fix pass and the N1 fix had updated only the serve/ header).
  - The Count paragraph now carries the literal count: 56 numbered rows (28 serve/ + 28 tools/) = 62 test
    methods - 54 single-test rows carry one each, row 26 carries two, row 52 carries six. The review's
    finding verified against the files before the edit: row 52's six are two LineEngines + four
    CrashPageRouting (tools/test_crash_trace_page_parity.py:114-197), row 26's two are
    serve/test_turbo.py:37 and :47; the old "55 rows / 57 methods" and "56 rows / 58 methods" counted row
    52's six as two, exactly as the review found.
  - The pure count is recomputed from the report's own row lists so every number is checkable against the
    table: 62 - 4 hybrids (rows 29-32) - 5 lints by design (rows 3, 34, 35, 49, 53 - section 2's own set,
    replacing the old unenumerated "lints (6)", which no row list in the report supported) = 53 pure
    source-text methods against the plan's "~45" (the old 48 sat on the 58-method arithmetic); the excess
    over the estimate is the engine-side family, row 52's six included. The list itself is unchanged and
    complete, per the review ("no bearing on the verdict").
  - Section 4's item-1 line aligned to section 1's new counts (the pass-2 fix had aligned them to the old
    ones; they follow the Count paragraph again).
  - One same-class stale count found while in there, unflagged by the review, one word: section 2's opener
    said the fix pass "converts two more" - it converted four (rows 28, 50, 55, 43, commits dd31760adc,
    34a662fe23, 83aaa247b9, 6b8acf1188); corrected to "four more".
- Tests: none owed - REPORT text only; no test or product code was touched.

## N2 (observation) - three harnesses write temp files to the OS tempdir: NOT CHANGED; the review waives it again this pass

The review re-states "No action owed" and calls the sites standard repo-wide practice with tiny
self-removing files (tools/test_page_check.py:227, tools/card_tests/test_page_load.py:460,
tools/test_bench.py:976's test). Changing dir= would touch three test files and oblige re-running three named
modules (13 + 35 + 80 tests) to verify a no-op - risk without benefit. Left as the three reviews left it.

## N3 (observation) - the started-server test borrows build/MAYA-BUILD.json: NOT CHANGED; verified acceptable by the review itself

The review re-verified this pass that the fixture is saved/restored and removed (build/ does not exist after
the run) and that only a SIGKILL between write and restore could leave a stale stamp. No action owed, none
taken.

## Test runs in this pass

None owed: the only change is REPORT-p1-behaviour-tests-a.md text (N4); no test or product code was touched,
so no module run is owed. The review re-ran all 11 named modules itself at this HEAD, one at a time, CPU
only, with the sanctioned venv python and exactly the counts REPORT section 3 claims -
17/103/35/8/29/3/80/6/13/35+1skip/53 OK - and those counts stand. This pass ran no test, built nothing, ran
no GPU, no CUDA/HIP binary, no engine, no nvidia-smi; it read files and edited one report.

## GPU tests owed to the manager

None from this job and none from this pass: no GPU test was added or run, nothing was built with CUDA/HIP, no
engine was run, no nvidia-smi was touched. The engine-side pins listed "remains for -b" in REPORT section 1
(rows 1, 2, 6-17, 23-26, 33, 39-41, 48, 51-52, 54) are the ones that need P1 item 8's gpu::fake / saguaro-fake
or a card; they are listed there for -b and untouched. The bench-pipeline harness (rows 45-47), if
green-lit, must mock every card-touching path (S.gpus(), MB.machine_quiet - saguaro.py:7711, 7745 above)
before it may run on this box.