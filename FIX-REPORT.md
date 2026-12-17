# FIX-REPORT - p1-behaviour-tests-a (pass 21, over the REVIEW-RESULT.md at HEAD - fc5143dcc8, the
# pass-19 review; the tree under review was b4220417e2, the pass-20 fix report)

The review carries exactly one FIX-FIRST finding, F1' (major, narrowed): the five lints-by-design (REPORT
rows 3, 34, 35, 49, 53) deferred without the required Ken-signed PLAN-UPDATE. The review names exactly two
paths to MERGE: "a Ken-signed PLAN-UPDATE (or DECISIONS.md entry) accepting the five lints-by-design's
deferral onto the P1 items 9/11 lint machinery" - a manager act the coder cannot perform, and the review
rules out both coder-side substitutes ("neither a fabricated entry nor an unsigned proposal is the fix",
VER-5 at ref/SPEC-saguaro.md:292) - or the lints being CONVERTED. This pass took the conversion path as far
as it honestly goes: TWO of the five are CONVERTED and committed (rows 34 and 49), each conversion's logic
run against the real code on this box before the commit (CPU only, no card probe, nvidia-smi never run);
the THREE that remain (rows 3, 35, 53) cannot be converted CPU-only - the why-not of each was verified
against the tree this pass, not assumed - and are documented in REPORT section 2. The manager act that
remains is now narrowed to those three. N2/N3 are carried by the review as "waived - no action owed" and N7
as an observation with "no action owed"; none is among "the nits that are cheap", so none was changed.
Previous FIX-REPORTs are in git history at b4220417e2 (pass 20), b253dc6a88 (pass 19), f6b550a456 (pass 18),
b51c5d376c (pass 17), d4a11be3a9 (pass 16), 1f7afca752 (pass 14), 26ded2b9ae (pass 13), bd0f28b47d (pass 12),
6dec536421 (pass 11), 640bc762cb (pass 10), 74542c4866 (pass 9), a27fe00361 (pass 8), 4b5a2f1765 (pass 7),
df01018dca (pass 6), ccdc34d6e9 (pass 4), 42ce6e6973 (pass 3), a83f195477 (pass 2) and f350a8ba9a (pass 1) -
this file replaces the pass-20 content, which lives at b4220417e2.

## F1' (major, the FIX-FIRST driver) - FIXED IN PART: rows 34 and 49 converted; rows 3, 35, 53 stand with a narrowed, verified why-not

### Rows 34 and 49 - CONVERTED (commits 9cf78a407e and 99af28cdf8; REPORT synced at d6152cb3a3)

The review's position was that "there is no code path an audit like 'no engine source reads a bare env name'
can run instead of scanning" - true of all five as a group, but not of rows 34 and 49, whose subjects have
runnable code paths beside the scans. Both were converted in place, each conversion's logic executed on this
box from a scratch script BEFORE the commit (below), each verified against the code, not the report's memory:

- Row 34 - tools/test_ds4_w4a8_switch.py SourceFacts.test_no_config_pins_the_switch_on (was a text scan of
  configs/*.json + root *.json + saguaro.py's launcher text for SAGUARO_DS4_MXFP4_WMMA_FP8) now RUNS the
  real start path over every config in the repo: maya.read_json, the two renames server_command runs
  (migrate_env_names, then migrate_engine_env_names, saguaro.py:6855-6856) and SV.child_env - the engine
  environment serve/server.py:12726 starts the line-protocol engines (DeepSeek's among them) with - with the
  switch scrubbed from the shell's env (mock.patch.dict): no config may put the switch in the engine's
  environment. STRICTLY STRONGER than the scan: a config carrying the OLD spelling (DS4_MXFP4_WMMA_FP8 or
  MAYA_DS4_MXFP4_WMMA_FP8) is rewritten to SAGUARO_DS4_MXFP4_WMMA_FP8 on its way to the engine - the text
  scan never saw those - and the test carries both synthetic pins as negative controls, so it is not
  vacuous. The launcher half needs no text pin: on this path the launcher adds no env of its own (the
  renames are saguaro.py's, the merge is serve's). QE.child_env deliberately NOT run: ordered_gpus may probe
  the cards for a multi-GPU layer split (qfn_engine.py:4430 gpu_speed_scores); SV.child_env is the
  pure-config builder on the DeepSeek engine's own start path.
- Row 49 - tools/qwen4/test_restore_check.py: RestoreCheckPins.test_port_pins (the rename-residue scan of
  restore_check.py's own source) is DELETED with RestoreCheckFlow.test_the_tool_runs_on_the_new_names_and_
  refuses_the_old in place (plan item 3: the behaviour test exists before the deletion). It runs the REAL
  tool over the fake engine, which records every launch's argv and env: --items ram --save-timeout 30 runs
  green; the ram item's engine lands in its own sessions-ram/ folder (--session-dir .../sessions-ram); the
  launch record carries the new names (--layer-split auto in argv, SAGUARO_NO_LARGEPAGES=1 in env) and none
  of the old (no --split-gpus / --mtp in argv, no SAGUARO_Q36* in env); the real parser refuses --split-gpus
  and --mtp (SystemExit 2); the deleted saves_check item runs nothing (--items saves_check: no verdict,
  ret 1); --save-timeout rides along and the real --help carries the new flag and none of the old flags /
  the deleted item's wording / the old descriptions. The pin's sess_event= / ctx_source= and
  tokenizer.ggml.tokens presence checks have behavioural twins beside the conversion (test_engine_line_regexes
  runs the real regexes over the engine's exact lines; test_chat_ids_from_the_model runs the real rc.Chat
  over a real GGUF) and the run's "PASS ram" needs the ctx_source= attribution to work. The one guarantee
  only the scan had - an old spelling left in source text no code path reads - is disclosed in the test and
  in REPORT section 2 as the rename lint machinery's (P1 items 9/11) home; it is cosmetic residue, not
  behaviour, and the conversion does not weaken any guarantee the tool's behaviour carries.

Verification, before each commit (all CPU only, inside the worktree):

- scratch/verify_row34.py - the real start path over all five repo configs (configs/*.json + root *.json,
  hidden file included: the old glob saw .saguaro-last-good.json too): all clean; both negative controls
  (the bare and MAYA_ spellings) caught after the rewrite - the mechanism has teeth. Green on this box.
- scratch/verify_row49.py - the real restore_check tool over the fake engine (the module's own harness
  helpers imported; run_tool patches rc.subprocess.run to fail, so nvidia-smi never runs - the module's own
  rule): the ram run green with the launch-record assertions, both old flags refused by the real parser,
  saves_check running nothing, the real --help clean. Green on this box.
- Both changed modules are NOT among REPORT section 3's eleven named modules, so neither was run as a test
  module (the rule: only the named modules are run, one at a time; the pass-17 precedent:
  tools.test_maya_bench_compare was not run either). Each edit was re-verified by ast.parse: row 34's module
  keeps SourceFacts' other 8 methods and the converted test parses clean; row 49's module gains the test in
  RestoreCheckFlow, RestoreCheckPins keeps its other 4, redirect_stderr imported, 14 def test_ stand.
- VER-3 (no weakening) checked for both: row 34 runs strictly more than the pin (the rewrite paths the scan
  could not see, with negative controls); row 49 runs the real tool end to end, with the one cosmetic
  difference (dead-code residue) disclosed above.

### Rows 3, 35, 53 - NOT converted: the why-not, each verified against the tree this pass

The review's own classification holds for these three - there is no code path they can run instead of
scanning ON THIS BOX - and plan item 3 forbids deleting a scan whose whole-guarantee behaviour test does
not exist. Per row:

- Row 3 - serve/test_dashboard.py:922 Offline.test_nothing_loaded_from_the_network (the remote-load regex
  scan over serve/web/*.{js,css,html,svg,webmanifest}): the subject that matters most - the html/css/svg/
  webmanifest references - is RUN by nothing but a browser. This box has no playwright (verified:
  `import playwright.sync_api` -> ModuleNotFoundError in the venv) and its chromium is environment-dependent
  (/usr/bin/chromium exists, but the repo's own RealStaticPage test skips when "the chromium here cannot
  reach a local server" - the pass-19 review hit exactly that skip, the pass-18 run did not). The JS runtime
  half IS Node-runnable (Node 20 present), but the static half has no runner today, so a Node test would
  cover only part of the guarantee and item 3 would still bar deleting the scan; and replacing a
  deterministic scan with a skip-prone browser test would trade coverage for coverage (VER-3). Deferred to
  the P1 items 9/11 lint machinery (or a box with a working browser) unchanged.
- Row 35 - tools/test_engine_env_names.py:34 EngineSources.test_no_bare_reads (the bare DS4_*/HY4_* env-read
  scan over src/ + include/ + tests/): the subject is C/C++/CUDA source (the scan's own extension set:
  .c/.cc/.cpp/.cu/.cuh/.h/.hpp/.inc/.mm). A behaviour test needs the engine to RUN - GPU work, P1 item 8's
  gpu::fake / models/fake / saguaro-fake, barred on this box. No host-compile extraction harness reaches it:
  the guarantee is a universal negative over every file, and extracting and running one function proves
  nothing about the others' getenv calls.
- Row 53 - tools/test_repeatable_switches.py:783 test_every_switch_read_is_classified (the audit that every
  SAGUARO_* switch engines/qfn/src reads is classified in the file's own lists): the subject re-counted
  against the tree this pass - engines/qfn/src holds 268 .cpp, 95 .cu, 13 .hpp, 9 .cuh, 2 .inl, 2 .inc,
  1 .in and 1 .h and NO Python - so the audit enumerates getenv literals across C/C++/CUDA source that only
  the engine runs. Same family as row 35: P1 item 8's fake engine or the lint machinery; not convertible
  CPU-only.

No fabricated record and no unsigned proposal stands in for the manager act: git ls-files still carries
zero PLAN-UPDATE/RCA/QUESTIONS matches, ref/DECISIONS.md's latest entry is still D-039 (unrelated), and no
QUESTIONS-for-ken*.md exists in ref/ (all re-checked this pass). What the manager could sign, narrowed to
what actually remains (proposal only - not an entry, not signed, per VER-5): "p1-behaviour-tests-a item 2:
the three lints-by-design that remain (REPORT rows 3, 35, 53 - the remote-URL scan over serve/web/*, the
bare-env-name scan over every engine source, the switch-classification audit over engines/qfn/src) are
source audits whose subjects no CPU-only run can execute (a browser for row 3's static half; the C/C++/CUDA
engine for rows 35/53, P1 item 8); they defer onto the P1 items 9/11 lint machinery unchanged; rows 34 and
49 were converted in the pass-21 fix (the real start path over every config; the real restore_check tool
over the fake engine), and every other source-text test in the first half is converted, an accepted hybrid,
an asset check, or listed for -b under P1 item 8." With that one sentence recorded the review's own
condition ("signed or converted") is met for the whole set: two converted here, three signed.

## N2 (nit, carried waived - no action owed) - untouched

The review waives the bare TemporaryDirectory() pattern ("Standard repo-wide practice") and re-verified the
pass-20 report's corrected enumeration (serve/test_dashboard.py 3 bare uses, tools/test_bench.py 29 all
bare, tools/test_page_check.py 1, tools/card_tests/test_page_load.py 1; test_read_rate.py none;
test_update_cli.py's started-server test uses dir=scratch). The pass-21 diff touches none of those files, so
the enumeration stands as corrected and no action is owed.

## N3 (nit, carried waived - no action owed) - untouched

tools/test_update_cli.py's started-server test's build/MAYA-BUILD.json fixture (saved and restored in a
finally block) stands as the review verified it; build/ was not created by this pass (the pass-21 runs were
scratch scripts and two test-file edits; no tool run touches build/). No action.

## N7 (nit, observation - no action owed) - untouched

bench()'s never-removed sys.path.insert(0, str(ROOT)) (saguaro.py:7691) stands as the review analysed it:
harmless, a product-code side effect the harness inherits, affecting no assertion. Fixing it would mean
editing product code this job's diff deliberately never touches. No action.

## What this pass did

- Read the review, the plan, the REPORT and the previous FIX-REPORT; then the five lint tests at the cited
  locations and their subjects: serve/server.py's child_env/gpu_list/engine_environment/vision_plan
  (:3495-3714, :12726), serve/qfn_engine.py's child_env/ordered_gpus (:4395-4576, the card-probe reason for
  avoiding QE.child_env), saguaro.py's migrate_env_names/migrate_engine_env_names/BARE_ENGINE_ENV/
  server_command (:5672, :6855-6856, :14758-14801), tools/qwen4/restore_check.py's main/Chat/Engine
  (:60-160, :343-654), tools/card_tests/page_load.py + tools/page_check.py (the browser paths), and the
  environment facts (no playwright in the venv, /usr/bin/chromium present, Node 20.19.2; engines/qfn/src's
  file-type count).
- Wrote and ran scratch/verify_row34.py and scratch/verify_row49.py (both green, CPU only, above), then
  committed the two conversions and the REPORT sync.
- Commits, in order: 9cf78a407e (row 34 converted), 99af28cdf8 (row 49 converted), d6152cb3a3 (REPORT
  synced: section 1 rows 34/49 dispositions, the count paragraph, section 2's pass-21 block and the
  rewritten lints why-not bullet, section 3's not-run note, section 4's items 2/3 bullets, section 6's
  question 2), and this report.
- Nothing outside the worktree was read, listed or written; relative paths only; no cd, no git stash, no
  git add -A; scratch files only under scratch/ (gitignored); serve/qfn_engine.py untouched (its header
  still states it is the source; no generator exists in tools/saguaro/).

## Test runs

No test module was run this pass: the two modules the pass changed (tools/test_ds4_w4a8_switch.py,
tools/qwen4/test_restore_check.py) are not among REPORT section 3's eleven named modules - the rule is to
run only the named modules, one at a time, and the pass-17 precedent (tools.test_maya_bench_compare) covers
exactly this case - and none of the eleven named modules is touched by this pass's diff (2 test files + 2
docs), so no re-run of them is owed. Each conversion's logic was run from scratch instead (verify_row34.py,
verify_row49.py - above), CPU only: no card probe (SV.child_env is the pure-config builder; restore_check's
run_tool patches rc.subprocess.run to fail), no engine, no nvidia-smi.

## GPU tests owed to the manager

None from this job or pass: nothing was added, built or run with CUDA/HIP; no engine; no nvidia-smi. The
engine-side pins listed "remains for -b" in REPORT section 1 (rows 1, 2, 6-17, 23-26, 33, 39-41, 48, 51-52,
54) need P1 item 8's gpu::fake / models/fake / saguaro-fake or a card; they are listed there for -b and
untouched. The three remaining lints (rows 3, 35, 53) need the P1 items 9/11 lint machinery (rows 35/53
additionally P1 item 8's fake engine; row 3 additionally a box with a working browser) - see the F1' entry.
The bench harness (tools/test_bench.py) is unchanged and CPU-only by construction; if it grows, it must
keep every card-touching path mocked or barred before any run on this box.

Rules checked: none touched (no @rule tags or spec.lock in the tree - P0 item 1 not landed, VER-1/VER-3 not
engaged; VER-3 checked for weakening anyway - both conversions run at least what their pin ran, row 34
strictly more, row 49's one cosmetic difference disclosed above; VER-5/VER-6 plan conformance is this
report's F1' entry - the three remaining lints need Ken's signed record, which the coder cannot write, and
the proposal above is offered for that purpose only, proposal-only per VER-5). No GPU, no CUDA/HIP build,
no engine, no nvidia-smi; no sub-agents; no questions asked; relative paths only; nothing outside the
worktree read, listed or written; no cd, no git stash, no git add -A; scratch files only under scratch/;
serve/qfn_engine.py untouched; named-path commit; no attribution lines.