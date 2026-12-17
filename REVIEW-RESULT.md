# REVIEW-RESULT - p1-behaviour-tests-a (pass-26 review)

**Verdict: FIX-FIRST** (plan conformance only - narrowed to the single manager decision the three remaining
lints-by-design's deferral needs; the pass-17 fix's three bench-orchestrator conversions (rows 45-47) and the
pass-21 fix's two conversions (rows 34 and 49) are FIXED and re-verified sound this pass. No code defect stands
between this job and MERGE once the three lints' deferral is signed or converted.)

Read-only review of `git diff 03991d8aa7260178d0bd328d8dad13b285ba5427..HEAD` (67 commits, re-counted with
git rev-list --count; HEAD 5739e6e27a, the coder's pass-25 fix report) against PLAN-p1-behaviour-tests-a.md,
REPORT-p1-behaviour-tests-a.md and FIX-REPORT.md.

Since the pass-24 review (9634971ef4, an ancestor of HEAD - confirmed) exactly two commits touch the tree -
9634971ef4 itself (REVIEW-RESULT.md) and 5739e6e27a (FIX-REPORT.md rewritten) - both docs only. The product tree
remains byte-identical over the whole range: the diff's 17 files are 3 docs (FIX-REPORT.md,
REPORT-p1-behaviour-tests-a.md, REVIEW-RESULT.md) + 14 test files, zero product code (pathspec diff re-checked
this pass over serve/qfn_engine.py, serve/server.py, saguaro.py, tools/maya_bench.py, serve/web/, include/,
engines/, src/, configs/, docs/, tools/saguaro/, tools/qwen4/restore_check.py -> 0 lines). The generated
serve/qfn_engine.py is untouched (0-line diff), its header still states "This file is the source: edit it
directly" (re-read), and tools/saguaro/extract_qfn_engine.py does not exist (tools/saguaro/ re-listed:
check_monitor.py, fixtures, migrate_configs.py, rename_*.py, smoke_profiles.py) - no generator run is due.
Feature-OFF behaviour unchanged trivially - a test- and docs-only diff.

## Plan conformance (VER-6, ref/SPEC-saguaro.md:293 - the brief's binding clause)

| PLAN item | Status |
|---|---|
| 1. List every source-text test, expect ~45 | **done** - ea9287a376 (list) + REPORT section 1: 56 numbered rows (28 serve/ + 28 tools/) / 62 test methods counted literally (rows 26 and 52 carry two and six), 53 pure source-text methods once the 4 hybrids (rows 29-32) and the lints-by-design (rows 3, 34, 35, 49, 53) are set aside; the excess over ~45 is the engine-side family, explained. Rows 54/55 (added by the fix pass) and 56 (pass-2 fix) are in the 56. |
| 2. Convert the first half (serve/ and tools/) into behaviour tests that run the code with fakes; each converted test keeps its @rule tag | **MISSING for the three lints-by-design - deferred by the coder without the required signed PLAN-UPDATE/DECISIONS -> FIX-FIRST** (finding F1''', carried from F1''/F1'). Done for everything else: rows 18-22, 28, 36-38, 42-44, 50, 55 (original job + fix pass), rows 45-47 (pass-17 fix, e883d34cbc - harness re-read and run green this pass, below), and rows 34 and 49 (pass-21 fix, 9cf78a407e / 99af28cdf8 - committed code and scratch verification re-run green this pass, below); the engine-side pins (rows 1, 2, 6-17, 23-26, 33, 39-41, 48, 51-52, 54) need P1 item 8's runnable fake engine, are listed for -b and were not deleted (item 3 honoured). The @rule-tag clause is vacuous: no @rule markers, no spec.lock, no tools/spec/ exist in this tree (re-verified this pass - grep over serve/ tools/ 0 matches, git ls-files 0 spec.lock/tools/spec); P0 item 1 not landed; conversions keep docstrings and "(was a pin over ...; P1 item 7: it runs ...)" notes instead. |
| 3. Delete a source-text test only when its behaviour test exists | **done** - re-derived from the full-range diff this pass: exactly eight `def test_` lines removed - four outright deletions, each covered by a behaviour test that exists AND runs (test_read_heartbeat's two pins: the driver pin covered by DriverReadLive, serve/test_read_heartbeat.py:63, the server+page pin by LiveEverySecond (:241) plus serve/test_dashboard.py:2047's test_a_reading_row_shows_its_staging_and_the_new_tokens - both modules ran green this pass; row 47's pin in tools/test_maya_bench_compare.py covered by CompareFreshSessions' test_every_compare_session_gets_its_own_fresh_folder_and_they_go_with_the_run, tools/test_bench.py:1383, which ran green this pass; row 49's test_port_pins covered by RestoreCheckFlow.test_the_tool_runs_on_the_new_names_and_refuses_the_old, tools/qwen4/test_restore_check.py:380, added in the same module - its logic re-run green this pass from scratch/verify_row49.py after reading it in full) + four in-place conversions (test_on_read_lambda_signature -> test_the_engine_side_positional_call_lands_prov_and_rms_on_its_stat, serve/test_read_rate.py:660; test_markers_live_in_the_app -> test_the_app_really_draws_the_three_panels; test_ling_sys_direct_reader_contract_present -> test_ling_sys_direct_reader_reads_exact_spans; test_server_py_prints_it_... -> test_the_started_server_prints_it_...); row 34's conversion keeps its method name (no def-line delta). Seven `def test_` lines added. No source-text test deleted without a behaviour test; no weakening, no "answered"->"refused" (VER-3 not engaged - no spec.lock - checked anyway; row 34's dropped launcher-text assertion and row 49's dead-text residue are the two cosmetic differences, both disclosed and analysed under N8 and the row-49 entry). |
| 4. REPORT: full list, converted, remain for -b, "Rules checked" | **done** - REPORT sections 1-6 present; section 3's table carries 11 rows for the 11 modules; this pass's re-runs match its counts exactly (17/103/35/8/29/3/81/6/13/35+1 env skip/53 OK). |

No PLAN-UPDATE or RCA is named by the PLAN (it names ref/PLAN-migration.md P1 item 7 only, :132 "The ~45
source-text tests become behaviour tests (M x2)"; items 8/9/11 at :133/:134/:138 re-read); none exists in the
tree (git ls-files re-checked this pass, zero matches over PLAN-UPDATE/RCA/QUESTIONS/spec.lock;
`git log --all --diff-filter=A` over '*QUESTIONS*'/'*PLAN-UPDATE*' empty). ref/DECISIONS.md carries no entry for
this job (log re-read; latest D-039, the unrelated round-4 sign-off) and VER-5 at ref/SPEC-saguaro.md:292: "The
manager records, Ken alone signs; agents and the designer may propose." Per the binding clause, a required item
"deferred" by the coder is FIX-FIRST whatever the reason given - the three lints-by-design are deferred in
REPORT section 1 ("remains (a lint, not convertible)", "remains until the P1 lints land") and in FIX-REPORT's
"Remains deferred"/"remains" dispositions without a Ken-signed record, so the verdict is FIX-FIRST on item 2
alone. The coder's pass-25 FIX-REPORT correctly declines to fabricate the record (no DECISIONS entry, no
PLAN-UPDATE and no QUESTIONS file written this pass) and carries the proposal sentence for Ken's signature,
explicitly proposal-only per VER-5.

## Findings

### F1''' (major, the FIX-FIRST driver, carried from F1''/F1') - the three lints-by-design (rows 3, 35, 53) still deferred without the required signed record

The three stand, re-read and re-verified this pass at the cited locations:

- Row 3 - serve/test_dashboard.py:922 Offline.test_nothing_loaded_from_the_network: the remote-load regex scan
  over every serve/web/*.{js,css,html,svg,webmanifest} reference. The scan's subject re-counted this pass via
  git ls-files serve/web: 16 .js, 8 .css, the one index.html, 7 .svg, 1 .webmanifest - 33 files (the two .woff2
  and two .txt are outside the scan's extensions). Why-not verified against this box: `import
  playwright.sync_api` -> ModuleNotFoundError in the sanctioned venv (run this pass); the repo's CLI-chromium
  path is incomplete by its own docstring (tools/card_tests/page_load.py:18 - "only playwright sees the whole
  network"); the repo's own RealStaticPage test is environment-dependent (this pass's run of
  tools.card_tests.test_page_load hit its skip - "the chromium here cannot reach a local http server (sandboxed
  browser: 40 DOM bytes)"; the pass-22 run did not - an environment factor, not a code change); and a runtime
  test witnesses only the references the executed paths load, while the scan covers every static reference
  including error-path fetches and conditional icons no run reaches. Plan item 3 bars deleting the scan until a
  behaviour test covering the whole guarantee exists; no such test can exist on this box.
- Row 35 - tools/test_engine_env_names.py:34 EngineSources.test_no_bare_reads: the bare DS4_*/HY4_* env-read
  scan over TREES = ("src", "include", "tests"), EXT = .c/.cc/.cpp/.cu/.cuh/.h/.hpp/.inc/.mm (re-read at
  :23-24). The subject is C/C++/CUDA source; the guarantee is a universal negative over every file; a run would
  need the engine to RUN (P1 item 8's gpu::fake / models/fake / saguaro-fake, ref/PLAN-migration.md:133), barred
  on this box. No host-compile extraction harness reaches it - extracting and running one function proves
  nothing about the other files' getenv calls.
- Row 53 - tools/test_repeatable_switches.py:783 test_every_switch_read_is_classified: the audit that every
  SAGUARO_* switch engines/qfn/src reads is classified in the file's own REVIEW/NEUTRAL lists. The subject
  re-counted against the tree this pass (git ls-files engines/qfn/src): 268 .cpp, 95 .cu, 13 .hpp, 9 .cuh,
  2 .inl, 2 .inc, 1 .in, 1 .h and 0 .py. Same family as row 35, plus the REVIEW-versus-NEUTRAL classification
  is a recorded human decision (the module's own docstring: "the mode's coverage of a new knob is a decision,
  not an accident"); no run produces it.

**Rows 34 and 49 (pass-21) and rows 45-47 (pass-17) - the finding's other members - are FIXED and re-verified
sound this pass**, independently, not from the reports' memory:

- Rows 45-47 (e883d34cbc) - the bench-pipeline harness in tools/test_bench.py (:31-145, re-read in full this
  pass) runs the REAL maya.bench() / maya.bench_compare() orchestrators (saguaro.py:7656 / :7886, 15,455 lines,
  re-counted) over fakes: every card-, build- and subprocess-touching path mocked or barred - _no_subprocess
  bars subprocess.run/Popen/os.system with AssertionError (:31-40), MB.start_command and MB.machine_quiet
  barred, S.amd_gpus()/S.intel_gpus() barred, S.gpus() faked, MB.wait_quiet answered "quiet", the GPU locks
  faked, urlopen -> OSError, the tokenizer faked via sys.modules, QE._CARD_CLASS seeded "other" so the builder's
  drafting suggestion never asks this box's cards; maya.bench_start_command wrapped with the real one underneath
  and every call recorded with its session folder's state. The card-probing call sites it bars were re-read
  (saguaro.py: MB.machine_quiet :7711, S.amd/intel/gpus :7745, MB.run_session :7765). Row 45's converted test
  (:1275) and row 46's (:1357) carry the "(was an inspect.getsource pin ...; P1 item 7: it runs ...)" note; no
  live getsource call stands in tools/test_bench.py or tools/test_maya_bench_compare.py (the four remaining
  "getsource" matches are all comments). Row 47's pin deletion is a pure removal (import saguaro as maya gone -
  its only use; 16 `def test_` stand; ast.parse clean). tools.test_bench 81 OK this pass - the harness ran green,
  CPU only.
- Row 34 (9cf78a407e) - tools/test_ds4_w4a8_switch.py:455 SourceFacts.test_no_config_pins_the_switch_on
  (was a text scan of configs/*.json + root *.json + saguaro.py's launcher text) now runs the real start path:
  maya.read_json + the two renames server_command runs (migrate_env_names, then migrate_engine_env_names,
  saguaro.py:6855-6856 - re-read) + SV.child_env (serve/server.py:3650; the line-protocol start path's builder,
  `env = child_env(cfg)` at serve/server.py:12726 - re-read) over every repo config with the switch scrubbed
  from the shell env. Strictly stronger than the scan: an OLD-spelling config is rewritten to the SAGUARO_ name
  on its way to the engine, and the test carries both synthetic pins (DS4_MXFP4_WMMA_FP8,
  MAYA_DS4_MXFP4_WMMA_FP8) as negative controls. QE.child_env deliberately not run: qfn_engine.py:4430
  (gpu_speed_scores - the card-probe reason, re-read) would probe the cards. Re-run green this pass from
  scratch/verify_row34.py (read in full first for safety): all FIVE configs clean (pathlib's glob matches the
  hidden .saguaro-last-good.json too), both negative controls caught. The committed test's logic matches the
  scratch script line for line. The dropped launcher-text half is analysed under N8.
- Row 49 (99af28cdf8) - tools/qwen4/test_restore_check.py: RestoreCheckPins.test_port_pins (the rename-residue
  scan of restore_check.py's own source) DELETED with
  RestoreCheckFlow.test_the_tool_runs_on_the_new_names_and_refuses_the_old (:380) in place (plan item 3). It
  runs the REAL tool over the fake engine, which records every launch's argv and env: --items ram --save-timeout
  30 runs green (PASS ram + ctx_source=ram); the ram item's engine lands in its own sessions-ram/ folder; the
  launch record carries --layer-split auto and SAGUARO_NO_LARGEPAGES=1 and none of the old names; the real
  parser refuses --split-gpus and --mtp (SystemExit 2); the deleted saves_check item runs nothing (ret 1, no
  verdict); the real --help carries --save-timeout and none of the old spellings. The pin's sess_event= /
  ctx_source= and tokenizer.ggml.tokens presence checks have behavioural twins beside it (test_engine_line_regexes,
  test_chat_ids_from_the_model). Re-run green this pass from scratch/verify_row49.py (read in full first for
  safety; nvidia-smi never ran - run_tool patches rc.subprocess.run to fail, the module's own harness); the
  committed test's logic matches the scratch script. The one guarantee only the scan had - an old spelling left
  in source text no code path reads - is disclosed in the test and REPORT section 2 as the rename lint machinery's
  (P1 items 9/11) home: cosmetic residue, not behaviour. Both modules ast.parse clean this pass (20 and 14 test
  defs stand).

**What would make this MERGE (one manager act):** a Ken-signed PLAN-UPDATE (or DECISIONS.md entry) accepting the
three lints-by-design's deferral onto the P1 items 9/11 lint machinery (ref/PLAN-migration.md:134 "The layering
lint", :138 "The no-include-source lint" - re-read). The coder's pass-25 FIX-REPORT carries the sentence for
that purpose (FIX-REPORT.md:103-115), proposal-only per VER-5. With that recorded this job is MERGE: no code
defect stands between it and MERGE, rows 34, 45-47 and 49 are converted and verified, item 3 is honoured, and
every other source-text test is either converted, an accepted hybrid, an asset check, or listed for -b under
P1 item 8.

### N8 (nit, observation - no action owed) - carried

Row 34's dropped launcher-text assertion (the old pin's assertNotIn(SWITCH, saguaro.py's text)). Verified sound
in the prior passes and unchanged since (product tree byte-identical): server_command's own env adds no config
env of its own on this path, the engine's environment is built inside the server process by child_env(cfg)
(serve/server.py:12726), which the converted test runs over all five configs; no repo config carries the
switch. The residual the dropped assertion would have caught - future launcher code putting the switch into the
server env outside any config - is a source-text audit (the rename lint machinery's, P1 items 9/11, home). No
action owed.

### N2 (nit, carried waived - no action owed)

The bare `TemporaryDirectory()` (OS tempdir) pattern stands and is waived ("Standard repo-wide practice"). No
file in the diff changed since the pass-24 review's enumeration (serve/test_dashboard.py :36/:453/:976,
tools/test_page_check.py:227, tools/card_tests/test_page_load.py:460, tools/qwen4/test_restore_check.py:462 -
the pre-existing one; serve/test_read_rate.py none; tools/test_update_cli.py's started-server test uses
dir=scratch). No action owed.

### N3 (nit, carried waived - no action owed)

tools/test_update_cli.py's started-server test borrows build/MAYA-BUILD.json as a stale-stamp fixture (git
ignored, saved and restored in a finally block). Re-verified this pass: build/ absent after this pass's run of
the module. No action.

### N7 (nit, observation - no action owed)

bench()'s never-removed `sys.path.insert(0, str(ROOT))` (saguaro.py:7691, re-read inside bench() this pass)
stands as the pass-19 review analysed it: harmless, a product-code side effect the harness inherits, affecting
no assertion. Fixing it would mean editing product code this job's diff deliberately never touches. No action
owed.

## Verification performed this pass (all CPU-only, no GPU)

- Tree state: `git status` clean at start and end; the range's 17 files are 3 docs + 14 test files, zero
  product code (pathspec-checked, 0 lines); serve/qfn_engine.py 0-line diff, no generator run due (extractor
  absent; the file is its own source per its header). The pass-25 FIX-REPORT (5739e6e27a) verified accurate:
  F1''' NOT FIXED as the manager act it is (no fabricated entry, no unsigned proposal recorded as the fix), the
  three why-nots re-verified against the tree this pass (playwright absence run-verified; engines/qfn/src
  re-count matched exactly; serve/web re-counted; the row-34/49/17 conversions and the cited product lines -
  saguaro.py:6855-6856/:7656/:7691/:7711/:7745/:7765, serve/server.py:3650/:12726, qfn_engine.py:4430 - all
  re-read), the nits carried, the proposal sentence carried.
- All 11 named modules re-run one at a time with /opt/llm/saguaro/.venv/bin/python (unittest; the venv has no
  pytest), counts matching REPORT section 3 exactly: serve.test_read_heartbeat 17 OK, serve.test_dashboard 103
  OK, serve.test_read_rate 35 OK, tools.test_engine_env_names 8 OK (the host-compile fixture ran, not skipped),
  tools.test_setup_clangcl 29 OK, tools.test_tuning_doc 3 OK, tools.test_bench 81 OK (the bench harness ran
  green, CPU only - its bar net re-read and the green run together mean no card probe was possible),
  tools.test_direct_read 6 OK (the host-compiled DirectGgufReader ran), tools.test_page_check 13 OK (the Node
  render + route test ran), tools.card_tests.test_page_load 35 OK with 1 skip - the environment-dependent
  sandboxed-browser RealStaticPage skip REPORT section 3 records (re-verified by name this pass: "the chromium
  here cannot reach a local http server"; the new panels test ran green), tools.test_update_cli 53 OK; build/
  gone after test_update_cli; tree clean after. tools.test_maya_bench_compare NOT run - not among the eleven
  named modules; its edit re-verified as a pure deletion (ast.parse clean, 16 `def test_` stand, the only
  "maya" matches the docstring, the run line, `import maya_bench as MB` and the deletion's comment).
- The two pass-21 modules NOT run as test modules (not among the named eleven; the pass-17 precedent) - but
  each conversion's logic re-run green this pass from the coder's scratch scripts AFTER reading both scripts in
  full for safety (scratch/verify_row34.py: read_json + the two renames + SV.child_env over all five repo
  configs, both negative controls caught; scratch/verify_row49.py: the real tool over the fake engine, all four
  parts, nvidia-smi never ran - run_tool patches rc.subprocess.run to fail). Both CPU-only, both in-worktree;
  the scratch work dir cleaned itself (absent after). The committed test code and the scratch scripts are the
  same logic (re-read side by side); both modules ast.parse clean this pass.
- Item 3 re-derived from the full-range diff: eight removed `def test_` lines (four covered deletions + four
  in-place conversions; row 34's conversion keeps its method name) and seven added - no test weakened, none
  changed from answered to refused/fails.
- Locks/threads/stdout: the only threading in the whole range is serve/test_read_rate.py's pump test
  (re-read at :610-655: threading.Thread + queue.Queue, `t.join(timeout=10)` at :650, the saw_view assertion at
  :651 fails loudly if the timing breaks, the count and queue-restoration assertions stand; queue.Queue is
  internally thread-safe, no non-reentrant lock acquired; _admission_wait runs on the main thread, the pump only
  puts); the remaining threading lines added in the range are threading.Event()/threading.local() passed to the
  real service/engine code under test; the row-34 test's redirect_stdout/redirect_stderr is confined to the
  test; no stdout-interleaving risk (single-threaded elsewhere; the bench harness's output goes to the test
  process's stdout in order).
- No secrets and no paths outside the repo in the diff's added code (all added code lines scanned: the only
  absolute-path-like strings are URL/module paths inside test assertions - "/preact.js", "/health", "/app.js";
  no /data, /tmp, /opt or /home reference; no secret-like strings). The scratch scripts use only in-worktree
  paths.
- ref/PLAN-migration.md items 7/8/9/11 at :132/:133/:134/:138 and VER-1..VER-6 at ref/SPEC-saguaro.md re-read;
  tools/review_lint.py and plans/arch-next/SPEC-saguaro.md do not exist in this tree (the spec is
  ref/SPEC-saguaro.md); no spec.lock, no tools/spec/, no @rule markers anywhere (git ls-files + grep,
  re-verified). The cited commits all exist (ea9287a376, e883d34cbc, 9cf78a407e, 99af28cdf8, 53b4a66213,
  9634971ef4, 5739e6e27a - the range's own history re-walked this pass).

## GPU tests owed to the manager

None from this job: it adds no GPU test and runs none (REPORT section 5, re-verified). The engine-side pins
listed "remains for -b" in REPORT section 1 (rows 1, 2, 6-17, 23-26, 33, 39-41, 48, 51-52, 54) need P1 item
8's gpu::fake / models/fake / saguaro-fake or a card; they are listed there for -b and untouched. The three
remaining lints (rows 3, 35, 53) need the P1 items 9/11 lint machinery (rows 35/53 additionally P1 item 8's
fake engine; row 3 additionally a box with a working browser) - see the F1''' entry. This pass ran nothing on
a GPU: no CUDA/HIP build, no engine, no nvidia-smi; the bench harness is CPU-only by construction (its bar net
re-verified by the green 81-test run).

Rules checked: none touched (test- and docs-only diff; no @rule tags or spec.lock in the tree - P0 item 1 not
landed, VER-1/VER-3 not engaged; VER-3 checked for weakening anyway - none, the two cosmetic differences
disclosed and analysed above; VER-5/VER-6 plan conformance carried out by this file).