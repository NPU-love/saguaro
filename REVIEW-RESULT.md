# REVIEW-RESULT - p1-behaviour-tests-a (second pass, over the fix pass)

Verdict: FIX-FIRST

Scope reviewed: `git diff 03991d8aa7260178d0bd328d8dad13b285ba5427..HEAD` (15 commits, ea9287a376..f350a8ba9a -
the original job plus the fix pass that answers the first REVIEW-RESULT, verdict FIX-FIRST at 66f52c9213) against
PLAN-p1-behaviour-tests-a.md, REPORT-p1-behaviour-tests-a.md and FIX-REPORT.md. The diff touches 7 test files and
the three agent reports only - no product code.

The fix pass is real and good: every finding of the first review that an unattended coder could act on is FIXED and
I verified each fix in the code and by re-running - F1's convertible rows (28, 50, 43), F2 (both missing pins
listed, row 55 converted), F3 (the pump thread now puts through the counting view), F4 (the tautological `states`
field replaced by the page's own rendered figures), F5 (the env-helper fixture loops five names). All 11 named
modules re-run one at a time, CPU only, with exactly the counts REPORT section 3 claims. The verdict is FIX-FIRST
on plan conformance alone, and the remaining gap is NOT coder work: rows 45-47 and the lints-by-design are still
deferred without the Ken PLAN-UPDATE that VER-6 requires for a deferral, and the coder's own FIX-REPORT says so
("a coder-side deferral does not satisfy item 2 (VER-6), and none is claimed here"). The fix this verdict needs is
a manager decision (PLAN-UPDATE, or green-lighting the bench-pipeline harness as its own job), not another coder
pass - the coder has exhausted what an unattended run can do. See "What the fix needs".

Rules checked: none touched

(The diff is test-only; no SPEC product rule's behaviour changes. Process rules applied in this review: VER-6 plan
conformance - the table below; VER-3 no-weakening and VER-1 @rule tags - checked, clean, see below.)

## Plan conformance

The plan (PLAN-p1-behaviour-tests-a.md:1) names no PLAN-UPDATE or RCA as binding; it cites ref/PLAN-migration.md P1
item 7 (ref/PLAN-migration.md:132, "The ~45 source-text tests become behaviour tests (M x2)" - the -a/-b split this
job is the first half of). Item 2's parenthetical "(the serve/ and tools/ ones)" reads on the SUBJECT code the pin
guards (every listed test file already lives under serve/ or tools/, so a file-location reading would leave -b
nothing to do): -a converts pins over serve/ and tools/ code, -b takes the engine-side pins, which item 8's
gpu::fake/saguaro-fake is what makes convertible. I review under that reading; if the manager meant otherwise,
every engine-side row of REPORT section 1 becomes a deferred required item too.

| # | Required item | Status |
|---|---|---|
| 1 | List every test that asserts on SOURCE TEXT (greps/regexes over .py/.cpp/.cu files instead of running code); expect ~45 | DONE (ea9287a376, completed by 83aaa247b9). REPORT section 1: 55 rows / 57 test methods, 47 pure source-text by its own criteria - within "~45". The first review's two misses (rows 54, 55) are now listed with dispositions. My independent re-scan (inspect.getsource, read_text/open over source extensions, rglob scans in every test module) found no further in-criterion miss; one out-of-criterion candidate - N1 below. |
| 2 | Convert the first half (the serve/ and tools/ ones) into behaviour tests that run the code with fakes; each converted test keeps its @rule tag | PARTIAL - the FIX-FIRST trigger, manager-action remainder. DONE: 14 pins converted or deleted, each verified to run real code (commits 03042be156, 0edc2aa44f, cc59285022, 0286043169, f7c8d0b3f1, 7438b14c9f; fix pass dd31760adc row 28, 34a662fe23 row 50, 6b8acf1188 row 43, 83aaa247b9 row 55). The @rule-tag half is vacuous: verified no @rule markers, no spec.lock and no tools/spec/ anywhere in the tree (P0 item 1 not landed), as REPORT states. MISSING (deferred, no PLAN-UPDATE): rows 45-47 (the three bench-orchestrator getsource pins over saguaro.py's bench()/bench_compare() - tools/test_bench.py:1114, tools/test_bench.py:1176, tools/test_maya_bench_compare.py:74) and the lints-by-design with serve//tools/ subjects (rows 3, 34, 49); the first review accepted the lints as a category error "provided Ken's PLAN-UPDATE says so" - it does not exist, and the coder cannot issue one. Rows 45-47's subject (saguaro.py) sits at the repo root, so whether they are even in -a's scope is a scope question for the same PLAN-UPDATE to settle. NOT a violation under the subject reading: the engine-side pins (rows 1, 2, 6-17, 23-26, 33, 39-41, 48, 51-52, 54) are -b's share by the plan's own split; none was deleted (plan item 3 honoured). |
| 3 | Delete a source-text test only when its behaviour test exists | DONE (03042be156). The only two deletions (serve/test_read_heartbeat.py EngineSideContract's driver pin over qfn_engine.py and server+page pin over server.py/monitor.js) name their covering behaviour tests, and I re-verified them: DriverReadLive (serve/test_read_heartbeat.py:63) runs the real QfnEngine._rhb over fake RHB/BRP/BRA lines and asserts the per-reader read_live; LiveEverySecond (serve/test_read_heartbeat.py:~241) runs the real Service.metrics() over fake beats and asserts read_states plus the row's read_stage/read_done/read_new/read_reused (serve/test_read_heartbeat.py:278-281, 358-359); the monitor.js half is covered by serve/test_dashboard.py:2047, which after F4 asserts the page's own rendered figures. No other source-text test was deleted (diff confirms). |
| 4 | REPORT-p1-behaviour-tests-a.md: the full list, which were converted, which remain for -b, "Rules checked". No GPU | DONE (66f52c9213, updated by the fix pass and f350a8ba9a). Sections 1-6 present, per-row dispositions, fix-pass section, "Rules checked" section. Counts verified by my re-runs (table below). No-GPU verified (below). The list inherits item 1's status (done, minus N1). |

Parent item 7 (ref/PLAN-migration.md:132): first half delivered except the deferred rows above; -b not started
(outside this job).

## The first review's findings - all actionable ones verified FIXED

- F1 rows 28/50/43 (convertible): FIXED and verified running. Row 28 - tools/test_direct_read.py:176
  test_ling_sys_direct_reader_reads_exact_spans host-compiles a fixture TU against the real src/ling/ling_sys.hpp
  (the hooks it uses - open_direct_refused_for_test, force_direct_read_refusal_for_test, read_span, direct_active -
  exist at src/ling/ling_sys.hpp:377-458) and runs the real DirectGgufReader over a real file: ran, 6 OK. Row 50 -
  tools/test_page_check.py:213 test_pages_match_the_app renders each PAGES view under Node with the real preact and
  drives the real app.js route(): ran, 13 OK (the chromium RealPage ran too). Row 43 - tools/test_update_cli.py:1088
  starts the real server (mock engine, SAGUARO_SUPERVISOR set) over a stale-stamp fixture and asserts the start log
  and /health: ran, 53 OK; the fixture is saved/restored and removed (build/ does not exist after the run -
  verified). Row 55 - tools/card_tests/test_page_load.py:453: ran, 35 OK (1 pre-existing skip).
- F2 (list misses): FIXED (83aaa247b9) - rows 54 and 55 listed; 55 converted rather than deferred (it is tools/,
  same family as row 50). Accepted.
- F3 (queue test did not exercise its named property): FIXED (4b059e93ad) - serve/test_read_rate.py:613 now puts
  through eng.slot_q[slot] from a pump thread WHILE the _ReadCounted view stands (the view is installed at
  serve/server.py:12581-12582 on the generator's first advance; the put-forwarding is __getattr__ at
  serve/server.py:12516-12517), records saw_view and fails loudly if the timing assumption breaks. Ran, 35 OK.
- F4 (tautological `states`): FIXED (79b241bde9) - serve/test_dashboard.py:2047 now asserts the rendered page's
  "staging · " + compact(1200) / compact(5600) figures and the Prefill slot's "–" off live.read_states (the
  consumption at serve/web/monitor.js:174-176, 295). Ran, 103 OK. The report's overstated sentence corrected.
- F5 (env-helper one name): FIXED (ba15868dc8) - tools/test_engine_env_names.py:48's fixture loops DS4_READ_HELP,
  DS4_BORROW, HY4_HOT, HY4_SLOT_GB, GLM_SPLIT: prefixed answers, bare never, unset nothing. Ran, 8 OK (compiled,
  not skipped - c++ present).
- F1's non-convertible remainder (rows 45-47, engine pins, lints): NOT resolved by the fix pass - surfaced for the
  manager with reasons (FIX-REPORT F1 items 4-6). This is the sole driver of the verdict; see below.

## Findings by severity

### F1' (major, plan conformance - carried, now a manager decision): deferred rows lack the required PLAN-UPDATE

Rows 45-47 (the bench-orchestrator getsource pins) and the lints-by-design (rows 3, 34, 49 - and 35/53 if the
manager reads item 2 as file-location) remain deferred to -b / the lint machinery with no Ken PLAN-UPDATE. Per the
brief and VER-6 (ref/SPEC-saguaro.md:293) a deferred required item is FIX-FIRST whatever the reason, and the
coder's own FIX-REPORT concedes the deferral does not satisfy item 2. What the fix pass could NOT do, and why that
is credible: (a) the bench-pipeline harness would need ~15 module-level mocks over saguaro.py's ~15k lines, and the
quiet-check / card-enumeration paths (S.gpus(), MB.machine_quiet) read this machine's card state - on a box whose
cards serve other work a missed mock is a real GPU probe, so the risk the coder cites is genuine, not convenience;
(b) a Ken PLAN-UPDATE is a manager act an unattended run cannot obtain, and the coder refused to fake one
(FIX-REPORT:54-57, 70-76). The engine-side pins are NOT part of this finding under the subject reading above - they
are -b's share by the plan's own split and item 8; the manager should simply confirm the split in the same
PLAN-UPDATE. The fix is one manager decision, stated in "What the fix needs".

### N1 (nit): one out-of-criterion source-text pin the list does not carry

serve/test_conv_titles_ui.py:210 ConvTitleStyles.test_the_group_styles_carry_both_themes reads serve/web/monitor.css
and tokens.css and asserts selectors/token counts over their text. CSS is outside the plan's criterion (".py/.cpp/.cu
files") and the report's (.py/.cpp/.cu/.hpp/.js), so it is not a miss against them - but the report DOES list its
comparable web-asset checks (rows 3-5, "asset check; remains"), so for -b's worklist completeness it should be added
as one more "remains (asset check)" row (48 pure). No conversion owed; the verdict does not turn on it.

### N2 (observation): three new harnesses write their temp files to the OS tempdir, not scratch/

tools/test_page_check.py:227, tools/card_tests/test_page_load.py:460 and tools/test_bench.py:976's test use
tempfile.TemporaryDirectory() without dir=scratch (the OS default), while the fix pass's other harnesses
(tools/test_direct_read.py:176, tools/test_engine_env_names.py:48, tools/test_update_cli.py:1088) use dir=scratch.
Standard repo-wide practice (the first review accepted it) and the files are tiny and self-removing; noted only for
consistency's sake.

### N3 (observation): the started-server test borrows build/MAYA-BUILD.json

tools/test_update_cli.py:1088 saves and restores any pre-existing build/MAYA-BUILD.json and removes its fixture in
a finally block (verified: build/ does not exist after the run). Only a SIGKILL between write and restore could
leave a stale stamp behind; acceptable for a test that must run where no build exists.

## Checks that came back clean

- Diff scope: 7 test files + REPORT/FIX-REPORT/REVIEW-RESULT only. Product code byte-identical - verified empty
  diff for serve/qfn_engine.py, serve/server.py, saguaro.py, tools/maya_bench.py, serve/web/, include/, engines/,
  src/. The feature-OFF path is unchanged by construction. The generated serve/qfn_engine.py was not touched, so no
  extract_qfn_engine.py run was due.
- Tests re-run (this review, one module at a time, /opt/llm/saguaro/.venv/bin/python, CPU only), counts matching
  REPORT section 3 exactly: serve.test_read_heartbeat 17 OK; serve.test_dashboard 103 OK (the F4 render test ran,
  not skipped); serve.test_read_rate 35 OK (the F3 pump test ran); tools.test_engine_env_names 8 OK (the F5
  fixture compiled and ran, not skipped); tools.test_setup_clangcl 29 OK; tools.test_tuning_doc 3 OK (saguaro.py
  --help subprocess, rc 0, 0.5 s); tools.test_bench 80 OK (the start_command conversion ran); tools.test_direct_read
  6 OK (the row-28 TU compiled and ran); tools.test_page_check 13 OK (the row-50 Node render + the mock-engine
  chromium RealPage ran); tools.card_tests.test_page_load 35 OK, 1 skipped (the pre-existing sandboxed-browser
  RealStaticPage skip); tools.test_update_cli 53 OK (the row-43 started mock server answered /health).
- No GPU: nothing built with CUDA/HIP, no engine run, no nvidia-smi. The host compiler (c++) compiled only the two
  CPU-only fixture TUs; Node renders are CPU; the server runs with --engine mock (the tools' own fake);
  saguaro.py --help and the --check flow run import-only with check_pc/say faked and SAGUARO_SH set (no re-exec, no
  card probed); the bench start_command subprocess imports serve.server and builds cmd/env without starting an
  engine.
- @rule tags: verified none exist anywhere in the tree (no @rule markers, no spec.lock, no tools/spec/) - P0 item 1
  not landed; "keeps its @rule tag" is vacuous, as REPORT states.
- No nested acquire of a non-reentrant lock, no new shared-state threads, no stdout interleaving: the F3 pump
  thread only calls queue put (thread-safe, forwarded through the view's __getattr__ to the real queue); the
  counting callbacks (_note_read/_read_start) run on the main thread only; the started-server child's stdout goes
  to a log file; the Node harnesses write one JSON line to a captured fd.
- No secrets in the diff; no paths outside the repo except the OS tempdir noted in N2 and the sanctioned venv
  python.
- No test changed from "answered" to "refused/fails"; no assertion weakened (VER-3): every conversion runs strictly
  more code than the pin it replaces (the real reader/request path/parser/header/server/start command over fakes),
  and the two deletions are covered by the behaviour tests named above.
- GPU tests owed to the manager: none from this job - it adds and runs none (REPORT section 5 agrees, and the fix
  pass adds none). The engine-side pins listed "remains for -b" are the ones that need P1 item 8's saguaro-fake or
  a card; they are listed in REPORT section 1 (rows 54 included) for -b.

## What the fix needs (narrow - a manager decision, not coder work)

The coder has completed everything an unattended run can: all convertible pins are converted, all five first-review
findings are fixed and verified, the list is complete in-criterion. What remains is exactly the first review's fix
item 3, and both of its paths are manager acts:

1. Either issue the Ken PLAN-UPDATE moving rows 45-47 (and settling their scope: saguaro.py sits at the repo root,
   neither serve/ nor tools/), the lints-by-design (rows 3, 34, 35, 49, 53 - onto the P1 items 9/11 machinery) and
   the engine-side pins (onto -b / item 8) explicitly - which also confirms the subject reading of item 2's
   "(the serve/ and tools/ ones)" - or green-light the bench-pipeline harness (mocked run_session / LearnedState /
   summarize-record over saguaro.py's bench()/bench_compare(), with every card-touching path mocked) as its own job.
2. Optionally fold N1 (the CSS row into the list) into the next report touch; N2/N3 are observations, no action owed.

With either decision recorded, this job is MERGE: there is no code defect left in the diff.