# FIX-REPORT - p1-behaviour-tests-a (pass 38, over the REVIEW-RESULT.md at HEAD 7a25699ed6 - the pass-38 review;
# the tree under review was 36791d29be, the coder's pass-37 fix report)

The pass-38 review carries exactly one FIX-FIRST finding - the three lints-by-design (REPORT rows 3, 35, 53) still
deferred without the required Ken-signed record. Its heading at REVIEW-RESULT.md:51 spells it F1'''''''' (8 primes);
the same line's "carried from" reference carries 9 primes and the conformance table's cell at :32 carries 10 - the
review's own spelling wobble over the same finding, carried unchanged in substance from F1''''''' and the second
through thirty-seventh passes. Its verdict: "No code defect stands between this job and MERGE once the three lints'
deferral is signed or converted" (REVIEW-RESULT.md:6-7, re-read). It verified the pass-37 FIX-REPORT's decline as
correct - "the decline is correct and no work is owed the coder" (:46-47) and "The pass-37 FIX-REPORT's decline is
verified accurate" (:93-96) - re-verified every ground fact independently against the tree, and introduced no new
findings: N9 and N10 are both recorded verified FIXED, and N2, N3 (waived) and N7, N8 (observations) are all carried
"no action owed". This pass re-verified every ground fact of the findings against the tree independently (each item
below marked as executed this pass), re-examined all three conversion paths one more time, ran one cheap named
module as a fresh data point, and changed no code: the finding is the single manager act it has been since pass 19 -
a Ken-signed PLAN-UPDATE or DECISIONS.md entry (VER-5 at ref/SPEC-saguaro.md:292, re-read this pass at :288-296:
"DECISIONS.md is the single decision log. The manager records, Ken alone signs; agents and the designer may propose.
... Nothing else (chat, code comments) counts") - and the conversion path is closed for all three on this box, for
the reasons the review itself verified and this pass re-verified. The review's own resolution sentence
(REVIEW-RESULT.md:87-93, re-read): "Resolution is one manager act, either path: (a) a Ken-signed PLAN-UPDATE or
DECISIONS.md entry accepting the three lints' deferral onto the P1 items 9/11 machinery (the proposal sentence
FIX-REPORT carries is ready for signature - carried verbatim from 5739e6e27a since the pass-25 report, re-verified
by this pass: extracted from both blobs, whitespace-normalized, exact 716-character match including the quotes),
or (b) the three converted by future work once item 8's fake engine / a working playwright browser exists. The
coder cannot issue either (VER-5); faking either would be exactly what the prior passes correctly refused." This
pass declines to fabricate, on the same grounds: no DECISIONS entry, no PLAN-UPDATE and no QUESTIONS file was
written (the record state re-verified this pass: git ls-files zero PLAN-UPDATE/RCA/QUESTIONS/spec.lock matches,
rc=1; ref/ listed, no QUESTIONS-for-ken*.md; DECISIONS.md latest entry D-039, the unrelated round-4 sign-off,
0 "behaviour" matches - all re-run this pass); the proposal sentence stands carried below, explicitly
proposal-only per VER-5, and re-verified verbatim from 5739e6e27a this pass: extracted from both blobs,
whitespace-normalized, exact match - 716 characters including the surrounding quotes
(scratch/proposal-check-p38.txt). The only file written this pass is this report; nothing else in the tree changed.
This file replaces the pass-37 content; earlier FIX-REPORTs are in history - the chain (36791d29be pass 37,
81fc20535a pass 36, df39938535 pass 34, 554acb124f pass 33, ce142b407d pass-33 N9 fix, fc37c60cbd pass 31,
89738500c2 pass 30, 2ab10b4232 pass 29, bbdfbaac52 pass 27, 5739e6e27a pass 25, 53b4a66213 pass 23, 292be5bf4a
pass 21, b4220417e2 pass 20, b253dc6a88 pass 19, f6b550a456 pass 18, b51c5d376c pass 17, d4a11be3a9 pass 16,
1f7afca752 pass 14, 26ded2b9ae pass 13, bd0f28b47d pass 12 (the corrected hash - N9), 6dec536421 pass 11,
640bc762cb pass 10, 74542c4866 pass 9, a27fe00361 pass 8, 4b5a2f1765 pass 7, df01018dca pass 6, ccdc34d6e9 pass
4, 42ce6e6973 pass 3, a83f195477 pass 2, f350a8ba9a pass 1, as listed in fc37c60cbd) is preserved in the git log.

## F1'''''''' (major, the FIX-FIRST driver, carried from F1''''''' and the second through thirty-seventh passes) - NOT FIXED by this pass: a manager act (Ken's signature), re-verified; every conversion path re-examined against the tree and confirmed closed

### The record, and why the coder cannot write it

- The review's MERGE condition, verbatim: "No code defect stands between this job and MERGE once the three lints'
  deferral is signed or converted" (REVIEW-RESULT.md:6-7, re-read). Items 7/8/9/11 of ref/PLAN-migration.md are
  the machinery the three lints defer onto - re-read this pass at :132 "The ~45 source-text tests become behaviour
  tests", :133 "gpu::fake + models/fake + saguaro-fake, including NUMA nodes and a TTM limit on the fake host",
  :134 "The layering lint, warn-only", :138 "The no-include-source lint with its expiring test allowlist". VER-6's
  binding clause re-read this pass at ref/SPEC-saguaro.md:293 (the VER table at :288-296): "a required item
  missing or 'deferred' makes the verdict FIX-FIRST, never MERGE or MERGE-WITH-NITS".
- VER-5 at ref/SPEC-saguaro.md:292 (re-read this pass): "DECISIONS.md is the single decision log. The manager
  records, Ken alone signs; agents and the designer may propose. ... Nothing else (chat, code comments) counts."
  The record state re-verified from the tree this pass: git ls-files carries zero PLAN-UPDATE/RCA/QUESTIONS/
  spec.lock matches (grep run this pass, rc=1, no output); ref/ listed this pass - no QUESTIONS-for-ken*.md;
  DECISIONS.md re-read - the latest entry is still D-039 (2026-12-15, the unrelated round-4 sign-off) and a grep
  for "behaviour" over it returns 0 (this pass): no entry exists for this job, and no signed record has appeared
  since the review (this report is written over the review's own commit 7a25699ed6, the only commit after
  36791d29be; the tree was clean at start and is clean after this pass's work - git status re-run this pass).
  The manager has not acted yet.
- The review rules out both coder-side substitutes: a fabricated signed entry, or an unsigned proposal recorded
  as the fix ("The coder cannot issue either (VER-5); faking either would be exactly what the prior passes
  correctly refused", REVIEW-RESULT.md:92-93, re-read), and endorses the pass-37 decline as correct (:44-47,
  :93-96). This pass declines again, on the same grounds - the instruction to fix the finding is not a decision
  artifact to record: it names no rule, carries no signature, and VER-5 counts nothing but a Ken-signed entry.
  The proposal channel is therefore the inline sentence below - the form the pass-23/25/27/29/30/31/32/33/34/36/37
  FIX-REPORTs used and the pass-38 review names as the ready-for-signature artifact (REVIEW-RESULT.md:89-91,
  "the proposal sentence FIX-REPORT carries is ready for signature - carried verbatim from 5739e6e27a since the
  pass-25 report") - offered in that capacity only; no new QUESTIONS-for-ken*.md artifact is created (none exists
  in the tree and nothing in it asks for one). A partial conversion is likewise not a fix: plan item 3 bars
  deleting a scan until a behaviour test covering the whole guarantee exists, and a partial, skip-prone run-based
  test would trade coverage for coverage (VER-3, the review's own point, REVIEW-RESULT.md:65-66).

### Row 3 - serve/test_dashboard.py:922 Offline.test_nothing_loaded_from_the_network (re-read at the cited line this pass)

The review cites :921 (REVIEW-RESULT.md:55); the def actually stands at :922 (:921 is a blank line - a one-line
wobble, the test and body re-read this pass at :922-934 and matching the review's account otherwise).

The conversion path examined: serve serve/web, load the page in a browser, witness no request leave the box.
Closed, four reasons, each verified against the tree this pass:

1. No playwright in the sanctioned venv - executed this pass:
   /opt/llm/saguaro/.venv/bin/python -c "import playwright.sync_api" -> ModuleNotFoundError (re-run, not
   assumed).
2. The repo's CLI-chromium path is incomplete by its own docstring: tools/card_tests/page_load.py:16-18 -
   "chromium's CLI logs resource failures nowhere, so the CLI path asks the server for every static file the
   loaded DOM references itself, and only playwright sees the whole network" (re-read this pass; the
   file is untouched - the product tree is byte-identical over the whole range, this pass's pathspec diff re-run:
   0 lines). Without playwright, even a successful load gives no whole-network witness, and the guarantee IS the
   whole network.
3. The box's chromium is environment-dependent: the repo's own RealStaticPage test carries the sandboxed-browser
   skip; the pass-38 review's run skipped it, confirmed by name via -v (REVIEW-RESULT.md:60-61/:135) - an
   environment factor, not a code change.
4. The coverage gap, decisive on its own: a runtime browser test witnesses only the references the executed paths
   load; the scan (re-read at :922-934 this pass - the test body and its remote-URL regex over every serve/web
   reference) covers every static reference in every serve/web/*.
   {js,css,html,svg,webmanifest} file - 33 scanned files (re-counted this pass from git ls-files serve/web:
   16 .js, 8 .css, 7 .svg, the one index.html, 1 .webmanifest; the two .woff2 and two .txt are outside the scan's
   extensions) - including references inside code paths a test run never reaches. Plan item 3 bars deleting the
   scan until a behaviour test covering the whole guarantee exists; no such test can exist on this box. Replacing
   a deterministic, always-runs scan with a partial, skip-prone browser test would trade coverage for coverage
    (VER-3, the review's own point, REVIEW-RESULT.md:65-66).

Remains deferred onto the P1 items 9/11 lint machinery (or a box with a working playwright) - unchanged.

### Row 35 - tools/test_engine_env_names.py:34 EngineSources.test_no_bare_reads (re-read at the cited line this pass)

The subject is C/C++/CUDA source - TREES = ("src", "include", "tests") and EXT = .c/.cc/.cpp/.cu/.cuh/.h/.hpp/
.inc/.mm at :23-24, re-read this pass (TREES/EXT and the four BAD regexes at :25-30 all re-read, matching the
review's account) - and the guarantee is a universal negative: no bare getenv/setenv/_putenv_s of a
"DS4_*"/"HY4_*" literal anywhere in any file (the four BAD regexes cover the literal forms, the cast-inside-
getenv form and both fallback shapes). A behaviour test needs the engine to RUN: P1 item 8's gpu::fake /
models/fake / saguaro-fake does not exist yet - verified this pass: engines/ holds only qfn (ls run), and the
tree's only *fake* files are the four Python serve-side fakes (git ls-files grep this pass:
serve/fake_ik2_stream_engine.py, serve/fake_multi_engine.py, serve/fake_solo_parity_engine.py,
serve/mcp_fake_server.py), none of which executes a single line of engines/qfn/src; and the real engine is barred
on this box (no CUDA/HIP build, no engine, no nvidia-smi - the cards serve other work). No host-compile extraction
harness reaches it: the module's own fixture (test_helper_has_no_fallback) host-compiles ONE TU against ONE header
(maya/platform/saguaro_env.hpp) and loops the five names DS4_READ_HELP/DS4_BORROW/HY4_HOT/HY4_SLOT_GB/GLM_SPLIT
plus one unset name - it proves the helper's behaviour for those names, and proves nothing about the OTHER files'
getenv calls; the guarantee is about every file, not one (the pass-38 review re-ran this module: 8 OK, the fixture
compiled+ran not skipped, REVIEW-RESULT.md:69-76/:129). Compiling the whole tree is out: .cu files need the CUDA
toolchain (a GPU build - barred), and a build's runtime paths need the engine to run anyway. Not convertible
CPU-only; remains until the P1 lints land.

### Row 53 - tools/test_repeatable_switches.py:783 test_every_switch_read_is_classified (re-read at the cited line this pass)

The review cites :782 (REVIEW-RESULT.md:77); the def actually stands at :783 (:782 is the class line - a one-line
wobble; the test and failure message re-read this pass at :783-788 and matching the review's account).

The audit enumerates every SAGUARO_* read literal in engines/qfn/src (switch_reads() over SRC.rglob,
first-reader-wins) and fails while one is in neither the file's REVIEW list nor its NEUTRAL baseline (re-read this
pass at :783-788 - the failure message itself says the classification is a recorded human decision: "classify each
in REVIEW (with what the mode does with it) or NEUTRAL, in this file"). The subject was re-counted against the
tree this pass (git ls-files engines/qfn/src: 268 .cpp, 95 .cu, 13 .hpp, 9 .cuh, 2 .inl, 2 .inc, 1 .in, 1 .h and
0 .py - 391 files, matching the review exactly). Two independent blocks: (a) the same
family as row 35 - a universal enumeration over C/C++/CUDA source that only the engine runs; a runtime check would
need P1 item 8's fake engine (absent, re-verified above) AND would still witness only the switches on executed
paths, not the literals the source carries; (b) the classification itself - REVIEW versus NEUTRAL - is a recorded
human decision; no run produces it. Not convertible CPU-only; remains.

### The proposal (proposal-only per VER-5 - not an entry, not signed)

Carried forward verbatim from the pass-21 report via the pass-23/25/27/29/30/31/32/33/34/36/37 reports, still
accurate (this pass re-verified the proposal sentence is carried verbatim from 5739e6e27a: extracted from both
blobs, whitespace-normalized, exact match - 716 characters including the surrounding quotes;
scratch/proposal-check-p38.txt; the pass-38 review verified the same, REVIEW-RESULT.md:89-91):
"p1-behaviour-tests-a item 2: the three lints-by-design that remain (REPORT rows 3, 35, 53 - the remote-URL scan
over serve/web/*, the bare-env-name scan over every engine source, the switch-classification audit over
engines/qfn/src) are source audits whose subjects no CPU-only run can execute (a browser for row 3's static half;
the C/C++/CUDA engine for rows 35/53, P1 item 8); they defer onto the P1 items 9/11 lint machinery unchanged; rows
34 and 49 were converted in the pass-21 fix (the real start path over every config; the real restore_check tool
over the fake engine), and every other source-text test in the first half is converted, an accepted hybrid, an
asset check, or listed for -b under P1 item 8." With that one sentence signed by Ken and recorded by the manager,
the review's own condition ("signed or converted") is met for the whole set: two converted in the pass-21 fix and
verified sound in the pass-22/24/26/28/30/31/32/33/34/35/36/37/38 reviews, three signed.

## N10 (nit, the pass-34 review's nit, docs only) - verified FIXED by the review this pass; carried

The pass-38 review verifies N10 fixed and re-verifies the counts against the tree (REVIEW-RESULT.md:101-104,
re-read): the FIX-REPORT carries the commit counts at every anchor with the anchor named (82 at df39938535, 83 at
116e18b3ae, 84 at 81fc20535a, 85 at 88764bbb01, 86 at the pass-37 report's own commit - the review's git
rev-list --count 03991d8aa7..HEAD = 86 at 36791d29be, exact match; all five re-counted by this pass too).
"Nothing else owed." The anchor-named phrasing stands in this rewrite too, with this pass's own anchors (below,
"What this pass did"): 82 at df39938535, 83 at 116e18b3ae, 84 at 81fc20535a, 85 at 88764bbb01, 86 at the reviewed
tree 36791d29be, 87 at the pass-38 review's own commit 7a25699ed6 (the counts git rev-list --count 03991d8aa7..
each gives this pass - re-run for all six), and 88 at this report's own commit. Nothing owed.

## N9 (nit, the pass-33 review's hash typo) - verified FIXED by the review this pass; carried

The pass-38 review verifies N9 fixed at ce142b407d and re-verifies it against the tree (REVIEW-RESULT.md:105-106,
re-read): bd0f28b47d exists (git cat-file -t: commit - re-run this pass), bd0f0b47d does not resolve (git
rev-parse --verify: fatal, rc=128 - re-run this pass), and the chain above carries the corrected hash. Nothing owed.

## N2 (nit, carried waived - no action owed) - carried

The bare TemporaryDirectory() (OS tempdir) pattern stands, waived ("repo-wide waiver", the review's wording,
REVIEW-RESULT.md:107-111). The six sites re-grepped this pass at exactly the cited lines -
serve/test_dashboard.py :36/:453/:976, tools/test_page_check.py:227, tools/card_tests/test_page_load.py:460,
tools/qwen4/test_restore_check.py:462 - no others (grep this pass with the dir= form excluded: exactly these six).
Not changed: converting the six would reverse an explicit "no action owed" waiver and force re-runs of three of
the eleven named modules (test_dashboard 103, test_page_check 13, test_page_load 35) for no review-requested
benefit - and one site (tools/qwen4/test_restore_check.py:462)
lives in a module that is NOT among the named run-set (REVIEW-RESULT.md:138-141), so the change could not be
verified by running it under this job's rule. Not among "the nits that are cheap" in the sense the brief means
(the review says so itself: "converting the six would reverse an explicit 'no action owed' ... for no
review-requested benefit", REVIEW-RESULT.md:110-111). No action.

## N3 (nit, carried waived - no action owed) - carried

tools/test_update_cli.py's started-server test borrows build/MAYA-BUILD.json as a stale-stamp fixture (saved and
restored in a finally block). build/ confirmed absent this pass (test -e build run this pass: BUILD-ABSENT, both
before and after this pass's test run) and after the pass-38 review's run (REVIEW-RESULT.md:112-114, re-read:
"build/ confirmed absent after this pass's run (BUILD-ABSENT; git status clean after)"). No action.

## N7 (nit, observation - no action owed) - carried

bench()'s never-removed sys.path.insert(0, str(ROOT)) (saguaro.py:7691) stands as the pass-19 review analysed it:
harmless, a product-code side effect the harness inherits, affecting no assertion. The pass-38 review carries it:
"fixing it would edit product code this job's diff deliberately never touches; not this job's"
(REVIEW-RESULT.md:115-116, re-read). The product tree has been byte-identical over the whole job range (this
pass's pathspec diff re-run: 0 lines over serve/qfn_engine.py, serve/server.py, saguaro.py, tools/maya_bench.py,
serve/web/, include/, engines/, src/, configs/, docs/, tools/saguaro/, tools/qwen4/restore_check.py; and
serve/qfn_engine.py carries a 0-line diff over the whole range with no extract_qfn_engine.py in tools/saguaro/ -
the file's own header states it is the source, so no generator run is due). No action.

## N8 (nit, observation - no action owed) - carried

Row 34's dropped launcher-text assertion (the old pin's assertNotIn(SWITCH, saguaro.py's text)): the review
re-verified it sound - "the real start path (maya.read_json + the two renames at saguaro.py:6855-6856 +
SV.child_env at serve/server.py:12726) runs over every repo config with negative controls; the residual (an old
spelling in source text no code path reads) is the rename lint machinery's home" (REVIEW-RESULT.md:117-120,
re-read). No action owed; nothing to change.

## What this pass did

- Read the pass-38 review (REVIEW-RESULT.md at HEAD 7a25699ed6), the plan (PLAN-p1-behaviour-tests-a.md), the
  REPORT (the three deferral statements at :21/:60/:78 re-read verbatim), the prior FIX-REPORT (pass-37, at
  36791d29be), and the git log (the counts: 82 at df39938535, 83 at 116e18b3ae, 84 at 81fc20535a, 85 at
  88764bbb01, 86 at the reviewed tree 36791d29be, 87 at 7a25699ed6 - git rev-list --count 03991d8aa7.. runs this
  pass for all six - and 88 at this report's own commit; the product tree byte-identical per this pass's pathspec
  diff re-run, 0 lines; the full-range diff 17 files = 3 docs + 14 test files, zero product code, git
  diff --name-only re-run this pass; 88764bbb01 and 36791d29be confirmed ancestors of HEAD this pass).
- Re-verified the finding's ground facts against the tree this pass, not from the reports' memory: the
  three lint tests stand at the cited lines (serve/test_dashboard.py:922 - the test body and regex re-read at
  :922-934, the review's :921 a one-line wobble; tools/test_engine_env_names.py:23-30 TREES/EXT/BAD re-read, the
  test at :34; tools/test_repeatable_switches.py:783-788 the test and the failure message re-read, the review's
  :782 a one-line wobble); playwright absent from the
  sanctioned venv (the import run above - executed, not assumed); engines/ holds only qfn and the four *fake*
  files are the Python serve-side ones (git ls-files grep); engines/qfn/src re-counted 268 .cpp / 95 .cu / 13 .hpp
  / 9 .cuh / 2 .inl / 2 .inc / 1 .in / 1 .h = 391 files, 0 .py (git ls-files this pass); serve/web re-counted
  16 .js / 8 .css / 7 .svg / 1 .html / 1 .webmanifest = 33 scanned + 2 .txt + 2 .woff2
  outside the extensions (same run); the record state re-checked (git ls-files: zero PLAN-UPDATE/RCA/QUESTIONS/
  spec.lock, rc=1; ref/ listed, no QUESTIONS-for-ken*.md; DECISIONS latest D-039, unrelated; grep "behaviour"
  over it 0 this pass); VER-5/VER-6 re-read at ref/SPEC-saguaro.md:288-296 and PLAN-migration items 7/8/9/11
  re-read at :132/:133/:134/:138; page_load.py's docstring re-read at :16-18; the N2 six sites re-grepped at the
  cited lines this pass; bd0f28b47d exists and bd0f0b47d does not resolve (N9); build/ absent before and after
  this pass's test run (N3); scratch/ gitignored (.gitignore:22 re-read).
- Verified the proposal sentence is carried verbatim from 5739e6e27a (extraction + whitespace-normalized compare
  this pass: 716 characters including the quotes, exact match - scratch/proposal-check-p38.txt, script
  scratch/proposal-check-p38.py; the two blobs extracted to scratch/fixreport-5739-p38.md and
  scratch/fixreport-head-p38.md for the read).
- Ran one named module as this pass's fresh data point (CPU only, one at a time, sanctioned venv python):
  tools.test_tuning_doc - 3 OK (scratch/t_tuning_doc-pass38.log); the tree was clean before and after. The other
  ten named modules were not re-run: this pass's only commit changes docs only (this report), the product and test
  tree is identical to the one the pass-38 review re-ran all eleven one at a time against (17/103/35/8/29/3/81/6/
  13/35+1 skip/53 OK, counts matching REPORT section 3 exactly - REVIEW-RESULT.md:124-136) and the only commits
  since are the review's own REVIEW-RESULT.md and this docs commit (the pass-23/25/.../34/36/37 precedent).
- No code changed: the one FIX-FIRST finding is a manager act the review itself rules the coder cannot perform
  without fabrication (which the review confirms is correctly refused, :44-47/:92-96), every conversion path is
  closed on this box (above), and the six carried nits are all "no action owed" / waived / verified-fixed with no
  new nits this pass. The only file written is FIX-REPORT.md; nothing else in the tree changed.

## GPU tests owed to the manager

None from this job or pass: nothing was added, built or run with CUDA/HIP; no engine; no nvidia-smi. The
engine-side pins listed "remains for -b" in REPORT section 1 (rows 1, 2, 6-17, 23-26, 33, 39-41, 48, 51-52, 54)
need P1 item 8's gpu::fake / models/fake / saguaro-fake or a card; they are listed there for -b and untouched.
The three remaining lints (rows 3, 35, 53) need the P1 items 9/11 lint machinery (rows 35/53 additionally P1
item 8's fake engine; row 3 additionally a box with a working playwright browser) - see the F1'''''''' entry. The
bench harness (tools/test_bench.py) is unchanged and CPU-only by construction (its _no_subprocess net bars
subprocess.run/Popen/os.system, tools/test_bench.py:31-41, and the card-class cache is seeded, :129/:165 - the
pass-38 review re-verified both before its run, REVIEW-RESULT.md:143-148); if it is ever green-lit on a
card-serving box, every card-touching path must be proven mocked or barred before it runs.

Rules checked: none touched (docs only; no @rule tags or spec.lock in the tree - P0 item 1 not landed,
VER-1/VER-3 not engaged, VER-3 checked for weakening anyway - none, no test changed this pass; VER-5/VER-6 plan
conformance is this report's F1'''''''' entry - the three remaining lints need Ken's signed record, which the coder
cannot write, and the proposal above is offered for that purpose only, proposal-only per VER-5). No GPU, no
CUDA/HIP build, no engine, no nvidia-smi; no sub-agents; no questions asked; relative paths only; nothing outside
the worktree read, listed or written (the sanctioned venv python's import/test runs excepted, as in every prior
pass); no cd, no git stash, no git add -A; scratch files only under scratch/ (scratch/proposal-check-p38.py,
scratch/proposal-check-p38.txt, scratch/fixreport-5739-p38.md, scratch/fixreport-head-p38.md,
scratch/t_tuning_doc-pass38.log - gitignored, .gitignore:22 re-read this pass); serve/qfn_engine.py untouched;
named-path commit; no attribution lines.