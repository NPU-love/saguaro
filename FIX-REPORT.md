# FIX-REPORT - p1-behaviour-tests-a (pass 31, over the REVIEW-RESULT.md at HEAD 14de8ef006 - the pass-31 review;
# the tree under review was 89738500c2, the coder's pass-30 fix report)

The pass-31 review carries exactly one FIX-FIRST finding, F1''' (major, carried unchanged from F1''/F1' and the
second through thirtieth passes): the three lints-by-design (REPORT rows 3, 35, 53) still deferred without the
required Ken-signed record. Its verdict: "No code defect stands between this job and MERGE once the three lints'
deferral is signed or converted" (REVIEW-RESULT.md:5-6). Under Minor findings: "None new" - the four carried nits
(N2, N3 waived; N7, N8 observations) are all "no action owed". This pass re-verified every ground fact of the
finding against the tree independently (each item below marked as executed this pass), re-examined all three
conversion paths one more time, and changed no code: F1''' is the single manager act it has been since pass 19 -
a Ken-signed PLAN-UPDATE or DECISIONS.md entry (VER-5 at ref/SPEC-saguaro.md:292, re-read this pass: "DECISIONS.md
is the single decision log. The manager records, Ken alone signs; agents and the designer may propose") - and the
conversion path is closed for all three on this box, for the reasons the review itself verified and this pass re-
verified. The review's own resolution sentence (REVIEW-RESULT.md:76-81, re-read): "Resolution is one manager act,
either path: (a) a Ken-signed PLAN-UPDATE or DECISIONS.md entry accepting the three lints' deferral onto the P1
items 9/11 machinery (the proposal sentence FIX-REPORT carries is ready for signature - verified carried verbatim
from 5739e6e27a this pass), or (b) the three converted by future work once item 8's fake engine / a working
playwright browser exists. The coder cannot issue either (VER-5); faking either would be exactly what the prior
passes correctly refused." The review also states, of the pass-30 report: "the decline is correct and no work is
owed the coder" (REVIEW-RESULT.md:40-43, re-read). This pass declines to fabricate, on the same grounds: no
DECISIONS entry, no PLAN-UPDATE and no QUESTIONS file was written (DECISIONS.md's header allows agent proposals
"in QUESTIONS files" - re-read this pass - but the review's resolution names this report's inline sentence as the
ready-for-signature artifact, REVIEW-RESULT.md:78-79, and the pass-23/25/27/29/30 FIX-REPORTs have carried that
inline channel throughout; the proposal sentence stands carried below, explicitly proposal-only per VER-5). The
four nits are
all carried by the review as "no action owed" / waived - so none is among "the nits that are cheap": the two that
could be "changed" would reverse an explicit repo-wide waiver (N2 - and force re-runs of three of the eleven named
modules for no review-requested benefit) or edit product code this job's diff deliberately never touches (N7 -
the product tree is byte-identical over the whole 74-commit range, re-verified this pass with the pathspec diff),
and none was changed. This file replaces the pass-30 content, which lives at 89738500c2; earlier FIX-REPORTs are
in history - the full chain (2ab10b4232 pass 29, bbdfbaac52 pass 27, 5739e6e27a pass 25, 53b4a66213 pass 23,
292be5bf4a pass 21, b4220417e2 pass 20, b253dc6a88 pass 19, f6b550a456 pass 18, b51c5d376c pass 17, d4a11be3a9
pass 16, 1f7afca752 pass 14, 26ded2b9ae pass 13, bd0f0b47d pass 12, 6dec536421 pass 11, 640bc762cb pass 10,
74542c4866 pass 9, a27fe00361 pass 8, 4b5a2f1765 pass 7, df01018dca pass 6, ccdc34d6e9 pass 4, 42ce6e6973 pass 3,
a83f195477 pass 2, f350a8ba9a pass 1) is listed in that report.

## F1''' (major, the FIX-FIRST driver, carried from F1'') - NOT FIXED by this pass: a manager act (Ken's signature), re-verified; every conversion path re-examined against the tree and confirmed closed

### The record, and why the coder cannot write it

- The review's MERGE condition, verbatim: "No code defect stands between this job and MERGE once the three lints'
  deferral is signed or converted" (REVIEW-RESULT.md:5-6, re-read). Items 7/8/9/11 of ref/PLAN-migration.md are
  the machinery the three lints defer onto (:132 re-read "The ~45 source-text tests become behaviour tests", :133
  "gpu::fake + models/fake + saguaro-fake, including NUMA nodes and a TTM limit on the fake host", :134 "The
  layering lint, warn-only", :138 "The no-include-source lint with its expiring test allowlist"). VER-6's binding
  clause ("a required item missing or 'deferred' makes the verdict FIX-FIRST, never MERGE or MERGE-WITH-NITS",
  ref/SPEC-saguaro.md:293) re-read this pass at :288-296.
- VER-5 at ref/SPEC-saguaro.md:292 (re-read this pass): "DECISIONS.md is the single decision log. The manager
  records, Ken alone signs; agents and the designer may propose." The record state re-verified from the tree this
  pass: git ls-files carries zero PLAN-UPDATE/RCA/QUESTIONS/spec.lock matches (grep run, rc=1, no output); ref/
  listed - no QUESTIONS-for-ken*.md; ref/DECISIONS.md's log re-read - the latest entry is still D-039 (2026-12-15,
  the unrelated round-4 sign-off) - no entry exists for this job, and no signed record has appeared since the
  review (this report is written over HEAD 14de8ef006, the review commit itself; the tree was clean at start -
  git status --short empty - and the only diff is this file). The manager has not acted yet.
- The review rules out both coder-side substitutes: a fabricated signed entry, or an unsigned proposal recorded
  as the fix ("faking either would be exactly what the prior passes correctly refused", :80-81, re-read). This
  pass declines again, on the same grounds. The proposal channel is therefore the inline sentence below - the
  form the pass-23/25/27/29/30 FIX-REPORTs used and the pass-31 review names as the ready-for-signature artifact
  (:78-79) - offered in that capacity only.

### Row 3 - serve/test_dashboard.py:922 Offline.test_nothing_loaded_from_the_network (re-read at the cited line this pass)

The conversion path examined: serve serve/web, load the page in a browser, witness no request leave the box.
Closed, four reasons, each verified against the tree this pass:

1. No playwright in the sanctioned venv - executed this pass:
   /opt/llm/saguaro/.venv/bin/python -c "import playwright.sync_api" -> ModuleNotFoundError.
2. The repo's CLI-chromium path is incomplete by its own docstring: tools/card_tests/page_load.py:16-18 -
   "chromium's CLI logs resource failures nowhere, so the CLI path asks the server for every static file the
   loaded DOM references itself, and only playwright sees the whole network". Without playwright, even a
   successful load gives no whole-network witness, and the guarantee IS the whole network.
3. The box's chromium is environment-dependent: the repo's own RealStaticPage test carries the sandboxed-browser
   skip (tools/card_tests/test_page_load.py:574-575, re-read - "the chromium here cannot reach a local http
   server (sandboxed browser: ... DOM bytes)"), and the pass-31 review's run hit it (skipped=1) - an environment
   factor, not a code change.
4. The coverage gap, decisive on its own: a runtime browser test witnesses only the references the executed paths
   load; the scan (re-read at :922-934 this pass) covers every static reference in every serve/web/*.
   {js,css,html,svg,webmanifest} file - the scan's own extension list re-verified this pass against git ls-files
   serve/web: 16 .js, 8 .css, 7 .svg, the one index.html, 1 .webmanifest - 33 scanned files (the two .woff2 and
   two .txt are outside the scan's extensions), matching the review - including references inside code paths a
   test run never reaches: an error-path fetch, a conditional icon, a manifest entry no visited page pulls.
   Plan item 3 bars deleting the scan until a behaviour test covering the whole guarantee exists; no such test
   can exist on this box. Replacing a deterministic, always-runs scan with a partial, skip-prone browser test
   would trade coverage for coverage (VER-3, the review's own point).

Remains deferred onto the P1 items 9/11 lint machinery (or a box with a working playwright) - unchanged.

### Row 35 - tools/test_engine_env_names.py:34 EngineSources.test_no_bare_reads (re-read at the cited line this pass)

The subject is C/C++/CUDA source - TREES = ("src", "include", "tests") and EXT = .c/.cc/.cpp/.cu/.cuh/.h/.hpp/
.inc/.mm at :23-24, re-read this pass - and the guarantee is a universal negative: no bare getenv/setenv/
_putenv_s of a "DS4_*"/"HY4_*" literal anywhere in any file (the four BAD regexes at :25-30, re-read this pass,
cover the literal forms, the cast-inside-getenv form and both fallback shapes). A behaviour test needs the engine
to RUN: P1 item 8's gpu::fake / models/fake / saguaro-fake does not exist yet - verified this pass: engines/
holds only qfn, and the tree's only *fake* files are the four Python serve-side fakes (serve/fake_ik2_stream_
engine.py, serve/fake_multi_engine.py, serve/fake_solo_parity_engine.py, serve/mcp_fake_server.py - git ls-files
grep this pass), none of which executes a single line of engines/qfn/src; and the real engine is barred on this
box (no CUDA/HIP build, no engine, no nvidia-smi - the cards serve other work). No host-compile extraction
harness reaches it: the module's own fixture (test_helper_has_no_fallback, :48-88, re-read this pass) host-
compiles ONE TU against ONE header (maya/platform/saguaro_env.hpp) and loops the five names DS4_READ_HELP/
DS4_BORROW/HY4_HOT/HY4_SLOT_GB/GLM_SPLIT plus one unset name (DS4_NEVER_SET) at :63 - it proves the helper's
behaviour for those names, and proves nothing about the OTHER files' getenv calls; the guarantee is about every
file, not one. Compiling the whole tree is out: .cu files need the CUDA toolchain (a GPU build - barred), and a
build's runtime paths need the engine to run anyway. Not convertible CPU-only; remains until the P1 lints land.

### Row 53 - tools/test_repeatable_switches.py:783 test_every_switch_read_is_classified (re-read at the cited line this pass)

The audit enumerates every SAGUARO_* read literal in engines/qfn/src (switch_reads() over SRC.rglob,
first-reader-wins) and fails while one is in neither the file's REVIEW list nor its NEUTRAL baseline (:783-788,
re-read this pass - the failure message itself says the classification is a recorded decision: "classify each in
REVIEW (with what the mode does with it) or NEUTRAL, in this file"). The subject re-counted against the tree this
pass (git ls-files engines/qfn/src): 268 .cpp, 95 .cu, 13 .hpp, 9 .cuh, 2 .inl, 2 .inc, 1 .in, 1 .h and 0 .py -
391 files, matching the review exactly. Two independent blocks: (a) the same family as row 35 - a universal
enumeration over C/C++/CUDA source that only the engine runs; a runtime check would need P1 item 8's fake engine
(absent, re-verified above) AND would still witness only the switches on executed paths, not the literals the
source carries; (b) the classification itself - REVIEW versus NEUTRAL - is a recorded human decision; no run
produces it. Not convertible CPU-only; remains.

### The proposal (proposal-only per VER-5 - not an entry, not signed)

Carried forward verbatim from the pass-21 report via the pass-23/25/27/29/30 reports, still accurate (this pass
re-verified the proposal sentence is carried verbatim from 5739e6e27a: extracted from both blobs, whitespace-
normalized, exact match - 716 characters; the pass-31 review verified the same, REVIEW-RESULT.md:78-79):
"p1-behaviour-tests-a item 2: the three lints-by-design that remain (REPORT rows 3, 35, 53 - the remote-URL scan
over serve/web/*, the bare-env-name scan over every engine source, the switch-classification audit over
engines/qfn/src) are source audits whose subjects no CPU-only run can execute (a browser for row 3's static half;
the C/C++/CUDA engine for rows 35/53, P1 item 8); they defer onto the P1 items 9/11 lint machinery unchanged; rows
34 and 49 were converted in the pass-21 fix (the real start path over every config; the real restore_check tool
over the fake engine), and every other source-text test in the first half is converted, an accepted hybrid, an
asset check, or listed for -b under P1 item 8." With that one sentence signed by Ken and recorded by the manager,
the review's own condition ("signed or converted") is met for the whole set: two converted in the pass-21 fix and
verified sound in the pass-22/24/26/28/30/31 reviews, three signed.

## N8 (nit, observation - no action owed) - carried

Row 34's dropped launcher-text assertion (the old pin's assertNotIn(SWITCH, saguaro.py's text)): the review
re-verified it sound this pass (the real start path - maya.read_json + the two renames at saguaro.py:6855-6856 +
SV.child_env at serve/server.py:12726 - runs over every repo config with negative controls; "the residual (an old
spelling in source text no code path reads) is the rename lint machinery's home", REVIEW-RESULT.md:96-99) - both
anchors re-read this pass (saguaro.py:6855-6856 = migrate_env_names then migrate_engine_env_names; serve/server.py
:12726 = env = child_env(cfg)); unchanged since (product tree byte-identical over the whole range, re-verified
this pass with the pathspec diff). No action owed; nothing to change.

## N2 (nit, carried waived - no action owed) - carried

The bare TemporaryDirectory() (OS tempdir) pattern stands, waived ("repo-wide waiver", the review's wording,
REVIEW-RESULT.md:87-91). The enumeration re-verified this pass: the six cited sites stand at exactly the cited
lines - serve/test_dashboard.py :36/:453/:976 (3; pre-existing: 3 at base 03991d8aa7, 3 at HEAD),
tools/test_page_check.py:227 (1; added by this job's diff: 0 at base), tools/card_tests/test_page_load.py:460 (1;
added by this job's diff: 0 at base), tools/qwen4/test_restore_check.py:462 (1; pre-existing: 1 at base, 1 at
HEAD) - and the pattern is repo-wide, as the waiver says: bare TemporaryDirectory() sites number in the hundreds
across the repo, including product code (saguaro.py:3627, setup.py:1205) and tools/test_bench.py itself (25 at
base; the job's diff adds 4 more there - the file's own convention). This job's added fixtures that choose a
worktree-local dir use it (tools/test_engine_env_names.py:76, tools/test_update_cli.py:1118's stale-server log,
tools/test_direct_read.py - all three re-read this pass). Not changed: converting the six would make them
inconsistent with the rest of the repo rather than more correct, would reverse an explicit "no action owed"
waiver, and would force re-runs of three of the eleven named modules (test_dashboard 103, test_page_check 13,
test_page_load 35) for no review-requested benefit - not among "the nits that are cheap" in the sense the brief
means. No action.

## N3 (nit, carried waived - no action owed) - carried

tools/test_update_cli.py's started-server test borrows build/MAYA-BUILD.json as a stale-stamp fixture (saved and
restored in a finally block - re-read this pass at :1088+: the made_dir/had_stamp/saved flags and the fixture's
own comment "The stamp fixture lives in build/ (gitignored) and goes away with the test - this worktree builds
nothing"; the mock server runs with SAGUARO_SUPERVISOR and its log under dir=scratch). build/ confirmed absent
this pass (test -e build -> BUILD-ABSENT), as after every prior run - the review's own run cleaned it. No action.

## N7 (nit, observation - no action owed) - carried

bench()'s never-removed sys.path.insert(0, str(ROOT)) (saguaro.py:7691, re-read this pass - inside bench(), after
the loading-on-port fail handler, before the serve.server import) stands as the pass-19 review analysed it:
harmless, a product-code side effect the harness inherits, affecting no assertion. The pass-31 review carries it:
"fixing it would edit product code this job's diff deliberately never touches; not this job's"
(REVIEW-RESULT.md:94-95). The product tree has been byte-identical over the whole job range, re-verified this
pass (git diff --stat 03991d8aa7..HEAD over serve/qfn_engine.py, serve/server.py, saguaro.py, tools/maya_bench.py,
serve/web/, include/, engines/, src/, configs/, docs/, tools/saguaro/, tools/qwen4/restore_check.py -> empty;
serve/qfn_engine.py's header re-read at :3 - "This file is the source: edit it directly" - and tools/saguaro/
re-listed this pass: no extract_qfn_engine.py, so no generator run is due). No action.

## What this pass did

- Read the pass-31 review (REVIEW-RESULT.md at HEAD 14de8ef006), the plan (PLAN-p1-behaviour-tests-a.md), the
  REPORT (sections 1-6 re-located this pass at :8/:102/:305/:336/:365/:371; the 56-row inventory re-counted -
  56 numbered rows, no gaps or duplicates; the three deferral statements re-read at :21 "remains (a lint, not
  convertible)", :60 "remains until the P1 lints land", :78 "remains"; section 3's 11-row table re-read; section
  6's open questions re-read), the prior FIX-REPORT, and the git log (74 commits over 03991d8aa7..HEAD re-counted
  with git rev-list --count; HEAD 14de8ef006 the review commit; 89738500c2 the pass-30 fix report, confirmed an
  ancestor with git merge-base --is-ancestor; the 17-file diff re-listed: 3 docs + 14 test files, zero product
  code; the product tree byte-identical per the pathspec diff above).
- Re-verified the finding's ground facts against the tree this pass, not from the reports' memory: the three lint
  tests stand at the cited lines (serve/test_dashboard.py:922 - scan body re-read; tools/test_engine_env_names.py
  :23-30 TREES/EXT/BAD re-read; tools/test_repeatable_switches.py:783-788 re-read); playwright absent from the
  sanctioned venv (the import run above - executed, not assumed); engines/ holds only qfn and the four *fake*
  files are the Python serve-side ones (git ls-files grep this pass); engines/qfn/src re-counted (268/95/13/9/2/2/
  1/1 = 391 files, no .py - matches); serve/web re-counted (16 .js / 8 .css / 7 .svg / 1 .html / 1 .webmanifest
  scanned = 33, plus 2 .txt and 2 .woff2 outside the extensions - matches); the record state re-checked (git
  ls-files: zero PLAN-UPDATE/RCA/QUESTIONS/spec.lock, rc=1; ref/ listed, no QUESTIONS-for-ken*.md; DECISIONS
  latest D-039, unrelated; its header re-read); VER-5/VER-6 re-read at ref/SPEC-saguaro.md:288-296; PLAN-migration
  items 7/8/9/11 re-read at :132/:133/:134/:138; build/ absent; the tree clean at start; qfn_engine.py's header
  and tools/saguaro/'s listing (no extractor - no generator run due); no @rule markers in any tracked .py (git
  grep rc=1 - the tag clause remains vacuous, P0 item 1 not landed); tools/review_lint.py and
  plans/arch-next/SPEC-saguaro.md absent (the spec is ref/SPEC-saguaro.md).
- Re-derived plan item 3 from the full-range diff this pass: exactly eight `def test_` lines removed, seven added
  (re-counted with grep over the diff); the covering tests re-verified at their cited lines (DriverReadLive
  serve/test_read_heartbeat.py:63, LiveEverySecond :241, test_a_reading_row_shows_its_staging_and_the_new_tokens
  serve/test_dashboard.py:2047 - re-read, it runs the page's own monitor.js/lib.js/preact.js and asserts the
  compact() figures and the Prefill slot's "-", CompareFreshSessions tools/test_bench.py:1376/:1383,
  RestoreCheckFlow tools/qwen4/test_restore_check.py:297/:380); row 47's deletion documented in-file at
  tools/test_maya_bench_compare.py:71-75 naming the covering test (re-read - the file's only "maya." occurrence
  is that comment: zero attribute uses, no saguaro import); the three not-named modules (test_ds4_w4a8_switch,
  qwen4/test_restore_check, test_maya_bench_compare) ast.parse clean this pass (20/14/16 test defs), and per the
  rule none was run.
- Confirmed no live getsource pin remains: every getsource match in the repo's tracked .py files is inside a
  comment or docstring (re-grepped this pass - the matches in tools/test_bench.py:1140/:1276/:1358,
  tools/test_maya_bench_compare.py:71 and tools/test_setup_qfn.py:2328 all record the pin as gone or converted).
- Verified every commit hash the REPORT cites exists (git cat-file this pass: 10 unique 10-hex-digit citations -
  0286043169, 03042be156, 0edc2aa44f, 7438b14c9f, 99af28cdf8, 9cf78a407e, cc59285022, e883d34cbc, ea9287a376,
  f7c8d0b3f1 - every one a commit; the review counted "twelve" (:145), a counting-method difference - no hash
  the REPORT cites is missing).
- Re-verified the bench harness's GPU-safety anchors this pass (for the record, since the harness stays CPU-only
  by construction): the _barred/_no_subprocess net bars subprocess.run/Popen/os.system with an AssertionError
  (tools/test_bench.py:31-45, re-read), and serve.qfn_engine's card-class cache is seeded ("other") so
  bench_start_command's drafting suggestion never asks this box's cards (tools/test_bench.py:92-110, re-read).
- No code changed: the finding is a manager act the review itself rules the coder cannot perform without
  fabrication (which the review confirms is correctly refused), every conversion path is closed on this box
  (above), and every nit is carried "no action owed" or waived. The only file written is this report; the commit
  carries it alone.

## Test runs

No test module was run this pass: the pass changed no code (this report is the whole diff), the product and test
tree is identical to the one the pass-31 review re-ran all eleven named modules against at 89738500c2 - one at a
time, CPU only, counts matching REPORT section 3 exactly (serve.test_read_heartbeat 17, serve.test_dashboard
103, serve.test_read_rate 35, tools.test_engine_env_names 8, tools.test_setup_clangcl 29, tools.test_tuning_doc
3, tools.test_bench 81, tools.test_direct_read 6, tools.test_page_check 13, tools.card_tests.test_page_load 35
with the environment-dependent RealStaticPage skip, tools.test_update_cli 53, all OK) - and the only commit since
that run is the review's own REVIEW-RESULT.md, a doc; none of the eleven is touched by this pass, so no re-run is
owed (the pass-23/25/27/29/30 precedent). What this pass executed (all CPU, in-worktree): the sanctioned venv
python's playwright import (the expected ModuleNotFoundError - the row 3 environment fact) and read-only
git/grep/ls/sed/ast.parse verifications. No GPU, no CUDA/HIP build, no engine, no nvidia-smi.

## GPU tests owed to the manager

None from this job or pass: nothing was added, built or run with CUDA/HIP; no engine; no nvidia-smi. The
engine-side pins listed "remains for -b" in REPORT section 1 (rows 1, 2, 6-17, 23-26, 33, 39-41, 48, 51-52, 54)
need P1 item 8's gpu::fake / models/fake / saguaro-fake or a card; they are listed there for -b and untouched.
The three remaining lints (rows 3, 35, 53) need the P1 items 9/11 lint machinery (rows 35/53 additionally P1
item 8's fake engine; row 3 additionally a box with a working playwright browser) - see the F1''' entry. The
bench harness (tools/test_bench.py) is unchanged and CPU-only by construction; if it is ever green-lit on a
card-serving box, every card-touching path must be proven mocked or barred before it runs.

Rules checked: none touched (docs only; no @rule tags or spec.lock in the tree - P0 item 1 not landed,
VER-1/VER-3 not engaged; VER-3 checked for weakening anyway - none, no test changed this pass; VER-5/VER-6 plan
conformance is this report's F1''' entry - the three remaining lints need Ken's signed record, which the coder
cannot write, and the proposal above is offered for that purpose only, proposal-only per VER-5). No GPU, no
CUDA/HIP build, no engine, no nvidia-smi; no sub-agents; no questions asked; relative paths only; nothing outside
the worktree read, listed or written (the sanctioned venv python's import run excepted, as in every prior pass);
no cd, no git stash, no git add -A; scratch files only under scratch/ (scratch/fixrep-5739.txt,
scratch/report-hashes.txt and scratch/commit-msg.txt - the verification extracts and the commit message,
gitignored); serve/qfn_engine.py untouched; named-path commit; no attribution lines.