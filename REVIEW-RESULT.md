# REVIEW-RESULT - p1-behaviour-tests-a (pass-18 review)

**Verdict: FIX-FIRST** (plan conformance only - narrowed to the single manager decision the five
lints-by-design's deferral needs; rows 45-47 are FIXED and verified sound, re-verified this pass. No code
defect stands between this job and MERGE once the lints' deferral is signed or converted.)

Read-only review of `git diff 03991d8aa7260178d0bd328d8dad13b285ba5427..HEAD` (56 commits: the original
job + the fix passes + the seventeen review passes and the fix reports between them; HEAD b253dc6a88, the
coder's pass-19 fix report) against PLAN-p1-behaviour-tests-a.md, REPORT-p1-behaviour-tests-a.md and
FIX-REPORT.md.

Since the pass-17 review (4701a04a11, an ancestor of HEAD - `git merge-base --is-ancestor` confirmed)
exactly one commit touches the tree - b253dc6a88, FIX-REPORT.md rewritten, docs only. The product tree is
byte-identical over the whole range: the diff's 15 files are 3 docs + 12 test files, zero product code
(empty diff for serve/qfn_engine.py - 0 lines, serve/server.py, saguaro.py, tools/maya_bench.py, serve/web/,
include/, engines/, src/, configs/, docs/, tools/saguaro/, tools/qwen4/). The generated serve/qfn_engine.py
is untouched and no generator run is due: tools/saguaro/extract_qfn_engine.py does not exist in this tree
(the directory carries check_monitor.py, migrate_configs.py, rename_*.py, smoke_profiles.py - no extractor)
and the file's own header states "This file is the source: edit it directly". Feature-OFF behaviour
unchanged trivially - a test- and docs-only diff. The pass-17 review's re-run of all 11 named modules
therefore applies to this exact product tree; this pass re-ran all 11 anyway (below) and the counts match.

## Plan conformance (VER-6, ref/SPEC-saguaro.md:293 - the brief's binding clause)

| PLAN item | Status |
|---|---|
| 1. List every source-text test, expect ~45 | **done** - ea9287a376 (list) + REPORT section 1: 56 numbered rows (28 serve/ + 28 tools/) / 62 test methods counted literally (rows 26 and 52 carry two and six), 53 pure source-text methods once the 4 hybrids (rows 29-32) and the 5 lints-by-design (rows 3, 34, 35, 49, 53) are set aside; the excess over ~45 is the engine-side family, explained. The 56 row lines re-counted from the table this pass (`grep -cE '^\| [0-9]+ \|'` -> 56). |
| 2. Convert the first half (serve/ and tools/) into behaviour tests that run the code with fakes; each converted test keeps its @rule tag | **MISSING for the five lints-by-design - deferred by the coder without the required PLAN-UPDATE -> FIX-FIRST** (finding F1', narrowed). Done for everything else: rows 18-22, 28, 36-38, 42-44, 50, 55 (fix pass) and rows 45-47 (pass-17 fix, e883d34cbc - converted over the bench-pipeline harness, verified sound, see below); the engine-side pins (rows 1, 2, 6-17, 23-26, 33, 39-41, 48, 51-52, 54) need P1 item 8's runnable fake engine and were not deleted (item 3 honoured). The @rule-tag clause is vacuous: no @rule markers, no spec.lock, no tools/spec/ exist in this tree (re-verified this pass - `git ls-files` zero matches, `grep -rl '@rule' serve tools` empty; P0 item 1 not landed); conversions keep docstrings and "(was a pin over ...; P1 item 7: it runs ...)" notes instead. |
| 3. Delete a source-text test only when its behaviour test exists | **done** - re-derived from the diff this pass: exactly seven `def test_` lines removed - three outright deletions, each covered by a behaviour test that exists AND runs (test_read_heartbeat's two pins: the driver pin covered by DriverReadLive, serve/test_read_heartbeat.py:63, which runs the real QfnEngine._rhb over fake lines, the server+page pin by LiveEverySecond (:241, runs the real Service.metrics()) plus the new render test, serve/test_dashboard.py:2047; row 47's pin in tools/test_maya_bench_compare.py covered by CompareFreshSessions, tools/test_bench.py, which drives the real bench_compare and ran green this pass) + four in-place conversions (test_on_read_lambda_signature -> test_the_engine_side_positional_call_lands_prov_and_rms_on_its_stat, test_markers_live_in_the_app -> test_the_app_really_draws_the_three_panels, test_ling_sys_direct_reader_contract_present -> test_ling_sys_direct_reader_reads_exact_spans, test_server_py_prints_it_... -> test_the_started_server_prints_it_...); six `def test_` lines added. No source-text test deleted without a behaviour test; no weakening, no "answered"->"refused" (VER-3 not engaged, checked anyway). |
| 4. REPORT: full list, converted, remain for -b, "Rules checked" | **done** - REPORT sections 1-6 present; section 3's table carries 11 rows for the 11 modules; this pass's re-runs match its counts exactly (17/103/35/8/29/3/81/6/13/35/53 OK). |

No PLAN-UPDATE or RCA is named by the PLAN; none exists in the tree (git ls-files re-checked this pass,
zero matches). Per the binding clause, a required item "deferred" by the coder is FIX-FIRST whatever the
reason given - the five lints-by-design are deferred in REPORT section 1 ("remains (a lint, not
convertible)", "remains until the P1 lints land") and section 2 without a Ken-signed PLAN-UPDATE or
DECISIONS entry, so the verdict is FIX-FIRST on item 2 alone.

## Findings

### F1' (major, the FIX-FIRST driver, NARROWED) - the five lints-by-design (rows 3, 34, 35, 49, 53) deferred without the required PLAN-UPDATE

The five stand, re-read this pass at the cited locations: REPORT line 21 (serve/test_dashboard.py:922
test_nothing_loaded_from_the_network - a regex scan over every serve/web/*.{js,css,html,svg,webmanifest}
for remote-load patterns), line 59 (tools/test_ds4_w4a8_switch.py:455 test_no_config_pins_the_switch_on -
a scan of every configs/*.json plus the saguaro.py launcher text for the switch name), line 60
(tools/test_engine_env_names.py:34 EngineSources.test_no_bare_reads - a line scan of every engine source
for bare DS4_*/HY4_* env reads), line 74 (tools/qwen4/test_restore_check.py:404 test_port_pins - an
assertNotIn/assertIn rename-residue scan of restore_check.py's own source), line 78
(tools/test_repeatable_switches.py:783 test_every_switch_read_is_classified - an audit that every
SAGUARO_* switch engines/qfn/src reads is classified in the file's own REVIEW/NEUTRAL lists). Each is a
repo-wide source scan whose subject IS source text; the coder's classification (REPORT section 2: "lints
by design ... P1 items 9 and 11 land the lint machinery") is technically sound - there is no code path an
audit like "no engine source reads a bare env name" can run instead of scanning, and a coder-side
"conversion" would be fake work - but the binding clause does not admit reasons: deferral without the
manager's act is FIX-FIRST.

No PLAN-UPDATE or RCA exists anywhere in the tree (git ls-files re-checked, zero matches) and
ref/DECISIONS.md carries no entry for this job (entries re-read; latest D-039, the unrelated round-4
sign-off; VER-5, ref/SPEC-saguaro.md:292 - "The manager records, Ken alone signs" - and DECISIONS.md's
own header's "not entries until signed" mean neither a fabricated entry nor an unsigned proposal is the
fix). No QUESTIONS-for-ken*.md exists in ref/ (listed). The coder's pass-19 FIX-REPORT correctly declines
to write one and offers a verbatim proposal sentence for Ken's signature, explicitly proposal-only per
VER-5.

**Rows 45-47 - the finding's other half - are FIXED and no manager act is owed for them.** The
bench-pipeline harness (tools/test_bench.py:21-179, _run_real_bench_compare / _run_real_plain_bench)
runs the REAL maya.bench_compare() (saguaro.py:7886) and maya.bench() (:7656) end to end over fakes, and
this pass re-verified the harness independently against the code, not the report's memory:

- Every card- or build-touching call is mocked or barred: S.gpus()/S.amd_gpus()/S.intel_gpus()
  (saguaro.py:7745/:7750 - second intel path S.intel_verdict(S.intel_gpus()) :7750) mocked/barred,
  MB.machine_quiet (:7711) barred, MB.wait_quiet mocked "quiet", select_build_backend mocked,
  MB.start_command barred, MB.commit_of, MB.other_root, MB.LearnedState (:7916 - MagicMock), MB.run_session
  (:7765/:7936), MB.summarize (:7957), MB.take_locks/release_locks, urlopen (-> OSError), strata_tokenizer
  (sys.modules), installed_version, the SV argument's child_env (SimpleNamespace -> {}). serve.qfn_engine's
  card-class cache is seeded (`patch.object(QE, "_CARD_CLASS", ["other"])`) - serve/qfn_engine.py:4019-4030
  re-read: drafting_card_class() returns _CARD_CLASS[0] before any probe - so the real bench_start_command
  underneath the wrapper never asks the cards.
- The bar net is airtight: _no_subprocess() patches subprocess.run/subprocess.Popen/os.system to raise
  AssertionError for the whole run, and every product module in the path uses `import subprocess`
  (module-attribute access), so a mock the list misses fails the test loudly instead of reaching a card on
  this box.
- Everything that runs for real is pure text/path/filesystem work under the temp root or harmless /proc
  reads.
- The three conversions run strictly more than the pins they replace (row 45: all four sessions' commands
  from this build's one builder, MB.start_command barred and never called; row 46: the throwaway folder
  wired, carried by the command, removed with the run, report + result line written, ret 0; row 47: every
  session its own fresh empty folder - r1-this/r1-other/r2-this/r2-other - gone with the run) -
  tools.test_bench ran 81 OK this pass, CPU only.

**What would make this MERGE (one manager act):** a Ken-signed PLAN-UPDATE (or DECISIONS.md entry)
accepting the five lints-by-design's deferral onto the P1 items 9/11 lint machinery
(ref/PLAN-migration.md:134 "The layering lint", :138 "The no-include-source lint" - re-read; item 7 at
:132). With that recorded this job is MERGE: no code defect stands between it and MERGE, rows 45-47 are
converted, item 3 is honoured, and every other source-text test is either converted, an accepted hybrid,
an asset check, or listed for -b under P1 item 8.

### N2 (nit, carried waived - no action owed; enumeration note)

The bare `TemporaryDirectory()` (OS tempdir) pattern stands and is waived ("Standard repo-wide
practice"). Enumeration note for accuracy: the pass-17 review's N2 named serve/test_read_rate.py and
tools/test_update_cli.py's server test among the bare-temp-dir harnesses, but re-checked this pass those
two no longer match - serve/test_read_rate.py uses no tempfile/TemporaryDirectory at all (its converted
tests run in-memory fakes + queue.Queue), and tools/test_update_cli.py's started-server test uses
`TemporaryDirectory(dir=scratch)` (inside the repo). The bare-temp-dir harnesses actually present at HEAD
are serve/test_dashboard.py (3), tools/test_bench.py (the pass-17 harness), tools/test_page_check.py (1)
and tools/card_tests/test_page_load.py (1). The pattern is unchanged and still waived; the drift is in the
waived observation's own file list, not a new defect. No action owed.

### N3 (nit, carried waived - no action owed)

tools/test_update_cli.py's started-server test borrows build/MAYA-BUILD.json as a stale-stamp fixture
(gitignored, saved and restored in a finally block, serve/test_update_cli.py:1088-1160 re-read). Re-verified
this pass: build/ absent after this pass's run of the module (`ls build` -> no such directory). No action.

### N7 (nit, observation - no action owed)

The harness runs the real bench(), which does `sys.path.insert(0, str(ROOT))` (saguaro.py:7691 - re-read)
and never removes it: after the two harness runs, dead temp-directory paths remain in the test process's
sys.path. Harmless (Python skips nonexistent paths and the temp dirs go with the tests), a product-code
side effect the harness inherits rather than something this job introduced, and it does not affect any
assertion. Noted for completeness; no action owed.

## Verification performed this pass (all CPU-only, no GPU)

- Tree state: `git status` clean at start and end; the range's 15 files are 3 docs + 12 test files, zero
  product code; serve/qfn_engine.py 0-line diff, no generator run due (extractor absent; the file is its
  own source per its header). The pass-19 FIX-REPORT (b253dc6a88) verified accurate: F1' correctly
  classified as a manager decision with no fake decision; its ground facts (the five lints' locations and
  their source-scan nature, no PLAN-UPDATE/RCA, no DECISIONS entry, no QUESTIONS-for-ken file, VER-5,
  build/ absent, scratch/ gitignored at .gitignore:22) re-verified independently this pass.
- All 11 named modules re-run one at a time with /opt/llm/saguaro/.venv/bin/python (unittest; the venv has
  no pytest), counts matching REPORT section 3 exactly: serve.test_read_heartbeat 17 OK, serve.test_dashboard
  103 OK, serve.test_read_rate 35 OK, tools.test_engine_env_names 8 OK (the host-compile fixture ran, not
  skipped), tools.test_setup_clangcl 29 OK, tools.test_tuning_doc 3 OK, tools.test_bench 81 OK (the bench
  harness ran green, CPU only - the bar net means no card probe was possible), tools.test_direct_read 6 OK
  (the host-compiled DirectGgufReader ran), tools.test_page_check 13 OK (the Node render + route test ran),
  tools.card_tests.test_page_load 35 OK - fully green this run, no skip -, tools.test_update_cli 53 OK;
  build/ gone after test_update_cli; tree clean after. tools.test_maya_bench_compare NOT run - not among
  the eleven named modules; its edit re-verified as a pure deletion (ast.parse clean, one test method + the
  now-unused "import saguaro as maya" removed, 16 `def test_` stand, grep: no other use of maya).
- Conversions spot-verified to run real code: the bench harness (above), serve/test_read_rate.py:613-651
  the pump thread puts through eng.slot_q[slot] WHILE the _ReadCounted view stands (the saw_view assertion
  fails loudly if the timing breaks) with the count and queue-restoration assertions, :659-680 the
  positional hook over the real Service request path, :700+ the real driver over canned lines (no RESUME ->
  nothing counted until RDONE), serve/test_dashboard.py:2047 the page's own rendered figures (compact() of
  1200 / 5600) + Prefill "-" off live.read_states, tools/test_engine_env_names.py:48-63 the five-name
  fixture TU (DS4_READ_HELP, DS4_BORROW, HY4_HOT, HY4_SLOT_GB, GLM_SPLIT + an unset name),
  tools/test_direct_read.py:176+ both refusal paths (open_direct_refused_for_test,
  force_direct_read_refusal_for_test) over the real DirectGgufReader, tools/test_update_cli.py:1088 the
  started mock server over the saved/restored stamp fixture, tools/test_tuning_doc.py the real --help
  subprocess.
- Item 3 re-derived from the diff: seven removed `def test_` lines (three covered deletions + four
  in-place conversions) and six added - no test weakened, none changed from answered to refused/fails.
- Locks/threads/stdout: no lock acquire in the diff's added lines (the only threading hits are the pump
  test's thread + Event + queue.Queue, serve/test_read_rate.py, which joins with a timeout - t.join(10) -
  and acquires no non-reentrant lock; queue.Queue is internally thread-safe); the bench harness spawns no
  threads; no stdout-interleaving risk (single-threaded; bench's say()/ok() output goes to the test
  process's stdout in order).
- No secrets and no paths outside the repo in the diff's added code; the only absolute path named anywhere
  is the sanctioned venv python in docstrings/prose; no GPU code built or run, no engine, no nvidia-smi.
- All 34 cited commit hashes re-verified to exist (git rev-parse: the REPORT's seven step commits +
  e883d34cbc/9cb37c0c62 + the FIX-REPORT's prior-pass hashes + b047b3ca68/dc7e23a5ab/91a016e8e7 +
  5b7f91aa1e + f350a8ba9a + the pass-15..19 review/fix commits 683a643c78/ec7d6b41db/2707b63df3/
  4701a04a11/fdf844b992).
- ref/PLAN-migration.md items 7/9/11 at :132/:134/:138 and VER-1..VER-6 at ref/SPEC-saguaro.md:288-293
  re-read; saguaro.py's bench():7656 / bench_compare():7886 / bench_start_command():7554 and the card-touch
  call sites MB.machine_quiet :7711, S.amd_gpus()/S.intel_gpus() :7745, S.intel_verdict(S.intel_gpus())
  :7750, MB.run_session :7765/:7936, MB.LearnedState :7916, MB.summarize :7957 re-read and shown to carry
  the call. tools/review_lint.py and plans/arch-next/SPEC-saguaro.md do not exist in this tree (the spec is
  ref/SPEC-saguaro.md).

## GPU tests owed to the manager

None from this job: it adds no GPU test and runs none (REPORT section 5, re-verified). The engine-side
pins listed "remains for -b" in REPORT section 1 (rows 1, 2, 6-17, 23-26, 33, 39-41, 48, 51-52, 54) need
P1 item 8's gpu::fake / models/fake / saguaro-fake or a card; they are listed there for -b and untouched.
The bench harness is CPU-only by construction - if it grows, it must keep every card-touching path mocked
or barred before any run on this box.

Rules checked: none touched (test-only diff; no @rule tags or spec.lock in the tree - P0 item 1 not
landed, VER-1/VER-3 not engaged; VER-3 checked for weakening anyway - none; VER-5/VER-6 plan conformance
carried out by this file).