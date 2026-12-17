# FIX-REPORT - p1-behaviour-tests-a (pass 20, over the REVIEW-RESULT.md at HEAD - e127cd8e71, the
# pass-18 review; the tree under review was b253dc6a88, the pass-19 fix report)

The review carries exactly one finding requiring action, F1' (major, the FIX-FIRST driver, NARROWED): the
five lints-by-design (REPORT rows 3, 34, 35, 49, 53) deferred without the required Ken-signed PLAN-UPDATE.
The review's own verdict states that rows 45-47 are FIXED and verified sound (re-verified against the code
this pass, not memory), that all 11 named modules were re-run green on this exact product tree
(17/103/35/8/29/3/81/6/13/35/53 OK), that "no code defect stands between this job and MERGE once the
lints' deferral is signed or converted", and that the single thing owed is "one manager act: a Ken-signed
PLAN-UPDATE (or DECISIONS.md entry) accepting the five lints-by-design's deferral onto the P1 items 9/11
lint machinery". This pass re-verified every ground fact of that position from the tree (below), found no
coder-actionable change to make, made none (the product tree stays byte-identical to the one the pass-18
review re-ran all 11 named modules against), and maps each finding to what changed or why not. N2/N3 are
carried by the review as "waived - no action owed" and N7 as an observation with "no action owed"; none is
among "the nits that are cheap", so none was changed - and the one stale fact inside N2's own file list is
corrected in this file's N2 entry (verified against the tree), so the current document no longer repeats
it. Previous FIX-REPORTs are in git history at b253dc6a88 (pass 19), f6b550a456 (pass 18), b51c5d376c
(pass 17), d4a11be3a9 (pass 16), 1f7afca752 (pass 14), 26ded2b9ae (pass 13), bd0f28b47d (pass 12),
6dec536421 (pass 11), 640bc762cb (pass 10), 74542c4866 (pass 9), a27fe00361 (pass 8), 4b5a2f1765 (pass
7), df01018dca (pass 6), ccdc34d6e9 (pass 4), 42ce6e6973 (pass 3), a83f195477 (pass 2) and f350a8ba9a
(pass 1) - this file replaces the pass-19 content, which lives at b253dc6a88.

## F1' (major, the FIX-FIRST driver) - the five lints-by-design deferred without the required PLAN-UPDATE

### NOT FIXED by this pass: the fix is a manager act (Ken's signature) the coder cannot perform, and the
### review itself rules out both coder-side substitutes

The review narrows F1' to exactly one resolution and names it: "What would make this MERGE (one manager
act): a Ken-signed PLAN-UPDATE (or DECISIONS.md entry) accepting the five lints-by-design's deferral onto
the P1 items 9/11 lint machinery". It then rules out the two things a coder could write instead: "neither
a fabricated entry nor an unsigned proposal is the fix" and "the coder's pass-19 FIX-REPORT correctly
declines to write one and offers a verbatim proposal sentence for Ken's signature, explicitly
proposal-only per VER-5". VER-5 at ref/SPEC-saguaro.md:292 - "The manager records, Ken alone signs; agents
and the designer may propose. An entry = rule, decision, reason, date. Nothing else (chat, code comments)
counts." - and DECISIONS.md's own header ("the manager records, Ken alone signs ... not entries until
signed", re-read in full this pass) say the same. So:

- No code change was made, and none is owed: the review's verdict is explicit that "no code defect stands
  between this job and MERGE once the lints' deferral is signed or converted". The five tests were re-read
  this pass and are what the review says they are - repo-wide source scans whose subject IS source text:
  - row 3, serve/test_dashboard.py:922 test_nothing_loaded_from_the_network - a regex scan over every
    serve/web/*.{js,css,html,svg,webmanifest} for remote-load patterns (re-read at the cited line; REPORT
    line 21 "lint by design; remains (a lint, not convertible)");
  - row 34, tools/test_ds4_w4a8_switch.py:455 test_no_config_pins_the_switch_on - a scan of every
    configs/*.json plus the saguaro.py launcher text for the switch name (re-read; REPORT line 59);
  - row 35, tools/test_engine_env_names.py:34 EngineSources.test_no_bare_reads - a line scan of every
    engine source for bare DS4_*/HY4_* env reads (re-read; REPORT line 60 "remains until the P1 lints
    land");
  - row 49, tools/qwen4/test_restore_check.py:404 test_port_pins - an assertNotIn/assertIn
    rename-residue scan of restore_check.py's own source (re-read; REPORT line 74);
  - row 53, tools/test_repeatable_switches.py:783 test_every_switch_read_is_classified - an audit that
    every SAGUARO_* switch engines/qfn/src reads is classified in the file's own REVIEW/NEUTRAL lists
    (re-read; REPORT line 78).
  There is no code path an audit like "no engine source reads a bare env name" can run instead of
  scanning; a coder-side "conversion" would be fake work, which the review itself classifies as such and
  which no prior pass has attempted (this review verified that refusal accurate across passes). Deleting
  them is not an option either: plan item 3 forbids it (a source-text test is deleted only when its
  behaviour test exists, and none exists for these five).
- No PLAN-UPDATE.md, DECISIONS.md entry or RCA was written, per the review's explicit ruling above.
  Re-verified from the tree this pass: git ls-files carries zero matches for PLAN-UPDATE, RCA or
  QUESTIONS; ref/DECISIONS.md's latest entry is D-039 (the unrelated round-4 sign-off, re-read; no entry
  for this job); no QUESTIONS-for-ken*.md exists in ref/ (listed). An unsigned proposal would not change
  the verdict - only a Ken-signed record does - and writing one would contradict the position the review
  has verified accurate across passes.
- The deferral itself remains as recorded in REPORT section 1 (the five rows above) and section 2: the
  lint machinery is P1 items 9 ("The layering lint, warn-only", ref/PLAN-migration.md:134) and 11 ("The
  no-include-source lint with its expiring test allowlist", ref/PLAN-migration.md:138), both re-read;
  item 7 at :132 is this job. The signed record the manager owes is exactly one sentence: accept the five
  lints' deferral onto the P1 items 9/11 machinery. With that recorded the review states this job is
  MERGE.

What the manager could sign, verbatim, if it chooses (proposal only - not an entry, not signed, per
VER-5; carried unchanged from the pass-19 FIX-REPORT so it stands in the current document):
"p1-behaviour-tests-a item 2: the five lints-by-design (REPORT rows 3, 34, 35, 49, 53 - a remote-URL scan
over serve/web/*, a configs+launcher scan, a bare-env-name scan over every engine source, a
rename-residue scan of restore_check.py's own source, a switch-classification audit over engines/qfn) are
repo-wide source audits whose subject is source text; they defer onto the P1 items 9/11 lint machinery
(ref/PLAN-migration.md:134/:138) unchanged; every other source-text test in the first half is converted,
an accepted hybrid, an asset check, or listed for -b under P1 item 8."

## N2 (nit, carried waived - no action owed) - enumeration corrected in this entry

Untouched, per the review's own waiver ("Standard repo-wide practice"). The review's N2 also corrects the
waived observation's own file list: the pass-17 review had named serve/test_read_rate.py and
tools/test_update_cli.py's server test among the bare-temp-dir harnesses, but "those two no longer match"
- the pass-19 FIX-REPORT's N2 entry repeated the stale list, and this entry replaces it with the corrected
enumeration, verified against the tree this pass: the bare TemporaryDirectory() harnesses actually present
are serve/test_dashboard.py (exactly 3 bare uses - lines 36, 453, 976), tools/test_bench.py (the pass-17
harness's tests' throwaway roots, the same bare pattern the rest of the file uses - 29 uses, all bare; the
review names no count), tools/test_page_check.py (exactly 1 - line 227) and tools/card_tests/test_page_load.py
(exactly 1 - line 460); serve/test_read_rate.py carries no tempfile/TemporaryDirectory at all (grep: zero
matches - its converted tests run in-memory fakes + queue.Queue), and tools/test_update_cli.py's
started-server test uses TemporaryDirectory(dir=scratch) (line 1110), inside the repo. The drift was in
the waived observation's own file list, not a product defect; the pattern is unchanged and still waived,
and no action is owed. The change itself would mean re-running the four affected modules (the dashboard,
bench, page-check and page-load suites - 232 tests between them per REPORT section 3) for a consistency
note, so it is not among "the nits that are cheap".

## N3 (nit, carried waived - no action owed)

Untouched, per the review's waiver: tools/test_update_cli.py's started-server test borrows
build/MAYA-BUILD.json as a stale-stamp fixture, saved and restored (the fixture code re-read at
tools/test_update_cli.py:1088-1110: the made_dir/had_stamp/saved capture, build/ created only for the
test). The review re-verified build/ is absent after its own run; this pass confirms build/ is still
absent (ls build -> no such directory). No action.

## N7 (nit, observation - no action owed)

Untouched, per the review's own "no action owed": the real bench() does sys.path.insert(0, str(ROOT))
(saguaro.py:7691 - re-read this pass) and never removes it, leaving dead temp-directory paths in the test
process's sys.path after the two harness runs. The review's analysis stands and was accepted as written:
harmless (Python skips nonexistent paths, the temp dirs go with the tests), a product-code side effect the
harness inherits rather than something this job introduced, affecting no assertion. Fixing it would mean
editing saguaro.py's bench() - product code this job's diff deliberately never touches - for a non-defect
the review owes no action on.

## What this pass did

Read-only verification of the review's ground facts at e127cd8e71 (all inside the worktree, relative
paths only), then this report:

- Tree state: git status clean at start; HEAD e127cd8e71 (the review's own commit); b253dc6a88 (the tree
  under review) confirmed an ancestor (git merge-base --is-ancestor); git diff
  03991d8aa726..HEAD is the same 15 files the review names - 3 docs (FIX-REPORT.md,
  REPORT-p1-behaviour-tests-a.md, REVIEW-RESULT.md) + 12 test files, zero product code; serve/qfn_engine.py
  0-line diff over the range, its header still stating "This file is the source: edit it directly" - no
  generator run due (tools/saguaro/ lists no extract_qfn_engine.py: rename_upstream, check_monitor,
  rename_internal_maya, smoke_profiles, rename_rules, migrate_configs, rename_env, rename_log_prefixes -
  no extractor). The product tree is byte-identical to the one the pass-18 review re-ran all 11 named
  modules against, so no test run is owed beyond the review's own.
- The five lints stand at the cited locations and are the source scans the review describes (all five
  re-read this pass at the cited lines; REPORT section 1's rows 3/34/35/49/53 at lines 21/59/60/74/78
  re-read with the matching dispositions).
- No PLAN-UPDATE or RCA anywhere in the tree (git ls-files pathspec, zero matches); ref/DECISIONS.md
  re-read in full (53 lines; latest D-039, the unrelated round-4 sign-off; no entry for this job; header
  "the manager records, Ken alone signs ... not entries until signed"); ref/ listed (no
  QUESTIONS-for-ken*.md); VER-5 at ref/SPEC-saguaro.md:292 and VER-6 at :293 re-read; ref/PLAN-migration.md
  items 7/9/11 at :132/:134/:138 re-read.
- All 15 commit hashes the review cites re-verified to exist (git rev-parse: 03991d8aa726, b253dc6a88,
  4701a04a11, ea9287a376, e883d34cbc, 9cb37c0c62, 683a643c78, ec7d6b41db, 2707b63df3, fdf844b992,
  b047b3ca68, dc7e23a5ab, 91a016e8e7, 5b7f91aa1e, f350a8ba9a).
- The review's re-run counts (17/103/35/8/29/3/81/6/13/35/53) match REPORT section 3's table exactly.
- N2's corrected enumeration verified against the tree (the counts and line numbers above); N3: build/
  absent; N7: saguaro.py:7691 carries the never-removed sys.path.insert.
- No @rule markers anywhere in serve/ or tools/ (grep: zero matches - P0 item 1 not landed, the plan's
  @rule-tag clause vacuous as the review says); scratch/ gitignored at .gitignore:22.

## Test runs

None owed: this pass changes docs only (this file), and the product tree is byte-identical to the one the
pass-18 review re-ran - all 11 named modules, one at a time, CPU only, with the venv python:
serve.test_read_heartbeat 17 OK, serve.test_dashboard 103 OK, serve.test_read_rate 35 OK,
tools.test_engine_env_names 8 OK (the host-compile fixture ran, not skipped), tools.test_setup_clangcl
29 OK, tools.test_tuning_doc 3 OK, tools.test_bench 81 OK (the bench harness ran green, CPU only - the bar
net means no card probe was possible), tools.test_direct_read 6 OK (the host-compiled DirectGgufReader
ran), tools.test_page_check 13 OK, tools.card_tests.test_page_load 35 OK (fully green, no skip),
tools.test_update_cli 53 OK (build/ gone after; tree clean after) - REVIEW-RESULT.md's verification
section, counts matching REPORT section 3 exactly. tools.test_maya_bench_compare remains not run - not
among the eleven named modules; its pass-17 edit (a pure deletion) stands verified.

## GPU tests owed to the manager

None from this job or pass: nothing was added, built or run with CUDA/HIP; no engine; no nvidia-smi. The
engine-side pins listed "remains for -b" in REPORT section 1 (rows 1, 2, 6-17, 23-26, 33, 39-41, 48,
51-52, 54) need P1 item 8's gpu::fake / models/fake / saguaro-fake or a card; they are listed there for
-b and untouched. The bench harness (tools/test_bench.py) is CPU-only by construction - every
card-touching path mocked, barred or seeded - and if it grows, it must keep every card-touching path
mocked or barred before any run on this box.

Rules checked: none touched (this pass is docs only; no @rule tags or spec.lock in the tree - P0 item 1
not landed, VER-1/VER-3 not engaged; VER-3 checked for weakening anyway - none, no test was touched;
VER-5/VER-6 plan conformance is this report's F1' entry - the five lints' deferral needs Ken's signed
record, which the coder cannot write, and the proposal above is offered for that purpose only).
No GPU, no CUDA/HIP build, no engine, no nvidia-smi; no sub-agents; no questions asked; relative paths
only; nothing outside the worktree read, listed or written; no cd, no git stash, no git add -A; scratch
files only under scratch/ (none needed this pass); serve/qfn_engine.py untouched; named-path commit; no
attribution lines.