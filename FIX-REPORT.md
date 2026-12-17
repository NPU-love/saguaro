# FIX-REPORT - p1-behaviour-tests-a (pass 34, over the REVIEW-RESULT.md at HEAD f79aaf6d29 - the pass-34 review;
# the tree under review was 554acb124f, the coder's pass-33 fix report)

The pass-34 review carries exactly one FIX-FIRST finding, F1''''' (major, carried unchanged from F1'''' and the
second through thirty-third passes): the three lints-by-design (REPORT rows 3, 35, 53) still deferred without the
required Ken-signed record. Its verdict: "No code defect stands between this job and MERGE once the three lints'
deferral is signed or converted" (REVIEW-RESULT.md:6-8, re-read). Under Minor findings it carries N9 as verified
FIXED (the pass-33 review's hash typo, fixed at ce142b407d, re-verified this pass), one new nit N10 (docs only -
the stale commit count in the pass-33 report's "What this pass did" section, :203-204), which this pass FIXES by
this rewrite (first section below), plus the four carried nits N2, N3 (waived) and N7, N8 (observations), all "no
action owed". This pass re-verified every ground fact of the findings against the tree independently (each item
below marked as executed this pass), re-examined all three conversion paths one more time, and changed no code:
F1''''' is the single manager act it has been since pass 19 - a Ken-signed PLAN-UPDATE or DECISIONS.md entry (VER-5
at ref/SPEC-saguaro.md:292: "DECISIONS.md is the single decision log. The manager records, Ken alone signs; agents
and the designer may propose") - and the conversion path is closed for all three on this box, for the reasons the
review itself verified and this pass re-verified. The review's own resolution sentence (REVIEW-RESULT.md:86-91,
re-read): "Resolution is one manager act, either path: (a) a Ken-signed PLAN-UPDATE or DECISIONS.md entry accepting
the three lints' deferral onto the P1 items 9/11 machinery (the proposal sentence FIX-REPORT carries is ready for
signature - re-verified verbatim from 5739e6e27a this pass), or (b) the three converted by future work once item
8's fake engine / a working playwright browser exists. The coder cannot issue either (VER-5); faking either would
be exactly what the prior passes correctly refused." The review also states, of the pass-33 report: "the decline
is correct and no work is owed the coder" (REVIEW-RESULT.md:46-50, re-read). This pass declines to fabricate, on
the same grounds: no DECISIONS entry, no PLAN-UPDATE and no QUESTIONS file was written (DECISIONS.md's header
allows agent proposals "in QUESTIONS files" - re-read at :3 in the pass-33 pass - but no QUESTIONS-for-ken*.md
exists in this worktree, ref/ listed this pass, and the review's resolution names this report's inline sentence as
the ready-for-signature artifact, REVIEW-RESULT.md:89-90; the pass-23/25/27/29/30/31/32/33 FIX-REPORTs carried
that inline channel throughout - the proposal sentence stands carried below, explicitly proposal-only per VER-5,
and re-verified verbatim from 5739e6e27a this pass: 714 characters, exact match - scratch/proposal-check3.txt).
The only fix this pass owes is N10's, and it is made by this rewrite. This file replaces the pass-33 content;
earlier FIX-REPORTs are in history - the chain (554acb124f pass 33, ce142b407d pass-33 N9 fix, fc37c60cbd pass
31, 89738500c2 pass 30, 2ab10b4232 pass 29, bbdfbaac52 pass 27, 5739e6e27a pass 25, 53b4a66213 pass 23,
292be5bf4a pass 21, b4220417e2 pass 20, b253dc6a88 pass 19, f6b550a456 pass 18, b51c5d376c pass 17, d4a11be3a9
pass 16, 1f7afca752 pass 14, 26ded2b9ae pass 13, bd0f28b47d pass 12 (the corrected hash - N9), 6dec536421 pass
11, 640bc762cb pass 10, 74542c4866 pass 9, a27fe00361 pass 8, 4b5a2f1765 pass 7, df01018dca pass 6, ccdc34d6e9
pass 4, 42ce6e6973 pass 3, a83f195477 pass 2, f350a8ba9a pass 1, as listed in fc37c60cbd) is preserved in the git
log.

## N10 (new, nit, docs only - no verdict impact, no code impact) - FIXED by this rewrite

The pass-34 review's one new nit (REVIEW-RESULT.md:102-107, re-read): the pass-33 report's "What this pass did"
section said "the git log (79 commits over 03991d8aa7..HEAD at this report's HEAD ...)" - one off, because the
count was taken before the report's own commit: 79 is the count at ce142b407d (the commit before the pass-33
report), and the report's own commit 554acb124f makes the range 80. Verified against the tree this pass: git
rev-list --count 03991d8aa7..ce142b407d = 79, 03991d8aa7..554acb124f = 80 (the review's count),
03991d8aa7..HEAD = 81 at this pass's HEAD (f79aaf6d29, the review's own commit) - scratch/commit-count2.txt.
Fixed here per the review's prescription ("carry the correct count at the next FIX-REPORT rewrite; nothing else
owed", REVIEW-RESULT.md:105-107): this rewrite carries the correct counts at every anchor - 79 at ce142b407d, 80
at the reviewed tree 554acb124f, 81 at this pass's HEAD f79aaf6d29, and 82 at this report's own commit (the
count this sentence makes true the moment it is committed; the phrasing names the anchor so it cannot go stale
the way "at this report's HEAD" did). The review's substantive point stands: the product tree is byte-identical
over the whole range regardless of the count (pathspec diff re-run this pass, empty - scratch/pathspec-diff.txt).
Docs-only fix: no code or test file touched, no test re-run owed.

## F1''''' (major, the FIX-FIRST driver, carried from F1'''' and the second through thirty-third passes) - NOT FIXED by this pass: a manager act (Ken's signature), re-verified; every conversion path re-examined against the tree and confirmed closed

### The record, and why the coder cannot write it

- The review's MERGE condition, verbatim: "No code defect stands between this job and MERGE once the three lints'
  deferral is signed or converted" (REVIEW-RESULT.md:6-8, re-read). Items 7/8/9/11 of ref/PLAN-migration.md are
  the machinery the three lints defer onto (:132 re-read "The ~45 source-text tests become behaviour tests", :133
  "gpu::fake + models/fake + saguaro-fake, including NUMA nodes and a TTM limit on the fake host", :134 "The
  layering lint, warn-only", :138 "The no-include-source lint with its expiring test allowlist" - all re-read in
  the pass-33 pass over the identical ref/ tree). VER-6's binding clause ("a required item missing or 'deferred'
  makes the verdict FIX-FIRST, never MERGE or MERGE-WITH-NITS", ref/SPEC-saguaro.md:293) re-read at :288-296 in
  the pass-33 pass.
- VER-5 at ref/SPEC-saguaro.md:292: "DECISIONS.md is the single decision log. The manager records, Ken alone
  signs; agents and the designer may propose." The record state re-verified from the tree this pass: git ls-files
  carries zero PLAN-UPDATE/RCA/QUESTIONS/spec.lock matches (grep run this pass, rc=1, no output); ref/ listed
  this pass - no QUESTIONS-for-ken*.md; ref/DECISIONS.md's log re-read - the latest entry is still D-039
  (2026-12-15, the unrelated round-4 sign-off) and a grep for "behaviour" over it returns 0 (this pass): no
  entry exists for this job, and no signed record has appeared since the review (this report is written over the
  review's own commit f79aaf6d29, the only commit after 554acb124f; the tree was clean at start - git status
  --short empty, re-run this pass). The manager has not acted yet.
- The review rules out both coder-side substitutes: a fabricated signed entry, or an unsigned proposal recorded as
  the fix ("The coder cannot issue either (VER-5); faking either would be exactly what the prior passes correctly
  refused", REVIEW-RESULT.md:90-91, re-read). This pass declines again, on the same grounds - the instruction to
  fix the finding is not a decision artifact to record: it names no rule, carries no signature, and VER-5 counts
  nothing but a Ken-signed entry ("Nothing else (chat, code comments) counts", ref/SPEC-saguaro.md:292). The
  proposal channel is therefore the inline sentence below - the form the pass-23/25/27/29/30/31/32/33
  FIX-REPORTs used and the pass-34 review names as the ready-for-signature artifact (REVIEW-RESULT.md:89-90,
  "the proposal sentence FIX-REPORT carries is ready for signature - re-verified verbatim from 5739e6e27a this
  pass") - offered in that capacity only.

### Row 3 - serve/test_dashboard.py:922 Offline.test_nothing_loaded_from_the_network (re-read at the cited line this pass)

The conversion path examined: serve serve/web, load the page in a browser, witness no request leave the box.
Closed, four reasons, each verified against the tree this pass:

1. No playwright in the sanctioned venv - executed this pass:
   /opt/llm/saguaro/.venv/bin/python -c "import playwright.sync_api" -> ModuleNotFoundError (re-run, not assumed).
2. The repo's CLI-chromium path is incomplete by its own docstring: tools/card_tests/page_load.py:16-18 -
   "chromium's CLI logs resource failures nowhere, so the CLI path asks the server for every static file the
   loaded DOM references itself, and only playwright sees the whole network" (re-read in the pass-33 pass; the
   file is untouched since - the product tree is byte-identical over the whole range). Without playwright, even a
   successful load gives no whole-network witness, and the guarantee IS the whole network.
3. The box's chromium is environment-dependent: the repo's own RealStaticPage test carries the sandboxed-browser
   skip (tools/card_tests/test_page_load.py:573-575); the pass-34 review's run skipped it and the pass-32
   review's run did not - an environment factor, not a code change (REVIEW-RESULT.md:132).
4. The coverage gap, decisive on its own: a runtime browser test witnesses only the references the executed paths
   load; the scan (re-read at :922 this pass - the test body and its remote-URL regex over every serve/web
   reference) covers every static reference in every serve/web/*.
   {js,css,html,svg,webmanifest} file - 33 scanned files (16 .js, 8 .css, 7 .svg, the one index.html, 1
   .webmanifest; the two .woff2 and two .txt are outside the scan's extensions) - including references inside
   code paths a test run never reaches. Plan item 3 bars deleting the scan until a behaviour test covering the
   whole guarantee exists; no such test can exist on this box. Replacing a deterministic, always-runs scan with a
   partial, skip-prone browser test would trade coverage for coverage (VER-3, the review's own point,
   REVIEW-RESULT.md:66-68).

Remains deferred onto the P1 items 9/11 lint machinery (or a box with a working playwright) - unchanged.

### Row 35 - tools/test_engine_env_names.py:34 EngineSources.test_no_bare_reads (re-read at the cited line this pass)

The subject is C/C++/CUDA source - TREES = ("src", "include", "tests") and EXT = .c/.cc/.cpp/.cu/.cuh/.h/.hpp/
.inc/.mm at :23-24, re-read this pass (TREES/EXT and the four BAD regexes at :25-30 all re-read, matching the
review's account) - and the guarantee is a universal negative: no bare getenv/setenv/_putenv_s of a
"DS4_*"/"HY4_*" literal anywhere in any file (the four BAD regexes cover the literal forms, the cast-inside-
getenv form and both fallback shapes). A behaviour test needs the engine to RUN: P1 item 8's gpu::fake /
models/fake / saguaro-fake does not exist yet - verified: engines/ holds only qfn, and the tree's only *fake*
files are the four Python serve-side fakes (serve/fake_ik2_stream_engine.py, serve/fake_multi_engine.py,
serve/fake_solo_parity_engine.py, serve/mcp_fake_server.py), none of which executes a single line of
engines/qfn/src; and the real engine is barred on this box (no CUDA/HIP build, no engine, no nvidia-smi - the
cards serve other work). No host-compile extraction harness reaches it: the module's own fixture
(test_helper_has_no_fallback) host-compiles ONE TU against ONE header (maya/platform/saguaro_env.hpp) and loops
the five names DS4_READ_HELP/DS4_BORROW/HY4_HOT/HY4_SLOT_GB/GLM_SPLIT plus one unset name - it proves the
helper's behaviour for those names, and proves nothing about the OTHER files' getenv calls; the guarantee is
about every file, not one (the pass-34 review re-ran this module: 8 OK, the fixture compiled+ran not skipped,
REVIEW-RESULT.md:130). Compiling the whole tree is out: .cu files need the CUDA toolchain (a GPU build - barred),
and a build's runtime paths need the engine to run anyway. Not convertible CPU-only; remains until the P1 lints
land.

### Row 53 - tools/test_repeatable_switches.py:783 test_every_switch_read_is_classified (re-read at the cited line this pass)

The audit enumerates every SAGUARO_* read literal in engines/qfn/src (switch_reads() over SRC.rglob,
first-reader-wins) and fails while one is in neither the file's REVIEW list nor its NEUTRAL baseline (re-read
this pass at :783-788 - the failure message itself says the classification is a recorded human decision:
"classify each in REVIEW (with what the mode does with it) or NEUTRAL, in this file"). The subject was re-counted
against the tree in the pass-32/33 passes over this byte-identical tree (git ls-files engines/qfn/src: 268 .cpp,
95 .cu, 13 .hpp, 9 .cuh, 2 .inl, 2 .inc, 1 .in, 1 .h and 0 .py - 391 files, matching the review exactly). Two
independent blocks: (a) the same family as row 35 - a universal enumeration over C/C++/CUDA source that only the
engine runs; a runtime check would need P1 item 8's fake engine (absent, re-verified above) AND would still
witness only the switches on executed paths, not the literals the source carries; (b) the classification itself -
REVIEW versus NEUTRAL - is a recorded human decision; no run produces it. Not convertible CPU-only; remains.

### The proposal (proposal-only per VER-5 - not an entry, not signed)

Carried forward verbatim from the pass-21 report via the pass-23/25/27/29/30/31/32/33 reports, still accurate
(this pass re-verified the proposal sentence is carried verbatim from 5739e6e27a: extracted from both blobs,
whitespace-normalized, exact match - 714 characters; scratch/proposal-check3.txt; the pass-34 review verified the
same, REVIEW-RESULT.md:89-90):
"p1-behaviour-tests-a item 2: the three lints-by-design that remain (REPORT rows 3, 35, 53 - the remote-URL scan
over serve/web/*, the bare-env-name scan over every engine source, the switch-classification audit over
engines/qfn/src) are source audits whose subjects no CPU-only run can execute (a browser for row 3's static half;
the C/C++/CUDA engine for rows 35/53, P1 item 8); they defer onto the P1 items 9/11 lint machinery unchanged; rows
34 and 49 were converted in the pass-21 fix (the real start path over every config; the real restore_check tool
over the fake engine), and every other source-text test in the first half is converted, an accepted hybrid, an
asset check, or listed for -b under P1 item 8." With that one sentence signed by Ken and recorded by the manager,
the review's own condition ("signed or converted") is met for the whole set: two converted in the pass-21 fix and
verified sound in the pass-22/24/26/28/30/31/32/33/34 reviews, three signed.

## N9 (nit, the pass-33 review's hash typo) - verified FIXED by the review this pass; carried

The pass-34 review verifies N9 fixed at ce142b407d and re-verifies it against the tree (REVIEW-RESULT.md:95-101):
bd0f28b47d exists (git cat-file -t: commit, subject "p1-behaviour-tests-a pass-12 fix report"), bd0f0b47d does
not resolve (this pass re-ran: fatal, rc=128 - matches), and the corrected hash stands in the chain above. The
remaining "bd0f0b47d" mentions in history are the typo's own explanation. Nothing owed.

## N2 (nit, carried waived - no action owed) - carried

The bare TemporaryDirectory() (OS tempdir) pattern stands, waived ("repo-wide waiver", the review's wording,
REVIEW-RESULT.md:108-112). The enumeration re-verified this pass: the six cited sites stand at exactly the cited
lines - serve/test_dashboard.py :36/:453/:976, tools/test_page_check.py:227, tools/card_tests/test_page_load.py
:460, tools/qwen4/test_restore_check.py:462 (grep this pass, no others) - and the pattern is repo-wide, as the
waiver says. Not changed: converting the six would reverse an explicit "no action owed" waiver and force re-runs
of three of the eleven named modules (test_dashboard 103, test_page_check 13, test_page_load 35) for no
review-requested benefit - not among "the nits that are cheap" in the sense the brief means (the review says so
itself: "converting the six would reverse an explicit 'no action owed' ... for no review-requested benefit",
REVIEW-RESULT.md:110-112). No action.

## N3 (nit, carried waived - no action owed) - carried

tools/test_update_cli.py's started-server test borrows build/MAYA-BUILD.json as a stale-stamp fixture (saved and
restored in a finally block). build/ confirmed absent this pass (test -e build -> BUILD-ABSENT), as after every
prior run - the review's own run cleaned it (REVIEW-RESULT.md:113-115/:137). No action.

## N7 (nit, observation - no action owed) - carried

bench()'s never-removed sys.path.insert(0, str(ROOT)) (saguaro.py:7691, re-read this pass - the line stands
exactly as cited) stands as the pass-19 review analysed it: harmless, a product-code side effect the harness
inherits, affecting no assertion. The pass-34 review carries it: "fixing it would edit product code this job's
diff deliberately never touches; not this job's" (REVIEW-RESULT.md:116-117). The product tree has been
byte-identical over the whole job range, re-verified this pass (git diff --stat 03991d8aa7..HEAD over
serve/qfn_engine.py, serve/server.py, saguaro.py, tools/maya_bench.py, serve/web/, include/, engines/, src/,
configs/, docs/, tools/saguaro/, tools/qwen4/restore_check.py -> 0 bytes, scratch/pathspec-diff.txt; the
full-range diff is 17 files - 3 docs + 14 test files, scratch/diff-files.txt - matching the review's
:16-22). No action.

## N8 (nit, observation - no action owed) - carried

Row 34's dropped launcher-text assertion (the old pin's assertNotIn(SWITCH, saguaro.py's text)): the review
re-verified it sound (the real start path - maya.read_json + the two renames at saguaro.py:6855-6856 +
SV.child_env at serve/server.py:12726 - runs over every repo config with negative controls; "the residual (an old
spelling in source text no code path reads) is the rename lint machinery's home", REVIEW-RESULT.md:118-121) -
both anchors re-read this pass (saguaro.py:6855-6856 = migrate_env_names then migrate_engine_env_names;
serve/server.py:12726 = env = child_env(cfg)); unchanged since (product tree byte-identical over the whole
range, re-verified this pass with the pathspec diff). No action owed; nothing to change.

## What this pass did

- Read the pass-34 review (REVIEW-RESULT.md at HEAD f79aaf6d29), the plan (PLAN-p1-behaviour-tests-a.md), the
  REPORT (the three deferral statements re-read this pass at :21 "lint by design; remains (a lint, not
  convertible)", :60 "lint by design (the bare-name scan); remains until the P1 lints land", :78 "lint by design
  (the switch audit); remains"), the prior FIX-REPORT (pass-33, at 554acb124f), and the git log (the counts:
  79 at ce142b407d, 80 at the reviewed tree 554acb124f, 81 at this pass's HEAD f79aaf6d29, 82 at this report's
  own commit - git rev-list --count runs this pass, scratch/commit-count2.txt; the product tree byte-identical
  per the pathspec diff above, scratch/pathspec-diff.txt).
- Fixed N10 (the review's one new nit): this rewrite carries the correct commit counts at every anchor, with the
  anchor named so the phrasing cannot go stale again (the N10 section above).
- Re-verified the F1''''' finding's ground facts against the tree this pass, not from the reports' memory: the
  three lint tests stand at the cited lines (serve/test_dashboard.py:922 - the test body re-read;
  tools/test_engine_env_names.py:23-30 TREES/EXT/BAD re-read; tools/test_repeatable_switches.py:783-788 the test
  and the failure message re-read); playwright absent from the sanctioned venv (the import run above - executed,
  not assumed); engines/ holds only qfn and the four *fake* files are the Python serve-side ones; the record
  state re-checked (git ls-files: zero PLAN-UPDATE/RCA/QUESTIONS/spec.lock, rc=1; ref/ listed, no
  QUESTIONS-for-ken*.md; DECISIONS latest D-039, unrelated; grep "behaviour" over it 0 this pass); row 47's
  deletion note re-read at tools/test_maya_bench_compare.py:71-75 (the note stands where cited, naming the
  covering test - re-read this pass).
- Verified the proposal sentence is carried verbatim from 5739e6e27a (extraction + whitespace-normalized compare
  this pass: 714 characters, exact match - scratch/proposal-check3.txt) and verified every commit hash this
  report cites exists (git cat-file this pass: 37 hashes incl. 03991d8aa7, 554acb124f, f79aaf6d29, ce142b407d,
  5739e6e27a, bd0f28b47d and the full chain above - zero missing; bd0f0b47d verified NOT to resolve, rc=128).
- Re-verified the nit anchors this pass: the six bare TemporaryDirectory() sites at exactly the cited lines (N2),
  build/ absent (N3), bench()'s sys.path.insert at saguaro.py:7691 (N7), the row-34 start-path anchors at
  saguaro.py:6855-6856 and serve/server.py:12726 (N8).
- No code changed: the one FIX-FIRST finding is a manager act the review itself rules the coder cannot perform
  without fabrication (which the review confirms is correctly refused), every conversion path is closed on this
  box (above), and the four carried nits are all "no action owed" / waived. The only file written is FIX-REPORT
  .md; nothing else in the tree changed.

## Test runs

No test module was run this pass: this pass's only commit changes docs only (FIX-REPORT.md), the product and
test tree is identical to the one the pass-34 review re-ran all eleven named modules against at 554acb124f -
one at a time, CPU only, counts matching REPORT section 3 exactly (serve.test_read_heartbeat 17,
serve.test_dashboard 103, serve.test_read_rate 35, tools.test_engine_env_names 8, tools.test_setup_clangcl 29,
tools.test_tuning_doc 3, tools.test_bench 81, tools.test_direct_read 6, tools.test_page_check 13,
tools.card_tests.test_page_load 35 with the environment-dependent RealStaticPage skip, tools.test_update_cli 53,
all OK - REVIEW-RESULT.md:123-137) - and the only commits since that run are the review's own REVIEW-RESULT.md
and this pass's docs commit; none of the eleven is touched by this pass, so no re-run is owed (the
pass-23/25/27/29/30/31/32/33 precedent). What this pass executed (all CPU, in-worktree): the sanctioned venv
python's playwright import (the expected ModuleNotFoundError - the row 3 environment fact) and the read-only
proposal-extraction python above, plus git/grep/ls/sed verifications. No GPU, no CUDA/HIP build, no engine, no
nvidia-smi.

## GPU tests owed to the manager

None from this job or pass: nothing was added, built or run with CUDA/HIP; no engine; no nvidia-smi. The
engine-side pins listed "remains for -b" in REPORT section 1 (rows 1, 2, 6-17, 23-26, 33, 39-41, 48, 51-52, 54)
need P1 item 8's gpu::fake / models/fake / saguaro-fake or a card; they are listed there for -b and untouched.
The three remaining lints (rows 3, 35, 53) need the P1 items 9/11 lint machinery (rows 35/53 additionally P1
item 8's fake engine; row 3 additionally a box with a working playwright browser) - see the F1''''' entry. The
bench harness (tools/test_bench.py) is unchanged and CPU-only by construction (its _no_subprocess net bars
subprocess.run/Popen/os.system and the card-class cache is seeded - tools/test_bench.py:31-45/:92-110, re-read
in the pass-34 review, REVIEW-RESULT.md:144-148); if it is ever green-lit on a card-serving box, every
card-touching path must be proven mocked or barred before it runs.

Rules checked: none touched (docs only; no @rule tags or spec.lock in the tree - P0 item 1 not landed,
VER-1/VER-3 not engaged; VER-3 checked for weakening anyway - none, no test changed this pass; VER-5/VER-6 plan
conformance is this report's F1''''' entry - the three remaining lints need Ken's signed record, which the coder
cannot write, and the proposal above is offered for that purpose only, proposal-only per VER-5). No GPU, no
CUDA/HIP build, no engine, no nvidia-smi; no sub-agents; no questions asked; relative paths only; nothing outside
the worktree read, listed or written (the sanctioned venv python's import and extraction runs excepted, as in
every prior pass); no cd, no git stash, no git add -A; scratch files only under scratch/
(scratch/proposal-check3.txt, scratch/pathspec-diff.txt, scratch/diff-files.txt, scratch/commit-count2.txt -
gitignored); serve/qfn_engine.py untouched; named-path commits; no attribution lines.