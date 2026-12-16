# FIX-REPORT - p1-behaviour-tests-a (pass 8, over the seventh-pass REVIEW-RESULT)

The seventh-pass review (8faf555455, verdict FIX-FIRST) found "no new finding of any severity", re-verified the
pass-7 fix report's ground facts independently, re-ran all 11 named modules one at a time at this HEAD with
counts matching REPORT section 3 exactly, and confirmed the product tree byte-identical over the whole range
(serve/qfn_engine.py's diff is 0 lines, so no extract_qfn_engine.py run is due). The verdict rests on F1' alone -
the same manager decision the second through seventh passes owed - and the review states of it: "Everything an
unattended coder run can do is done and re-verified; the remaining gap is exactly the manager decision", and of
the fix: "What the fix needs is below - a manager decision, not coder work". This pass re-verified F1''s ground
facts from the tree rather than taking them on trust, found no coder-actionable item (N2/N3 waived again with "no
action owed - carried"; N4 fixed at b047b3ca68 and re-verified by the review), and maps every finding below to
what changed or why not. The previous FIX-REPORTs are in git history at 4b5a2f1765 (pass 7), df01018dca (pass 6),
ccdc34d6e9 (pass 4), 42ce6e6973 (pass 3), a83f195477 (pass 2) and f350a8ba9a (pass 1); this file replaces the
former for the current review.

Commits this pass: this FIX-REPORT itself, and nothing else - no fix was owed, and the reasons for each finding
are below. HEAD is the seventh-pass review commit 8faf555455; `git diff --stat 4b5a2f1765..HEAD` shows exactly
one file changed (REVIEW-RESULT.md, +65/-54, docs only), so the review's verification and test re-runs stand for
this HEAD exactly and nothing in the product tree has moved since.

## F1' (major, the FIX-FIRST driver) - deferred rows lack the required PLAN-UPDATE: NOT FIXED by this pass; a manager decision, as the review itself states

The review: "What the fix needs is below - a manager decision, not coder work", and "The coder cannot issue
either: an unattended run cannot obtain a Ken sign-off, cannot fake a PLAN-UPDATE, and must not build or run the
harness un-green-lit on this card-serving box." Neither path is a coder act. This pass re-verified the ground
facts from the tree:

- The three pins are still getsource pins, re-read this pass at the cited lines: tools/test_bench.py:1114
  (test_compare_uses_this_builds_builder_not_the_others, over maya.bench_compare's source), tools/test_bench.py:1176
  (test_the_plain_bench_wires_it_and_removes_the_folder, over maya.bench's source), tools/test_maya_bench_compare.py:74
  (test_compare_gives_every_session_a_fresh_folder, over maya.bench_compare's source). "maya" is saguaro.py in both
  files: `import saguaro as maya` re-read at tools/test_bench.py:17 and tools/test_maya_bench_compare.py:18.
- No PLAN-UPDATE file exists anywhere in the tree (git ls-files re-searched this pass: zero matches), and
  ref/DECISIONS.md carries no entry for this job - its latest is D-039 (2026-12-15, the unrelated round-4
  sign-off; the file re-read this pass). VER-6 (ref/SPEC-saguaro.md:293, re-read) makes a required item missing or
  "deferred" FIX-FIRST whatever the reason, so the deferral stands until the manager records a decision either way.
- The harness alternative's risk is real, on this box, re-verified this pass: saguaro.py is 15,455 lines
  (wc -l re-checked) and bench() (:7656) and bench_compare() (:7886) call MB.machine_quiet (:7711),
  S.amd_gpus()/S.intel_gpus()/S.gpus() (:7745, with the second S.intel_gpus() path at :7750), MB.run_session
  (:7765, :7936), MB.LearnedState (:7916) and MB.summarize (:7769, :7957) - every cited line re-read and shown to
  carry the cited call. The card-enumeration and quiet-check paths read this machine's card state; the cards serve
  other work and this run is barred from GPU load, so a missed mock among the ~15 module-level ones the review
  counts is a real GPU probe - the risk the review calls genuine on this box.

Why this pass did not take either path anyway (all blockers re-verified):

- A PLAN-UPDATE is a Ken/manager act an unattended run cannot obtain. VER-5 (ref/SPEC-saguaro.md:292, re-read):
  "The manager records, Ken alone signs; agents and the designer may propose." Issuing or faking a PLAN-UPDATE
  would put a fabricated decision into the tree. The review confirms the report-only posture: the pass-7 report
  "re-states both decision paths for the manager without faking either or building the harness un-green-lit,
  which is correct". Every prior fix pass declined to create a decision document; this pass holds that line.
- Building the harness un-green-lit is exactly what the review withholds (option 2: "as its own job"), and three
  further blockers make it impossible to complete and check within this run regardless: (a) rows 45-47's subject
  (saguaro.py) sits at the repo root, neither serve/ nor tools/, so whether they are even in -a's scope is
  unsettled without the PLAN-UPDATE - converting now risks doing -b's or another job's work; (b)
  tools/test_maya_bench_compare.py is not among the eleven named modules this job may run (REPORT section 3), so
  a converted row 47 could not be run and verified under this run's own named-modules-only constraint - an
  unverifiable replacement would not satisfy item 3's "delete only when its behaviour test exists" in spirit; and
  (c) writing a harness whose every card-touching path cannot be proven mocked would risk the very probe this run
  is barred from, whenever it next runs.
- The lints-by-design half of F1' (rows 3, 34, 35, 49, 53) is a category error the manager must accept, not a
  conversion a coder can perform: REPORT section 6 item 2 itself says the lints "should move under the P1 item
  9/11 lint machinery rather than become behaviour tests" (item 9 exists at ref/PLAN-migration.md:137,
  "The layering lint, warn-only"), and the review accepted that reading only "provided Ken's PLAN-UPDATE says so"
  - which does not exist.

**For the manager** (the review's "What the fix needs", unchanged): record either (1) the Ken PLAN-UPDATE (VER-6)
moving rows 45-47 (settling their scope: saguaro.py at the repo root, arguably neither serve/ nor tools/ code in
the sense item 2's "(the serve/ and tools/ ones)" parenthetical reads) and the lints-by-design (rows 3, 34, 35,
49, 53 - onto the P1 items 9/11 lint machinery) explicitly, which also confirms the subject reading of item 2;
with that recorded, the job is MERGE. Or (2) the green-light of the bench-pipeline harness as its own job: ~15
module-level mocks over saguaro.py's bench()/bench_compare() with EVERY card-touching path mocked - S.gpus(),
S.amd_gpus(), S.intel_gpus(), MB.machine_quiet at saguaro.py:7711, 7745, 7750 above, then run_session/LearnedState/
summarize - before any run on this box, and tools.test_maya_bench_compare added to the runnable set. With either
decision recorded, the review's own verdict is MERGE: "no code defect stands between this job and MERGE."

## N4 (nit) - stale tools/ header and the row-52 method-count arithmetic: fixed at b047b3ca68, re-verified by the seventh-pass review - nothing owed this pass

The review: "N4: fixed (b047b3ca68) - the REPORT's counts are literal and self-consistent (56 rows = 62 methods,
53 pure); nothing owed." No action this pass; nothing done.

## N2 (observation) - three new harnesses write temp files to the OS tempdir: NOT CHANGED; the review waives it again, "no action owed"

The review: "N2 (waived again): ... standard repo-wide practice (the pass-7 fix report counts 589 bare uses
against 26 with dir= repo-wide), self-removing tiny files; changing dir= would touch three test files and force
re-running 128 tests for a waived consistency note." The three sites (tools/test_page_check.py:227,
tools/card_tests/test_page_load.py:460, tools/test_bench.py:982's TemporaryDirectory() inside the test at :976)
follow the existing repo pattern; changing dir= at just these three would add inconsistency rather than remove it
while obliging a re-run of 128 tests (13 + 35 + 80) to verify a note the review itself waives. Risk without
benefit; left as all reviews have left it.

## N3 (observation) - the started-server test borrows build/MAYA-BUILD.json: NOT CHANGED; the review re-verified it acceptable

The review: "N3 (waived again): ... re-verified this pass: the fixture is saved and restored in a finally block,
the test removes it, and build/ does not exist after my run of tools.test_update_cli." The fixture at
tools/test_update_cli.py:1088 (test_the_started_server_prints_it_under_a_supervisor_and_says_it_in_health) saves
any pre-existing stamp, restores it in a finally block or unlinks its own, rmdir's build/ if it made the
directory, and its own temp files already go under scratch/ (gitignored - git check-ignore re-checked this pass).
Only a SIGKILL between write and restore could leave a stale stamp behind; the review found no defect. No action
taken.

## What this pass did

Read-only verification of the review's ground facts at this HEAD (8faf555455): `git diff --stat 4b5a2f1765..HEAD`
(the only change since the pass-7 fix report is REVIEW-RESULT.md itself, docs only - so the review's independent
re-verification and its re-run of all 11 modules apply to this exact HEAD); the three getsource pins at
tools/test_bench.py:1114/:1176 and tools/test_maya_bench_compare.py:74, re-read in place, with the
`import saguaro as maya` lines at tools/test_bench.py:17 and tools/test_maya_bench_compare.py:18; no PLAN-UPDATE
anywhere (git ls-files, zero matches); ref/DECISIONS.md's latest entry D-039 (the unrelated round-4 sign-off);
VER-5/VER-6 at ref/SPEC-saguaro.md:288-298 and P1 item 7 at ref/PLAN-migration.md:134, re-read; saguaro.py's
15,455 lines (wc -l) and all eight card-touching call sites in bench()/bench_compare() at 7711/7745/7750/7765/
7769/7916/7936/7957, each line re-read and shown to carry the cited call; scratch/ present and gitignored. Then
this report. No test, tool or product code and no REPORT text changed - the review found no new finding of any
severity, every prior fix stands, and the nits owed nothing. No fix was owed, so the only commit this pass is
this report.

## Test runs in this pass

None owed: the only change is FIX-REPORT.md itself; no test or product code was touched, and the tree is
byte-identical to the HEAD the seventh-pass review itself re-ran - all 11 named modules one at a time, CPU only,
with the sanctioned venv python, counts matching REPORT section 3 exactly (serve.test_read_heartbeat 17 OK,
serve.test_dashboard 103 OK, serve.test_read_rate 35 OK, tools.test_engine_env_names 8 OK, tools.test_setup_clangcl
29 OK, tools.test_tuning_doc 3 OK, tools.test_bench 80 OK, tools.test_direct_read 6 OK, tools.test_page_check
13 OK, tools.card_tests.test_page_load 35 OK + 1 environment-dependent skip, tools.test_update_cli 53 OK; build/
gone after test_update_cli; tree clean after). serve/qfn_engine.py's diff over the whole range is 0 lines, so no
extract_qfn_engine.py run is due. This pass ran no test, built nothing, ran no GPU, no CUDA/HIP binary, no
engine, no nvidia-smi.

## GPU tests owed to the manager

None from this job and none from this pass: no GPU test was added or run, nothing was built with CUDA/HIP, no
engine was run, no nvidia-smi was touched. The engine-side pins listed "remains for -b" in REPORT section 1
(rows 1, 2, 6-17, 23-26, 33, 39-41, 48, 51-52, 54) are the ones that need P1 item 8's gpu::fake / models/fake /
saguaro-fake or a card; they are listed there for -b and untouched. The bench-pipeline harness (rows 45-47), if
green-lit, must mock every card-touching path (S.gpus(), S.amd_gpus(), S.intel_gpus(), MB.machine_quiet -
saguaro.py:7711, 7745, 7750 above) before it may run on this box.