# FIX-REPORT - p1-behaviour-tests-a (pass 6, over the fifth-pass REVIEW-RESULT)

The fifth-pass review (08b9ce96d2, verdict FIX-FIRST) re-verified everything an unattended coder run can do: all
convertible pins converted and running real code, the list complete with literal self-consistent counts, all 11
named modules re-run one at a time CPU-only with counts matching REPORT section 3 exactly, the product tree
byte-identical, and no code defect and no new conformance gap anywhere in the diff. The verdict rests on F1'
alone - the same manager decision the second through fourth passes owed, which no PLAN-UPDATE or DECISIONS entry
has settled since - and the review states of it: "Everything an unattended coder run can do is done and re-verified
here; the remaining gap is exactly the manager decision." This pass re-verified F1''s ground facts from the tree
rather than taking them on trust, found no coder-actionable item (the review: "No new findings this pass"; N4
fixed; N2/N3 waived again with "no action owed"), and maps every finding below to what changed or why not. The
previous FIX-REPORTs are in git history at ccdc34d6e9 (pass 4), 42ce6e6973 (pass 3), a83f195477 (pass 2) and
f350a8ba9a (pass 1); this file replaces the former for the current review.

Commits this pass: this FIX-REPORT itself, and nothing else - no fix was owed, and the reasons for each finding
are below.

## F1' (major, the FIX-FIRST driver) - deferred rows lack the required PLAN-UPDATE: NOT FIXED by this pass; a manager decision, as the review itself states

The review: "The fix is one manager decision, stated in 'What the fix needs'" - either a Ken PLAN-UPDATE or the
green-light of the bench-pipeline harness - and "What the fix needs" is headed "narrow - a manager decision, not
coder work; unchanged from the second, third and fourth passes". Neither path is a coder act. This pass
re-verified the ground facts from the tree:

- The three pins are still getsource pins, re-checked this pass at the cited lines: tools/test_bench.py:1114
  (test_compare_uses_this_builds_builder_not_the_others, over maya.bench_compare's source - maya is saguaro.py,
  tools/test_bench.py:17), tools/test_bench.py:1176 (test_the_plain_bench_wires_it_and_removes_the_folder, over
  maya.bench's source), tools/test_maya_bench_compare.py:74 (test_compare_gives_every_session_a_fresh_folder,
  over maya.bench_compare's source - maya is saguaro.py, tools/test_maya_bench_compare.py:18).
- No PLAN-UPDATE file exists anywhere in the tree (glob re-checked this pass), and ref/DECISIONS.md carries no
  entry for this job - its latest is D-039, the unrelated round-4 sign-off. VER-6 (ref/SPEC-saguaro.md:293,
  re-checked) makes any required item missing or "deferred" FIX-FIRST whatever the reason, so the deferral stands
  until the manager records a decision either way.
- The harness alternative's risk is real, on this box, re-verified this pass: bench() (saguaro.py:7656) and
  bench_compare() (saguaro.py:7886) sit in the 15,455-line file (wc -l re-checked) and call MB.machine_quiet
  (saguaro.py:7711), S.amd_gpus()/S.intel_gpus()/S.gpus() (7745, 7750), MB.run_session (7765, 7936),
  MB.LearnedState (7916) and MB.summarize (7769, 7957) - every cited line re-checked. The card-enumeration and
  quiet-check paths read this machine's card state; the cards serve other work and this run is barred from GPU
  load, so a missed mock among the ~15 module-level ones the review counts is a real GPU probe - the risk the
  review calls "genuine, not convenience".

Why this pass did not take either path anyway (unchanged from passes 2-4, all blockers re-verified):

- A PLAN-UPDATE is a Ken/manager act an unattended run cannot obtain; issuing or faking one would put a
  fabricated decision into the tree. The fifth-pass review found the coder's refusal to fake one "correct", and
  this pass holds that line.
- Building the harness un-green-lit is exactly what the review withholds ("as its own job"), and two further
  blockers verified this pass make it impossible to complete and check within this run regardless: rows 45-47's
  subject (saguaro.py) sits at the repo root, neither serve/ nor tools/ (REPORT section 1 rows 45-47: "remains
  for -b (orchestrator wiring; needs a bench-pipeline harness)"), so whether they are even in -a's scope is
  unsettled without the PLAN-UPDATE - converting now risks doing -b's or another job's work; and
  tools/test_maya_bench_compare.py is not among the plan's named test modules (REPORT section 3's eleven), so a
  converted row 47 could not be run and verified under this run's own named-modules-only constraint - an
  unverifiable replacement test would not satisfy item 3's "delete only when its behaviour test exists" in
  spirit. Writing the harness without being able to prove every card-touching path is mocked would also risk
  the very probe this run is barred from, whenever it next runs.
- The lints-by-design half of F1' (rows 3, 34, 49 - and 35/53 under a file-location reading) is a category
  error the manager must accept, not a conversion a coder can perform: REPORT section 6 item 2 itself says the
  lints "should move under the P1 item 9/11 lint machinery rather than become behaviour tests", and the
  second-pass review accepted that "provided Ken's PLAN-UPDATE says so" - which does not exist.

**For the manager** (the review's "What the fix needs", unchanged): record either (1) the Ken PLAN-UPDATE
moving rows 45-47 (settling their scope: saguaro.py at the repo root), the lints-by-design (rows 3, 34, 35, 49,
53 - onto the P1 items 9/11 lint machinery) and the engine-side pins (rows 1, 2, 6-17, 23-26, 33, 39-41, 48,
51-52, 54 - onto -b / P1 item 8) explicitly, which also confirms the subject reading of item 2's "(the serve/
and tools/ ones)"; or (2) the green-light of the bench-pipeline harness (mocked run_session / LearnedState /
summarize-record over saguaro.py's bench()/bench_compare(), every card-touching path mocked - S.gpus(),
S.amd_gpus(), S.intel_gpus(), MB.machine_quiet at saguaro.py:7711, 7745, 7750 above) as its own job. With
either decision recorded, the review's own verdict is MERGE: "there is no code defect left in the diff."

## N4 (nit) - stale tools/ header and the row-52 method-count arithmetic: fixed at b047b3ca68, re-verified by this review - nothing owed this pass

The fifth review re-derived the counts from the tree and confirmed them (56 rows = 28 serve/ + 28 tools/ = 62
methods, row 26's two and row 52's six counted literally; 62 - 4 hybrids - 5 lints = 53 pure against the plan's
"~45"; section 4 aligned). No action owed this pass; nothing done.

## N2 (observation) - three harnesses write temp files to the OS tempdir: NOT CHANGED; the review waives it again, "no action owed"

The review re-states the three sites (tools/test_page_check.py:227, tools/card_tests/test_page_load.py:460,
tools/test_bench.py:976's test - the TemporaryDirectory() inside it re-checked this pass at :982) as standard
repo-wide practice with tiny self-removing files, and that "the second-pass review waived it and the coder's
refusal to change it is consistent with that waiver. No action owed." Changing dir= would touch three test
files and oblige re-running 128 tests (13 + 35 + 80) to verify a consistency note the review itself waives -
risk without benefit. Left as all prior reviews left it.

## N3 (observation) - the started-server test borrows build/MAYA-BUILD.json: NOT CHANGED; verified acceptable by the review itself

The review re-verified this pass that the started-server test's fixture at tools/test_update_cli.py:1088
(test_the_started_server_prints_it_under_a_supervisor_and_says_it_in_health) saves any pre-existing stamp
(re-checked: the fixture reads and keeps it) and removes its own in a finally block (build/ does not exist after
the review's run), and that only a SIGKILL between write and restore could leave a stale stamp behind -
"acceptable ... No action owed." None taken; the site re-checked this pass.

## What this pass did

Read-only verification of the review's ground facts (the three pins at their lines and the maya/MB imports at
tools/test_bench.py:17-18 and tools/test_maya_bench_compare.py:18-19, the absence of any PLAN-UPDATE and of a
DECISIONS entry for this job, the bench()/bench_compare() card-touching call sites in saguaro.py, REPORT
section 3's named-module list, REPORT rows 45-47 and the lint rows, the N2/N3 sites, VER-6 at
ref/SPEC-saguaro.md:293, and the clean tree at 08b9ce96d2), plus an independent re-check of plan item 3: the
diff against the base removes six `def test_` lines in total - two outright deletions (serve/test_read_heartbeat.
py's test_the_driver_keeps_the_heartbeat_per_reader and test_the_server_marks_the_heartbeat_fields_on_the_live_
view, covered by DriverReadLive at serve/test_read_heartbeat.py:63 and LiveEverySecond at :241, both re-checked
to stand and to run the real code) and four conversions in which the pin was replaced in place by a behaviour
test in the same file (serve/test_read_rate.py:613/:660 for test_on_read_lambda_signature,
tools/card_tests/test_page_load.py:453/:474 for test_markers_live_in_the_app, tools/test_direct_read.py:176 for
test_ling_sys_direct_reader_contract_present, tools/test_update_cli.py:1088 renamed from
test_server_py_prints_it_under_a_supervisor_and_says_it_in_health) - so no source-text test was deleted without
a behaviour test existing, and item 3 stands as done. Then this report. No test, tool or product code and no
REPORT text changed - the review found no defect and no new gap, and every prior fix stands. No fix was owed,
so the only commit this pass is this report.

## Test runs in this pass

None owed: the only change is FIX-REPORT.md itself; no test or product code was touched. The fifth review
re-ran all 11 named modules itself at this HEAD, one at a time, CPU only, with the sanctioned venv python and
exactly the counts REPORT section 3 claims - 17/103/35/8/29/3/80/6/13/35+1skip/53 OK - and the tree has not
changed since (git status clean at 08b9ce96d2). This pass ran no test, built nothing, ran no GPU, no CUDA/HIP
binary, no engine, no nvidia-smi.

## GPU tests owed to the manager

None from this job and none from this pass: no GPU test was added or run, nothing was built with CUDA/HIP, no
engine was run, no nvidia-smi was touched. The engine-side pins listed "remains for -b" in REPORT section 1
(rows 1, 2, 6-17, 23-26, 33, 39-41, 48, 51-52, 54) are the ones that need P1 item 8's gpu::fake / saguaro-fake
or a card; they are listed there for -b and untouched. The bench-pipeline harness (rows 45-47), if green-lit,
must mock every card-touching path (S.gpus(), S.amd_gpus(), S.intel_gpus(), MB.machine_quiet - saguaro.py:7711,
7745, 7750 above) before it may run on this box.