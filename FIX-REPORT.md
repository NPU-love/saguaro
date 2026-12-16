# FIX-REPORT - p1-behaviour-tests-a (pass 7, over the sixth-pass REVIEW-RESULT)

The sixth-pass review (e9a1547f03, verdict FIX-FIRST) re-verified everything an unattended coder run can do: all
convertible pins converted and running real code, the list complete with literal self-consistent counts, all 11
named modules re-run one at a time CPU-only at this HEAD with counts matching REPORT section 3 exactly, the
product tree byte-identical, and "no new finding of any severity" anywhere in the diff. The verdict rests on F1'
alone - the same manager decision the second through fifth passes owed, which no PLAN-UPDATE or DECISIONS entry
has settled since - and the review states of it: "Everything an unattended coder run can do is done and re-verified
here; the remaining gap is exactly the manager decision." This pass re-verified F1''s ground facts from the tree
rather than taking them on trust, found no coder-actionable item (the review: no new findings; N4 fixed; N2/N3
waived again with "no action owed"), and maps every finding below to what changed or why not. The previous
FIX-REPORTs are in git history at df01018dca (over the fifth-pass review), ccdc34d6e9 (pass 4), 42ce6e6973
(pass 3), a83f195477 (pass 2) and f350a8ba9a (pass 1); this file replaces the former for the current review.

Commits this pass: this FIX-REPORT itself, and nothing else - no fix was owed, and the reasons for each finding
are below.

## F1' (major, the FIX-FIRST driver) - deferred rows lack the required PLAN-UPDATE: NOT FIXED by this pass; a manager decision, as the review itself states

The review: "What the fix needs is below - a manager decision, not coder work", and "The coder cannot issue
either: an unattended run cannot obtain a Ken sign-off, cannot fake a PLAN-UPDATE, and must not build or run the
harness un-green-lit on this card-serving box." Neither path is a coder act. This pass re-verified the ground
facts from the tree:

- The three pins are still getsource pins, re-checked this pass at the cited lines: tools/test_bench.py:1114
  (test_compare_uses_this_builds_builder_not_the_others, over maya.bench_compare's source - maya is saguaro.py,
  tools/test_bench.py:17), tools/test_bench.py:1176 (test_the_plain_bench_wires_it_and_removes_the_folder, over
  maya.bench's source), tools/test_maya_bench_compare.py:74 (test_compare_gives_every_session_a_fresh_folder,
  over maya.bench_compare's source - maya is saguaro.py, tools/test_maya_bench_compare.py:18).
- No PLAN-UPDATE file exists anywhere in the tree (glob and git ls-files both re-checked this pass: zero
  matches), and ref/DECISIONS.md carries no entry for this job - its latest is D-039 (2026-12-15, the unrelated
  round-4 sign-off; the file re-read this pass). VER-6 (ref/SPEC-saguaro.md:293, re-checked) makes a required
  item missing or "deferred" FIX-FIRST whatever the reason, so the deferral stands until the manager records a
  decision either way.
- The harness alternative's risk is real, on this box, re-verified this pass: saguaro.py is 15,455 lines
  (wc -l re-checked) and bench() (:7656) and bench_compare() (:7886) call MB.machine_quiet (:7711),
  S.amd_gpus()/S.intel_gpus()/S.gpus() (:7745, with a second S.intel_gpus() path at :7750), MB.run_session
  (:7765, :7936), MB.LearnedState (:7916) and MB.summarize (:7769, :7957) - every cited line re-read. The
  card-enumeration and quiet-check paths read this machine's card state; the cards serve other work and this run
  is barred from GPU load, so a missed mock among the ~15 module-level ones the review counts is a real GPU
  probe - the risk the review calls genuine on this box.

Why this pass did not take either path anyway (all blockers re-verified):

- A PLAN-UPDATE is a Ken/manager act an unattended run cannot obtain. VER-5 (ref/DECISIONS.md header, re-read):
  "the manager records, Ken alone signs; agents and the designer may propose (in QUESTIONS files)", and unsigned
  proposals "are not entries until signed". Issuing or faking a PLAN-UPDATE would put a fabricated decision into
  the tree. Even the sanctioned proposal channel would not resolve the finding: the review's MERGE condition is
  precisely "Ken's PLAN-UPDATE ... recorded" or a harness green-light, and the sixth-pass review itself confirms
  the report-only posture - the pass-5 report "re-states both decision paths for the manager without faking
  either or building the harness un-green-lit, which is correct". Every prior fix pass declined to create a
  decision document; this pass holds that line.
- Building the harness un-green-lit is exactly what the review withholds ("as its own job"), and three further
  blockers verified this pass make it impossible to complete and check within this run regardless: (a) rows
  45-47's subject (saguaro.py) sits at the repo root, neither serve/ nor tools/ (REPORT section 1 rows 45-47:
  "remains for -b (orchestrator wiring; needs a bench-pipeline harness)"), so whether they are even in -a's
  scope is unsettled without the PLAN-UPDATE - converting now risks doing -b's or another job's work; (b)
  tools/test_maya_bench_compare.py is not among REPORT section 3's eleven named modules, so a converted row 47
  could not be run and verified under this run's own named-modules-only constraint - an unverifiable replacement
  would not satisfy item 3's "delete only when its behaviour test exists" in spirit; and (c) writing a harness
  whose every card-touching path cannot be proven mocked would risk the very probe this run is barred from,
  whenever it next runs.
- The lints-by-design half of F1' (rows 3, 34, 35, 49, 53) is a category error the manager must accept, not a
  conversion a coder can perform: REPORT section 6 item 2 itself says the lints "should move under the P1 item
  9/11 lint machinery rather than become behaviour tests", and the second-pass review accepted that "provided
  Ken's PLAN-UPDATE says so" - which does not exist.

**For the manager** (the review's "What the fix needs", unchanged): record either (1) the Ken PLAN-UPDATE
(VER-6) moving rows 45-47 (settling their scope: saguaro.py at the repo root, arguably neither serve/ nor tools/
code in the sense item 2's "(the serve/ and tools/ ones)" parenthetical reads), the lints-by-design (rows 3, 34,
35, 49, 53 - onto the P1 items 9/11 lint machinery) and the engine-side pins (rows 1, 2, 6-17, 23-26, 33, 39-41,
48, 51-52, 54 - onto -b / P1 item 8) explicitly, which also confirms the subject reading of item 2; with that
recorded, the job is MERGE. Or (2) the green-light of the bench-pipeline harness (mocked run_session /
LearnedState / summarize-record over saguaro.py's bench()/bench_compare(), EVERY card-touching path mocked -
S.gpus(), S.amd_gpus(), S.intel_gpus(), MB.machine_quiet at saguaro.py:7711, 7745, 7750 above - before any run
on this box) as its own job, with tools.test_maya_bench_compare added to the runnable set. With either decision
recorded, the review's own verdict is MERGE: "no code defect stands between this job and MERGE."

## N4 (nit) - stale tools/ header and the row-52 method-count arithmetic: fixed at b047b3ca68, re-verified by the sixth-pass review - nothing owed this pass

The review re-derived the counts from the tree and confirmed them (56 rows = 28 serve/ + 28 tools/ = 62 methods,
row 26's two and row 52's six counted literally; 62 - 4 hybrids - 5 lints = 53 pure against the plan's "~45";
section 4 aligned). No action owed this pass; nothing done.

## N2 (observation) - three new harnesses write temp files to the OS tempdir: NOT CHANGED; the review waives it again, "no action owed"

The review re-states the three sites (tools/test_page_check.py:227, tools/card_tests/test_page_load.py:460,
tools/test_bench.py:982's TemporaryDirectory() inside the test at :976 - all re-checked this pass) as "standard
repo-wide practice, self-removing tiny files". This pass quantified that practice: bare TemporaryDirectory()
appears 589 times across the serve/ and tools/ test suite against 26 uses that pass a directory (grep -o count
this pass), so the three new harnesses follow the existing pattern - changing dir= at just these three would add
inconsistency rather than remove it, while obliging a re-run of 128 tests (13 + 35 + 80) to verify a consistency
note the review itself waives. Risk without benefit; left as all reviews have left it.

## N3 (observation) - the started-server test borrows build/MAYA-BUILD.json: NOT CHANGED; verified acceptable by the review itself

The fixture at tools/test_update_cli.py:1088
(test_the_started_server_prints_it_under_a_supervisor_and_says_it_in_health) re-checked line by line this pass:
it reads and keeps any pre-existing stamp (had_stamp/saved), restores it in a finally block or unlinks its own,
rmdir's build/ if it made the directory, unlinks its log and terminates the mock server - and the test's own
temp files already go under scratch/ (TemporaryDirectory(dir=scratch), NamedTemporaryFile(dir=scratch)), which
is gitignored (git check-ignore re-checked). Only a SIGKILL between write and restore could leave a stale stamp
behind - "acceptable ... No action owed." None taken.

## What this pass did

Read-only verification of the review's ground facts (the three pins at their lines and the maya=saguaro imports
at tools/test_bench.py:17 and tools/test_maya_bench_compare.py:18; the absence of any PLAN-UPDATE - glob and git
ls-files - and of a DECISIONS entry for this job, latest D-039; VER-5/VER-6 at ref/DECISIONS.md:1-11 and
ref/SPEC-saguaro.md:288-298; P1 item 7 at ref/PLAN-migration.md:132; the bench()/bench_compare() card-touching
call sites in saguaro.py at 7656/7711/7745/7750/7765/7769/7886/7916/7936/7957 and the file's 15,455 lines;
REPORT section 1's rows 45-47 and the lint rows, section 3's eleven named modules, section 6 items 2-3; the N2
and N3 sites; and the clean tree at e9a1547f03), plus an independent re-check of plan item 3: the diff against
the base removes exactly six `def test_` lines - two outright deletions (serve/test_read_heartbeat.py's
test_the_driver_keeps_the_heartbeat_per_reader and test_the_server_marks_the_heartbeat_fields_on_the_live_view,
covered by DriverReadLive at serve/test_read_heartbeat.py:63 and LiveEverySecond at :241, both re-checked to
stand and to run the real code) and four in-place conversions where the pin was replaced by a behaviour test in
the same file (serve/test_read_rate.py's test_on_read_lambda_signature, tools/card_tests/test_page_load.py's
test_markers_live_in_the_app, tools/test_direct_read.py's test_ling_sys_direct_reader_contract_present,
tools/test_update_cli.py's test_server_py_prints_it_under_a_supervisor_and_says_it_in_health) - so no
source-text test was deleted without a behaviour test existing, and item 3 stands as done. Then this report. No
test, tool or product code and no REPORT text changed - the review found no new finding of any severity, and
every prior fix stands. No fix was owed, so the only commit this pass is this report.

## Test runs in this pass

None owed: the only change is FIX-REPORT.md itself; no test or product code was touched. The sixth-pass review
re-ran all 11 named modules itself at this HEAD (e9a1547f03), one at a time, CPU only, with the sanctioned venv
python and exactly the counts REPORT section 3 claims - 17/103/35/8/29/3/80/6/13/35/53 OK - and the tree has
not changed since (git status clean; serve/qfn_engine.py's diff over the whole range is 0 lines, so no
extract_qfn_engine.py run is due). This pass ran no test, built nothing, ran no GPU, no CUDA/HIP binary, no
engine, no nvidia-smi.

## GPU tests owed to the manager

None from this job and none from this pass: no GPU test was added or run, nothing was built with CUDA/HIP, no
engine was run, no nvidia-smi was touched. The engine-side pins listed "remains for -b" in REPORT section 1
(rows 1, 2, 6-17, 23-26, 33, 39-41, 48, 51-52, 54) are the ones that need P1 item 8's gpu::fake / models/fake /
saguaro-fake or a card; they are listed there for -b and untouched. The bench-pipeline harness (rows 45-47), if
green-lit, must mock every card-touching path (S.gpus(), S.amd_gpus(), S.intel_gpus(), MB.machine_quiet -
saguaro.py:7711, 7745, 7750 above) before it may run on this box.