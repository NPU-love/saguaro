# REVIEW-RESULT - p1-behaviour-tests-a (fifth pass, over the pass-4 fix)

Verdict: FIX-FIRST

Scope reviewed: `git diff 03991d8aa7260178d0bd328d8dad13b285ba5427..HEAD` (24 commits, ea9287a376..ccdc34d6e9 -
the original job, the fix pass, the four review passes and the fix reports between them) against
PLAN-p1-behaviour-tests-a.md, REPORT-p1-behaviour-tests-a.md and FIX-REPORT.md. Since the fourth-pass review
(821bb60574) exactly one commit touches the tree - ccdc34d6e9, FIX-REPORT.md rewritten (91+/84-), docs only;
no test, tool or product code changed, and I re-verified the product tree is byte-identical (empty diff for
serve/qfn_engine.py, serve/server.py, saguaro.py, tools/maya_bench.py, serve/web/, include/, engines/, src/,
configs/, docs/; serve/qfn_engine.py's diff is 0 lines, so no extract_qfn_engine.py run is due). The whole diff
touches 11 test files and the agent reports only; the feature-OFF path is unchanged by construction.

The fourth-pass verdict was FIX-FIRST on plan conformance alone, classified there as a manager decision, not
coder work: the Ken PLAN-UPDATE that VER-6 requires for a deferral (ref/SPEC-saguaro.md:293), or a green-light
of the bench-pipeline harness. Neither has landed since - no PLAN-UPDATE file exists anywhere in the tree
(searched this pass), ref/DECISIONS.md carries no entry for this job (its latest, D-039, is the unrelated
round-4 sign-off), and the coder's pass-4 FIX-REPORT (ccdc34d6e9) re-states both decision paths for the manager
without faking either or building the harness un-green-lit, which is correct. Per the brief's binding clause a
required item missing or "deferred" is FIX-FIRST whatever the reason given, so the verdict carries: FIX-FIRST.
The pass-4 review found no defect and no new gap; this pass re-verified its ground facts independently (below)
and found no new finding of any severity. Everything an unattended coder run can do is done and re-verified
here; the remaining gap is exactly the manager decision, restated in "What the fix needs".

Rules checked: none touched

(The diff is test-only; no SPEC product rule's behaviour changes - VER-1/VER-3 are not engaged: re-verified no
@rule markers, no spec.lock and no tools/spec/ anywhere in the tree (P0 item 1 not landed), no test changed from
"answered" to "refused/fails", no assertion weakened. Process rule applied in this review: VER-6 plan conformance
(ref/SPEC-saguaro.md:293) - the table below.)

## Plan conformance

The plan (PLAN-p1-behaviour-tests-a.md:1) names no PLAN-UPDATE or RCA as binding; it cites ref/PLAN-migration.md
P1 item 7 (ref/PLAN-migration.md:132, "The ~45 source-text tests become behaviour tests (M x2)" - the -a/-b split
this job is the first half of). Item 2's parenthetical "(the serve/ and tools/ ones)" reads on the SUBJECT code
the pin guards (every listed test file already lives under serve/ or tools/, so a file-location reading would
leave -b nothing to do): -a converts pins over serve/ and tools/ code, -b takes the engine-side pins, which item
8's gpu::fake/saguaro-fake is what makes convertible. I review under that reading, as the second- through
fourth-pass reviews did; if the manager meant otherwise, every engine-side row of REPORT section 1 becomes a
deferred required item too.

| # | Required item | Status |
|---|---|---|
| 1 | List every test that asserts on SOURCE TEXT (greps/regexes over .py/.cpp/.cu files instead of running code); expect ~45 | DONE (ea9287a376, completed by 83aaa247b9, 5b7f91aa1e and b047b3ca68). REPORT section 1 carries the literal, self-consistent counts verified by the third and fourth passes and unchanged since: 56 numbered rows (28 serve/ + 28 tools/, both table headers match their rows) = 62 test methods counted literally (54 single-test rows carry one each, row 26 carries two - serve/test_turbo.py:37 and :47 - row 52 carries six - tools/test_crash_trace_page_parity.py:115/125/151/163/179/197), and 53 pure source-text methods once the 4 hybrids (rows 29-32) and the 5 lints-by-design (rows 3, 34, 35, 49, 53) are set aside, against the plan's "~45". The N1 row 56 (CSS pin, serve/test_conv_titles_ui.py:210) and the F2 rows 54/55 stand. |
| 2 | Convert the first half (the serve/ and tools/ ones) into behaviour tests that run the code with fakes; each converted test keeps its @rule tag | PARTIAL - the FIX-FIRST trigger, manager-action remainder. DONE: 14 pins converted or deleted, each verified to run real code (commits 03042be156, 0edc2aa44f, cc59285022, 0286043169, f7c8d0b3f1, 7438b14c9f; fix pass dd31760adc row 28, 34a662fe23 row 50, 6b8acf1188 row 43, 83aaa247b9 row 55); spot-checked again this pass, below. The @rule-tag half is vacuous: re-verified no @rule markers, no spec.lock, no tools/spec/ (P0 item 1 not landed), as REPORT states. MISSING (deferred, no PLAN-UPDATE): rows 45-47 (the three bench-orchestrator getsource pins over saguaro.py's bench()/bench_compare() - the getsource lines at tools/test_bench.py:1114, tools/test_bench.py:1176 and tools/test_maya_bench_compare.py:74, all still present, code re-checked at each line this pass) and the lints-by-design with serve//tools/ subjects (rows 3, 34, 49; 35/53 too under a file-location reading). The second-pass review accepted the lints as a category error "provided Ken's PLAN-UPDATE says so" - it does not exist, and the coder cannot issue one (FIX-REPORT F1'). Rows 45-47's subject (saguaro.py) sits at the repo root, so whether they are even in -a's scope is a scope question for the same PLAN-UPDATE to settle. NOT a violation under the subject reading: the engine-side pins (rows 1, 2, 6-17, 23-26, 33, 39-41, 48, 51-52, 54) are -b's share by the plan's own split; none was deleted (plan item 3 honoured). |
| 3 | Delete a source-text test only when its behaviour test exists | DONE (03042be156). The diff deletes exactly two source-text tests (serve/test_read_heartbeat.py's EngineSideContract driver pin over qfn_engine.py and server+page pin over server.py/monitor.js - re-verified this pass: those are the only two `def test_` lines the diff removes), and each names its covering behaviour test, re-verified this pass: DriverReadLive (serve/test_read_heartbeat.py:63) runs the real QfnEngine._rhb over fake RHB/BRP/BRA lines and asserts the per-reader read_live; LiveEverySecond (serve/test_read_heartbeat.py:241) runs the real Service.metrics() over fake beats and asserts read_states plus the row's read_stage/read_done/read_new/read_reused; the monitor.js half is covered by serve/test_dashboard.py:2047, which asserts the page's own rendered figures. No other source-text test was deleted. |
| 4 | REPORT-p1-behaviour-tests-a.md: the full list, which were converted, which remain for -b, "Rules checked". No GPU | DONE (66f52c9213, updated by f350a8ba9a, 5b7f91aa1e and b047b3ca68). Sections 1-6 present, per-row dispositions, the fix-pass section, section 4's "Rules checked" and section 5's GPU statement. Counts verified by my re-runs (below) and by the third-pass N4 arithmetic check. No-GPU verified (below). |

Parent item 7 (ref/PLAN-migration.md:132): first half delivered except the deferred rows above; -b not started
(outside this job).

## Since the fourth-pass review - what changed and what I verified this pass

- ccdc34d6e9 (FIX-REPORT.md rewrite, docs only) checked for accuracy against the tree, and its ground facts
  re-verified independently rather than taken on trust:
  - F1' stated NOT FIXED as a manager decision, with both decision paths (the Ken PLAN-UPDATE, or the
    green-lit bench-pipeline harness) written for the manager and no fake decision issued - correct posture, and
    consistent with what the second- through fourth-pass reviews required.
  - The three getsource pins re-checked at the cited lines: tools/test_bench.py:1114
    (test_compare_uses_this_builds_builder_not_the_others, over maya.bench_compare's source),
    tools/test_bench.py:1176 (test_the_plain_bench_wires_it_and_removes_the_folder, over maya.bench's source),
    tools/test_maya_bench_compare.py:74 (test_compare_gives_every_session_a_fresh_folder, over
    maya.bench_compare's source).
  - The harness-risk claims re-checked line by line: saguaro.py is 15,455 lines (wc -l); bench() at :7656 and
    bench_compare() at :7886 call MB.machine_quiet (:7711), S.amd_gpus()/S.intel_gpus()/S.gpus() (:7745, :7750),
    MB.run_session (:7765, :7936), MB.LearnedState (:7916) and MB.summarize (:7769, :7957) - the card-enumeration
    and quiet-check paths read this machine's card state, so a missed mock among the ~15 module-level ones is a
    real GPU probe on this box. The risk the review calls "genuine, not convenience" stands.
  - No PLAN-UPDATE file anywhere in the tree; ref/DECISIONS.md's latest is D-039, the unrelated round-4
    sign-off; no entry for this job.
- All 11 modules REPORT section 3 names re-run by me this pass, one at a time, CPU only, with
  /opt/llm/saguaro/.venv/bin/python - counts match the report exactly: serve.test_read_heartbeat 17 OK;
  serve.test_dashboard 103 OK (the F4 render test ran, not skipped); serve.test_read_rate 35 OK (the F3 pump
  test ran); tools.test_engine_env_names 8 OK (the F5 fixture compiled and ran - no skip line);
  tools.test_setup_clangcl 29 OK; tools.test_tuning_doc 3 OK; tools.test_direct_read 6 OK (no skip - the host
  compile ran); tools.test_page_check 13 OK (the chromium RealPage ran); tools.test_bench 80 OK;
  tools.card_tests.test_page_load 35 OK, 1 skipped (verified: the pre-existing RealStaticPage sandboxed-browser
  skip, "the chromium here cannot reach a local http server"); tools.test_update_cli 53 OK. build/ does not
  exist after the run (the N3 stale-stamp fixture is removed, re-verified). The tree is clean after the runs.
- Conversions spot-verified to still exercise real code (no test code changed since the third pass, so this is
  a re-check, not a new audit): serve/test_read_rate.py:634-651's pump thread puts through eng.slot_q[slot]
  WHILE the _ReadCounted view stands and fails loudly if the timing assumption breaks (saw_view == [True] at
  :651); serve/test_dashboard.py:2047's Node render asserts the page's own rendered "staging · " figures and
  the Prefill slot's "–" off live.read_states (the F4 fix stands); tools/test_engine_env_names.py:63's fixture
  loops the five names (DS4_READ_HELP, DS4_BORROW, HY4_HOT, HY4_SLOT_GB, GLM_SPLIT); the two deletions' covering
  tests exist at serve/test_read_heartbeat.py:63 and :241.
- Rows 45-47 re-checked still getsource pins (above); the lints-by-design untouched. git log 821bb60574..HEAD
  touches only FIX-REPORT.md - no test, tool or product code and no REPORT text changed since the fourth-pass
  review.

## Findings by severity

### F1' (major, plan conformance - carried, unchanged: a manager decision)

Rows 45-47 (the bench-orchestrator getsource pins at tools/test_bench.py:1114, tools/test_bench.py:1176 and
tools/test_maya_bench_compare.py:74) and the lints-by-design (rows 3, 34, 49 - and 35/53 if the manager reads
item 2 as file-location) remain deferred to -b / the lint machinery with no Ken PLAN-UPDATE. Per the brief and
VER-6 (ref/SPEC-saguaro.md:293) a deferred required item is FIX-FIRST whatever the reason, and the coder's
FIX-REPORT concedes the deferral does not satisfy item 2. What the coder cannot do, and why that is credible
(unchanged from the second- through fourth-pass reviews): (a) the bench-pipeline harness would need ~15
module-level mocks over saguaro.py's 15,455 lines, and the quiet-check / card-enumeration paths
(S.gpus(), S.amd_gpus(), S.intel_gpus(), MB.machine_quiet - saguaro.py:7711, :7745, :7750) read this machine's
card state - on a box whose cards serve other work a missed mock is a real GPU probe, so the risk is genuine,
not convenience; (b) a Ken PLAN-UPDATE is a manager act an unattended run cannot obtain, and the coder refused
to fake one. The engine-side pins are NOT part of this finding under the subject reading above - they are -b's
share by the plan's own split and item 8; the manager should confirm the split in the same PLAN-UPDATE. The fix
is one manager decision, stated in "What the fix needs".

### N2 (observation, carried, waived): three harnesses write their temp files to the OS tempdir, not scratch/

tools/test_page_check.py:227, tools/card_tests/test_page_load.py:460 and tools/test_bench.py:976's test use
tempfile.TemporaryDirectory() without dir=scratch (the OS default; tools/test_bench.py:982 re-checked this
pass), while the fix pass's other harnesses (tools/test_direct_read.py:176, tools/test_engine_env_names.py:48,
tools/test_update_cli.py:1088) use dir=scratch. Standard repo-wide practice, tiny self-removing files; the
second-pass review waived it and the coder's refusal to change it is consistent with that waiver. No action
owed.

### N3 (observation, carried, waived): the started-server test borrows build/MAYA-BUILD.json

tools/test_update_cli.py:1088 saves and restores any pre-existing build/MAYA-BUILD.json and removes its fixture
in a finally block (re-verified this pass: build/ does not exist after my run of the module). Only a SIGKILL
between write and restore could leave a stale stamp behind; acceptable, as the second-pass review found. No
action owed.

No new findings this pass: the one commit since the fourth-pass review is docs-only and accurate, and my
independent re-verification (diff scope, FIX-REPORT ground facts, module runs, conversions, pins) found no
defect and no new conformance gap.

## Checks that came back clean

- Diff scope: 11 test files + the agent reports only. Product code byte-identical - verified empty diff for
  serve/qfn_engine.py, serve/server.py, saguaro.py, tools/maya_bench.py, serve/web/, include/, engines/, src/,
  configs/, docs/. The feature-OFF path is unchanged by construction. The generated serve/qfn_engine.py was not
  touched, so no extract_qfn_engine.py run was due.
- Tests re-run (this review, one module at a time, /opt/llm/saguaro/.venv/bin/python, CPU only), counts matching
  REPORT section 3 exactly - see the list under "Since the fourth-pass review" above.
- No GPU: nothing built with CUDA/HIP, no engine run, no nvidia-smi. The host compiler compiled only the
  CPU-only fixture TUs (test_direct_read's, test_engine_env_names'); Node renders are CPU; the server runs with
  --engine mock (the tools' own fake); saguaro.py --help and the --check flow run import-only with the PC check
  faked and SAGUARO_SH set (no re-exec, no card probed); the bench start_command subprocess builds cmd/env
  without starting an engine.
- @rule tags: verified none exist anywhere in the tree (no @rule markers, no spec.lock, no tools/spec/) - P0
  item 1 not landed; "keeps its @rule tag" is vacuous, as REPORT states.
- No nested acquire of a non-reentrant lock, no new shared-state threads, no stdout interleaving: the F3 pump
  thread (serve/test_read_rate.py:636) only calls queue put (thread-safe, forwarded through the view's
  __getattr__ to the real queue); the counting callbacks run on the main thread only; the started-server child's
  stdout goes to a log file; the Node harnesses write one JSON line to a captured fd.
- No secrets in the diff; no paths outside the repo except the OS tempdir noted in N2 and the sanctioned venv
  python.
- No test changed from "answered" to "refused/fails"; no assertion weakened (VER-3): every conversion runs
  strictly more code than the pin it replaces (the real reader/request path/parser/header/server/start command
  over fakes), and the two deletions are covered by the behaviour tests named above.
- GPU tests owed to the manager: none from this job - it adds and runs none (REPORT section 5 agrees). The
  engine-side pins listed "remains for -b" are the ones that need P1 item 8's saguaro-fake or a card; they are
  listed in REPORT section 1 (rows 54 included) for -b. The bench-pipeline harness, if green-lit, must mock
  every card-touching path (S.gpus(), S.amd_gpus(), S.intel_gpus(), MB.machine_quiet - saguaro.py:7711, :7745,
  :7750) before it may run on this box.

## What the fix needs (narrow - a manager decision, not coder work; unchanged from the second, third and fourth passes)

The coder has completed everything an unattended run can: all convertible pins are converted, every review
finding that is coder work (the five first-review findings, the second-review N1, the third-review N4) is fixed
and verified, the list is complete and its counts literal, and this pass found no code defect and no new
conformance gap. What remains is exactly the second-pass fix item, and both of its paths are manager acts:

1. Either issue the Ken PLAN-UPDATE moving rows 45-47 (and settling their scope: saguaro.py sits at the repo
   root, neither serve/ nor tools/), the lints-by-design (rows 3, 34, 35, 49, 53 - onto the P1 items 9/11
   machinery) and the engine-side pins (onto -b / item 8) explicitly - which also confirms the subject reading
   of item 2's "(the serve/ and tools/ ones)" - or green-light the bench-pipeline harness (mocked run_session /
   LearnedState / summarize-record over saguaro.py's bench()/bench_compare(), with every card-touching path
   mocked) as its own job.
2. Nothing else is owed: N4 is fixed; N2/N3 are observations, no action owed.

With either decision recorded, this job is MERGE: there is no code defect left in the diff.