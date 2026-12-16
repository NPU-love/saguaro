# FIX-REPORT - p1-behaviour-tests-a (pass 4, over the fourth-pass REVIEW-RESULT)

The fourth-pass review (821bb60574, verdict FIX-FIRST) re-verified everything an unattended coder run can do:
all convertible pins converted and running real code, the list complete with literal self-consistent counts
(N4 confirmed fixed), the rewritten pass-3 FIX-REPORT accurate, all 11 named modules re-run one at a time
CPU-only with counts matching REPORT section 3 exactly, the product tree byte-identical, and no code defect and
no new conformance gap anywhere in the diff. The verdict rests on F1' alone - the same manager decision the
second and third passes owed, which no PLAN-UPDATE or DECISIONS entry has settled since - and the review states
of it: "Everything an unattended coder run can do is done and re-verified here; the remaining gap is exactly
the manager decision." This pass re-verified F1''s ground facts from the tree rather than taking them on trust,
found no coder-actionable item (the review: "No new findings this pass"; N4 fixed; N2/N3 waived again), and maps
every finding below to what changed or why not. The previous FIX-REPORTs are in git history at 42ce6e6973
(pass 3), a83f195477 (pass 2) and f350a8ba9a (pass 1); this file replaces the former for the current review.

Commits this pass: this FIX-REPORT itself, and nothing else - no fix was owed, and the reasons for each finding
are below.

## F1' (major, the FIX-FIRST driver) - deferred rows lack the required PLAN-UPDATE: NOT FIXED by this pass; a manager decision, as the review itself states

The review: "The fix is one manager decision, stated in 'What the fix needs'" - either a Ken PLAN-UPDATE or the
green-light of the bench-pipeline harness - and "What the fix needs" is headed "narrow - a manager decision,
not coder work; unchanged from the second and third passes". Neither path is a coder act. This pass re-verified
the ground facts from the tree:

- The three pins are still getsource pins, re-checked this pass at the cited lines:
  tools/test_bench.py:1114 (test_compare_uses_this_builds_builder_not_the_others, over maya.bench_compare's
  source), tools/test_bench.py:1176 (test_the_plain_bench_wires_it_and_removes_the_folder, over maya.bench's
  source), tools/test_maya_bench_compare.py:74 (test_compare_gives_every_session_a_fresh_folder, over
  maya.bench_compare's source).
- No PLAN-UPDATE file exists anywhere in the tree (searched this pass), and ref/DECISIONS.md carries no entry
  for this job - its latest is D-039, the unrelated round-4 sign-off.
- The harness alternative's risk is real, on this box, re-verified this pass: bench() (saguaro.py:7656) and
  bench_compare() (saguaro.py:7886) sit in the 15,455-line file (wc -l re-checked) and call MB.machine_quiet
  (saguaro.py:7711), S.amd_gpus()/S.intel_gpus()/S.gpus() (7745, 7750), MB.run_session (7765, 7936),
  MB.LearnedState (7916) and MB.summarize (7769, 7957) - every cited line re-checked. The card-enumeration and
  quiet-check paths read this machine's card state; the cards serve other work and this run is barred from GPU
  load, so a missed mock among the ~15 module-level ones the review counts is a real GPU probe - the risk the
  review calls "genuine, not convenience".

Why this pass did not take either path anyway:

- A PLAN-UPDATE is a Ken/manager act an unattended run cannot obtain; issuing or faking one would put a
  fabricated decision into the tree. The pass-3 review found the coder's refusal to fake one "correct", and
  this pass holds that line.
- Building the harness un-green-lit is exactly what the review withholds ("as its own job"), and two further
  blockers verified this pass make it impossible to complete and check within this run regardless: rows 45-47's
  subject (saguaro.py) sits at the repo root, neither serve/ nor tools/, so whether they are even in -a's scope
  is unsettled without the PLAN-UPDATE - converting now risks doing -b's or another job's work; and
  tools/test_maya_bench_compare.py is not among the plan's named test modules (REPORT section 3), so a
  converted row 47 could not be run and verified under this run's own named-modules-only constraint - an
  unverifiable replacement test would not satisfy item 3's "delete only when its behaviour test exists" in
  spirit. Writing the harness without being able to prove every card-touching path is mocked would also risk
  the very probe this run is barred from, whenever it next runs.

**For the manager** (the review's "What the fix needs", unchanged): record either (1) the Ken PLAN-UPDATE
moving rows 45-47 (settling their scope: saguaro.py at the repo root), the lints-by-design (rows 3, 34, 35, 49,
53 - onto the P1 items 9/11 lint machinery) and the engine-side pins (rows 1, 2, 6-17, 23-26, 33, 39-41, 48,
51-52, 54 - onto -b / P1 item 8) explicitly, which also confirms the subject reading of item 2's "(the serve/
and tools/ ones)"; or (2) the green-light of the bench-pipeline harness (mocked run_session / LearnedState /
summarize-record over saguaro.py's bench()/bench_compare(), every card-touching path mocked - S.gpus(),
S.amd_gpus(), S.intel_gpus(), MB.machine_quiet at saguaro.py:7711, 7745, 7750 above) as its own job. With
either decision recorded, the review's own verdict is MERGE: "there is no code defect left in the diff."

## N4 (nit) - stale tools/ header and the row-52 method-count arithmetic: FIXED last pass (b047b3ca68), verified by this review - nothing owed this pass

The fourth review re-derived the counts from the tree and confirmed them: the tools/ header's 28 matches its 28
rows, the Count paragraph is literal (56 rows = 28 serve/ + 28 tools/ = 62 methods: 54 single-test rows, row
26's two at serve/test_turbo.py:37/:47, row 52's six at tools/test_crash_trace_page_parity.py:114-197), the
pure count recomputed (62 - 4 hybrids rows 29-32 - 5 lints rows 3/34/35/49/53 = 53 against the plan's "~45"),
section 4 aligned, and section 2's opener corrected to "converts four more" (rows 28, 50, 55, 43). No action
owed this pass; nothing done.

## N2 (observation) - three harnesses write temp files to the OS tempdir: NOT CHANGED; the review waives it again, "no action owed"

The review re-states the three sites (tools/test_page_check.py:227, tools/card_tests/test_page_load.py:460,
tools/test_bench.py:976's test - the TemporaryDirectory() inside it re-checked this pass at :982) as standard
repo-wide practice with tiny self-removing files, and that "the second-pass review waived it and the coder's
refusal to change it is consistent with that waiver. No action owed." Changing dir= would touch three test
files and oblige re-running 128 tests (13 + 35 + 80) to verify a consistency note the review itself waives -
risk without benefit. Left as all three prior reviews left it.

## N3 (observation) - the started-server test borrows build/MAYA-BUILD.json: NOT CHANGED; verified acceptable by the review itself

The review re-verified this pass that the fixture at tools/test_update_cli.py:1088 is saved/restored and
removed (build/ does not exist after the run) and that only a SIGKILL between write and restore could leave a
stale stamp behind - "acceptable ... No action owed." None taken.

## What this pass did

Read-only verification of the review's ground facts (the three pins at their lines, the absence of any
PLAN-UPDATE and of a DECISIONS entry for this job, the bench()/bench_compare() card-touching call sites in
saguaro.py, the N2/N3 sites, the named-module list, the clean tree at 821bb60574), then this report. No test,
tool or product code and no REPORT text changed - the review found no defect and no new gap, and every prior
fix stands. No fix was owed, so the only commit this pass is this report.

## Test runs in this pass

None owed: the only change is FIX-REPORT.md itself; no test or product code was touched. The fourth review
re-ran all 11 named modules itself at this HEAD, one at a time, CPU only, with the sanctioned venv python and
exactly the counts REPORT section 3 claims - 17/103/35/8/29/3/80/6/13/35+1skip/53 OK - and those counts stand.
This pass ran no test, built nothing, ran no GPU, no CUDA/HIP binary, no engine, no nvidia-smi.

## GPU tests owed to the manager

None from this job and none from this pass: no GPU test was added or run, nothing was built with CUDA/HIP, no
engine was run, no nvidia-smi was touched. The engine-side pins listed "remains for -b" in REPORT section 1
(rows 1, 2, 6-17, 23-26, 33, 39-41, 48, 51-52, 54) are the ones that need P1 item 8's gpu::fake / saguaro-fake
or a card; they are listed there for -b and untouched. The bench-pipeline harness (rows 45-47), if green-lit,
must mock every card-touching path (S.gpus(), S.amd_gpus(), S.intel_gpus(), MB.machine_quiet - saguaro.py:7711,
7745, 7750 above) before it may run on this box.