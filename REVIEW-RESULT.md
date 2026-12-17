# REVIEW-RESULT - p1-behaviour-tests-a (pass-22 review)

**Verdict: FIX-FIRST** (plan conformance only - narrowed to the single manager decision the three remaining
lints-by-design's deferral needs; the pass-21 fix's two conversions (rows 34 and 49) are FIXED and verified
sound this pass. No code defect stands between this job and MERGE once the three lints' deferral is signed
or converted.)

Read-only review of `git diff 03991d8aa7260178d0bd328d8dad13b285ba5427..HEAD` (63 commits: the original
job + the fix passes + the review passes and fix reports between them; HEAD 292be5bf4a, the coder's pass-21
fix report) against PLAN-p1-behaviour-tests-a.md, REPORT-p1-behaviour-tests-a.md and FIX-REPORT.md.

Since the pass-19 review (fc5143dcc8, an ancestor of HEAD - confirmed) four commits touch the tree:
9cf78a407e (row 34 converted), 99af28cdf8 (row 49 converted), d6152cb3a3 (REPORT synced), 292be5bf4a
(FIX-REPORT). The product tree remains byte-identical over the whole range: the diff's 17 files are 3 docs
(FIX-REPORT.md, REPORT-p1-behaviour-tests-a.md, REVIEW-RESULT.md) + 14 test files, zero product code
(empty diff re-checked with explicit pathspecs: serve/qfn_engine.py, serve/server.py, saguaro.py, src/,
include/, engines/, configs/, docs/, tools/maya_bench.py, tools/page_check.py, tools/card_tests/page_load.py,
tools/saguaro/). The generated serve/qfn_engine.py is untouched (0-line diff), its header still states "This
file is the source: edit it directly" (re-read), and tools/saguaro/extract_qfn_engine.py does not exist
(tools/saguaro/ holds check_monitor.py, fixtures, migrate_configs.py) - no generator run is due.
Feature-OFF behaviour unchanged trivially - a test- and docs-only diff.

## Plan conformance (VER-6, ref/SPEC-saguaro.md - the brief's binding clause)

| PLAN item | Status |
|---|---|
| 1. List every source-text test, expect ~45 | **done** - ea9287a376 (list) + REPORT section 1: 56 numbered rows (28 serve/ + 28 tools/) / 62 test methods counted literally (rows 26 and 52 carry two and six), 53 pure source-text methods once the 4 hybrids (rows 29-32) and the lints-by-design are set aside; the excess over ~45 is the engine-side family, explained. The 56 row lines re-counted from the table this pass (`grep -cE '^\| [0-9]+ \|'` -> 56). |
| 2. Convert the first half (serve/ and tools/) into behaviour tests that run the code with fakes; each converted test keeps its @rule tag | **MISSING for the three lints-by-design - deferred by the coder without the required signed PLAN-UPDATE/DECISIONS -> FIX-FIRST** (finding F1'', narrowed from five to three). Done for everything else: rows 18-22, 28, 36-38, 42-44, 50, 55 (fix pass), rows 45-47 (pass-17 fix, e883d34cbc - verified sound in the pass-19 review, unchanged since), and NEW this pass: rows 34 and 49 (pass-21 fix, 9cf78a407e / 99af28cdf8 - verified sound below); the engine-side pins (rows 1, 2, 6-17, 23-26, 33, 39-41, 48, 51-52, 54) need P1 item 8's runnable fake engine, are listed for -b and were not deleted (item 3 honoured) - the same position the pass-19 review carried. The @rule-tag clause is vacuous: no @rule markers, no spec.lock, no tools/spec/ exist in this tree (re-verified this pass - `git ls-files` zero matches, `grep -rl '@rule' serve tools` zero matches; P0 item 1 not landed); conversions keep docstrings and "(was a pin over ...; P1 item 7: it runs ...)" notes instead. |
| 3. Delete a source-text test only when its behaviour test exists | **done** - re-derived from the full-range diff this pass: exactly eight `def test_` lines removed - four outright deletions, each covered by a behaviour test that exists AND runs (test_read_heartbeat's two pins: the driver pin covered by DriverReadLive, serve/test_read_heartbeat.py:63, the server+page pin by LiveEverySecond plus the new render test serve/test_dashboard.py:2047 - both ran green this pass; row 47's pin in tools/test_maya_bench_compare.py covered by CompareFreshSessions, tools/test_bench.py:1376/:1383, which ran green this pass; row 49's test_port_pins covered by RestoreCheckFlow.test_the_tool_runs_on_the_new_names_and_refuses_the_old, tools/qwen4/test_restore_check.py:380, added in the same module before the deletion - its logic re-run green this pass from scratch/verify_row49.py) + four in-place conversions (test_on_read_lambda_signature -> test_the_engine_side_positional_call_lands_prov_and_rms_on_its_stat, test_markers_live_in_the_app -> test_the_app_really_draws_the_three_panels, test_ling_sys_direct_reader_contract_present -> test_ling_sys_direct_reader_reads_exact_spans, test_server_py_prints_it_... -> test_the_started_server_prints_it_...); row 34's conversion keeps its method name (no def-line delta). Seven `def test_` lines added. No source-text test deleted without a behaviour test; no weakening, no "answered"->"refused" (VER-3 not engaged - no spec.lock - checked anyway; row 34's dropped launcher-text assertion and row 49's dead-text residue are the two cosmetic differences, both disclosed and analysed under F1''/N8). |
| 4. REPORT: full list, converted, remain for -b, "Rules checked" | **done** - REPORT sections 1-6 present; section 3's table carries 11 rows for the 11 modules; this pass's re-runs match its counts exactly (17/103/35/8/29/3/81/6/13/35/53 OK). |

No PLAN-UPDATE or RCA is named by the PLAN (it names ref/PLAN-migration.md P1 item 7 only); none exists in
the tree (git ls-files re-checked this pass, zero matches). ref/DECISIONS.md carries no entry for this job
(entries re-read; latest D-039, the unrelated round-4 sign-off) and no QUESTIONS-for-ken*.md exists in ref/
(listed). Per the binding clause, a required item "deferred" by the coder is FIX-FIRST whatever the reason
given - the three lints-by-design are deferred in REPORT section 1 ("remains (a lint, not convertible)",
"remains until the P1 lints land") and in FIX-REPORT section "Rows 3, 35, 53 - NOT converted" without a
Ken-signed PLAN-UPDATE or DECISIONS entry, so the verdict is FIX-FIRST on item 2 alone. The coder's pass-21
FIX-REPORT correctly declines to fabricate the record and carries the narrowed proposal sentence for Ken's
signature, explicitly proposal-only per VER-5 (ref/SPEC-saguaro.md: "The manager records, Ken alone signs").

## Findings

### F1'' (major, the FIX-FIRST driver, NARROWED from F1') - the three lints-by-design (rows 3, 35, 53) still deferred without the required signed record

The three stand, re-read and re-verified this pass at the cited locations:

- Row 3 - serve/test_dashboard.py:922 Offline.test_nothing_loaded_from_the_network: the remote-load regex
  scan over every serve/web/*.{js,css,html,svg,webmanifest} reference. Why-not verified against this box:
  `import playwright.sync_api` -> ModuleNotFoundError in the sanctioned venv (run this pass); the JS runtime
  half is Node-runnable but the static half (html/css/svg/webmanifest references) has no runner but a
  browser, and the repo's own RealStaticPage test is environment-dependent (it skipped in the pass-19 run
  and ran in this pass's - see the verification section); plan item 3 bars deleting the scan until a
  behaviour test covering the whole guarantee exists.
- Row 35 - tools/test_engine_env_names.py:34 EngineSources.test_no_bare_reads: the bare DS4_*/HY4_* env-read
  scan over TREES = ("src", "include", "tests") with EXT = .c/.cc/.cpp/.cu/.cuh/.h/.hpp/.inc/.mm (re-read at
  :23-24). The subject is C/C++/CUDA source; the guarantee is a universal negative over every file; a run
  would need the engine to RUN (P1 item 8's gpu::fake / models/fake / saguaro-fake), barred on this box.
- Row 53 - tools/test_repeatable_switches.py:783 test_every_switch_read_is_classified: the audit that every
  SAGUARO_* switch engines/qfn/src reads is classified in the file's own REVIEW/NEUTRAL lists. The subject
  re-counted against the tree this pass (git ls-files): engines/qfn/src holds 268 .cpp, 95 .cu, 13 .hpp,
  9 .cuh, 2 .inl, 2 .inc, 1 .in, 1 .h and 0 .py - matching the FIX-REPORT exactly. Same family as row 35.

**Rows 34 and 49 - the finding's other two - are FIXED and verified sound this pass**, independently, not
from the report's memory:

- Row 34 (9cf78a407e) - tools/test_ds4_w4a8_switch.py:455 SourceFacts.test_no_config_pins_the_switch_on
  (was a text scan of configs/*.json + root *.json + saguaro.py's launcher text for SAGUARO_DS4_MXFP4_WMMA_
  FP8) now runs the real start path: maya.read_json + maya.migrate_env_names + maya.migrate_engine_env_names
  (the two renames server_command runs, saguaro.py:6855-6856; the functions at saguaro.py:14758/:14783,
  BARE_ENGINE_ENV at :5672 - re-read) + SV.child_env (serve/server.py:3650; the line-protocol start path's
  engine-env builder, `env = child_env(cfg)` at serve/server.py:12726 - re-read) over every repo config with
  the switch scrubbed from the shell env (mock.patch.dict). Strictly stronger than the scan: a config
  carrying an OLD spelling is rewritten to the SAGUARO_ name on its way to the engine, and the test carries
  both synthetic pins (DS4_MXFP4_WMMA_FP8, MAYA_DS4_MXFP4_WMMA_FP8) as negative controls - re-run green this
  pass from scratch/verify_row34.py, which lists all FIVE configs (pathlib's glob matches the hidden
  .saguaro-last-good.json too - the FIX-REPORT's claim confirmed by the run, not assumed). QE.child_env
  deliberately not run: qfn_engine.py:4430 (gpu_speed_scores - the card-probe reason, re-read at the cited
  line); SV.child_env is pure on this path: gpu_list reads cfg only (serve/server.py:3550, re-read), and the
  family branches that could write (hy4_measure_ids -> data/hy4-*.txt, ik2_draft_ids -> data/ik2-draft-ids-*.txt,
  var/) are gitignored (.gitignore:80-83, confirmed with git check-ignore) and unreached on a bare checkout
  (the configs' tokenizer paths do not exist here; no hip backend in any config). The dropped launcher-text
  half is analysed under N8.
- Row 49 (99af28cdf8) - tools/qwen4/test_restore_check.py: RestoreCheckPins.test_port_pins (the
  rename-residue scan of restore_check.py's own source) DELETED with
  RestoreCheckFlow.test_the_tool_runs_on_the_new_names_and_refuses_the_old (:380) in place (plan item 3).
  It runs the REAL tool over the fake engine, which records every launch's argv and env: --items ram
  --save-timeout 30 runs green (PASS ram + ctx_source=ram - the attribution the pin's ctx_source= presence
  check stood in for); the ram item's engine lands in its own sessions-ram/ folder; the launch record carries
  --layer-split auto and SAGUARO_NO_LARGEPAGES=1 (the tool sets that env itself, restore_check.py:384 -
  re-read) and none of the old names; the real parser refuses --split-gpus and --mtp (SystemExit 2 - and
  --model/--exe/--items are all defaulted at restore_check.py:345-364 with ap.parse_args() at :365, so the
  exit-2 is attributable to the old flags alone, not a missing required argument); the deleted saves_check
  item runs nothing (ret 1, no verdict); the real --help carries --save-timeout and none of the old
  spellings. The pin's sess_event= / ctx_source= / tokenizer.ggml.tokens presence checks have behavioural
  twins beside it: test_engine_line_regexes (:476, runs the real regexes over the engine's exact lines) and
  test_chat_ids_from_the_model (:460, runs the real rc.Chat over a real GGUF). Re-run green this pass from
  scratch/verify_row49.py (all four parts; nvidia-smi never ran - run_tool patches rc.subprocess.run to fail,
  tools/qwen4/test_restore_check.py:288-289, and the fake engine launches via Popen - the module's own
  harness). The one guarantee only the scan had - an old spelling left in source text no code path reads -
  is disclosed in the test and REPORT section 2 as the rename lint machinery's (P1 items 9/11) home:
  cosmetic residue, not behaviour.

**What would make this MERGE (one manager act):** a Ken-signed PLAN-UPDATE (or DECISIONS.md entry) accepting
the three lints-by-design's deferral onto the P1 items 9/11 lint machinery (ref/PLAN-migration.md:134 "The
layering lint", :138 "The no-include-source lint" - re-read; item 7 at :132). The coder's pass-21 FIX-REPORT
carries the narrowed sentence for that purpose (FIX-REPORT.md:111-118), proposal-only per VER-5. With that
recorded this job is MERGE: no code defect stands between it and MERGE, rows 34 and 49 are converted and
verified, item 3 is honoured, and every other source-text test is either converted, an accepted hybrid, an
asset check, or listed for -b under P1 item 8.

### N8 (nit, observation - no action owed) - row 34's dropped launcher-text assertion

The old pin's second half (assertNotIn(SWITCH, saguaro.py's text)) is gone with the conversion. Verified
sound this pass: server_command's own env adds only SAGUARO_RESTART_ON_UPDATE="1" and (conditionally)
PYTHONUNBUFFERED (saguaro.py:7005 region - re-read), and the engine's environment is built inside the server
process by child_env(cfg) (serve/server.py:12726), which the converted test runs over all five configs; no
repo config carries the switch. The residual the dropped assertion would have caught - future launcher code
putting the switch into the server env outside any config - is a source-text audit (the rename lint
machinery's, P1 items 9/11, home), and the old assertion was over-broad anyway (it fired on a comment
mentioning the switch while missing env built from a variable). The converted test's guarantee ("no config
pins the switch on", run end to end) is strictly stronger than what the pin behaviourally carried. No action
owed.

### N2 (nit, carried waived - no action owed)

The bare `TemporaryDirectory()` (OS tempdir) pattern stands and is waived ("Standard repo-wide practice").
The pass-19 review's corrected enumeration re-verified: the pass-21 diff touches none of those files (it
touches tools/test_ds4_w4a8_switch.py, tools/qwen4/test_restore_check.py and two docs); the only
TemporaryDirectory in tools/qwen4/test_restore_check.py is the pre-existing one at :462 (test_chat_ids_from_
the_model), untouched by the diff; the new row-49 test works under SCRATCH = ROOT/"scratch" (in-repo,
:42/:299). No action owed.

### N3 (nit, carried waived - no action owed)

tools/test_update_cli.py's started-server test borrows build/MAYA-BUILD.json as a stale-stamp fixture
(gitignored, saved and restored in a finally block). Re-verified this pass: build/ absent after this pass's
run of the module. No action.

### N7 (nit, observation - no action owed)

bench()'s never-removed `sys.path.insert(0, str(ROOT))` (saguaro.py:7691) stands as the pass-19 review
analysed it: harmless, a product-code side effect the harness inherits, affecting no assertion. Fixing it
would mean editing product code this job's diff deliberately never touches. No action owed.

## Verification performed this pass (all CPU-only, no GPU)

- Tree state: `git status` clean at start and end; the range's 17 files are 3 docs + 14 test files, zero
  product code (pathspec-checked); serve/qfn_engine.py 0-line diff, no generator run due (extractor absent;
  the file is its own source per its header). The pass-21 FIX-REPORT (292be5bf4a) verified accurate: the
  two conversions' claims, the three why-nots (playwright absence run-verified; engines/qfn/src re-count
  matched exactly; TREES/EXT re-read), the five-configs-including-hidden claim (confirmed by running
  verify_row34.py), no PLAN-UPDATE/RCA/DECISIONS entry/QUESTIONS-for-ken (all re-checked), N2/N3/N7 carried.
- All 11 named modules re-run one at a time with /opt/llm/saguaro/.venv/bin/python (unittest; the venv has
  no pytest), counts matching REPORT section 3 exactly: serve.test_read_heartbeat 17 OK, serve.test_dashboard
  103 OK, serve.test_read_rate 35 OK, tools.test_engine_env_names 8 OK (the host-compile fixture ran, not
  skipped), tools.test_setup_clangcl 29 OK, tools.test_tuning_doc 3 OK, tools.test_bench 81 OK (the bench
  harness ran green, CPU only - its bar net means no card probe was possible), tools.test_direct_read 6 OK
  (the host-compiled DirectGgufReader ran), tools.test_page_check 13 OK (the Node render + route test ran),
  tools.card_tests.test_page_load 35 OK - this pass with NO skip: the environment-dependent sandboxed-browser
  RealStaticPage test ran (chromium reached the local server; it skipped in the pass-19 run - an environment
  factor, not a code change), tools.test_update_cli 53 OK; build/ gone after test_update_cli; tree clean
  after. tools.test_maya_bench_compare NOT run - not among the eleven named modules; its edit re-verified as
  a pure deletion (ast.parse clean, 16 `def test_` stand, the only "maya" matches the docstring, the run
  line, `import maya_bench as MB` and the deletion's comment).
- The two pass-21 modules NOT run as test modules (not among the named eleven; the pass-17 precedent) - but
  each conversion's logic re-run green this pass from the coder's scratch scripts AFTER reading both scripts
  in full for safety (scratch/verify_row34.py: read_json + the two renames + SV.child_env over all five repo
  configs, both negative controls caught; scratch/verify_row49.py: the real tool over the fake engine, all
  four parts, nvidia-smi never ran). Both CPU-only, both in-worktree. The committed test code and the
  scratch scripts are the same logic (re-read side by side); both modules ast.parse clean.
- Item 3 re-derived from the full-range diff: eight removed `def test_` lines (four covered deletions + four
  in-place conversions; row 34's conversion keeps its method name) and seven added - no test weakened, none
  changed from answered to refused/fails.
- Locks/threads/stdout: the only threading in the whole range is serve/test_read_rate.py's pump test
  (threading.Thread + Event + queue.Queue; re-read at :642-655: `t.join(timeout=10)`, the saw_view assertion
  fails loudly if the timing breaks, the count and queue-restoration assertions stand; queue.Queue is
  internally thread-safe, no non-reentrant lock acquired); the pass-21 diff adds zero threading/lock lines
  (grep over the added lines: 0); the row-34 test redirects stdout/stderr around child_env; no
  stdout-interleaving risk (single-threaded elsewhere; the bench harness's say()/ok() output goes to the test
  process's stdout in order).
- No secrets and no paths outside the repo in the diff's added code (scanned: the only absolute path named
  anywhere is the sanctioned venv python in docstrings/prose); the scratch scripts use only in-worktree
  paths; no GPU code built or run, no engine, no nvidia-smi.
- All 30 cited commit hashes re-verified to exist (git rev-parse --verify: the REPORT's seven step commits +
  e883d34cbc/9cb37c0c62 + the pass-21 commits 9cf78a407e/99af28cdf8/d6152cb3a3 + the FIX-REPORT's prior-pass
  hashes b4220417e2/b253dc6a88/f6b550a456/b51c5d376c/d4a11be3a9/1f7afca752/26ded2b9ae/bd0f28b47d/6dec536421/
  640bc762cb/74542c4866/a27fe00361/4b5a2f1765/df01018dca/ccdc34d6e9/42ce6e6973/a83f195477/f350a8ba9a).
- ref/PLAN-migration.md items 7/9/11 at :132/:134/:138 and VER-1..VER-6 at ref/SPEC-saguaro.md re-read;
  tools/review_lint.py and plans/arch-next/SPEC-saguaro.md do not exist in this tree (the spec is
  ref/SPEC-saguaro.md); no spec.lock, no tools/spec/, no @rule markers anywhere (git ls-files + grep,
  re-verified).

## GPU tests owed to the manager

None from this job: it adds no GPU test and runs none (REPORT section 5, re-verified). The engine-side pins
listed "remains for -b" in REPORT section 1 (rows 1, 2, 6-17, 23-26, 33, 39-41, 48, 51-52, 54) need P1 item
8's gpu::fake / models/fake / saguaro-fake or a card; they are listed there for -b and untouched. The three
remaining lints (rows 3, 35, 53) need the P1 items 9/11 lint machinery (rows 35/53 additionally P1 item 8's
fake engine; row 3 additionally a box with a working browser) - see the F1'' entry. This pass ran nothing on
a GPU: no CUDA/HIP build, no engine, no nvidia-smi; the bench harness is CPU-only by construction (its bar
net re-verified by the green 81-test run).

Rules checked: none touched (test-only diff; no @rule tags or spec.lock in the tree - P0 item 1 not landed,
VER-1/VER-3 not engaged; VER-3 checked for weakening anyway - none, the two cosmetic differences disclosed
and analysed above; VER-5/VER-6 plan conformance carried out by this file).