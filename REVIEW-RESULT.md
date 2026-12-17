# REVIEW-RESULT - p1-behaviour-tests-a (pass-39 review)

**Verdict: MERGE** (the single FIX-FIRST driver carried from the second through the thirty-eighth passes - the three
lints-by-design (rows 3, 35, 53) deferred without the required signed record - is RESOLVED by the manager act it
named: Ken signed D-040 in ref/DECISIONS.md (12-16, verified on disk this pass at the entry), the PLAN's MANAGER
NOTE (12-16) records the signing and prescribes the fix round, and the fix round (ae7cb27fc4) did exactly what the
note prescribes - the three rows labelled lint-by-design in the REPORT's inventory with D-040 cited, no code
changed. Every plan item is done; no test weakened; the product tree is byte-identical over the whole range. One
new observation (N11): tools.test_update_cli's started-server test failed twice in this review's run for an
environmental reason - measured and diagnosed below; it is not a defect of this job's diff.)

Read-only review of `git diff 03991d8aa7260178d0bd328d8dad13b285ba5427..HEAD` (90 commits, git rev-list --count
re-run this pass; HEAD 54cd58d972, the coder's pass-39 FIX-REPORT) against PLAN-p1-behaviour-tests-a.md,
REPORT-p1-behaviour-tests-a.md and FIX-REPORT.md.

Since the pass-38 review (7a25699ed6, confirmed an ancestor of HEAD) exactly three commits touch the tree, all
docs: da8d3b92af (the pass-38 FIX-REPORT), ae7cb27fc4 (the D-040 fix round - REPORT-p1-behaviour-tests-a.md only,
19+/14-), 54cd58d972 (the pass-39 FIX-REPORT). The product tree remains byte-identical over the whole range: the
diff's 17 files are 3 docs (FIX-REPORT.md, REPORT-p1-behaviour-tests-a.md, REVIEW-RESULT.md) + 14 test files, zero
product code (pathspec diff re-run this pass over serve/qfn_engine.py, serve/server.py, saguaro.py,
tools/maya_bench.py, serve/web/, include/, engines/, src/, configs/, docs/, tools/saguaro/ -> 0 lines). The
generated-file rule is satisfied trivially: serve/qfn_engine.py carries a 0-line diff over the whole range, its
header states "This file is the source: edit it directly", and tools/saguaro/ holds no extract_qfn_engine.py - no
generator run is due. Feature-OFF behaviour unchanged trivially - a test- and docs-only diff. The tree was clean
at review start (git status --porcelain empty) and after this review's test runs (build/ absent; git status clean
after; the three not-named modules ast.parse clean - 20/14/16 test defs - and not run, per the rule).
tools/review_lint.py and plans/arch-next/SPEC-saguaro.md do not exist in this tree (the spec is ref/SPEC-saguaro.md;
the "Rules checked" line is carried regardless).

## The FIX-FIRST driver's resolution - D-040 verified (VER-5/VER-6, ref/SPEC-saguaro.md:288-296, re-read this pass)

- The signed record exists: ref/DECISIONS.md:54 (the last row; the file is gitignored - a .git/info/exclude entry,
  manager-owned, read from disk this pass, not fabricated): "D-040 | 2026-12-16 | VER-3, VER-5, BLD-4, CFG-3 |
  Three source scans stay as LINTS BY DESIGN, not converted to behaviour tests (p1-behaviour-tests-a rows 3, 35,
  53) ... Each is a universal property over every file that no run can prove; kept unchanged, labelled
  lint-by-design in the test inventory; a later behaviour test may add to them, never replace them. Signed: Ken
  (12-16, in chat)." - matching the PLAN's MANAGER NOTE (12-16, in the binding PLAN file itself): "Ken SIGNED
  D-040 (ref/DECISIONS.md, last row): rows 3, 35, 53 stay as lints by design." VER-5's requirement (DECISIONS.md
  is the single decision log; the manager records, Ken alone signs) is met in substance: the entry is in the log,
  dated, with its rules, decision, reason and Ken's signature.
- Observation N12 (manager-file formality, no action owed, not the coder's file): the D-040 row folds its reason
  and signature into the decision cell (4 cells against the table's 6-column header), and the signature is
  annotated "in chat" - the header's "nothing else (chat) counts" bars chat-ONLY decisions, while this entry is
  recorded in the log itself and the PLAN's own MANAGER NOTE - the manager's record, per VER-5 - independently
  states the signing. Noted for the manager's awareness; the coder does not own this gitignored file and the fix
  round was told to change no code.
- The fix round did exactly what the MANAGER NOTE prescribes (ae7cb27fc4, REPORT-p1-behaviour-tests-a.md only):
  D-040 cited at the three inventory rows (row 3 :22, row 35 :61, row 53 :79 - each "lint by design - D-040
  (ref/DECISIONS.md, Ken-signed 12-16) keeps it a lint ... a later behaviour test may add to it, never replace
  it"), in the section-1 "lint" definition and the count paragraph, in section 2's remaining-lints bullet (its
  "P1 items 9/11 ... belong there" closing replaced by D-040's settled status), and section 6's open question 2
  rewritten as RESOLVED by D-040. The three test files themselves are untouched, as D-040 requires: this pass's
  diff re-check shows serve/test_dashboard.py's only added def is test_a_reading_row (the Offline lint at :921
  untouched), tools/test_engine_env_names.py's diff has no def-line change (test_no_bare_reads at :34 untouched -
  and it ran green in this review's run), and tools/test_repeatable_switches.py carries a 0-line diff over the
  whole range.
- The prior passes' ground facts for why no CPU-only run can replace the three lints were re-verified as still
  true and are unchanged (playwright absent from the sanctioned venv; the CLI-chromium path incomplete by its own
  docstring; engines/ holds only qfn and the tree's only *fake* files are the four Python serve-side fakes;
  engines/qfn/src is 391 C/C++/CUDA files with 0 .py; the REVIEW-versus-NEUTRAL classification is a recorded
  human decision). D-040's reasoning matches them: each is a universal property no run can prove.

## Plan conformance (VER-6 - the brief's binding clause)

| PLAN item | Status |
|---|---|
| 1. List every source-text test, expect ~45 | **done** - ea9287a376 (the list) + REPORT section 1: 56 numbered rows (28 serve/ + 28 tools/) / 62 test methods counted literally (rows 26 and 52 carry two and six), 53 pure source-text methods once the 4 hybrids (rows 29-32) and the lints-by-design are set aside; the excess over ~45 is the engine-side family, explained in the report's count paragraph. |
| 2. Convert the first half (serve/ and tools/) into behaviour tests that run the code with fakes; each converted test keeps its @rule tag | **done** - every convertible row converted: 18-22 (serve, commits 03042be156/0edc2aa44f), 28/36-38/42-44/50/55 (fix pass dd31760adc/cc59285022/0286043169/f7c8d0b3f1/7438b14c9f/34a662fe23/83aaa247b9), 45-47 (pass-17 fix e883d34cbc), 34/49 (pass-21 fix 9cf78a407e/99af28cdf8). The three lints-by-design (rows 3, 35, 53) are NOT deferred by the coder: D-040 (Ken-signed, verified above) keeps them as lints by design, and the PLAN's MANAGER NOTE closes the item with the fix round ("then done") - which ae7cb27fc4 carried out exactly. The engine-side pins (rows 1, 2, 6-17, 23-26, 33, 39-41, 48, 51-52, 54) need P1 item 8's runnable fake engine (ref/PLAN-migration.md:133 - does not exist: engines/ holds only qfn), are listed for -b and were not deleted (item 3 honoured). The @rule-tag clause is vacuous: no @rule markers in any tracked .py (git grep this pass: rc=1, 0 files), no spec.lock, no PLAN-UPDATE/QUESTIONS tracked, no tools/spec/ (P0 item 1 not landed); conversions keep docstrings and "(was a pin over ...; P1 item 7: it runs ...)" notes instead. |
| 3. Delete a source-text test only when its behaviour test exists | **done** - re-derived from the full-range diff this pass: exactly eight `def test_` lines removed, seven added (the eighth +match is a docs line inside REVIEW-RESULT.md's own table). Four outright deletions, each covered by a behaviour test that exists AND ran this pass: test_read_heartbeat's driver pin covered by DriverReadLive (serve/test_read_heartbeat.py:63), its server+page pin by LiveEverySecond (:241) plus test_a_reading_row_shows_its_staging_and_the_new_tokens (serve/test_dashboard.py:2047); row 47's pin in tools/test_maya_bench_compare.py (deletion documented in-file at :71-75, naming the covering test) covered by CompareFreshSessions' test (tools/test_bench.py:1376/:1383); row 49's test_port_pins covered by RestoreCheckFlow.test_the_tool_runs_on_the_new_names_and_refuses_the_old (tools/qwen4/test_restore_check.py:297/:380 - the cover is an addition of the same pass-21 fix, deletion and cover landing together). Four in-place conversions: test_on_read_lambda_signature -> test_the_engine_side_positional_call_lands_prov_and_rms_on_its_stat; test_markers_live_in_the_app -> test_the_app_really_draws_the_three_panels; test_ling_sys_direct_reader_contract_present -> test_ling_sys_direct_reader_reads_exact_spans; test_server_py_prints_it_... -> test_the_started_server_prints_it_.... Row 34's conversion keeps its method name (no def-line delta). No source-text test deleted without a behaviour test; no weakening, no "answered"->"refused" (VER-3 checked anyway - none; row 34's dropped launcher-text assertion and row 49's dead-text residue are the two cosmetic differences, both disclosed - N8 and the report's row-49 entry - carried as observations). |
| 4. REPORT: full list, converted, remain for -b, "Rules checked" | **done** - REPORT sections 1-6 present and updated by the fix round (ae7cb27fc4); section 3's table carries 11 rows for the 11 named modules; this pass's re-runs match its counts for 10 of the 11 (17/103/35/8/29/3/81/6/13/35 OK) - the eleventh (tools.test_update_cli) ran 53 with 52 OK and 1 environmental failure, diagnosed as N11 below; the same tree passed 53 OK in the pass-38 review's run. |
| MANAGER NOTE (12-16) fix round: label the three as lint-by-design in the REPORT's inventory, cite D-040, change no code | **done** - ae7cb27fc4, verified above: REPORT-only, the three rows labelled and D-040 cited at every site the note implies, no code changed, the three test files untouched. |

No PLAN-UPDATE or RCA is named by the PLAN (it names ref/PLAN-migration.md P1 item 7 only); none exists in the
tree (git ls-files re-checked this pass, zero matches over PLAN-UPDATE/RCA/QUESTIONS/spec.lock; ref/ listed - no
QUESTIONS-for-ken*.md). The required signed record for the three lints is D-040, verified above; the brief's
FIX-FIRST trigger ("any required item missing or 'deferred' by the coder") is not engaged: nothing is missing and
the three lints are not deferred - they are settled by signed decision, which is what the prior passes' FIX-FIRST
was waiting for.

## Findings

### N11 (minor, new this pass, environmental - no action owed this job) - tools.test_update_cli's started-server test fails under this box's current load

This pass ran tools.test_update_cli twice: 53 ran, 52 OK, and
ServerStaleWarning.test_the_started_server_prints_it_under_a_supervisor_and_says_it_in_health FAILED both times at
tools/test_update_cli.py:1140 ("the mock server never answered /health with 200" - the 60 s polling deadline
expired; the server process never died). Diagnosis, measured on this box:

- The test's own stale-stamp fixture (build/MAYA-BUILD.json) makes the server's start path run
  engine_stale_note(ROOT, cfg) (serve/server.py:12947 -> serve/update.py:71), which calls
  setup.source_hash(S.ENGINE_SOURCES) - a sha256 over the whole source tree (11 roots: src, include,
  third_party/ggml, engines/qfn/src, ... - setup.py:990-1005). Measured this pass: 128.1 s on this box right now
  (load average ~32, with four concurrent `unittest discover -s serve` runs from OTHER sessions - ps verified,
  none of them writing into this worktree).
- The server log of a reproduced start (scratch/diag_health.py, scratch/diag-server.log) shows the gap exactly:
  first line 23:50:27.736, ENGINE STALE + ready 23:52:35.805 - 128.07 s, the hash and nothing else.
- The conversion's logic is correct end to end: the 300 s diagnostic reproduced the test's start exactly and saw
  every condition the test asserts come true - the loud "ENGINE STALE" line in the start log carrying the
  fixture's stamp, /health answering 200 after 133.2 s, and the engine_stale note carrying the stamp and
  "--update" (scratch/diag_health.py output: FIRST 200 after 133.2s; the note verbatim). The test fails only
  because 60 s < 133 s under this box's current contention.
- It is not this job's defect: the test and product trees are byte-identical to what the pass-38 review ran with
  53 OK (git diff 36791d29be..HEAD touches docs only), the slow function is product code this job's diff never
  touches (0-line diff over the whole range), and the test has passed on every prior pass (39 of them) on this
  same code. It is not a weakening and not "answered"->"refused" (VER-3: no test changed by anyone this pass; the
  assertion is identical).
- No action owed this job; if the manager wants the test robust on loaded boxes, raising the 60 s deadline is a
  one-line future change outside this job's plan (and outside this review's read-only mandate). The mock path was
  verified CPU-only before the diagnostic ran: --engine mock takes the MockEngine branch (serve/server.py:12821),
  gpu_list is pure config parsing (:3550-3558), the vision/card-probe code sits in the kind=="line" branch only;
  no card was probed, no nvidia-smi, no CUDA/HIP build.

### Minor findings carried (no action owed)

- N10 (verified FIXED at df39938535, carried): the FIX-REPORT carries the commit counts at every anchor with the
  anchor named - re-verified this pass: 88 at da8d3b92af, 89 at ae7cb27fc4, 90 at 54cd58d972 (git rev-list
  --count 03991d8aa7.. runs, exact match with the pass-39 report's claims).
- N9 (verified FIXED at ce142b407d, carried): bd0f28b47d resolves as a commit; bd0f0b47d does not (rc=128) - the
  N9-corrected hash stands in the chain.
- N2 (waived, carried, no action owed): six bare `TemporaryDirectory()` sites in test code (serve/test_dashboard.py
  :36/:453/:976, tools/test_page_check.py:227, tools/card_tests/test_page_load.py:460,
  tools/qwen4/test_restore_check.py:462) - repo-wide waiver; this job's own added fixtures use dir=scratch
  (re-read: tools/test_engine_env_names.py:79, tools/test_update_cli.py:1108).
- N3 (waived, carried, no action owed): test_update_cli's stale-stamp fixture lives under build/ (gitignored,
  saved and restored in a finally block, removed with the test - re-read at tools/test_update_cli.py:1097-1164);
  build/ confirmed absent after this pass's runs (both the test's and the diagnostic's).
- N7 (observation, carried, no action owed): bench()'s never-removed sys.path.insert (saguaro.py:7691) - fixing it
  would edit product code this job's diff deliberately never touches; not this job's.
- N8 (observation, carried, no action owed): row 34's conversion drops the launcher-text assertion; verified sound
  - the real start path (maya.read_json + the two renames at saguaro.py:6855-6856 + SV.child_env at
  serve/server.py:12726) runs over every repo config with negative controls; the residual (an old spelling in
  source text no code path reads) is the rename lint machinery's home.

## Test runs this pass (all CPU only, one module at a time, /opt/llm/saguaro/.venv/bin/python -m unittest)

| Module | Result | Matches REPORT section 3 |
|---|---|---|
| serve.test_read_heartbeat | 17 OK | yes |
| serve.test_dashboard | 103 OK | yes (the Node render test ran - test_a_reading_row... ok, not skipped) |
| serve.test_read_rate | 35 OK | yes |
| tools.test_engine_env_names | 8 OK | yes (env-helper fixture compiled+ran, not skipped; row 35's lint ran) |
| tools.test_setup_clangcl | 29 OK | yes |
| tools.test_tuning_doc | 3 OK | yes |
| tools.test_bench | 81 OK | yes (the bar net fired on nothing - tools/test_bench.py:31-41 re-read, card-class cache seeded :129/:165) |
| tools.test_direct_read | 6 OK | yes (host compile ran, not skipped - test_ling_sys_direct_reader_reads_exact_spans ok) |
| tools.test_page_check | 13 OK | yes (fully green; the mock-engine RealPage ran) |
| tools.card_tests.test_page_load | 35 OK | yes (fully green this run - the environment-dependent RealStaticPage skip did not occur; the report's "1 skipped" is environment-dependent, as prior passes recorded both outcomes) |
| tools.test_update_cli | 53 ran, 52 OK, 1 FAIL | no - the failure is N11 (environmental, diagnosed above; the same tree passed 53 OK in the pass-38 review's run; the failing test's asserted conditions were independently verified met by the 300 s diagnostic) |

The three modules whose conversions are not among the eleven named (tools/test_ds4_w4a8_switch.py - row 34,
tools/qwen4/test_restore_check.py - row 49, tools/test_maya_bench_compare.py - row 47's deletion) were NOT run
(the rule: only the named modules, one at a time - the report's own pass-17/21 precedent); all three ast.parse
clean this pass (20/14/16 test defs); the row-47 deletion is documented in-file naming the covering test
(tools/test_maya_bench_compare.py:71-75, re-read).

No GPU, no CUDA/HIP build, no engine, no nvidia-smi was run or built by this review. The only server started was
the test's own mock-engine server (CPU-scripted, serve/server.py:28/:12821 - no card probe on the mock path,
verified above), reproduced once under scratch/diag_health.py for the N11 diagnosis. Conversion spot-verification
this pass: the pump-through-view test asserts saw_view == [True] (the pump put through the _ReadCounted view
while it stands), the 5000 count through the view, and the queue restoration (assertIs q0), the pump thread joined
with a timeout in a finally block (serve/test_read_rate.py:610-655, re-read); the dashboard render test asserts
the page's own rendered figures - "staging · " + the page's own compact() of 1200 / 5600 - and the Prefill slot's
"–" off live.read_states (serve/test_dashboard.py:2047-2101, re-read); the env-helper fixture loops five names
plus an unset name against the real header (tools/test_engine_env_names.py:48-88, re-read). The diff's added lines
carry no secrets and no outside-repo paths (grep over the full-range diff this pass - the only "/opt" hits are the
docs' prose naming the sanctioned venv python; no absolute /data, /tmp or /home strings in added code).
Locks/threads: no Lock(/acquire/RLock added anywhere (product tree byte-identical; the one threading.Lock in the
diff's test file, serve/test_read_rate.py:300, is pre-existing fixture code untouched by this job) - no nested
acquire of a non-reentrant lock; the only threading added is the pump test's thread, joined with a timeout in a
finally block; the added tests' stdout handling is capture-only (redirect_stdout / StringIO patch / subprocess
pipes), no interleaving risk. No live getsource pin remains (git grep this pass: every match in
tools/test_bench.py:1140/:1276/:1358, tools/test_maya_bench_compare.py:71 and tools/test_setup_qfn.py:2328 is a
comment or docstring recording the pin as gone or converted).

Rules checked: none touched (test- and docs-only diff; VER-1/VER-3 not engaged - no @rule markers or spec.lock in
the tree, VER-3 checked for weakening anyway - none, no test changed from "answered" to "refused/fails"; VER-5/VER-6
plan conformance carried out by this file - the binding record is D-040, verified at ref/DECISIONS.md:54 against
ref/SPEC-saguaro.md:292-293).

## GPU tests owed to the manager

None from this job: it adds no GPU test and runs none (REPORT section 5, confirmed). The engine-side pins listed
"remains for -b" need P1 item 8's runnable fake engine (gpu::fake / models/fake / saguaro-fake) or a card; the
three lints-by-design are settled by D-040 as lints by design - not owed conversions; if a later behaviour test
ever adds to them (per D-040, it may add, never replace), rows 35/53 would need item 8's fake engine and row 3 a
working browser. If the bench harness is ever green-lit on a card-serving box, every card-touching path must be
proven mocked or barred before it runs (the pass-17 harness bars them by construction - tools/test_bench.py:31-41,
re-verified this pass before its run).