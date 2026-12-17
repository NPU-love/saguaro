# FIX-REPORT - p1-behaviour-tests-a (pass 33, over the REVIEW-RESULT.md at HEAD f7ba85726b - the pass-33 review;
# the tree under review was d589d003c5, the coder's pass-32 fix report)

The pass-33 review carries exactly one FIX-FIRST finding, F1''''' (major, carried unchanged from F1'''' and the
second through thirty-second passes): the three lints-by-design (REPORT rows 3, 35, 53) still deferred without the
required Ken-signed record. Its verdict: "No code defect stands between this job and MERGE once the three lints'
deferral is signed or converted" (REVIEW-RESULT.md:6, re-read). Under Minor findings it carries one new nit, N9
(docs only - a one-character hash typo in this file's own history chain, :36), which this pass FIXES (commit
ce142b407d, the fix commit preceding this report, first section below), plus the four carried nits N2, N3 (waived)
and N7, N8 (observations), all "no action owed". This pass re-verified every ground fact of the findings against
the tree independently (each item below marked as executed this pass), re-examined all three conversion paths one
more time, and changed no code: F1''''' is the single manager act it has been since pass 19 - a Ken-signed
PLAN-UPDATE or DECISIONS.md entry (VER-5 at ref/SPEC-saguaro.md:292, re-read this pass: "DECISIONS.md is the single
decision log. The manager records, Ken alone signs; agents and the designer may propose") - and the conversion path
is closed for all three on this box, for the reasons the review itself verified and this pass re-verified. The
review's own resolution sentence (REVIEW-RESULT.md:84-91, re-read): "Resolution is one manager act, either path:
(a) a Ken-signed PLAN-UPDATE or DECISIONS.md entry accepting the three lints' deferral onto the P1 items 9/11
machinery (the proposal sentence FIX-REPORT carries is ready for signature - re-verified verbatim from 5739e6e27a
this pass), or (b) the three converted by future work once item 8's fake engine / a working playwright browser
exists. The coder cannot issue either (VER-5); faking either would be exactly what the prior passes correctly
refused." The review also states, of the pass-32 report: "the decline is correct and no work is owed the coder"
(REVIEW-RESULT.md:43-47, re-read). This pass declines to fabricate, on the same grounds: no DECISIONS entry, no
PLAN-UPDATE and no QUESTIONS file was written (DECISIONS.md's header allows agent proposals "in QUESTIONS files" -
re-read this pass at :3 - but no QUESTIONS-for-ken*.md exists in this worktree, ref/ listed this pass, and the
review's resolution names this report's inline sentence as the ready-for-signature artifact, REVIEW-RESULT.md:87-88;
the pass-23/25/27/29/30/31/32 FIX-REPORTs carried that inline channel throughout - the proposal sentence stands
carried below, explicitly proposal-only per VER-5, and re-verified verbatim from 5739e6e27a this pass: 714
characters, exact match). The only fix this pass owes is N9's, and it is made and committed (ce142b407d) before
this report. This file replaces the pass-32 content with its N9 hash fix, which lives at ce142b407d; earlier
FIX-REPORTs are in history - the chain (fc37c60cbd pass 31, 89738500c2 pass 30, 2ab10b4232 pass 29, bbdfbaac52
pass 27, 5739e6e27a pass 25, 53b4a66213 pass 23, 292be5bf4a pass 21, b4220417e2 pass 20, b253dc6a88 pass 19,
f6b550a456 pass 18, b51c5d376c pass 17, d4a11be3a9 pass 16, 1f7afca752 pass 14, 26ded2b9ae pass 13, bd0f28b47d
pass 12 (the corrected hash - N9), 6dec536421 pass 11, 640bc762cb pass 10, 74542c4866 pass 9, a27fe00361 pass 8,
4b5a2f1765 pass 7, df01018dca pass 6, ccdc34d6e9 pass 4, 42ce6e6973 pass 3, a83f195477 pass 2, f350a8ba9a pass 1,
as listed in fc37c60cbd) is preserved in the git log.

## N9 (new, nit, docs only - no verdict impact, no code impact) - FIXED this pass: commit ce142b407d

The pass-33 review's one new actionable nit (REVIEW-RESULT.md:95-102, re-read): the history chain in this file's
pass-32 content (:36) cited "bd0f0b47d pass 12"; the pass-12 fix-report commit is bd0f28b47d - a one-character
typo (the "2" dropped), introduced at fc37c60cbd (the pass-31 FIX-REPORT) and carried into the pass-32 report;
89738500c2 and the earlier reports spell it correctly. Verified against the tree this pass, matching the review's
account exactly: bd0f28b47d exists (git cat-file -t: commit; its subject reads "p1-behaviour-tests-a pass-12 fix
report: FIX-REPORT.md - the pass-10 review at HEAD (7b9fc9cc96...)"); bd0f0b47d does not resolve (git cat-file -t:
fatal, rc=128); the typo's origin confirmed by extraction from each blob (89738500c2's FIX-REPORT.md carries
"bd0f28b47d pass 12", fc37c60cbd's carries "bd0f0b47d pass 12" - grep this pass). Fixed at ce142b407d: the chain
in the pass-32 content now cites bd0f28b47d, and this rewrite carries the corrected hash (above and in the chain).
The review's prescription - "Carry the correct hash at the next FIX-REPORT rewrite; nothing else owed"
(REVIEW-RESULT.md:101-102) - is carried in full. Docs-only fix: no code or test file touched, product tree
untouched (pathspec diff empty - scratch/pathspec-diff.txt), no test re-run owed.

## F1''''' (major, the FIX-FIRST driver, carried from F1'''' and the second through thirty-second passes) - NOT FIXED by this pass: a manager act (Ken's signature), re-verified; every conversion path re-examined against the tree and confirmed closed

### The record, and why the coder cannot write it

- The review's MERGE condition, verbatim: "No code defect stands between this job and MERGE once the three lints'
  deferral is signed or converted" (REVIEW-RESULT.md:6, re-read). Items 7/8/9/11 of ref/PLAN-migration.md are the
  machinery the three lints defer onto (:132 re-read "The ~45 source-text tests become behaviour tests", :133
  "gpu::fake + models/fake + saguaro-fake, including NUMA nodes and a TTM limit on the fake host", :134 "The
  layering lint, warn-only", :138 "The no-include-source lint with its expiring test allowlist" - all re-read this
  pass). VER-6's binding clause ("a required item missing or 'deferred' makes the verdict FIX-FIRST, never MERGE
  or MERGE-WITH-NITS", ref/SPEC-saguaro.md:293) re-read this pass at :288-296.
- VER-5 at ref/SPEC-saguaro.md:292 (re-read this pass): "DECISIONS.md is the single decision log. The manager
  records, Ken alone signs; agents and the designer may propose." The record state re-verified from the tree this
  pass: git ls-files carries zero PLAN-UPDATE/RCA/QUESTIONS/spec.lock matches (grep run, rc=1, no output); ref/
  listed this pass - no QUESTIONS-for-ken*.md; ref/DECISIONS.md's log re-read - the latest entry is still D-039
  (2026-12-15, the unrelated round-4 sign-off) and a grep for "behaviour" over it returns nothing (rc=1): no entry
  exists for this job, and no signed record has appeared since the review (this report is written over the N9 fix
  commit ce142b407d, one docs commit after the review's f7ba85726b; the tree was clean at start - git status
  --short empty). The manager has not acted yet.
- The review rules out both coder-side substitutes: a fabricated signed entry, or an unsigned proposal recorded as
  the fix ("The coder cannot issue either (VER-5); faking either would be exactly what the prior passes correctly
  refused", :90-91, re-read). This pass declines again, on the same grounds - the instruction to fix the finding is
  not a decision artifact to record: it names no rule, carries no signature, and VER-5 counts nothing but a
  Ken-signed entry ("Nothing else (chat, code comments) counts", ref/SPEC-saguaro.md:292, re-read). The proposal
  channel is therefore the inline sentence below - the form the pass-23/25/27/29/30/31/32 FIX-REPORTs used and the
  pass-33 review names as the ready-for-signature artifact (:87-88) - offered in that capacity only.

### Row 3 - serve/test_dashboard.py:922 Offline.test_nothing_loaded_from_the_network (re-read at the cited line this pass)

The conversion path examined: serve serve/web, load the page in a browser, witness no request leave the box.
Closed, four reasons, each verified against the tree this pass:

1. No playwright in the sanctioned venv - executed this pass:
   /opt/llm/saguaro/.venv/bin/python -c "import playwright.sync_api" -> ModuleNotFoundError.
2. The repo's CLI-chromium path is incomplete by its own docstring: tools/card_tests/page_load.py:16-18 -
   "chromium's CLI logs resource failures nowhere, so the CLI path asks the server for every static file the
   loaded DOM references itself, and only playwright sees the whole network" (re-read this pass). Without
   playwright, even a successful load gives no whole-network witness, and the guarantee IS the whole network.
3. The box's chromium is environment-dependent: the repo's own RealStaticPage test carries the sandboxed-browser
   skip (tools/card_tests/test_page_load.py:573-575, re-read this pass - "the check itself cannot run"); the
   pass-33 review's run skipped it and the pass-32 review's run did not - an environment factor, not a code
   change (REVIEW-RESULT.md:32/:132).
4. The coverage gap, decisive on its own: a runtime browser test witnesses only the references the executed paths
   load; the scan (re-read at :922-934 this pass) covers every static reference in every serve/web/*.
   {js,css,html,svg,webmanifest} file - the scan's own extension list re-verified this pass against git ls-files
   serve/web: 16 .js, 8 .css, 7 .svg, the one index.html, 1 .webmanifest - 33 scanned files (the two .woff2 and
   two .txt are outside the scan's extensions), matching the review - including references inside code paths a
   test run never reaches: an error-path fetch, a conditional icon, a manifest entry no visited page pulls.
   Plan item 3 bars deleting the scan until a behaviour test covering the whole guarantee exists; no such test
   can exist on this box. Replacing a deterministic, always-runs scan with a partial, skip-prone browser test
   would trade coverage for coverage (VER-3, the review's own point, REVIEW-RESULT.md:65-66).

Remains deferred onto the P1 items 9/11 lint machinery (or a box with a working playwright) - unchanged.

### Row 35 - tools/test_engine_env_names.py:34 EngineSources.test_no_bare_reads (re-read at the cited line this pass)

The subject is C/C++/CUDA source - TREES = ("src", "include", "tests") and EXT = .c/.cc/.cpp/.cu/.cuh/.h/.hpp/
.inc/.mm at :23-24, re-read this pass (the three trees re-listed: all present) - and the guarantee is a universal
negative: no bare getenv/setenv/_putenv_s of a "DS4_*"/"HY4_*" literal anywhere in any file (the four BAD regexes
at :25-30, re-read this pass, cover the literal forms, the cast-inside-getenv form and both fallback shapes). A
behaviour test needs the engine to RUN: P1 item 8's gpu::fake / models/fake / saguaro-fake does not exist yet -
verified this pass: engines/ holds only qfn, and the tree's only *fake* files are the four Python serve-side
fakes (serve/fake_ik2_stream_engine.py, serve/fake_multi_engine.py, serve/fake_solo_parity_engine.py,
serve/mcp_fake_server.py - git ls-files grep this pass), none of which executes a single line of engines/qfn/
src; and the real engine is barred on this box (no CUDA/HIP build, no engine, no nvidia-smi - the cards serve
other work). No host-compile extraction harness reaches it: the module's own fixture (test_helper_has_no_fallback,
:48-88) host-compiles ONE TU against ONE header (maya/platform/saguaro_env.hpp) and loops the five names
DS4_READ_HELP/DS4_BORROW/HY4_HOT/HY4_SLOT_GB/GLM_SPLIT plus one unset name (DS4_NEVER_SET) - it proves the
helper's behaviour for those names, and proves nothing about the OTHER files' getenv calls; the guarantee is about
every file, not one (the pass-33 review re-ran this module: 8 OK, the fixture compiled+ran not skipped,
REVIEW-RESULT.md:126). Compiling the whole tree is out: .cu files need the CUDA toolchain (a GPU build - barred),
and a build's runtime paths need the engine to run anyway. Not convertible CPU-only; remains until the P1 lints
land.

### Row 53 - tools/test_repeatable_switches.py:783 test_every_switch_read_is_classified (re-read at the cited line this pass)

The audit enumerates every SAGUARO_* read literal in engines/qfn/src (switch_reads() over SRC.rglob,
first-reader-wins, :770-779 re-read) and fails while one is in neither the file's REVIEW list nor its NEUTRAL
baseline (:783-788, re-read this pass - the failure message itself says the classification is a recorded human
decision: "classify each in REVIEW (with what the mode does with it) or NEUTRAL, in this file"). The subject
re-counted against the tree this pass (git ls-files engines/qfn/src): 268 .cpp, 95 .cu, 13 .hpp, 9 .cuh, 2 .inl,
2 .inc, 1 .in, 1 .h and 0 .py - 391 files, matching the review exactly. Two independent blocks: (a) the same
family as row 35 - a universal enumeration over C/C++/CUDA source that only the engine runs; a runtime check
would need P1 item 8's fake engine (absent, re-verified above) AND would still witness only the switches on
executed paths, not the literals the source carries; (b) the classification itself - REVIEW versus NEUTRAL - is a
recorded human decision; no run produces it. Not convertible CPU-only; remains.

### The proposal (proposal-only per VER-5 - not an entry, not signed)

Carried forward verbatim from the pass-21 report via the pass-23/25/27/29/30/31/32 reports, still accurate (this
pass re-verified the proposal sentence is carried verbatim from 5739e6e27a: extracted from both blobs,
whitespace-normalized, exact match - 714 characters; scratch/proposal-check.txt; the pass-33 review verified the
same, REVIEW-RESULT.md:87-88):
"p1-behaviour-tests-a item 2: the three lints-by-design that remain (REPORT rows 3, 35, 53 - the remote-URL scan
over serve/web/*, the bare-env-name scan over every engine source, the switch-classification audit over
engines/qfn/src) are source audits whose subjects no CPU-only run can execute (a browser for row 3's static half;
the C/C++/CUDA engine for rows 35/53, P1 item 8); they defer onto the P1 items 9/11 lint machinery unchanged; rows
34 and 49 were converted in the pass-21 fix (the real start path over every config; the real restore_check tool
over the fake engine), and every other source-text test in the first half is converted, an accepted hybrid, an
asset check, or listed for -b under P1 item 8." With that one sentence signed by Ken and recorded by the manager,
the review's own condition ("signed or converted") is met for the whole set: two converted in the pass-21 fix and
verified sound in the pass-22/24/26/28/30/31/32/33 reviews, three signed.

## N2 (nit, carried waived - no action owed) - carried

The bare TemporaryDirectory() (OS tempdir) pattern stands, waived ("repo-wide waiver", the review's wording,
REVIEW-RESULT.md:103-108). The enumeration re-verified this pass: the six cited sites stand at exactly the cited
lines - serve/test_dashboard.py :36/:453/:976, tools/test_page_check.py:227, tools/card_tests/test_page_load.py
:460, tools/qwen4/test_restore_check.py:462 (grep this pass, no others in those files) - and the pattern is
repo-wide, as the waiver says. This job's added fixtures that choose a worktree-local dir use it
(tools/test_engine_env_names.py:79's dir=scratch re-read in the pass-32 review). Not changed: converting the six
would make them inconsistent with the rest of the repo rather than more correct, would reverse an explicit "no
action owed" waiver, and would force re-runs of three of the eleven named modules (test_dashboard 103,
test_page_check 13, test_page_load 35) for no review-requested benefit - not among "the nits that are cheap" in
the sense the brief means. No action.

## N3 (nit, carried waived - no action owed) - carried

tools/test_update_cli.py's started-server test borrows build/MAYA-BUILD.json as a stale-stamp fixture (saved and
restored in a finally block; the mock server runs with SAGUARO_SUPERVISOR and its log under dir=scratch). build/
confirmed absent this pass (test -e build -> BUILD-ABSENT), as after every prior run - the review's own run
cleaned it (REVIEW-RESULT.md:109-111/:133). No action.

## N7 (nit, observation - no action owed) - carried

bench()'s never-removed sys.path.insert(0, str(ROOT)) (saguaro.py:7691, re-read this pass - inside bench(), after
the loading-on-port fail handler, before the serve.server import) stands as the pass-19 review analysed it:
harmless, a product-code side effect the harness inherits, affecting no assertion. The pass-33 review carries it:
"fixing it would edit product code this job's diff deliberately never touches; not this job's"
(REVIEW-RESULT.md:112-113). The product tree has been byte-identical over the whole job range, re-verified this
pass (git diff --stat 03991d8aa7..HEAD over serve/qfn_engine.py, serve/server.py, saguaro.py, tools/maya_bench.py,
serve/web/, include/, engines/, src/, configs/, docs/, tools/saguaro/, tools/qwen4/restore_check.py -> empty,
scratch/pathspec-diff.txt; serve/qfn_engine.py untouched and its header re-read at :3 in the pass-33 review -
"This file is the source: edit it directly" - and tools/saguaro/ holds no extract_qfn_engine.py there, so no
generator run is due). No action.

## N8 (nit, observation - no action owed) - carried

Row 34's dropped launcher-text assertion (the old pin's assertNotIn(SWITCH, saguaro.py's text)): the review
re-verified it sound this pass (the real start path - maya.read_json + the two renames at saguaro.py:6855-6856 +
SV.child_env at serve/server.py:12726 - runs over every repo config with negative controls; "the residual (an old
spelling in source text no code path reads) is the rename lint machinery's home", REVIEW-RESULT.md:114-117) - both
anchors re-read this pass (saguaro.py:6855-6856 = migrate_env_names then migrate_engine_env_names; serve/server.py
:12726 = env = child_env(cfg)); unchanged since (product tree byte-identical over the whole range, re-verified
this pass with the pathspec diff). No action owed; nothing to change.

## What this pass did

- Read the pass-33 review (REVIEW-RESULT.md at HEAD f7ba85726b), the plan (PLAN-p1-behaviour-tests-a.md), the
  REPORT (the three deferral statements re-read this pass at :21 "lint by design; remains (a lint, not
  convertible)", :60 "lint by design (the bare-name scan); remains until the P1 lints land", :78 "lint by design
  (the switch audit); remains"), the prior FIX-REPORT (pass-32, at d589d003c5), and the git log (79 commits over
  03991d8aa7..HEAD at this report's HEAD - the review's 77 counted at d589d003c5 plus the review's own commit and
  the N9 fix commit; scratch/commit-count.txt; the product tree byte-identical per the pathspec diff above,
  scratch/pathspec-diff.txt).
- Fixed N9 (the review's one new actionable nit): corrected the pass-12 hash in the chain, bd0f0b47d ->
  bd0f28b47d, verified against the tree (the correct hash is a commit whose subject is the pass-12 fix report; the
  typo'd one does not resolve; the typo's origin at fc37c60cbd and the correct spelling at 89738500c2 confirmed by
  blob extraction) and committed as ce142b407d before this rewrite; the corrected hash is carried in this
  report's chain.
- Re-verified the F1''''' finding's ground facts against the tree this pass, not from the reports' memory: the
  three lint tests stand at the cited lines (serve/test_dashboard.py:922 - scan body and extension list re-read;
  tools/test_engine_env_names.py:23-30 TREES/EXT/BAD re-read, the three scan trees re-listed;
  tools/test_repeatable_switches.py:770-788 switch_reads() + the test + the failure message re-read); playwright
  absent from the sanctioned venv (the import run above - executed, not assumed); the CLI-chromium docstring
  (tools/card_tests/page_load.py:16-18) and the RealStaticPage skip (tools/card_tests/test_page_load.py:573-575)
  re-read; engines/ holds only qfn and the four *fake* files are the Python serve-side ones (git ls-files grep
  this pass); engines/qfn/src re-counted (268/95/13/9/2/2/1/1 = 391 files, no .py - matches); serve/web re-counted
  (16 .js / 8 .css / 7 .svg / 1 .html / 1 .webmanifest scanned = 33, plus 2 .txt and 2 .woff2 outside the
  extensions - matches); the record state re-checked (git ls-files: zero PLAN-UPDATE/RCA/QUESTIONS/spec.lock,
  rc=1; ref/ listed, no QUESTIONS-for-ken*.md; DECISIONS latest D-039, unrelated; grep "behaviour" over it rc=1);
  VER-5/VER-6 re-read at ref/SPEC-saguaro.md:288-296; PLAN-migration items 7/8/9/11 re-read at
  :132/:133/:134/:138; row 47's deletion note re-read at tools/test_maya_bench_compare.py:71-75 (the note stands
  where cited, naming the covering test).
- Verified the proposal sentence is carried verbatim from 5739e6e27a (extraction + whitespace-normalized compare
  this pass: 714 characters, exact match - scratch/proposal-check.txt) and verified every commit hash this report
  cites exists (git cat-file this pass: 34 hashes incl. 03991d8aa7, d589d003c5, 6ea86417b6, f7ba85726b,
  fc37c60cbd, ce142b407d, 5739e6e27a, bd0f28b47d and the full chain above - scratch/hash-check.txt, zero missing).
- Re-verified the nit anchors this pass: the six bare TemporaryDirectory() sites at exactly the cited lines (N2),
  build/ absent (N3), bench()'s sys.path.insert at saguaro.py:7691 (N7), the row-34 start-path anchors at
  saguaro.py:6855-6856 and serve/server.py:12726 (N8).
- No code changed: the one FIX-FIRST finding is a manager act the review itself rules the coder cannot perform
  without fabrication (which the review confirms is correctly refused), every conversion path is closed on this
  box (above), and the four carried nits are all "no action owed" / waived. The only files written are FIX-REPORT
  .md (twice: the N9 fix at ce142b407d, then this rewrite) and gitignored scratch/ files.

## Test runs

No test module was run this pass: both commits changed docs only (FIX-REPORT.md - the N9 hash fix and this
report), the product and test tree is identical to the one the pass-33 review re-ran all eleven named modules
against at d589d003c5 - one at a time, CPU only, counts matching REPORT section 3 exactly (serve.test_read_heartbeat
17, serve.test_dashboard 103, serve.test_read_rate 35, tools.test_engine_env_names 8, tools.test_setup_clangcl 29,
tools.test_tuning_doc 3, tools.test_bench 81, tools.test_direct_read 6, tools.test_page_check 13,
tools.card_tests.test_page_load 35 with the environment-dependent RealStaticPage skip, tools.test_update_cli 53,
all OK - REVIEW-RESULT.md:119-133) - and the only commits since that run are the review's own REVIEW-RESULT.md and
this pass's two docs commits; none of the eleven is touched by this pass, so no re-run is owed (the
pass-23/25/27/29/30/31/32 precedent). What this pass executed (all CPU, in-worktree): the sanctioned venv python's
playwright import (the expected ModuleNotFoundError - the row 3 environment fact) and the read-only
proposal-extraction python above, plus git/grep/ls/sed verifications. No GPU, no CUDA/HIP build, no engine, no
nvidia-smi.

## GPU tests owed to the manager

None from this job or pass: nothing was added, built or run with CUDA/HIP; no engine; no nvidia-smi. The
engine-side pins listed "remains for -b" in REPORT section 1 (rows 1, 2, 6-17, 23-26, 33, 39-41, 48, 51-52, 54)
need P1 item 8's gpu::fake / models/fake / saguaro-fake or a card; they are listed there for -b and untouched. The
three remaining lints (rows 3, 35, 53) need the P1 items 9/11 lint machinery (rows 35/53 additionally P1 item 8's
fake engine; row 3 additionally a box with a working playwright browser) - see the F1''''' entry. The bench
harness (tools/test_bench.py) is unchanged and CPU-only by construction (its _no_subprocess net bars
subprocess.run/Popen/os.system and the card-class cache is seeded - tools/test_bench.py:31-45/:92-110, re-read in
the pass-33 review, REVIEW-RESULT.md:140-144); if it is ever green-lit on a card-serving box, every card-touching
path must be proven mocked or barred before it runs.

Rules checked: none touched (docs only; no @rule tags or spec.lock in the tree - P0 item 1 not landed,
VER-1/VER-3 not engaged; VER-3 checked for weakening anyway - none, no test changed this pass; VER-5/VER-6 plan
conformance is this report's F1''''' entry - the three remaining lints need Ken's signed record, which the coder
cannot write, and the proposal above is offered for that purpose only, proposal-only per VER-5). No GPU, no
CUDA/HIP build, no engine, no nvidia-smi; no sub-agents; no questions asked; relative paths only; nothing outside
the worktree read, listed or written (the sanctioned venv python's import and extraction runs excepted, as in
every prior pass); no cd, no git stash, no git add -A; scratch files only under scratch/
(scratch/proposal-5739.txt, scratch/proposal-check.txt, scratch/hash-check.txt, scratch/pathspec-diff.txt,
scratch/commit-count.txt - gitignored); serve/qfn_engine.py untouched; named-path commits; no attribution
lines.