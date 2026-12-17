# REVIEW-RESULT - p1-behaviour-tests-a (pass-31 review)

**Verdict: FIX-FIRST** (plan conformance only - narrowed to the single manager decision the three remaining
lints-by-design's deferral needs; the pass-17 fix's three bench-orchestrator conversions (rows 45-47) and the
pass-21 fix's two conversions (rows 34 and 49) remain FIXED and re-verified sound this pass. No code defect
stands between this job and MERGE once the three lints' deferral is signed or converted.)

Read-only review of `git diff 03991d8aa7260178d0bd328d8dad13b285ba5427..HEAD` (73 commits, re-counted with
git rev-list --count; HEAD 89738500c2, the coder's pass-30 fix report) against PLAN-p1-behaviour-tests-a.md,
REPORT-p1-behaviour-tests-a.md and FIX-REPORT.md.

Since the pass-30 review (ff7caaf8e5, confirmed an ancestor of HEAD) exactly one commit touches the tree -
89738500c2, FIX-REPORT.md rewritten (git diff --stat ff7caaf8e5..HEAD: 1 file, 133+/140-, docs only). The
product tree remains byte-identical over the whole range: the diff's 17 files are 3 docs (FIX-REPORT.md,
REPORT-p1-behaviour-tests-a.md, REVIEW-RESULT.md) + 14 test files, zero product code (pathspec diff re-checked
this pass over serve/qfn_engine.py, serve/server.py, saguaro.py, tools/maya_bench.py, serve/web/, include/,
engines/, src/, configs/, docs/, tools/saguaro/, tools/qwen4/restore_check.py -> 0 lines). The generated
serve/qfn_engine.py is untouched (0-line diff), its header still states it is the source edited directly (:3,
re-read), and tools/saguaro/extract_qfn_engine.py does not exist (tools/saguaro/ re-listed this pass) - no
generator run is due. Feature-OFF behaviour unchanged trivially - a test- and docs-only diff. The tree was
clean at review start (git status --short empty) and after this review's test runs.

## Plan conformance (VER-6, ref/SPEC-saguaro.md:293 - the brief's binding clause)

| PLAN item | Status |
|---|---|
| 1. List every source-text test, expect ~45 | **done** - ea9287a376 (list) + REPORT section 1: 56 numbered rows re-counted this pass (grep over the table: 56 rows, numbered 1-56, no gaps or duplicates; 28 serve/ + 28 tools/) / 62 test methods counted literally (rows 26 and 52 carry two and six), 53 pure source-text methods once the 4 hybrids (rows 29-32) and the lints-by-design are set aside; the excess over ~45 is the engine-side family, explained. |
| 2. Convert the first half (serve/ and tools/) into behaviour tests that run the code with fakes; each converted test keeps its @rule tag | **MISSING for the three lints-by-design (rows 3, 35, 53) - deferred by the coder without the required signed PLAN-UPDATE/DECISIONS record -> FIX-FIRST** (finding F1''', carried unchanged from the second through thirtieth passes). Done for everything else: rows 18-22, 28, 36-38, 42-44, 50, 55 (original job + fix pass), rows 45-47 (pass-17 fix, e883d34cbc), and rows 34 and 49 (pass-21 fix, 9cf78a407e / 99af28cdf8); the engine-side pins (rows 1, 2, 6-17, 23-26, 33, 39-41, 48, 51-52, 54) need P1 item 8's runnable fake engine, are listed for -b and were not deleted (item 3 honoured). The @rule-tag clause is vacuous: no @rule markers in any tracked .py (git grep rc=1 this pass), no spec.lock, no tools/spec/ (all re-checked this pass; P0 item 1 not landed); conversions keep docstrings and "(was a pin over ...; P1 item 7: it runs ...)" notes instead. |
| 3. Delete a source-text test only when its behaviour test exists | **done** - re-derived from the full-range diff this pass: exactly eight `def test_` lines removed, seven added. Four outright deletions, each covered by a behaviour test that exists AND runs: test_read_heartbeat's driver pin covered by DriverReadLive (serve/test_read_heartbeat.py:63) and its server+page pin by LiveEverySecond (:241) plus serve/test_dashboard.py:2047's test_a_reading_row_shows_its_staging_and_the_new_tokens; row 47's pin in tools/test_maya_bench_compare.py (deletion documented in-file at :71-75, naming the covering test; the module re-verified this pass as a pure removal - ast.parse clean, 16 test defs, zero `maya` attribute uses, no `import saguaro`) covered by CompareFreshSessions' test_every_compare_session_gets_its_own_fresh_folder_and_they_go_with_the_run (tools/test_bench.py:1376/:1383); row 49's test_port_pins covered by RestoreCheckFlow.test_the_tool_runs_on_the_new_names_and_refuses_the_old (tools/qwen4/test_restore_check.py:297/:380). Four in-place conversions: test_on_read_lambda_signature -> test_the_engine_side_positional_call_lands_prov_and_rms_on_its_stat; test_markers_live_in_the_app -> test_the_app_really_draws_the_three_panels; test_ling_sys_direct_reader_contract_present -> test_ling_sys_direct_reader_reads_exact_spans; test_server_py_prints_it_... -> test_the_started_server_prints_it_... Row 34's conversion keeps its method name (no def-line delta). No source-text test deleted without a behaviour test; no weakening, no "answered"->"refused" (VER-3 checked anyway - none; row 34's dropped launcher-text assertion and row 49's dead-text residue are the two cosmetic differences, both disclosed - N8 and the report's row-49 entry - and re-verified sound). |
| 4. REPORT: full list, converted, remain for -b, "Rules checked" | **done** - REPORT sections 1-6 present; section 3's table carries 11 rows for the 11 modules; this pass's re-runs match its counts exactly (17/103/35/8/29/3/81/6/13/35+1 env skip/53 OK). |

No PLAN-UPDATE or RCA is named by the PLAN (it names ref/PLAN-migration.md P1 item 7 only, :132; items 8/9/11
at :133/:134/:138 - all re-read this pass); none exists in the tree (git ls-files re-checked this pass, zero
matches over PLAN-UPDATE/RCA/QUESTIONS/spec.lock; ref/ listed - no QUESTIONS-for-ken*.md). ref/DECISIONS.md
carries no entry for this job (latest D-039, the unrelated round-4 sign-off, re-read) and VER-5 at
ref/SPEC-saguaro.md:292: "DECISIONS.md is the single decision log. The manager records, Ken alone signs; agents
and the designer may propose." Per the binding clause, a required item "deferred" by the coder is FIX-FIRST
whatever the reason given - the three lints-by-design are deferred in REPORT section 1 ("remains (a lint, not
convertible)", "remains until the P1 lints land") and in FIX-REPORT's dispositions without a Ken-signed record,
so the verdict is FIX-FIRST on item 2 alone. The coder's pass-30 FIX-REPORT correctly declines to fabricate the
record, re-verified every ground fact against the tree independently this pass, and carries the proposal
sentence for Ken's signature, explicitly proposal-only per VER-5 (verified carried verbatim from 5739e6e27a
modulo line wrapping, diffed against that blob this pass) - the decline is correct and no work is owed the coder.

## Findings

### F1''' (major, the FIX-FIRST driver, carried from F1''/F1' and unchanged from the second through
twentieth passes) - the three lints-by-design (rows 3, 35, 53) still deferred without the required signed record

The three stand, re-read and re-verified this pass at the cited locations:

- Row 3 - serve/test_dashboard.py:922 Offline.test_nothing_loaded_from_the_network (re-read at the cited line):
  the remote-load regex scan over every serve/web reference. Why-not verified against this box: no playwright in
  the sanctioned venv (the FIX-REPORT's import run; the repo's own RealStaticPage test skips when the browser
  cannot reach a local server, and this pass's run of tools.card_tests.test_page_load hit exactly that skip -
  identified by name as RealStaticPage.test_the_static_page_loads_clean_and_says_pass, "the chromium here cannot
  reach a local http server (sandboxed browser: 40 DOM bytes)" - an environment factor, not a code change); the
  repo's CLI-chromium path is incomplete by its own docstring (tools/card_tests/page_load.py:16-18 - "only
  playwright sees the whole network"); and a runtime test witnesses only the references the executed paths
  load, while the scan covers every static reference including paths no run reaches - so item 3 bars the
  deletion and a skip-prone partial browser test would trade coverage (VER-3).
- Row 35 - tools/test_engine_env_names.py:34 EngineSources.test_no_bare_reads (TREES/EXT at :23-24 and the four
  BAD regexes at :25-30, re-read this pass): a universal negative over every C/C++/CUDA source in
  src/+include/+tests/. A run-based check would need the engine to RUN - P1 item 8's fake
  (ref/PLAN-migration.md:133) does not exist (engines/ holds only qfn; the tree's only *fake* files are the
  Python serve-side fakes, none of which executes a line of engines/qfn/src) and the real engine is barred on
  this box; the module's own host-compile fixture (:48-88, re-read - this pass's run compiled and ran it, not
  skipped) compiles one TU against one header and loops five names - it proves the helper for those names, not
  the other files' getenv calls.
- Row 53 - tools/test_repeatable_switches.py:783 test_every_switch_read_is_classified (re-read): engines/qfn/src
  is a C/C++/CUDA tree with no Python, same family as row 35, plus the REVIEW-versus-NEUTRAL classification is a
  recorded human decision no run produces (the module's own failure message says so).

All three belong to the P1 items 9/11 lint machinery (ref/PLAN-migration.md:132-138 re-read at items 7/8/9/11)
- a category error REPORT section 6 item 2 itself names. The review accepted that move only "provided Ken's
PLAN-UPDATE says so" (pass-24 review, carried forward); no signed record exists. **Resolution is one manager
act, either path: (a) a Ken-signed PLAN-UPDATE or DECISIONS.md entry accepting the three lints' deferral onto
the P1 items 9/11 machinery (the proposal sentence FIX-REPORT carries is ready for signature - verified carried
verbatim from 5739e6e27a this pass), or (b) the three converted by future work once item 8's fake engine / a
working playwright browser exists.** The coder cannot issue either (VER-5); faking either would be exactly what
the prior passes correctly refused.

### Minor findings

None new. Carried from prior passes, no action owed:

- N2 (waived): six bare `TemporaryDirectory()` sites in test code (serve/test_dashboard.py :36/:453/:976,
  tools/test_page_check.py:227, tools/card_tests/test_page_load.py:460, tools/qwen4/test_restore_check.py:462)
  - repo-wide waiver; the conversions this job added use `dir=scratch` (re-read at
  tools/test_engine_env_names.py:76 and tools/test_update_cli.py:1117); converting the six would reverse an
  explicit "no action owed" and force re-runs of three named modules for no review-requested benefit.
- N3 (waived): test_update_cli's stale-stamp fixture lives under build/ (gitignored) - build/ confirmed absent
  after this pass's run (fixture cleaned up; test -e build -> ABSENT).
- N7 (observation): bench()'s never-removed sys.path.insert (saguaro.py:7691) - fixing it would edit product
  code this job's diff deliberately never touches; not this job's.
- N8 (observation): row 34's conversion drops the launcher-text assertion; verified sound - the real start path
  (maya.read_json + the two renames at saguaro.py:6855-6856 + SV.child_env at serve/server.py:12726) runs over
  every repo config with negative controls; the residual (an old spelling in source text no code path reads) is
  the rename lint machinery's home.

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
| tools.card_tests.test_page_load | 35 OK (skipped=1, the environment-dependent sandboxed-browser test) | yes |
| tools.test_update_cli | 53 OK | yes (build/ gone after; tree clean after) |

The three modules whose conversions are not among the eleven named (tools/test_ds4_w4a8_switch.py - row 34,
tools/qwen4/test_restore_check.py - row 49, tools/test_maya_bench_compare.py - row 47's deletion) were NOT run
(the rule: only the named modules, one at a time - the report's own pass-17/21 precedent); each parses clean
(ast.parse this pass: 20/14/16 test defs), the row-47 deletion is documented in-file naming the covering test,
and the coder's scratch/verify_row34.py / verify_row49.py stand in scratch/ (re-listed this pass).

No GPU, no CUDA/HIP build, no engine, no nvidia-smi was run or built. The bench harness was re-verified
GPU-safe BEFORE this pass ran tools.test_bench (81 OK, green - the bar net fired on nothing): _no_subprocess
bars subprocess.run/Popen/os.system with an AssertionError (tools/test_bench.py:31-41), every subprocess call
in saguaro.py / maya_bench.py / serve/server.py goes through the module attribute (grep: no
`from subprocess import ...` anywhere), the harness's config backend is "cuda" so the intel-card path
(saguaro.py:7750, reached only when backend == "intel") is not taken and S.intel_gpus/S.amd_gpus are barred
anyway, S.gpus() is faked, MB.machine_quiet/wait_quiet/take_locks/run_session/summarize/commit_of and
SV.child_env are faked, and QE._CARD_CLASS is seeded so the real bench_start_command's drafting suggestion
never asks the cards (:92-110, re-read). Conversion spot-verification this pass: the pump-through-view test
asserts saw_view == [True] and the queue restoration, the pump thread joined with a timeout in a finally block
(serve/test_read_rate.py:610-655, re-read); the dashboard test asserts the page's own compact() figures and the
Prefill slot's "–" off live.read_states (serve/test_dashboard.py:2047-2100, re-read); the env-helper fixture
loops the five names DS4_READ_HELP/DS4_BORROW/HY4_HOT/HY4_SLOT_GB/GLM_SPLIT plus an unset name
(tools/test_engine_env_names.py:63, re-read); the direct-read fixture exercises both refusal paths against the
real ling_sys.hpp (tools/test_direct_read.py:176+, re-read); the started-server test runs the real serve.server
over the mock engine with the stamp saved/restored in a finally block (tools/test_update_cli.py:1088+,
re-read). The diff's added lines carry no secrets and no outside-repo paths (grep over the full-range diff this
pass - the only absolute strings are URL paths like "/health"; the sanctioned venv python appears only in docs).
Locks/threads: the only threading in the diff's added lines is threading.local()/Event() and the pump test's
thread, joined with a timeout in a finally block (serve/test_read_rate.py:643-651), no Lock/acquire added
anywhere - no nested acquire of a non-reentrant lock; the only stdout touch is one test's patched StringIO -
no stdout-interleaving risk. tools/review_lint.py and plans/arch-next/SPEC-saguaro.md do not exist in this tree
(the spec is ref/SPEC-saguaro.md). All twelve commit hashes the REPORT cites re-verified to exist
(git cat-file -t this pass).

Rules checked: none touched (test- and docs-only diff; VER-1/VER-3 not engaged, VER-3 checked for weakening
anyway - none; VER-5/VER-6 plan conformance carried out by this file).

## GPU tests owed to the manager

None from this job: it adds no GPU test and runs none. The engine-side pins listed "remains for -b" need P1
item 8's runnable fake engine (gpu::fake / models/fake / saguaro-fake) or a card; the three remaining lints need
the P1 items 9/11 machinery (rows 35/53 additionally item 8's fake engine, row 3 additionally a working
playwright browser). If the bench harness is ever green-lit on a card-serving box, every card-touching path
must be proven mocked or barred before it runs.