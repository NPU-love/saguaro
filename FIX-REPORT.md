# FIX-REPORT - p1-behaviour-tests-a (pass 29, over the REVIEW-RESULT.md at HEAD d4c05ca208 - the pass-28 review;
# the tree under review was bbdfbaac52, the coder's pass-27 fix report)

The review carries exactly one FIX-FIRST finding, F1''' (major, carried from F1''/F1'): the three lints-by-design
(REPORT rows 3, 35, 53 - REPORT lines 21/60/78, dispositions "lint by design; remains (a lint, not convertible)" /
"remains until the P1 lints land" / "remains", re-read at those lines this pass) still deferred without the
required Ken-signed record. Its verdict: "no code defect stands between this job and MERGE once the three lints'
deferral is signed or converted." Its four nits (N8, N7 as observations; N2, N3 as waived) are all carried "no
action owed" - "None new" under Minor findings. This pass re-verified every ground fact of the finding against
the tree independently (not from the reports' memory - each item below marked as executed this pass), re-examined
all three conversion paths one more time, and changed no code: F1''' is the single manager act it has been since
pass 19 - a Ken-signed PLAN-UPDATE or DECISIONS.md entry (VER-5 at ref/SPEC-saguaro.md:292, re-read: "DECISIONS.md
is the single decision log. The manager records, Ken alone signs; agents and the designer may propose") - and the
conversion path is closed for all three on this box, for the reasons the review itself verified and this pass re-
verified line by line. The review's own resolution sentence (re-read at REVIEW-RESULT.md:72-76): "Resolution is
one manager act, either path: (a) a Ken-signed PLAN-UPDATE or DECISIONS.md entry accepting the three lints'
deferral onto the P1 items 9/11 machinery (the proposal sentence FIX-REPORT carries is ready for signature), or
(b) the three converted by future work once item 8's fake engine / a working playwright browser exists. The coder
cannot issue either (VER-5); faking either would be exactly what the prior passes correctly refused." This pass
declines to fabricate again, on the same grounds: no DECISIONS entry, no PLAN-UPDATE and no QUESTIONS file was
written; the proposal sentence stands carried below, explicitly proposal-only. The four nits are all carried by
the review as "no action owed" - so none is among "the nits that are cheap": the two that could be "changed"
would reverse an explicit waiver (N2 - and force re-runs of three of the eleven named modules for no review-
requested benefit) or edit product code this job's diff deliberately never touches (N7 - the product tree is
byte-identical over the whole 70-commit range, re-verified this pass with the pathspec diff), and none was
changed. This file replaces the pass-27 content, which lives at bbdfbaac52; earlier FIX-REPORTs are in history -
the full chain (5739e6e27a pass 25, 53b4a66213 pass 23, 292be5bf4a pass 21, b4220417e2 pass 20, b253dc6a88 pass
19, f6b550a456 pass 18, b51c5d376c pass 17, d4a11be3a9 pass 16, 1f7afca752 pass 14, 26ded2b9ae pass 13,
bd0f28b47d pass 12, 6dec536421 pass 11, 640bc762cb pass 10, 74542c4866 pass 9, a27fe00361 pass 8, 4b5a2f1765
pass 7, df01018dca pass 6, ccdc34d6e9 pass 4, 42ce6e6973 pass 3, a83f195477 pass 2, f350a8ba9a pass 1) is listed
in that report.

## F1''' (major, the FIX-FIRST driver, carried from F1'') - NOT FIXED by this pass: a manager act (Ken's signature), re-verified; every conversion path re-examined against the tree and confirmed closed

### The record, and why the coder cannot write it

- The review's MERGE condition, verbatim: "no code defect stands between this job and MERGE once the three lints'
  deferral is signed or converted" (REVIEW-RESULT.md:5-6, re-read). Items 7/8/9/11 of ref/PLAN-migration.md re-read
  at :132/:133/:134/:138 this pass (item 7 "The ~45 source-text tests become behaviour tests (M x2)", item 8
  "gpu::fake + models/fake + saguaro-fake, including NUMA nodes and a TTM limit on the fake host", item 9 "The
  layering lint, warn-only", item 11 "The no-include-source lint with its expiring test allowlist"). VER-6's
  binding clause ("a required item missing or 'deferred' makes the verdict FIX-FIRST, never MERGE or MERGE-WITH-
  NITS", ref/SPEC-saguaro.md:293) re-read.
- VER-5 at ref/SPEC-saguaro.md:292 (re-read): "DECISIONS.md is the single decision log. The manager records, Ken
  alone signs; agents and the designer may propose." The record state re-verified from the tree this pass:
  git ls-files carries zero PLAN-UPDATE/RCA/QUESTIONS/spec.lock matches (grep run, rc=1); no QUESTIONS-for-ken*.md
  exists in ref/ (ref/ listed); ref/DECISIONS.md's header re-read - "Proposed amendments awaiting signature ...
  are not entries until signed" - and the log's latest entry is still D-039 (2026-12-15, the unrelated round-4
  sign-off, re-read at its line) - no entry exists for this job, and no signed record has appeared since the
  review (this report is written over HEAD d4c05ca208, the review commit itself; the tree was clean at start and
  the only diff is this file). The manager has not acted yet.
- The review rules out both coder-side substitutes: a fabricated signed entry, or an unsigned proposal recorded
  as the fix ("faking either would be exactly what the prior passes correctly refused", re-read). This pass
  declines again, on the same grounds. The proposal channel is therefore the inline sentence below - the form the
  pass-23/25/27 FIX-REPORTs used and the pass-24/26/28 reviews endorsed - offered in that capacity only.

### Row 3 - serve/test_dashboard.py:922 Offline.test_nothing_loaded_from_the_network (re-read at the cited line this pass)

The conversion path examined: serve serve/web, load the page in a browser, witness no request leave the box.
Closed, four reasons, each verified against the tree this pass:

1. No playwright in the sanctioned venv - executed this pass:
   /opt/llm/saguaro/.venv/bin/python -c "import playwright.sync_api" -> ModuleNotFoundError.
2. The repo's CLI-chromium path is incomplete by its own docstring: tools/card_tests/page_load.py:16-18 (re-read
   this pass) - "chromium's CLI logs resource failures nowhere, so the CLI path asks the server for every static
   file the loaded DOM references itself, and only playwright sees the whole network". Without playwright, even
   a successful load gives no whole-network witness, and the guarantee IS the whole network.
3. The box's chromium is environment-dependent: the repo's own RealStaticPage test (tools/card_tests/
   test_page_load.py) carries the skip re-verified at :574 this pass ("the chromium here cannot reach a local
   http server ... sandboxed browser ... the check itself cannot run"). The pass-28 review's run hit the skip
   (skipped=1); the pass-22 run did not - an environment factor, not a code change.
4. The coverage gap, decisive on its own: a runtime browser test witnesses only the references the executed
   paths load; the scan (re-read at :922-934) covers every static reference in every serve/web/*.
   {js,css,html,svg,webmanifest} file - the scan's own enumeration (:929) re-run this pass against git ls-files
   serve/web: 16 .js, 8 .css, 7 .svg, the one index.html, 1 .webmanifest - 33 scanned files (the two .woff2 and
   two .txt are outside the scan's extensions), matching the review - including references inside code paths a
   test run never reaches: an error-path fetch, a conditional icon, a manifest entry no visited page pulls.
   Plan item 3 bars deleting the scan until a behaviour test covering the whole guarantee exists; no such test
   can exist on this box. Replacing a deterministic, always-runs scan with a partial, skip-prone browser test
   would trade coverage for coverage (VER-3, the review's own point).

Remains deferred onto the P1 items 9/11 lint machinery (or a box with a working playwright) - unchanged.

### Row 35 - tools/test_engine_env_names.py:34 EngineSources.test_no_bare_reads (re-read at the cited line this pass; the whole module re-read)

The subject is C/C++/CUDA source - TREES = ("src", "include", "tests") and EXT = .c/.cc/.cpp/.cu/.cuh/.h/.hpp/
.inc/.mm at :23-24, re-read - and the guarantee is a universal negative: no bare getenv/setenv/_putenv_s of a
"DS4_*"/"HY4_*" literal anywhere in any file (the four BAD regexes at :25-30, re-read, cover the literal forms,
the cast-inside-getenv form and both fallback shapes). A behaviour test needs the engine to RUN: P1 item 8's
gpu::fake / models/fake / saguaro-fake (ref/PLAN-migration.md:133, re-read) does not exist yet - verified this
pass: engines/ holds only qfn, and the tree's only *fake* files are the four Python serve-side fakes (serve/
fake_ik2_stream_engine.py, fake_multi_engine.py, fake_solo_parity_engine.py, mcp_fake_server.py), none of which
executes a single line of engines/qfn/src; and the real engine is barred on this box (no CUDA/HIP build, no
engine, no nvidia-smi - the cards serve other work). No host-compile extraction harness reaches it: the module's
own fixture (test_helper_has_no_fallback, :48-88, re-read this pass) host-compiles ONE TU against ONE header
(maya/platform/saguaro_env.hpp) and loops five names (DS4_READ_HELP/DS4_BORROW/HY4_HOT/HY4_SLOT_GB/GLM_SPLIT at
:63) - it proves the helper's behaviour for those names, and proves nothing about the OTHER files' getenv calls;
the guarantee is about every file, not one. Compiling the whole tree is out: .cu files need the CUDA toolchain
(a GPU build - barred), and a build's runtime paths need the engine to run anyway. Not convertible CPU-only;
remains until the P1 lints land.

### Row 53 - tools/test_repeatable_switches.py:783 test_every_switch_read_is_classified (re-read at the cited line this pass)

The audit enumerates every SAGUARO_* read literal in engines/qfn/src (switch_reads() at :770-779, re-read:
SRC.rglob over EXTS, first-reader-wins) and fails while one is in neither the file's REVIEW list nor its NEUTRAL
baseline (:783-788). The subject re-counted against the tree this pass (git ls-files engines/qfn/src): 268 .cpp,
95 .cu, 13 .hpp, 9 .cuh, 2 .inl, 2 .inc, 1 .in, 1 .h and 0 .py - 391 files, matching the review exactly. Two
independent blocks: (a) the same family as row 35 - a universal enumeration over C/C++/CUDA source that only the
engine runs; a runtime check would need P1 item 8's fake engine (absent, re-verified above) AND would still
witness only the switches on executed paths, not the literals the source carries; (b) the classification itself -
REVIEW (what --repeatable does with the switch) versus NEUTRAL (the frozen baseline) - is a recorded human
decision, the module's own failure message saying so ("classify each in REVIEW (with what the mode does with it)
or NEUTRAL, in this file"); no run produces it. Not convertible CPU-only; remains.

### The proposal (proposal-only per VER-5 - not an entry, not signed)

Carried forward verbatim from the pass-21 report via the pass-23/25/27 reports, still accurate (the pass-28
review verified all three why-nots again this pass): "p1-behaviour-tests-a item 2: the three lints-by-design that
remain (REPORT rows 3, 35, 53 - the remote-URL scan over serve/web/*, the bare-env-name scan over every engine
source, the switch-classification audit over engines/qfn/src) are source audits whose subjects no CPU-only run
can execute (a browser for row 3's static half; the C/C++/CUDA engine for rows 35/53, P1 item 8); they defer
onto the P1 items 9/11 lint machinery unchanged; rows 34 and 49 were converted in the pass-21 fix (the real
start path over every config; the real restore_check tool over the fake engine), and every other source-text test
in the first half is converted, an accepted hybrid, an asset check, or listed for -b under P1 item 8." With that
one sentence signed by Ken and recorded by the manager, the review's own condition ("signed or converted") is met
for the whole set: two converted in the pass-21 fix and verified sound in the pass-22/24/26/28 reviews, three
signed.

## N8 (nit, observation - no action owed) - carried

Row 34's dropped launcher-text assertion (the old pin's assertNotIn(SWITCH, saguaro.py's text)): the review re-
verified it sound this pass (the real start path - maya.read_json + the two renames at saguaro.py:6855-6856 +
SV.child_env at serve/server.py:12726 - runs over every repo config with negative controls; the residual is the
rename lint machinery's home) - unchanged since (product tree byte-identical over the whole range, re-verified
this pass with the pathspec diff). No action owed; nothing to change.

## N2 (nit, carried waived - no action owed) - carried

The bare TemporaryDirectory() (OS tempdir) pattern stands, waived ("Standard repo-wide waiver", the review's
wording). The enumeration re-verified at the review's sites this pass, line by line (grep run):
serve/test_dashboard.py :36/:453/:976 (3 uses), tools/test_page_check.py:227 (1),
tools/card_tests/test_page_load.py:460 (1), tools/qwen4/test_restore_check.py:462 (1) - exactly the six cited,
no others. Not changed: the review waives the pattern itself repo-wide, so converting these six would make them
inconsistent with the rest of the repo rather than more correct, would reverse an explicit "no action owed"
waiver, and would force re-runs of three of the eleven named modules (test_dashboard 103, test_page_check 13,
test_page_load 35) for no review-requested benefit - not among "the nits that are cheap" in the sense the brief
means. No action.

## N3 (nit, carried waived - no action owed) - carried

tools/test_update_cli.py's started-server test borrows build/MAYA-BUILD.json as a stale-stamp fixture (saved and
restored in a finally block; the fixture code verified in prior passes, untouched since). build/ confirmed absent
this pass (test -e build -> ABSENT), as after every prior run. No action.

## N7 (nit, observation - no action owed) - carried

bench()'s never-removed sys.path.insert(0, str(ROOT)) (saguaro.py:7691, re-read this pass inside bench(), right
after the "Saguaro is loading on port" fail and before the serve.server import) stands as the pass-19 review
analysed it: harmless, a product-code side effect the harness inherits, affecting no assertion. Fixing it would
mean editing product code this job's diff deliberately never touches - the product tree has been byte-identical
over the whole job range, re-verified this pass (git diff --stat 03991d8aa7..HEAD over serve/qfn_engine.py,
serve/server.py, saguaro.py, tools/maya_bench.py, serve/web/, include/, engines/, src/, configs/, docs/,
tools/saguaro/, tools/qwen4/restore_check.py -> empty, 70 commits counted with git rev-list). No action.

## What this pass did

- Read the review (REVIEW-RESULT.md at HEAD d4c05ca208), the plan (PLAN-p1-behaviour-tests-a.md), the REPORT's
  rows 3/35/53 (lines 21/60/78) and the section 1 "remains for -b" rows, and the prior FIX-REPORT; then the
  three lint tests at the cited locations - serve/test_dashboard.py:922 (scan at :922-934, extension list at
  :929), tools/test_engine_env_names.py (whole module: TREES/EXT :23-24, BAD :25-30, test_no_bare_reads :34, the
  host-compile fixture :48-88, the five names :63), tools/test_repeatable_switches.py:755-811 (switch_reads() at
  :770-779, test_every_switch_read_is_classified at :783-788) - all confirmed at those lines this pass, and the
  machinery around them: page_load.py's CLI-chromium docstring (:16-18) and RealStaticPage's skip (:574),
  DECISIONS.md's header and D-039 (latest; unrelated; "not entries until signed"), VER-5/VER-6
  (ref/SPEC-saguaro.md:292-293), ref/PLAN-migration.md items 7/8/9/11 at :132/:133/:134/:138, the N2 sites line
  by line, the N7 line, the qfn_engine header (serve/qfn_engine.py:3, "This file is the source: edit it
  directly") and tools/saguaro/'s file list (no extract_qfn_engine.py - no generator run is due).
- Environment and tree facts verified this pass (all CPU-only, in-worktree): playwright absent from the sanctioned
  venv (the import run above - the row 3 fact, executed not assumed); engines/qfn/src's file-type count re-run
  (268/95/13/9/2/2/1/1, no .py - 391 files, matching the review exactly); serve/web re-counted (16 .js, 8 .css,
  7 .svg, 1 .html, 1 .webmanifest scanned - 33 files, plus the two .woff2 and two .txt outside the scan's
  extensions); the record state re-checked (git ls-files: zero PLAN-UPDATE/RCA/QUESTIONS/spec.lock; no
  QUESTIONS-for-ken*.md in ref/; DECISIONS latest D-039; no signed record since the review); the P1 item 8 fake
  re-checked (engines/ holds only qfn; the four *fake* files are Python serve-side fakes, none named in item 8);
  build/ absent; the product tree byte-identical over the whole 70-commit range (the pathspec diff above); the
  tree clean at start (git status --short empty; HEAD d4c05ca208).
- No code changed: the finding is a manager act, every conversion path is closed on this box (above), and every
  nit is carried "no action owed". The only file written is this report; the commit carries it alone.

## Test runs

No test module was run this pass: the pass changed no code (this report is the whole diff), the product and test
tree is identical to the one the pass-28 review re-ran all eleven named modules against at bbdfbaac52 - one at a
time, CPU only, counts matching REPORT section 3 exactly (serve.test_read_heartbeat 17, serve.test_dashboard
103, serve.test_read_rate 35, tools.test_engine_env_names 8, tools.test_setup_clangcl 29, tools.test_tuning_doc
3, tools.test_bench 81, tools.test_direct_read 6, tools.test_page_check 13, tools.card_tests.test_page_load 35
with the environment-dependent RealStaticPage skip, tools.test_update_cli 53, all OK) - and the only commit since
that run is the review's own REVIEW-RESULT.md, a doc; none of the eleven is touched by this pass, so no re-run is
owed (the pass-23/25/27 precedent). What this pass executed (all CPU, in-worktree): the sanctioned venv python's
playwright import (the expected ModuleNotFoundError - the row 3 environment fact) and read-only git/grep/ls
verifications. No GPU, no CUDA/HIP build, no engine, no nvidia-smi.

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
no cd, no git stash, no git add -A; scratch files only under scratch/ (none needed this pass);
serve/qfn_engine.py untouched; named-path commit; no attribution lines.