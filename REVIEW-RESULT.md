# REVIEW-RESULT - p1-behaviour-tests-a (pass-15 review)

**Verdict: FIX-FIRST** (plan conformance only - the same manager decision the second through fourteenth
passes owed, unchanged; no code defect stands between this job and MERGE).

Read-only review of `git diff 03991d8aa7260178d0bd328d8dad13b285ba5427..HEAD` (48 commits: the original
job + the fix pass + the fourteen review passes and the fix reports between them; HEAD d4a11be3a9, the
coder's pass-16 fix report) against PLAN-p1-behaviour-tests-a.md, REPORT-p1-behaviour-tests-a.md and
FIX-REPORT.md.

Since the pass-14 review (683a643c78) exactly one commit touches the tree - d4a11be3a9, FIX-REPORT.md
rewritten, docs only; the product tree is byte-identical over the whole range (empty diff for
serve/qfn_engine.py, serve/server.py, saguaro.py, tools/maya_bench.py, serve/web/, include/, engines/,
src/, configs/, docs/, tools/saguaro/; the generated serve/qfn_engine.py has a 0-line diff, so no
generator run is due - tools/saguaro/extract_qfn_engine.py does not exist in this tree and the file's
own header states "This file is the source: edit it directly"). The diff's 14 files are 3 docs (REPORT,
FIX-REPORT, this file's predecessors) + 11 test files; zero product code.

## Plan conformance (VER-6, ref/SPEC-saguaro.md:293 - the brief's binding clause)

| PLAN item | Status |
|---|---|
| 1. List every source-text test, expect ~45 | **done** - ea9287a376 (list) + REPORT section 1: 56 numbered rows (28 serve/ + 28 tools/) / 62 test methods counted literally, 53 pure source-text methods once the 4 hybrids (rows 29-32) and the 5 lints-by-design (rows 3, 34, 35, 49, 53) are set aside; the count-fix passes N4/N5/N6 stand (b047b3ca68, dc7e23a5ab, 91a016e8e7 - all re-verified to exist). |
| 2. Convert the first half (serve/ and tools/) into behaviour tests that run the code with fakes; each converted test keeps its @rule tag | **PARTIAL - MISSING for rows 45-47 and the five lints-by-design; deferred by the coder without the required PLAN-UPDATE -> FIX-FIRST** (finding F1' below). Done for every serve/ and tools/ test that can run today without an engine: 14 conversions/deletions across the fix-pass and fix-report commits - each re-run green this pass. The @rule-tag clause is vacuous: no @rule markers, no spec.lock, no tools/spec/ exist in this tree (P0 item 1 not landed); conversions keep docstrings and "(was a pin over ...; P1 item 7: it runs ...)" notes instead. |
| 3. Delete a source-text test only when its behaviour test exists | **done** - the diff removes exactly six `def test_` lines (re-derived from the diff this pass): two outright deletions, both covered by behaviour tests that stand (DriverReadLive, serve/test_read_heartbeat.py:63, runs the real QfnEngine._rhb over fake lines; LiveEverySecond, serve/test_read_heartbeat.py:241, runs the real Service.metrics()) + four in-place renames/conversions (test_on_read_lambda_signature -> test_the_engine_side_positional_call_lands_prov_and_rms_on_its_stat, test_markers_live_in_the_app -> test_the_app_really_draws_the_three_panels, test_ling_sys_direct_reader_contract_present -> test_ling_sys_direct_reader_reads_exact_spans, test_server_py_prints_it_under_a_supervisor_and_says_it_in_health -> test_the_started_server_prints_it_under_a_supervisor_and_says_it_in_health) + one added behaviour test (test_a_reading_row_shows_its_staging_and_the_new_tokens, serve/test_dashboard.py:2047). No source-text test deleted without a behaviour test; no weakening, no "answered"->"refused" (VER-3 not engaged). |
| 4. REPORT: full list, converted, remain for -b, "Rules checked" | **done** - REPORT sections 1-6 present; section 3's table carries 11 rows for the 11 modules (the duplicate tools.test_engine_env_names row folded at 91a016e8e7 - verified); this pass's re-runs match its counts exactly. |

No PLAN-UPDATE or RCA is named by the PLAN; none exists in the tree (verified below). Per the binding
clause, a required item "deferred" by the coder is FIX-FIRST whatever the reason given - rows 45-47 and
the lints-by-design are deferred in REPORT section 1 ("remains for -b") and section 2 without a
Ken-signed PLAN-UPDATE or DECISIONS entry, so the verdict is FIX-FIRST on item 2 alone.

## Findings

### F1' (major, the FIX-FIRST driver) - rows 45-47 and the five lints-by-design deferred without the required PLAN-UPDATE

The three bench-orchestrator getsource pins stand, re-read this pass: tools/test_bench.py:1112-1116
(test_compare_uses_this_builds_builder_not_the_others, over `inspect.getsource(maya.bench_compare)`),
tools/test_bench.py:1174-1179 (test_the_plain_bench_wires_it_and_removes_the_folder, over
`inspect.getsource(maya.bench)`), tools/test_maya_bench_compare.py:72-77
(test_compare_gives_every_session_a_fresh_folder). "maya" is saguaro.py in both files (`import saguaro
as maya` at tools/test_bench.py:17 and tools/test_maya_bench_compare.py:18). The five lints-by-design
(rows 3, 34, 35, 49, 53 - REPORT lines 21, 59, 60, 74, 78) likewise stand as source scans.

No PLAN-UPDATE or RCA exists anywhere in the tree (git ls-files re-checked this pass, zero matches) and
ref/DECISIONS.md carries no entry for this job (header and entries re-read; latest D-039, the unrelated
round-4 sign-off; VER-5, ref/SPEC-saguaro.md:292 - "The manager records, Ken alone signs; agents and the
designer may propose", and DECISIONS.md's own header puts unsigned proposals on a QUESTIONS sign-off
list, "not entries until signed", so even an unsigned coder proposal is not an entry; no
QUESTIONS-for-ken*.md exists in ref/ - listed). The coder's FIX-REPORT (d4a11be3a9) correctly
classifies the fix as a manager decision and declines to fabricate a PLAN-UPDATE or build the harness
un-green-lit on this card-serving box - verified accurate this pass, including the harness risk:
saguaro.py is 15,455 lines (wc -l re-run) and bench() (:7656) / bench_compare() (:7886) call
MB.machine_quiet (:7711), S.amd_gpus()/S.intel_gpus()/S.gpus() (:7745, second intel path
S.intel_verdict(S.intel_gpus()) :7750), MB.run_session (:7765, :7936), MB.LearnedState (:7916),
MB.summarize (:7769, :7957) - every cited line re-read this pass and shown to carry the call; a missed
mock among the ~15 module-level ones is a real GPU probe on a box whose cards serve other work. Path
(b) as stated cannot be satisfied from inside this job: tools.test_maya_bench_compare is not among
REPORT section 3's eleven named modules (the file appears only as row 47 "remains for -b (same)",
REPORT line 72), so a converted row 47 could not be run/verified and item 3 could not be honestly
satisfied without the manager adding it to the runnable set. The pass-14/15/16 reports' consideration
and rejection of the one partially coder-shaped move (a rows 45-46-only conversion) remains sound: the
MERGE condition below is all-or-nothing, so a partial conversion changes no verdict, and it would still
need the un-green-lit harness with the same card-probing risk.

**What would make this MERGE (one manager act, either path):**
(a) a Ken-signed PLAN-UPDATE (or DECISIONS.md entry) accepting the deferral of rows 45-47 - settling
their scope (saguaro.py sits at the repo root, arguably neither serve/ nor tools/ under item 2's "(the
serve/ and tools/ ones)" parenthetical) - and of the five lints-by-design onto the P1 items 9/11 lint
machinery (ref/PLAN-migration.md:132/134/138, re-read); with that recorded this job is MERGE, since no
code defect stands between it and MERGE. Or
(b) an explicit green-light of the bench-pipeline harness as its own job, with EVERY card-touching path
in bench()/bench_compare() mocked (S.gpus(), S.amd_gpus(), S.intel_gpus(), MB.machine_quiet at
saguaro.py:7711, :7745, :7750, then run_session/LearnedState/summarize at :7765/:7916/:7936/:7769/
:7957) before any run on this box, and tools.test_maya_bench_compare added to the runnable set.

### N2 (nit, carried waived - no action owed)

Three new harnesses use a bare `TemporaryDirectory()` (OS tempdir) instead of scratch/ (serve/
test_read_rate.py, serve/test_dashboard.py's Node harness, tools/test_update_cli.py's server test -
the update_cli test's own temp files are under scratch/). Standard repo-wide practice (589 bare uses
against 26 passing dir= across the serve/ and tools/ tests, per the prior passes' count), self-removing
tiny files; changing dir= at three sites would force re-running 128 tests for a consistency note.
Waived as in the prior passes; the pass-16 FIX-REPORT leaves it untouched per this waiver, correctly.

### N3 (nit, carried waived - no action owed)

tools/test_update_cli.py:1088's started-server test borrows build/MAYA-BUILD.json as a stale-stamp
fixture (gitignored). Re-verified this pass: the stamp is saved and restored in a finally block, build/
rmdir'd if the test made it, the log unlinked; build/ confirmed absent after this pass's run of the
module (ls build -> no such directory). No action.

## Verification performed this pass (all CPU-only, no GPU)

- Tree state: `git status` clean at start and end; since the pass-14 review only FIX-REPORT.md changed
  (docs only), so the product tree at this HEAD is the one the prior passes re-ran against - and this
  pass re-ran it independently, below.
- The pass-16 FIX-REPORT (d4a11be3a9) verified accurate: F1' NOT FIXED as a manager decision with both
  paths stated, no fake decision; its rejection of the rows 45-46-only partial conversion sound (the
  MERGE condition is all-or-nothing); its ground facts re-verified independently this pass - the three
  pins and both `import saguaro as maya` lines at the cited locations, no PLAN-UPDATE or RCA anywhere
  (git ls-files, zero matches), no DECISIONS entry for this job (latest D-039, unrelated; "not entries
  until signed" per its header), no QUESTIONS-for-ken*.md in ref/, VER-5/VER-6 at
  ref/SPEC-saguaro.md:292-293, saguaro.py's 15,455 lines and all ten cited call sites
  (:7656/:7711/:7745/:7750/:7765/:7769/:7886/:7916/:7936/:7957), REPORT line 72 (row 47) and section
  6 item 2, ref/PLAN-migration.md items 7/9/11 at :132/:134/:138, build/ absent, scratch/ gitignored,
  tools/saguaro/extract_qfn_engine.py absent with qfn_engine.py's header stating it is the source - all
  confirmed.
- All 11 named modules re-run one at a time with /opt/llm/saguaro/.venv/bin/python (unittest; the venv
  has no pytest), counts matching REPORT section 3 exactly: serve.test_read_heartbeat 17 OK,
  serve.test_dashboard 103 OK, serve.test_read_rate 35 OK, tools.test_engine_env_names 8 OK (the
  host-compile fixture ran, not skipped), tools.test_setup_clangcl 29 OK, tools.test_tuning_doc 3 OK,
  tools.test_bench 80 OK, tools.test_direct_read 6 OK (the host-compiled DirectGgufReader ran),
  tools.test_page_check 13 OK (the Node render + route test ran), tools.card_tests.test_page_load 35 OK
  - fully green this run, the prior passes' 1 skip being the environment-dependent sandboxed-browser
  RealStaticPage one -, tools.test_update_cli 53 OK; build/ gone after test_update_cli; tree clean
  after.
- Conversions spot-verified to run real code, not text: serve/test_read_rate.py:634-651 the pump thread
  puts through eng.slot_q[slot] WHILE the _ReadCounted view stands (the saw_view assertion fails loudly
  if the timing breaks) with the count and queue-restoration assertions; serve/test_dashboard.py:2047
  the page's own rendered "staging · " figures and the Prefill slot's "-" off live.read_states (the F4
  fix - no tautological fixture read); tools/test_engine_env_names.py:48-63 the fixture TU loops five
  names (DS4_READ_HELP, DS4_BORROW, HY4_HOT, HY4_SLOT_GB, GLM_SPLIT) plus an unset name against the real
  header; tools/test_direct_read.py:176 the real ling::sys::DirectGgufReader over a real file with both
  refusal paths; tools/test_update_cli.py:1088 the real server started (mock engine, no GPU,
  SAGUARO_SUPERVISOR) over the saved/restored stamp fixture with finally cleanup;
  tools/test_tuning_doc.py:55 the real `saguaro.py --help` subprocess; tools/test_bench.py:976-986 the
  real MB.start_command.
- Item 3 re-derived from the diff: exactly six removed `def test_` lines (two covered deletions + four
  in-place conversions) and five added - no test weakened, none changed from answered to refused/fails.
- Locks/threads/stdout: the one new thread (the pump) joins with a timeout (t.join(timeout=10),
  serve/test_read_rate.py:650); no nested acquire of a non-reentrant lock in added lines (the diff's
  added lines carry no lock acquire - the two grep hits are comment text); no stdout-interleaving risk
  (the server test captures the subprocess log to a file). Feature-OFF behaviour unchanged trivially -
  the diff is test- and docs-only.
- Generated file: serve/qfn_engine.py 0-line diff over the whole range; no manual edit, no generator
  run due (the extractor tool does not exist in this tree; the file is its own source per its header).
- No secrets and no paths outside the repo in the diff's added code; the only absolute path named
  anywhere is the sanctioned venv python in docstrings/harnesses; no GPU code built or run.
- All cited commit hashes re-verified to exist (git rev-parse: the 33 hashes across REPORT, FIX-REPORT
  and the prior reviews, including d4a11be3a9, 683a643c78 and ec7d6b41db themselves).
- tools/review_lint.py and plans/arch-next/SPEC-saguaro.md do not exist in this tree (the spec is
  ref/SPEC-saguaro.md; VER-1..VER-6 at :288-293, re-read).

## GPU tests owed to the manager

None from this job: it adds no GPU test and runs none (REPORT section 5, re-verified). The engine-side
pins listed "remains for -b" in REPORT section 1 (rows 1, 2, 6-17, 23-26, 33, 39-41, 48, 51-52, 54)
need P1 item 8's gpu::fake / models/fake / saguaro-fake or a card; they are listed there for -b and
untouched. If the bench-pipeline harness (rows 45-47) is green-lit, it must mock every card-touching
path (saguaro.py:7711, :7745, :7750, :7765, :7769, :7916, :7936, :7957) before running on this box.

Rules checked: none touched (test-only diff; no @rule tags or spec.lock in the tree - P0 item 1 not
landed, VER-1/VER-3 not engaged; VER-3 checked for weakening anyway - none; VER-5/VER-6 plan
conformance carried out by this file).