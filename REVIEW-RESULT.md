# REVIEW-RESULT - p1-behaviour-tests-a (pass-11 review)

**Verdict: FIX-FIRST** (plan conformance only - the same manager decision the second through tenth passes
owed, unchanged; no code defect stands between this job and MERGE).

Read-only review of `git diff 03991d8aa7260178d0bd328d8dad13b285ba5427..HEAD` (40 commits: the original
job + the fix pass + the ten review passes and the fix reports between them; HEAD bd0f28b47d, the coder's
pass-12 fix report) against PLAN-p1-behaviour-tests-a.md, REPORT-p1-behaviour-tests-a.md and FIX-REPORT.md.

Since the pass-10 review (7b9fc9cc96) exactly one commit touches the tree - bd0f28b47d, FIX-REPORT.md
rewritten, docs only; the product tree is byte-identical over the whole range (empty diff for
serve/qfn_engine.py, serve/server.py, saguaro.py, tools/maya_bench.py, serve/web/, include/, engines/,
src/, configs/, docs/; the generated serve/qfn_engine.py has a 0-line diff, so no generator run is due -
tools/saguaro/extract_qfn_engine.py does not exist in this tree and the file's own header states it is the
source).

## Plan conformance (VER-6, ref/SPEC-saguaro.md:293 - the brief's binding clause)

| PLAN item | Status |
|---|---|
| 1. List every source-text test, expect ~45 | **done** - ea9287a376 (list) + REPORT section 1: 56 rows / 62 test methods counted literally, 53 pure source-text methods once the 4 hybrids (rows 29-32) and the 5 lints-by-design (rows 3, 34, 35, 49, 53) are set aside; the report's own counts re-verified (row 26's two at serve/test_turbo.py:37/:47, row 52's six at tools/test_crash_trace_page_parity.py:114-197); N4/N5/N6 fixed at b047b3ca68, dc7e23a5ab, 91a016e8e7 - all re-verified. |
| 2. Convert the first half (serve/ and tools/) into behaviour tests that run the code with fakes; each converted test keeps its @rule tag | **PARTIAL - MISSING for rows 45-47 and the five lints-by-design; deferred by the coder without the required PLAN-UPDATE -> FIX-FIRST** (finding F1' below). Done for every serve/ and tools/ test that can run today without an engine: 14 conversions/deletions across commits 03042be156, 0edc2aa44f, cc59285022, 0286043169, f7c8d0b3f1, 7438b14c9f, dd31760adc, 34a662fe23, 83aaa247b9, 6b8acf1188 + fixes 4b059e93ad, 79b241bde9, ba15868dc8 - each re-run green this pass. The @rule-tag clause is vacuous: no @rule markers, no spec.lock, no tools/spec/ exist in this tree (P0 item 1 not landed); conversions keep docstrings and "(was a pin over ...; P1 item 7: it runs ...)" notes instead. |
| 3. Delete a source-text test only when its behaviour test exists | **done** - the diff removes exactly six `def test_` lines: two outright deletions, both covered by behaviour tests that stand (DriverReadLive, serve/test_read_heartbeat.py:63, runs the real QfnEngine._rhb; LiveEverySecond, serve/test_read_heartbeat.py:241, runs the real Service.metrics()) + four in-place conversions (serve/test_read_rate.py:613/:660, tools/card_tests/test_page_load.py:453, tools/test_direct_read.py:176, tools/test_update_cli.py:1088). No source-text test deleted without a behaviour test; no weakening, no "answered"->"refused" (VER-3 not engaged). |
| 4. REPORT: full list, converted, remain for -b, "Rules checked" | **done** - REPORT sections 1-6 present; section 3's table now carries 11 rows for the 11 modules (the duplicate tools.test_engine_env_names row folded at 91a016e8e7 - verified). |

Per the binding clause, a required item "deferred" by the coder is FIX-FIRST whatever the reason given -
rows 45-47 and the lints-by-design are deferred in REPORT section 1 ("remains for -b") and section 2
without a Ken-signed PLAN-UPDATE or DECISIONS entry, so the verdict is FIX-FIRST on item 2 alone.

## Findings

### F1' (major, the FIX-FIRST driver) - rows 45-47 and the five lints-by-design deferred without the required PLAN-UPDATE

The three bench-orchestrator getsource pins stand, re-read this pass: tools/test_bench.py:1114
(test_compare_uses_this_builds_builder_not_the_others, over `inspect.getsource(maya.bench_compare)`),
tools/test_bench.py:1176 (test_the_plain_bench_wires_it_and_removes_the_folder, over
`inspect.getsource(maya.bench)`), tools/test_maya_bench_compare.py:74
(test_compare_gives_every_session_a_fresh_folder). "maya" is saguaro.py in both files (`import saguaro as
maya` at tools/test_bench.py:17 and tools/test_maya_bench_compare.py:18). The five lints-by-design (rows
3, 34, 35, 49, 53) likewise stand as source scans.

No PLAN-UPDATE exists anywhere in the tree (git ls-files re-checked, zero matches) and ref/DECISIONS.md
carries no entry for this job (latest D-039, the unrelated round-4 sign-off; VER-5, ref/SPEC-saguaro.md:292
- the manager records, Ken alone signs, so even an unsigned coder proposal is not an entry). The coder's
FIX-REPORT (bd0f28b47d) correctly classifies the fix as a manager decision and declines to fabricate a
PLAN-UPDATE or build the harness un-green-lit on this card-serving box - verified accurate this pass,
including the harness risk: saguaro.py is 15,455 lines and bench()/bench_compare() call MB.machine_quiet
(saguaro.py:7711), S.amd_gpus()/S.intel_gpus() (:7745, second intel path :7750) and MB.run_session
(:7765) - every cited line re-read and shown to carry the call; a missed mock among the ~15 module-level
ones is a real GPU probe on a box whose cards serve other work.

**What would make this MERGE (one manager act, either path):**
(a) a Ken-signed PLAN-UPDATE (or DECISIONS.md entry) accepting the deferral of rows 45-47 - settling their
scope (saguaro.py sits at the repo root, arguably neither serve/ nor tools/ under item 2's "(the serve/ and
tools/ ones)" parenthetical) - and of the five lints-by-design onto the P1 items 9/11 lint machinery; with
that recorded this job is MERGE, since no code defect stands between it and MERGE. Or (b) an explicit
green-light of the bench-pipeline harness as its own job, with EVERY card-touching path in bench()/
bench_compare() mocked (S.gpus(), S.amd_gpus(), S.intel_gpus(), MB.machine_quiet at saguaro.py:7711,
:7745, :7750, then run_session/LearnedState/summarize at :7765/:7916/:7936/:7769/:7957) before any run on
this box, and tools.test_maya_bench_compare added to the runnable set (it is not among REPORT section 3's
eleven named modules, so a converted row 47 could not be run/verified under this job's constraints and item
3 could not be honestly satisfied without one).

### N2 (nit, carried waived - no action owed)

Three new harnesses use a bare `TemporaryDirectory()` (OS tempdir) instead of scratch/ (serve/test_read_rate.py,
serve/test_dashboard.py's Node harness, tools/test_update_cli.py:1088's server test - the update_cli test's
own temp files are under scratch/). Standard repo-wide practice (589 bare uses against 26 passing dir=
across the serve/ and tools/ tests), self-removing tiny files; changing dir= at three sites would force
re-running 128 tests for a consistency note. Waived as in the prior passes.

### N3 (nit, carried waived - no action owed)

tools/test_update_cli.py:1088's started-server test borrows build/MAYA-BUILD.json as a stale-stamp fixture
(gitignored). Re-verified: the stamp is saved and restored in a finally block, build/ rmdir'd if the test
made it, the log unlinked; build/ confirmed absent after this pass's run of the module.

## Verification performed this pass (all CPU-only, no GPU)

- Tree state: `git status` clean at start and end; since the pass-10 review only FIX-REPORT.md changed
  (docs only), so the pass-10 review's re-runs and mine apply to this exact product tree; product diff over
  03991d8..HEAD empty for every product path listed above.
- All 11 named modules re-run one at a time with /opt/llm/saguaro/.venv/bin/python, counts matching REPORT
  section 3 exactly: serve.test_read_heartbeat 17 OK, serve.test_dashboard 103 OK, serve.test_read_rate 35
  OK, tools.test_engine_env_names 8 OK (the host-compile fixture ran, not skipped), tools.test_setup_clangcl
  29 OK, tools.test_tuning_doc 3 OK, tools.test_bench 80 OK, tools.test_direct_read 6 OK (the
  host-compiled DirectGgufReader ran), tools.test_page_check 13 OK (the Node render + route test and the
  chromium RealPage ran), tools.card_tests.test_page_load 35 OK + 1 skip (the pre-existing
  sandboxed-browser RealStaticPage skip - environment-dependent, as prior passes found),
  tools.test_update_cli 53 OK; build/ gone after test_update_cli.
- Conversions spot-verified to run real code, not text: serve/test_read_rate.py:613 the pump thread puts
  through eng.slot_q[slot] WHILE the _ReadCounted view stands (the saw_view assertion fails loudly if the
  timing breaks) with the count and queue-restoration assertions; serve/test_dashboard.py:2047 the page's
  own rendered "staging · " figures (compact() of 1200/5600) and the Prefill slot's "-" off live.read_states
  (the F4 fix - no tautological fixture read); tools/test_engine_env_names.py:48 the fixture TU loops five
  names (DS4_READ_HELP, DS4_BORROW, HY4_HOT, HY4_SLOT_GB, GLM_SPLIT); tools/test_direct_read.py:176 the real
  ling::sys::DirectGgufReader over a real file with both refusal paths; tools/test_update_cli.py:1088 the
  real server started (mock engine, no GPU, SAGUARO_SUPERVISOR) over the saved/restored stamp fixture.
- Item 3 re-derived from the diff: exactly six removed `def test_` lines (two covered deletions + four
  in-place conversions), five added - no test weakened, none changed from answered to refused/fails.
- Locks/threads/stdout: the one new thread (the pump) joins with a timeout; no nested acquire of a
  non-reentrant lock in added lines; no stdout-interleaving risk (the server test captures the subprocess
  log to a file). Feature-OFF behaviour unchanged trivially - the diff is test- and docs-only.
- Generated file: serve/qfn_engine.py 0-line diff over the whole range; no manual edit, no generator run
  due (the extractor tool does not exist in this tree; the file is its own source per its header).
- No secrets and no paths outside the repo in the diff (the only absolute path named is the sanctioned venv
  python in docstrings/test harnesses); no GPU code built or run.
- tools/review_lint.py and plans/arch-next/SPEC-saguaro.md do not exist in this tree (the spec is
  ref/SPEC-saguaro.md; VER-1..VER-6 at :288-293, re-read).

## GPU tests owed to the manager

None from this job: it adds no GPU test and runs none (REPORT section 5, re-verified). The engine-side pins
listed "remains for -b" in REPORT section 1 (rows 1, 2, 6-17, 23-26, 33, 39-41, 48, 51-52, 54) need P1 item
8's gpu::fake / models/fake / saguaro-fake or a card; they are listed there for -b and untouched. If the
bench-pipeline harness (rows 45-47) is green-lit, it must mock every card-touching path (saguaro.py:7711,
:7745, :7750 above) before running on this box.

Rules checked: none touched (test-only diff; no @rule tags or spec.lock in the tree - P0 item 1 not landed,
VER-1/VER-3 not engaged; VER-3 checked for weakening anyway - none; VER-5/VER-6 plan conformance carried
out by this file).