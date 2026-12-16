# REVIEW-RESULT - p1-behaviour-tests-a (third pass, over the pass-2 fix)

Verdict: FIX-FIRST

Scope reviewed: `git diff 03991d8aa7260178d0bd328d8dad13b285ba5427..HEAD` (17 commits, ea9287a376..a83f195477 -
the original job, the fix pass, the second-pass review at 19ad962f3d, and the two pass-2 fix commits 5b7f91aa1e
(N1) + a83f195477 (FIX-REPORT rewrite)) against PLAN-p1-behaviour-tests-a.md, REPORT-p1-behaviour-tests-a.md and
FIX-REPORT.md. Since the second-pass review only two docs-only commits touch the tree; no test, tool or product
code changed. The whole diff touches 10 test files and the three agent reports only - product code is
byte-identical (verified: empty diff for serve/qfn_engine.py, serve/server.py, saguaro.py, tools/maya_bench.py,
serve/web/, include/, engines/, src/, configs/, docs/; serve/qfn_engine.py's diff is 0 lines, so no
extract_qfn_engine.py run was due).

The second-pass verdict was FIX-FIRST on plan conformance alone, and that review classified the fix as a manager
decision, not coder work: the Ken PLAN-UPDATE that VER-6 requires for a deferral (ref/SPEC-saguaro.md:293), or a
green-light of the bench-pipeline harness. Neither has landed since - no PLAN-UPDATE file exists, ref/DECISIONS.md
has no entry (git log since the base touches only the three agent reports), and the coder's pass-2 FIX-REPORT
(a83f195477) explicitly declines to fake either, which is correct. Per the brief's binding clause a required item
missing or "deferred" is FIX-FIRST whatever the reason given, so the verdict carries: FIX-FIRST. The pass-2 nit N1
is FIXED and verified below. Everything an unattended coder run can do is done and re-verified here; the remaining
gap is exactly the manager decision, restated in "What the fix needs".

Rules checked: none touched

(The diff is test-only; no SPEC product rule's behaviour changes - VER-1/VER-3 are not engaged: verified no @rule
markers, no spec.lock and no tools/spec/ anywhere in the tree (P0 item 1 not landed), no test changed from
"answered" to "refused/fails", no assertion weakened. Process rule applied in this review: VER-6 plan conformance -
the table below.)

## Plan conformance

The plan (PLAN-p1-behaviour-tests-a.md:1) names no PLAN-UPDATE or RCA as binding; it cites ref/PLAN-migration.md
P1 item 7 (ref/PLAN-migration.md:132, "The ~45 source-text tests become behaviour tests (M x2)" - the -a/-b split
this job is the first half of). Item 2's parenthetical "(the serve/ and tools/ ones)" reads on the SUBJECT code
the pin guards (every listed test file already lives under serve/ or tools/, so a file-location reading would leave
-b nothing to do): -a converts pins over serve/ and tools/ code, -b takes the engine-side pins, which item 8's
gpu::fake/saguaro-fake is what makes convertible. I review under that reading, as the second-pass review did; if
the manager meant otherwise, every engine-side row of REPORT section 1 becomes a deferred required item too.

| # | Required item | Status |
|---|---|---|
| 1 | List every test that asserts on SOURCE TEXT (greps/regexes over .py/.cpp/.cu files instead of running code); expect ~45 | DONE (ea9287a376, completed by 83aaa247b9 and 5b7f91aa1e). REPORT section 1: 56 rows / 58 test methods, 48 pure source-text by its own criteria - within "~45". The second-pass nit N1 is fixed: the CSS pin (serve/test_conv_titles_ui.py:210, serve/web/monitor.css + tokens.css) is now row 56, "remains (asset check)", beside its comparable web-asset rows 3-5, with the out-of-criterion note. (One stale header and a count-arithmetic ambiguity remain - N4 below; docs only, no bearing.) |
| 2 | Convert the first half (the serve/ and tools/ ones) into behaviour tests that run the code with fakes; each converted test keeps its @rule tag | PARTIAL - the FIX-FIRST trigger, manager-action remainder. DONE: 14 pins converted or deleted, each verified to run real code (commits 03042be156, 0edc2aa44f, cc59285022, 0286043169, f7c8d0b3f1, 7438b14c9f; fix pass dd31760adc row 28, 34a662fe23 row 50, 6b8acf1188 row 43, 83aaa247b9 row 55). The @rule-tag half is vacuous: verified no @rule markers, no spec.lock, no tools/spec/ (P0 item 1 not landed), as REPORT states. MISSING (deferred, no PLAN-UPDATE): rows 45-47 (the three bench-orchestrator getsource pins over saguaro.py's bench()/bench_compare() - tools/test_bench.py:1114, tools/test_bench.py:1176, tools/test_maya_bench_compare.py:74, all still present, re-checked this pass) and the lints-by-design with serve//tools/ subjects (rows 3, 34, 49; 35/53 too under a file-location reading). The second-pass review accepted the lints as a category error "provided Ken's PLAN-UPDATE says so" - it does not exist, and the coder cannot issue one (FIX-REPORT F1'). Rows 45-47's subject (saguaro.py) sits at the repo root, so whether they are even in -a's scope is a scope question for the same PLAN-UPDATE to settle. NOT a violation under the subject reading: the engine-side pins (rows 1, 2, 6-17, 23-26, 33, 39-41, 48, 51-52, 54) are -b's share by the plan's own split; none was deleted (plan item 3 honoured). |
| 3 | Delete a source-text test only when its behaviour test exists | DONE (03042be156). The only two deletions (serve/test_read_heartbeat.py EngineSideContract's driver pin over qfn_engine.py and server+page pin over server.py/monitor.js) name their covering behaviour tests, re-verified this pass: DriverReadLive (serve/test_read_heartbeat.py:63) runs the real QfnEngine._rhb over fake RHB/BRP/BRA lines and asserts the per-reader read_live; LiveEverySecond (serve/test_read_heartbeat.py:241) runs the real Service.metrics() over fake beats and asserts read_states (serve/test_read_heartbeat.py:278, 358) plus the row's read_stage/read_done/read_new/read_reused (serve/test_read_heartbeat.py:280); the monitor.js half is covered by serve/test_dashboard.py:2047, which asserts the page's own rendered figures. No other source-text test was deleted (diff confirms). |
| 4 | REPORT-p1-behaviour-tests-a.md: the full list, which were converted, which remain for -b, "Rules checked". No GPU | DONE (66f52c9213, updated by the fix pass, f350a8ba9a and 5b7f91aa1e). Sections 1-6 present, per-row dispositions, fix-pass section, "Rules checked" section. Counts verified by my re-runs (table below). No-GPU verified (below). The list inherits item 1's status (done, minus N4's stale header). |

Parent item 7 (ref/PLAN-migration.md:132): first half delivered except the deferred rows above; -b not started
(outside this job).

## Since the second-pass review - what changed and what I verified this pass

- N1 FIXED (5b7f91aa1e, docs only): REPORT row 56 added for the CSS pin; serve/ table count 27->28 (matches its
  28 rows), the Count paragraph 55/57/47 -> 56/58/48, section 4's stale item-1 counts aligned. No test or product
  code touched, so no test run was owed for that commit - correct.
- FIX-REPORT rewritten (a83f195477): accurate mapping of the second-pass findings - F1' NOT FIXED as a manager
  decision (with both decision paths stated for the manager), N1 fixed, N2/N3 unchanged per this review's own
  "no action owed" waivers. The previous FIX-REPORT content is preserved in git history (f350a8ba9a), as claimed.
- All 11 modules REPORT section 3 names re-run by me this pass, one at a time, CPU only, with
  /opt/llm/saguaro/.venv/bin/python - counts match the report exactly: serve.test_read_heartbeat 17 OK;
  serve.test_dashboard 103 OK (the F4 render test ran, not skipped); serve.test_read_rate 35 OK (the F3 pump
  test ran); tools.test_engine_env_names 8 OK (the F5 fixture compiled and ran - c++ present - not skipped);
  tools.test_setup_clangcl 29 OK; tools.test_tuning_doc 3 OK; tools.test_bench 80 OK; tools.test_direct_read
  6 OK; tools.test_page_check 13 OK (the chromium RealPage ran); tools.card_tests.test_page_load 35 OK, 1 skipped
  (the pre-existing sandboxed-browser RealStaticPage skip); tools.test_update_cli 53 OK. build/ does not exist
  after the run (the N3 stale-stamp fixture is removed, re-verified).
- Conversions spot-verified to still exercise real code: tools/test_direct_read.py:176 host-compiles a fixture TU
  against the real src/ling/ling_sys.hpp and runs the real DirectGgufReader over a real file including the
  open-refused and mid-read-refused paths; serve/test_read_rate.py:613's pump thread puts through
  eng.slot_q[slot] WHILE the _ReadCounted view stands and fails loudly if the timing assumption breaks
  (saw_view); serve/test_read_rate.py:660 runs the real Service request path with the QFN view's positional hook
  shape; serve/test_dashboard.py:2047 asserts the page's own rendered "staging · " + compact(1200)/compact(5600)
  figures and the Prefill slot's "–" off live.read_states.
- Rows 45-47 re-checked still getsource pins (tools/test_bench.py:1114, tools/test_bench.py:1176,
  tools/test_maya_bench_compare.py:74); the lints-by-design untouched. No PLAN-UPDATE or DECISIONS.md entry has
  landed (git log 19ad962f3d..HEAD touches only REPORT-p1-behaviour-tests-a.md and FIX-REPORT.md).

## Findings by severity

### F1' (major, plan conformance - carried, unchanged: a manager decision)

Rows 45-47 (the bench-orchestrator getsource pins) and the lints-by-design (rows 3, 34, 49 - and 35/53 if the
manager reads item 2 as file-location) remain deferred to -b / the lint machinery with no Ken PLAN-UPDATE. Per the
brief and VER-6 (ref/SPEC-saguaro.md:293) a deferred required item is FIX-FIRST whatever the reason, and the
coder's FIX-REPORT concedes the deferral does not satisfy item 2. What the coder cannot do, and why that is
credible (unchanged from the second-pass review): (a) the bench-pipeline harness would need ~15 module-level mocks
over saguaro.py's ~15k lines, and the quiet-check / card-enumeration paths (S.gpus(), MB.machine_quiet) read this
machine's card state - on a box whose cards serve other work a missed mock is a real GPU probe, so the risk is
genuine, not convenience; (b) a Ken PLAN-UPDATE is a manager act an unattended run cannot obtain, and the coder
refused to fake one. The engine-side pins are NOT part of this finding under the subject reading above - they are
-b's share by the plan's own split and item 8; the manager should confirm the split in the same PLAN-UPDATE. The
fix is one manager decision, stated in "What the fix needs".

### N4 (nit, new this pass): stale section header and count arithmetic in REPORT section 1

REPORT-p1-behaviour-tests-a.md:48's tools/ table header says "(25)" but the table carries 28 rows (it was already
wrong at the first commit - it said 24 when it carried 27; the fix pass and the N1 fix updated only the serve/
header). And the Count paragraph's "56 numbered rows = 58 test methods" adds up only if row 52's six tests are
counted as two (literally the rows carry 62 methods); the same ambiguity sits in the earlier 55/57 counts. Docs
only - the list itself is complete and the official Count paragraph's row total (56 = 28 serve + 28 tools) is
correct; no bearing on the verdict. Fold into the next report touch, if one comes.

### N2 (observation, carried): three harnesses write their temp files to the OS tempdir, not scratch/

tools/test_page_check.py:227, tools/card_tests/test_page_load.py:460 and tools/test_bench.py:976's test use
tempfile.TemporaryDirectory() without dir=scratch (the OS default), while the fix pass's other harnesses
(tools/test_direct_read.py:176, tools/test_engine_env_names.py:48, tools/test_update_cli.py:1088) use dir=scratch.
Standard repo-wide practice, tiny self-removing files; the second-pass review waived it and the coder's refusal to
change it is consistent with that waiver. No action owed.

### N3 (observation, carried): the started-server test borrows build/MAYA-BUILD.json

tools/test_update_cli.py:1088 saves and restores any pre-existing build/MAYA-BUILD.json and removes its fixture in
a finally block (re-verified this pass: build/ does not exist after the run). Only a SIGKILL between write and
restore could leave a stale stamp behind; acceptable, as the second-pass review found. No action owed.

## Checks that came back clean

- Diff scope: 10 test files + the three agent reports only. Product code byte-identical - verified empty diff for
  serve/qfn_engine.py, serve/server.py, saguaro.py, tools/maya_bench.py, serve/web/, include/, engines/, src/,
  configs/, docs/. The feature-OFF path is unchanged by construction. The generated serve/qfn_engine.py was not
  touched, so no extract_qfn_engine.py run was due.
- Tests re-run (this review, one module at a time, /opt/llm/saguaro/.venv/bin/python, CPU only), counts matching
  REPORT section 3 exactly - see the list under "Since the second-pass review" above.
- No GPU: nothing built with CUDA/HIP, no engine run, no nvidia-smi. The host compiler (c++) compiled only the
  CPU-only fixture TUs (test_direct_read's, test_engine_env_names'); Node renders are CPU; the server runs with
  --engine mock (the tools' own fake); saguaro.py --help and the --check flow run import-only with the PC check
  faked and SAGUARO_SH set (no re-exec, no card probed); the bench start_command subprocess builds cmd/env without
  starting an engine.
- @rule tags: verified none exist anywhere in the tree (no @rule markers, no spec.lock, no tools/spec/) - P0 item
  1 not landed; "keeps its @rule tag" is vacuous, as REPORT states.
- No nested acquire of a non-reentrant lock, no new shared-state threads, no stdout interleaving: the F3 pump
  thread (serve/test_read_rate.py:636) only calls queue put (thread-safe, forwarded through the view's
  __getattr__ to the real queue); the counting callbacks run on the main thread only; the started-server child's
  stdout goes to a log file; the Node harnesses write one JSON line to a captured fd.
- No secrets in the diff; no paths outside the repo except the OS tempdir noted in N2 and the sanctioned venv
  python.
- No test changed from "answered" to "refused/fails"; no assertion weakened (VER-3): every conversion runs strictly
  more code than the pin it replaces (the real reader/request path/parser/header/server/start command over fakes),
  and the two deletions are covered by the behaviour tests named above.
- GPU tests owed to the manager: none from this job - it adds and runs none (REPORT section 5 agrees, and the
  pass-2 fix adds none). The engine-side pins listed "remains for -b" are the ones that need P1 item 8's
  saguaro-fake or a card; they are listed in REPORT section 1 (rows 54 included) for -b. The bench-pipeline
  harness, if green-lit, must mock every card-touching path (S.gpus(), MB.machine_quiet) before it may run on this
  box.

## What the fix needs (narrow - a manager decision, not coder work; unchanged from the second pass)

The coder has completed everything an unattended run can: all convertible pins are converted, all five first-review
findings and the second-review nit are fixed and verified, the list is complete in-criterion, and this pass found
no code defect and no new conformance gap. What remains is exactly the second-pass fix item, and both of its paths
are manager acts:

1. Either issue the Ken PLAN-UPDATE moving rows 45-47 (and settling their scope: saguaro.py sits at the repo root,
   neither serve/ nor tools/), the lints-by-design (rows 3, 34, 35, 49, 53 - onto the P1 items 9/11 machinery) and
   the engine-side pins (onto -b / item 8) explicitly - which also confirms the subject reading of item 2's
   "(the serve/ and tools/ ones)" - or green-light the bench-pipeline harness (mocked run_session / LearnedState /
   summarize-record over saguaro.py's bench()/bench_compare(), with every card-touching path mocked) as its own
   job.
2. Optionally fold N4 (the stale tools/ header count and the row-52 method-count arithmetic) into the next report
   touch; N2/N3 are observations, no action owed.

With either decision recorded, this job is MERGE: there is no code defect left in the diff.