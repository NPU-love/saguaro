# REVIEW-RESULT - p1-behaviour-tests-a (pass-33 review)

**Verdict: FIX-FIRST** (plan conformance only - the single manager decision the three remaining lints-by-design's
deferral needs, carried unchanged from the second through thirty-second passes. The pass-17 fix's three
bench-orchestrator conversions (rows 45-47) and the pass-21 fix's two conversions (rows 34 and 49) remain FIXED
and re-verified sound this pass. No code defect stands between this job and MERGE once the three lints' deferral
is signed or converted.)

Read-only review of `git diff 03991d8aa7260178d0bd328d8dad13b285ba5427..HEAD` (77 commits, re-counted with
git rev-list --count this pass; HEAD d589d003c5, the coder's pass-32 fix report) against PLAN-p1-behaviour-tests-a.md,
REPORT-p1-behaviour-tests-a.md and FIX-REPORT.md.

Since the pass-32 review (6ea86417b6, confirmed an ancestor of HEAD) exactly one commit touches the tree -
d589d003c5, FIX-REPORT.md rewritten (git diff --stat 6ea86417b6..HEAD: 1 file, 132+/133-, docs only). The
product tree remains byte-identical over the whole range: the diff's 17 files are 3 docs (FIX-REPORT.md,
REPORT-p1-behaviour-tests-a.md, REVIEW-RESULT.md) + 14 test files, zero product code (pathspec diff re-checked
this pass over serve/qfn_engine.py, serve/server.py, saguaro.py, tools/maya_bench.py, serve/web/, include/,
engines/, src/, configs/, docs/, tools/saguaro/, tools/qwen4/restore_check.py -> 0 lines). The generated
serve/qfn_engine.py is untouched (0-line diff), its header still states it is the source edited directly (:3,
re-read), and tools/saguaro/extract_qfn_engine.py does not exist (tools/saguaro/ re-listed this pass) - no
generator run is due. Feature-OFF behaviour unchanged trivially - a test- and docs-only diff. The tree was
clean at review start (git status --short empty) and after this review's test runs (build/ absent before and
after tools.test_update_cli; the stamp fixture cleans up after itself).

## Plan conformance (VER-6, ref/SPEC-saguaro.md:293 - the brief's binding clause)

| PLAN item | Status |
|---|---|
| 1. List every source-text test, expect ~45 | **done** - ea9287a376 (list) + REPORT section 1: 56 numbered rows re-counted this pass (grep over the table: 56 rows, no gaps or duplicates; 28 serve/ + 28 tools/) / 62 test methods counted literally (rows 26 and 52 carry two and six), 53 pure source-text methods once the 4 hybrids (rows 29-32) and the lints-by-design are set aside; the excess over ~45 is the engine-side family, explained. The three deferral statements re-read at :21 ("lint by design; remains (a lint, not convertible)"), :60 ("lint by design (the bare-name scan); remains until the P1 lints land") and :78 ("lint by design (the switch audit); remains"). |
| 2. Convert the first half (serve/ and tools/) into behaviour tests that run the code with fakes; each converted test keeps its @rule tag | **MISSING for the three lints-by-design (rows 3, 35, 53) - deferred by the coder without the required signed PLAN-UPDATE/DECISIONS record -> FIX-FIRST** (finding F1''''', carried unchanged from the second through thirty-second passes). Done for everything else: rows 18-22, 28, 36-38, 42-44, 50, 55 (original job + fix pass), rows 45-47 (pass-17 fix, e883d34cbc), and rows 34 and 49 (pass-21 fix, 9cf78a407e / 99af28cdf8); the engine-side pins (rows 1, 2, 6-17, 23-26, 33, 39-41, 48, 51-52, 54) need P1 item 8's runnable fake engine, are listed for -b and were not deleted (item 3 honoured). The @rule-tag clause is vacuous: no @rule markers in any tracked .py (git grep this pass, rc=1), no spec.lock anywhere (find this pass), no tools/spec/ (re-checked this pass; P0 item 1 not landed); conversions keep docstrings and "(was a pin over ...; P1 item 7: it runs ...)" notes instead. |
| 3. Delete a source-text test only when its behaviour test exists | **done** - re-derived from the full-range diff this pass: exactly eight `def test_` lines removed, seven added (the docs-side `+def test_` match is prose in REVIEW-RESULT's own table). Four outright deletions, each covered by a behaviour test that exists AND runs: test_read_heartbeat's driver pin (test_the_driver_keeps_the_heartbeat_per_reader) covered by DriverReadLive (serve/test_read_heartbeat.py:63) and its server+page pin by LiveEverySecond (:241) plus serve/test_dashboard.py:2047's test_a_reading_row_shows_its_staging_and_the_new_tokens; row 47's pin in tools/test_maya_bench_compare.py (deletion documented in-file at :71-75, naming the covering test) covered by CompareFreshSessions' test_every_compare_session_gets_its_own_fresh_folder_and_they_go_with_the_run (tools/test_bench.py:1376/:1383); row 49's test_port_pins covered by RestoreCheckFlow.test_the_tool_runs_on_the_new_names_and_refuses_the_old (tools/qwen4/test_restore_check.py:297/:380). Four in-place conversions: test_on_read_lambda_signature -> test_the_engine_side_positional_call_lands_prov_and_rms_on_its_stat; test_markers_live_in_the_app -> test_the_app_really_draws_the_three_panels; test_ling_sys_direct_reader_contract_present -> test_ling_sys_direct_reader_reads_exact_spans; test_server_py_prints_it_... -> test_the_started_server_prints_it_.... Row 34's conversion keeps its method name (no def-line delta). No source-text test deleted without a behaviour test; no weakening, no "answered"->"refused" (VER-3 checked anyway - none; row 34's dropped launcher-text assertion and row 49's dead-text residue are the two cosmetic differences, both disclosed - N8 and the report's row-49 entry - and re-verified sound). |
| 4. REPORT: full list, converted, remain for -b, "Rules checked" | **done** - REPORT sections 1-6 present (section heads re-located this pass at :8/:102/:305/:336/:365/:371); section 3's table carries 11 rows for the 11 modules; this pass's re-runs match its counts exactly (17/103/35/8/29/3/81/6/13/35+1 skip/53 OK - the 1 skip is the environment-dependent sandboxed-browser RealStaticPage one, confirmed by name via -v this pass; the report's own run recorded the same skip). |

No PLAN-UPDATE or RCA is named by the PLAN (it names ref/PLAN-migration.md P1 item 7 only, :132 "The ~45
source-text tests become behaviour tests"; items 8/9/11 at :133/:134/:138 - all re-read this pass); none exists
in the tree (git ls-files re-checked this pass, zero matches over PLAN-UPDATE/RCA/QUESTIONS/spec.lock, rc=1;
find over the tree: no spec.lock; ref/ listed - no QUESTIONS-for-ken*.md). ref/DECISIONS.md carries no entry for
this job (latest D-039, the unrelated round-4 sign-off, re-read; grep over the log for "behaviour": 0 matches)
and VER-5 at ref/SPEC-saguaro.md:292: "DECISIONS.md is the single decision log. The manager records, Ken alone
signs; agents and the designer may propose." Per the binding clause, a required item "deferred" by the coder is
FIX-FIRST whatever the reason given - the three lints-by-design are deferred in REPORT section 1 (:21/:60/:78,
re-read) and in FIX-REPORT's dispositions without a Ken-signed record, so the verdict is FIX-FIRST on item 2
alone. The coder's pass-32 FIX-REPORT correctly declines to fabricate the record, re-verified every ground fact
against the tree independently this pass, and carries the proposal sentence for Ken's signature, explicitly
proposal-only per VER-5 (the sentence re-verified carried verbatim from 5739e6e27a: extracted from both blobs,
whitespace-normalized, exact match - 714 characters plus the two quotation marks, the report's 716) - the decline
is correct and no work is owed the coder.

## Findings

### F1''''' (major, the FIX-FIRST driver, carried from F1'''' and the second through thirty-second passes) - the three lints-by-design (rows 3, 35, 53) still deferred without the required signed record

The three stand, re-read and re-verified this pass at the cited locations:

- Row 3 - serve/test_dashboard.py:922 Offline.test_nothing_loaded_from_the_network (re-read at the cited line):
  the remote-load regex scan over every serve/web reference (.js/.css/.html/.svg/.webmanifest). Why-not verified
  against this box: no playwright in the sanctioned venv (the import run executed this pass:
  ModuleNotFoundError); the repo's CLI-chromium path is incomplete by its own docstring (tools/card_tests/
  page_load.py:16-18, re-read - "chromium's CLI logs resource failures nowhere, so the CLI path asks the server
  for every static file the loaded DOM references itself, and only playwright sees the whole network"); the
  box's chromium is environment-dependent (the repo's own RealStaticPage test carries the sandboxed-browser
  skip - this pass's run skipped it, the pass-32 review's run did not: an environment factor, not a code
  change); and a runtime test witnesses only the references the executed paths load, while the scan covers every
  static reference including paths no run reaches - the extension list re-verified this pass against git ls-files
  serve/web: 16 .js / 8 .css / 7 .svg / 1 .html / 1 .webmanifest = 33 scanned files, plus the two .woff2 and two
  .txt outside the extensions. So item 3 bars the deletion and a skip-prone partial browser test would trade
  coverage (VER-3).
- Row 35 - tools/test_engine_env_names.py:34 EngineSources.test_no_bare_reads (TREES/EXT at :23-24 and the four
  BAD regexes at :25-30, re-read this pass): a universal negative over every C/C++/CUDA source in
  src/+include/+tests/. A run-based check would need the engine to RUN - P1 item 8's fake
  (ref/PLAN-migration.md:133) does not exist (engines/ holds only qfn; the tree's only *fake* files are the
  four Python serve-side fakes - git ls-files grep this pass - none of which executes a line of engines/qfn/
  src) and the real engine is barred on this box; the module's own host-compile fixture (test_helper_
  has_no_fallback) compiles one TU against one header and loops five names plus one unset name - this pass's
  run compiled and ran it, not skipped (8 OK, no skips) - it proves the helper for those names, not the other
  files' getenv calls.
- Row 53 - tools/test_repeatable_switches.py:783 test_every_switch_read_is_classified (re-read, with
  switch_reads() at :770-779 and the failure message at :786-788): engines/qfn/src is a C/C++/CUDA tree with no
  Python, re-counted this pass via git ls-files (268 .cpp / 95 .cu / 13 .hpp / 9 .cuh / 2 .inl / 2 .inc / 1 .in /
  1 .h = 391 files, 0 .py - matching the FIX-REPORT exactly), same family as row 35, plus the
  REVIEW-versus-NEUTRAL classification is a recorded human decision no run produces (the module's own failure
  message says so).

All three belong to the P1 items 9/11 lint machinery (ref/PLAN-migration.md:132-138 re-read at items 7/8/9/11)
- a category error REPORT section 6 item 2 itself names. The review accepted that move only "provided Ken's
PLAN-UPDATE says so" (pass-24 review, carried forward); no signed record exists. **Resolution is one manager
act, either path: (a) a Ken-signed PLAN-UPDATE or DECISIONS.md entry accepting the three lints' deferral onto
the P1 items 9/11 machinery (the proposal sentence FIX-REPORT carries is ready for signature - re-verified
verbatim from 5739e6e27a this pass), or (b) the three converted by future work once item 8's fake engine / a
working playwright browser exists.** The coder cannot issue either (VER-5); faking either would be exactly what
the prior passes correctly refused.

### Minor findings

- N9 (new, nit, docs only - no verdict impact, no code impact): FIX-REPORT.md:36's history chain cites
  "bd0f0b47d pass 12"; the pass-12 fix-report commit is bd0f28b47d (exists, git cat-file -t: commit) - a
  one-character typo (the "2" dropped). Introduced at fc37c60cbd (the pass-31 FIX-REPORT) and carried into the
  current one; 89738500c2 and the earlier reports spell it correctly (verified by extraction from each blob).
  The pass-32 review's "all seventeen commit hashes the REPORT and FIX-REPORT cite re-verified to exist"
  sentence did not catch it (bd0f0b47d does not resolve). The chain is otherwise accurate - every other cited
  hash re-verified to exist this pass (git cat-file, 40 hashes incl. the REPORT's ten). Carry the correct hash
  at the next FIX-REPORT rewrite; nothing else owed.
- N2 (waived, carried, no action owed): six bare `TemporaryDirectory()` sites in test code
  (serve/test_dashboard.py :36/:453/:976, tools/test_page_check.py:227, tools/card_tests/test_page_load.py:460,
  tools/qwen4/test_restore_check.py:462) - repo-wide waiver (the pattern numbers in the hundreds across the
  repo, product code included); the conversions this job added use `dir=scratch` (re-read at
  tools/test_engine_env_names.py:79 and tools/test_update_cli.py:1108); converting the six would reverse an
  explicit "no action owed" and force re-runs of three named modules for no review-requested benefit.
- N3 (waived, carried, no action owed): test_update_cli's stale-stamp fixture lives under build/ (gitignored,
  saved and restored in a finally block, re-read at tools/test_update_cli.py:1088+) - build/ confirmed absent
  after this pass's run (test -e build -> BUILD-ABSENT).
- N7 (observation, carried, no action owed): bench()'s never-removed sys.path.insert (saguaro.py:7691) - fixing
  it would edit product code this job's diff deliberately never touches; not this job's.
- N8 (observation, carried, no action owed): row 34's conversion drops the launcher-text assertion; verified
  sound - the real start path (maya.read_json + the two renames at saguaro.py:6855-6856 + SV.child_env at
  serve/server.py:12726) runs over every repo config with negative controls; the residual (an old spelling in
  source text no code path reads) is the rename lint machinery's home.

## Test runs this pass (all CPU only, one module at a time, /opt/llm/saguaro/.venv/bin/python -m unittest)

| Module | Result | Matches REPORT section 3 |
|---|---|---|
| serve.test_read_heartbeat | 17 OK | yes |
| serve.test_dashboard | 103 OK | yes |
| serve.test_read_rate | 35 OK | yes |
| tools.test_engine_env_names | 8 OK | yes (env-helper fixture compiled+ran, not skipped) |
| tools.test_setup_clangcl | 29 OK | yes |
| tools.test_tuning_doc | 3 OK | yes |
| tools.test_bench | 81 OK | yes |
| tools.test_direct_read | 6 OK | yes (host compile ran, not skipped - test_ling_sys_direct_reader_reads_exact_spans ok) |
| tools.test_page_check | 13 OK | yes |
| tools.card_tests.test_page_load | 35 OK, skipped=1 | yes (the skip is RealStaticPage's sandboxed-browser one, confirmed by name via -v; environment-dependent) |
| tools.test_update_cli | 53 OK | yes (build/ gone after; tree clean after) |

The three modules whose conversions are not among the eleven named (tools/test_ds4_w4a8_switch.py - row 34,
tools/qwen4/test_restore_check.py - row 49, tools/test_maya_bench_compare.py - row 47's deletion) were NOT run
(the rule: only the named modules, one at a time - the report's own pass-17/21 precedent); the row-47 deletion
is documented in-file naming the covering test (tools/test_maya_bench_compare.py:71-75, re-read).

No GPU, no CUDA/HIP build, no engine, no nvidia-smi was run or built. The bench harness was re-verified
GPU-safe BEFORE this pass ran tools.test_bench (81 OK, green - the bar net fired on nothing): _barred/_no_
subprocess bar subprocess.run/Popen/os.system with an AssertionError (tools/test_bench.py:31-45, re-read), and
serve.qfn_engine's card-class cache is seeded ("other") so the real bench_start_command's drafting suggestion
never asks the cards (tools/test_bench.py:92-110, re-read). Conversion spot-verification this pass: the
pump-through-view test asserts saw_view == [True] and the queue restoration, the pump thread joined with a
timeout in a finally block (serve/test_read_rate.py:610-655, re-read); the dashboard render test runs the page's
own monitor.js/lib.js/preact.js and asserts the rendered figures (serve/test_dashboard.py:2047, re-read); the
env-helper fixture loops five names plus one unset over the real header (tools/test_engine_env_names.py:48-88,
re-read); the direct-read fixture TU compiles against the real ling_sys.hpp with both refusal paths
(tools/test_direct_read.py:176, re-read); the started-server test saves/restores the stamp fixture and logs under
dir=scratch (tools/test_update_cli.py:1088, re-read); the covering tests for all four deletions/row-47/row-49
stand at the cited lines (grep this pass). The diff's added lines carry no secrets and no outside-repo paths
(grep over the full-range diff this pass - the only absolute strings are the sanctioned venv python in docs; the
one "secret"-pattern hit is the prior review's own prose). Locks/threads: no Lock(/acquire/RLock added anywhere
(grep over added lines: 0 matches) - no nested acquire of a non-reentrant lock; the only threading added is
threading.local()/Event() and the pump test's thread, joined with a timeout in a finally block; the only stdout
touch is one patched StringIO in the added test lines - no stdout-interleaving risk. No live getsource pin
remains (git grep: every match in tools/test_bench.py:1140/:1276/:1358, tools/test_maya_bench_compare.py:71 and
tools/test_setup_qfn.py:2328 is a comment or docstring recording the pin as gone or converted).
tools/review_lint.py and plans/arch-next/SPEC-saguaro.md do not exist in this tree (the spec is
ref/SPEC-saguaro.md; the "Rules checked" line below is carried regardless).

Rules checked: none touched (test- and docs-only diff; VER-1/VER-3 not engaged - no @rule markers or spec.lock
in the tree, VER-3 checked for weakening anyway - none, no test changed from "answered" to "refused/fails";
VER-5/VER-6 plan conformance carried out by this file).

## GPU tests owed to the manager

None from this job: it adds no GPU test and runs none. The engine-side pins listed "remains for -b" need P1
item 8's runnable fake engine (gpu::fake / models/fake / saguaro-fake) or a card; the three remaining lints need
the P1 items 9/11 machinery (rows 35/53 additionally item 8's fake engine, row 3 additionally a working
playwright browser). If the bench harness is ever green-lit on a card-serving box, every card-touching path
must be proven mocked or barred before it runs.