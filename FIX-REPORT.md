# FIX-REPORT - p1-behaviour-tests-a (pass 19, over the REVIEW-RESULT.md at HEAD - 4701a04a11, the
# pass-17 review; the tree under review was f6b550a456, the pass-18 fix report)

The review carries exactly one finding requiring action, F1' (major, the FIX-FIRST driver, NARROWED): the
five lints-by-design (REPORT rows 3, 34, 35, 49, 53) deferred without the required Ken-signed PLAN-UPDATE.
The review's own verdict states that rows 45-47 are FIXED and verified sound, that "no code defect stands
between this job and MERGE once the lints' deferral is signed or converted", and that the single thing owed
is "one manager act: a Ken-signed PLAN-UPDATE (or DECISIONS.md entry) accepting the five lints-by-design's
deferral onto the P1 items 9/11 lint machinery". This pass re-verified every ground fact of that position
from the tree (below), found no coder-actionable change to make, made none (the product tree stays
byte-identical to the one the pass-17 review re-ran all 11 named modules against), and maps the finding to
why not. N2/N3 are carried by the review as "waived - no action owed" and N7 as an observation with "no
action owed"; none is among "the nits that are cheap", so none was changed. Previous FIX-REPORTs are in
git history at f6b550a456 (pass 18), b51c5d376c (pass 17), d4a11be3a9 (pass 16), 1f7afca752 (pass 14),
26ded2b9ae (pass 13), bd0f28b47d (pass 12), 6dec536421 (pass 11), 640bc762cb (pass 10), 74542c4866 (pass
9), a27fe00361 (pass 8), 4b5a2f1765 (pass 7), df01018dca (pass 6), ccdc34d6e9 (pass 4), 42ce6e6973 (pass
3), a83f195477 (pass 2) and f350a8ba9a (pass 1) - this file replaces the pass-18 content, which lives at
f6b550a456.

## F1' (major, the FIX-FIRST driver) - the five lints-by-design deferred without the required PLAN-UPDATE

### NOT FIXED by this pass: the fix is a manager act (Ken's signature) the coder cannot perform, and the
### review itself rules out both coder-side substitutes

The review narrows F1' to exactly one resolution and names it: "What would make this MERGE (one manager
act): a Ken-signed PLAN-UPDATE (or DECISIONS.md entry) accepting the five lints-by-design's deferral onto
the P1 items 9/11 lint machinery". It then rules out the two things a coder could write instead: "neither a
fabricated entry nor an unsigned proposal is the fix" and "the coder's pass-18 FIX-REPORT correctly declines
to write one and offers a verbatim proposal sentence for Ken's signature, explicitly proposal-only per
VER-5". VER-5 at ref/SPEC-saguaro.md:292 - "The manager records, Ken alone signs; agents and the designer
may propose" - and DECISIONS.md's own header ("not entries until signed") say the same. So:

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
  which no prior pass has attempted (the review's six passes verified that refusal accurate).
- No PLAN-UPDATE.md, DECISIONS.md entry or RCA was written, per the review's explicit ruling above.
  Re-verified from the tree this pass: git ls-files carries zero matches for PLAN-UPDATE or RCA;
  ref/DECISIONS.md's latest entry is D-039 (the unrelated round-4 sign-off, re-read); no
  QUESTIONS-for-ken*.md exists in ref/ (listed). An unsigned proposal would not change the verdict -
  only a Ken-signed record does - and writing one would contradict the position the review has verified
  accurate across passes 15-18.
- The deferral itself remains as recorded in REPORT section 1 (the five rows above) and section 2: the
  lint machinery is P1 items 9 ("The layering lint, warn-only", ref/PLAN-migration.md:134) and 11 ("The
  no-include-source lint with its expiring test allowlist", ref/PLAN-migration.md:138), both re-read;
  item 7 at :132 is this job. The signed record the manager owes is exactly one sentence: accept the five
  lints' deferral onto the P1 items 9/11 machinery. With that recorded the review states this job is
  MERGE.

What the manager could sign, verbatim, if it chooses (proposal only - not an entry, not signed, per
VER-5): "p1-behaviour-tests-a item 2: the five lints-by-design (REPORT rows 3, 34, 35, 49, 53 - a
remote-URL scan over serve/web/*, a configs+launcher scan, a bare-env-name scan over every engine
source, a rename-residue scan of restore_check.py's own source, a switch-classification audit over
engines/qfn) are repo-wide source audits whose subject is source text; they defer onto the P1 items 9/11
lint machinery (ref/PLAN-migration.md:134/:138) unchanged; every other source-text test in the first
half is converted, an accepted hybrid, an asset check, or listed for -b under P1 item 8."

## N2 (nit, carried waived - no action owed)

Untouched, per the review's own waiver ("Standard repo-wide practice; the pass-15 review waived it") and
the prior passes' pricing of the change (re-running 128 tests for a consistency note - the opposite of
cheap, so it is not among "the nits that are cheap"). The three bare TemporaryDirectory() uses stand
(serve/test_read_rate.py, serve/test_dashboard.py's Node harness, tools/test_update_cli.py's server test),
as do the pass-17 harnesses' own temp dirs in tools/test_bench.py, which the review waives with N2 too.

## N3 (nit, carried waived - no action owed)

Untouched, per the review's waiver: tools/test_update_cli.py's started-server test borrows
build/MAYA-BUILD.json as a stale-stamp fixture, saved and restored in a finally block, and the review
re-verified build/ is absent after its own run. This pass confirms build/ is still absent (ls build ->
no such directory). No action.

## N7 (nit, observation - no action owed)

Untouched, per the review's own "no action owed": the real bench() does sys.path.insert(0, str(ROOT))
(saguaro.py:7691) and never removes it, leaving dead temp-directory paths in the test process's sys.path
after the two harness runs. The review's analysis stands and was accepted as written: harmless (Python
skips nonexistent paths, the temp dirs go with the tests), a product-code side effect the harness
inherits rather than something this job introduced, affecting no assertion. Fixing it would mean editing
saguaro.py's bench() - product code this job's diff deliberately never touches, for a non-defect.

## What this pass did

Read-only verification of the review's ground facts at 4701a04a11 (all inside the worktree, relative
paths only), then this report:

- Tree state: git status clean at start; HEAD 4701a04a11 (the review's own commit); fdf844b992 (the
  pass-16 review) confirmed an ancestor (git merge-base --is-ancestor); git diff fdf844b992..HEAD touches
  only FIX-REPORT.md and REVIEW-RESULT.md - docs only, the product tree byte-identical to the one the
  pass-17 review re-ran all 11 named modules against, so no test run is owed beyond the review's own
  (17/103/35/8/29/3/81/6/13/35/53 OK, one at a time, CPU only).
- The five lints stand at the cited locations and are the source scans the review describes (all five
  re-read this pass at the cited lines; REPORT section 1's rows 3/34/35/49/53 at lines 21/59/60/74/78
  re-read with the matching dispositions).
- No PLAN-UPDATE or RCA anywhere in the tree (git ls-files, zero matches); ref/DECISIONS.md re-read
  (latest D-039, the unrelated round-4 sign-off; no entry for this job); ref/ listed (no
  QUESTIONS-for-ken*.md); VER-5 at ref/SPEC-saguaro.md:292 and PLAN-migration items 7/9/11 at :132/:134/
  :138 re-read.
- build/ absent (N3); scratch/ gitignored (.gitignore:22).

## Test runs

None owed: this pass changes docs only (this file), and the product tree is byte-identical to the one the
pass-17 review re-ran - all 11 named modules, one at a time, CPU only, with the venv python:
serve.test_read_heartbeat 17 OK, serve.test_dashboard 103 OK, serve.test_read_rate 35 OK,
tools.test_engine_env_names 8 OK, tools.test_setup_clangcl 29 OK, tools.test_tuning_doc 3 OK,
tools.test_bench 81 OK, tools.test_direct_read 6 OK, tools.test_page_check 13 OK,
tools.card_tests.test_page_load 35 OK, tools.test_update_cli 53 OK (REVIEW-RESULT.md's verification
section; build/ gone after test_update_cli; tree clean after). tools.test_maya_bench_compare remains not
run - not among the eleven named modules; its pass-17 edit (a pure deletion) stands verified.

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