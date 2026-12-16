# FIX-REPORT - p1-behaviour-tests-a (pass 11, over the REVIEW-RESULT.md at HEAD - 159f8f1a57, the pass-9 review)

The review (verdict FIX-FIRST, plan item 2 alone) carries exactly one finding, F1' - the same manager
decision the second through ninth passes owed - and states "No new findings", "No code defect stands
between this job and MERGE" and "No coder work is owed; the tree is otherwise complete and clean". Of the
fix it says: "The fix is one manager decision, with two paths ... The coder cannot issue either; faking one
would be exactly what the prior passes refused." This pass re-verified F1''s ground facts from the tree
rather than taking them on trust, found no coder-actionable item among the review's findings, fixed one
self-found nit of the N4/N5 class (N6, REPORT section 3's duplicated results-table row), and maps every
finding to what changed or why not. The previous FIX-REPORTs are in git history at 640bc762cb (pass 10),
74542c4866 (pass 9), a27fe00361 (pass 8), 4b5a2f1765 (pass 7), df01018dca (pass 6), ccdc34d6e9 (pass 4),
42ce6e6973 (pass 3), a83f195477 (pass 2) and f350a8ba9a (pass 1); this file replaces the former for the
current review.

Commits this pass: two - 91a016e8e7 (the self-found nit N6, docs only) and this FIX-REPORT. Nothing else
changed. HEAD at pass start was 159f8f1a57; `git diff --stat HEAD~1..HEAD` shows exactly one file changed
(REVIEW-RESULT.md, +57/-43, docs only), so the product tree at this HEAD is byte-identical to the tree the
review itself re-ran all 11 named modules against. The full range 03991d8..HEAD is 36 commits at pass start
(the review's 35 plus its own commit); 38 after this pass. The product diff over the range is empty for
serve/qfn_engine.py, serve/server.py, saguaro.py, tools/maya_bench.py, serve/web/, include/, engines/, src/,
configs/, docs/ (re-checked this pass with `git diff --stat 03991d8..HEAD`), so no extract run is due - and
tools/saguaro/extract_qfn_engine.py does not exist in this tree (glob, zero matches); serve/qfn_engine.py's
own header states "This file is the source: edit it directly" (re-read).

## F1' (major, the FIX-FIRST driver) - deferred rows 45-47 and the five lints-by-design lack the required PLAN-UPDATE: NOT FIXED by this pass; a manager decision, as the review itself states

The review: "The fix is one manager decision, with two paths: (a) Ken signs a PLAN-UPDATE accepting the
deferral ... or (b) the manager green-lights the bench harness as its own job, with every card-touching
path mocked before it runs on this box. The coder cannot issue either; faking one would be exactly what
the prior passes refused." Neither path is a coder act. This pass re-verified the ground facts from the
tree:

- The three pins are still getsource pins, re-read this pass at the cited lines: tools/test_bench.py:1114
  (test_compare_uses_this_builds_builder_not_the_others, over `inspect.getsource(maya.bench_compare)`),
  tools/test_bench.py:1176 (test_the_plain_bench_wires_it_and_removes_the_folder, over
  `inspect.getsource(maya.bench)`), tools/test_maya_bench_compare.py:74 (test_compare_gives_every_session_a_fresh_folder,
  over `inspect.getsource(maya.bench_compare)`). "maya" is saguaro.py in both files: `import saguaro as
  maya` re-read at tools/test_bench.py:17 and tools/test_maya_bench_compare.py:18.
- No PLAN-UPDATE file exists anywhere in the tree: glob `**/*PLAN-UPDATE*` and `git ls-files` both zero
  matches this pass. ref/DECISIONS.md carries no entry for this job - re-read this pass (tail), latest
  entry D-039 (2026-12-15, the unrelated round-4 sign-off, S-1..S-22). VER-5 (ref/SPEC-saguaro.md:292):
  "The manager records, Ken alone signs; agents and the designer may propose." VER-6
  (ref/SPEC-saguaro.md:293): a required item missing or "deferred" makes the verdict FIX-FIRST whatever the
  reason - so the deferral stands until the manager records a decision either way.
- The harness alternative's risk is real, on this box, re-verified this pass: saguaro.py is 15,455 lines
  (wc -l) and bench() (:7656) and bench_compare() (:7886) call MB.machine_quiet (:7711),
  S.amd_gpus()/S.intel_gpus()/S.gpus() (:7745, with the second S.intel_gpus() path -
  S.intel_verdict(S.intel_gpus()) - at :7750), MB.run_session (:7765, :7936), MB.LearnedState (:7916) and
  MB.summarize (:7769, :7957) - every cited line read this pass and shown to carry the cited call. The
  card-enumeration and quiet-check paths read this machine's card state; the cards serve other work and
  this run is barred from GPU load, so a missed mock among the ~15 module-level ones the review counts is a
  real GPU probe - the risk the review calls genuine on this box.

Why this pass did not take either path anyway (all blockers re-verified):

- Path (a) is a Ken/manager act an unattended run cannot issue. VER-5 makes Ken the sole signer; writing a
  "Ken-signed" PLAN-UPDATE here would fabricate the very decision whose absence is the finding - the
  review names this ("faking one would be exactly what the prior passes refused") and confirms the
  report-only posture ("No coder work is owed; the tree is otherwise complete and clean"). Every prior fix
  pass (1-10) declined to create a decision document; this pass holds that line. The proposal channel does
  not resolve it either: VER-5 admits proposals ("agents and the designer may propose") but what counts is
  an entry ("An entry = rule, decision, reason, date. Nothing else ... counts"), and the finding's MERGE
  condition is a signed PLAN-UPDATE or the harness green-light - an unsigned proposal by a coder run is
  neither, and a pre-written PLAN-UPDATE sitting in the tree would blur the very line the prior passes
  held and the review re-checks ("no PLAN-UPDATE or DECISIONS entry exists anywhere in the tree").
- Path (b)'s green-light is withheld by the review itself, "as its own job", and building it
  un-green-lit is barred by this run's own constraints regardless of the decision: (a) rows 45-47's
  subject (saguaro.py) sits at the repo root, neither serve/ nor tools/, so whether they are even in -a's
  scope (PLAN item 2's "(the serve/ and tools/ ones)") is unsettled without the PLAN-UPDATE - converting
  now risks doing -b's or another job's work; (b) tools/test_maya_bench_compare.py is not among the
  eleven named modules this job may run (REPORT section 3's table - 11 rows after N6's fold; the file
  appears there only as row 47, "remains for -b"), so a converted row 47 could not be run and verified
  under this run's named-modules-only constraint - and item 3 ("Delete a source-text test only when its
  behaviour test exists") cannot be honestly satisfied with an unverifiable replacement; deleting the pins
  without a runnable behaviour test would weaken verified coverage; (c) writing a harness whose every
  card-touching path cannot be proven mocked would risk the very probe this run is barred from, whenever
  it next runs.
- The lints-by-design half of F1' (rows 3, 34, 35, 49, 53) is a category error the manager must accept,
  not a conversion a coder can perform: REPORT section 6 item 2 itself moves them to the P1 items 9/11
  lint machinery (item 7, this job's own item, re-read at ref/PLAN-migration.md:132; item 9, "The layering
  lint, warn-only", at :134; item 11, the no-include-source lint, at :138), and the review accepted that
  reading only "provided Ken's PLAN-UPDATE says so" - which does not exist. A repo-wide source scan's
  behaviour IS reading source text (REPORT section 2); there is no fake-driven behaviour test to convert
  one into today.

**For the manager** (the review's "What would make this MERGE", unchanged): record either (1) the Ken
signed PLAN-UPDATE (VER-5/VER-6) accepting the deferral of rows 45-47 (settling their scope: saguaro.py at
the repo root, arguably neither serve/ nor tools/ code in the sense item 2's "(the serve/ and tools/ ones)"
parenthetical reads) and the five lints-by-design (rows 3, 34, 35, 49, 53 - onto the P1 items 9/11 lint
machinery) explicitly, which also confirms the subject reading of item 2; with that recorded, the job is
MERGE, since the review states "no code defect stands between this job and MERGE". Or (2) the green-light
of the bench-pipeline harness as its own job: ~15 module-level mocks over saguaro.py's bench()/
bench_compare() with EVERY card-touching path mocked - S.gpus(), S.amd_gpus(), S.intel_gpus(),
MB.machine_quiet at saguaro.py:7711, 7745, 7750 above, then run_session/LearnedState/summarize at
:7765/:7916/:7936/:7769/:7957 - before any run on this box, and tools.test_maya_bench_compare added to
the runnable set.

## Nits flagged by the review - none; one self-found nit fixed (N6)

The review carries no nits: F1' is the sole finding ("No new findings"; "Prior nits: N4 fixed
(b047b3ca68), N5 fixed (dc7e23a5ab); N2/N3 carried as waived observations, no action owed"). N4 and N5
remain fixed at the cited commits - both re-verified to exist this pass (b047b3ca68: REPORT-only, +16/-9,
the tools/ header count and the "two more" opener; dc7e23a5ab: the four->five lints count, in the log) -
and N2 (bare TemporaryDirectory uses) and N3 (the started-server fixture) remain waived with no action
owed and untouched.

N6 (self-found, not flagged by the review - same class as N4/N5, which the reviews verified and credited;
the review's own nit numbering ends at N5) FIXED at 91a016e8e7: REPORT section 3's results table carried
12 rows for the 11 modules - tools.test_engine_env_names appeared twice, its original row ("8 tests OK
(incl. the host-compiled helper test)") plus a 12th row the F5 fix pass added to record the re-run ("8
tests OK (fix pass: the env-helper fixture now loops five names)") - against the table's own convention
(every other fix-pass re-run is folded into its existing row with a "(fix pass: ...)" note) and the
review's re-run table, which lists each module once and matched counts "exactly" against section 3.
Folded into one row, counts unchanged, no meaning changed: 11 rows. Docs only, no test run owed.

## What this pass did

Read-only verification of the review's ground facts at HEAD 159f8f1a57, then the N6 fix and this report -
no other change: `git status` clean at start and end; `git diff --stat HEAD~1..HEAD` (only
REVIEW-RESULT.md changed since the pass-10 fix report - docs only, so the review's independent
re-verification and its re-run of all 11 modules apply to this exact HEAD); `git rev-list --count
03991d8..HEAD` (36 at pass start); the product diff over the range empty for serve/qfn_engine.py,
serve/server.py, saguaro.py, tools/maya_bench.py, serve/web/, include/, engines/, src/, configs/, docs/;
the three getsource pins at tools/test_bench.py:1114/:1176 and tools/test_maya_bench_compare.py:74 re-read
in place, with the `import saguaro as maya` lines at tools/test_bench.py:17 and
tools/test_maya_bench_compare.py:18; no PLAN-UPDATE anywhere (glob and git ls-files, zero matches);
ref/DECISIONS.md re-read (latest D-039, the unrelated round-4 sign-off; the file is on disk and untracked
past the shared repo exclude's `ref/` rule - `git check-ignore` confirms - but present and readable, as
every pass has read it); VER-5/VER-6 at ref/SPEC-saguaro.md:292-293 re-read; ref/PLAN-migration.md P1
items 7/9/11 re-read at :132/:134/:138; saguaro.py's 15,455 lines (wc -l) and all cited card-touching call
sites in bench()/bench_compare() re-verified by reading the lines at 7656/7711/7745/7750/7765/7769/7886/
7916/7936/7957, each shown to carry the cited call; PLAN-p1-behaviour-tests-a.md re-read (the four
required items, "No GPU"); REPORT sections 1/2/3/5/6 re-read (rows 45-47, the five lints rows 3/34/35/49/53,
the 11-module table, the -b worklist, section 6 items 2/3); b047b3ca68 and dc7e23a5ab re-verified to
exist; build/ absent; scratch/ present and gitignored (.gitignore:22); tools/saguaro/extract_qfn_engine.py
absent (glob) and serve/qfn_engine.py's header re-read. Then 91a016e8e7 (N6) and this report. No test,
tool or product code changed - the review found no finding but F1', every prior fix stands, and F1' is a
manager decision with the reasons above.

## Test runs in this pass

None owed: the only changes are REPORT section 3's row fold (N6) and FIX-REPORT.md itself - docs only, no
test or product code touched, and the product tree is byte-identical to the HEAD the review itself re-ran -
all 11 named modules one at a time, CPU only, with the sanctioned venv python
(/opt/llm/saguaro/.venv/bin/python), counts matching REPORT section 3 exactly (serve.test_read_heartbeat
17 OK, serve.test_dashboard 103 OK, serve.test_read_rate 35 OK, tools.test_engine_env_names 8 OK,
tools.test_setup_clangcl 29 OK, tools.test_tuning_doc 3 OK, tools.test_bench 80 OK, tools.test_direct_read
6 OK, tools.test_page_check 13 OK, tools.card_tests.test_page_load 35 OK + 1 environment-dependent skip,
tools.test_update_cli 53 OK; build/ gone after test_update_cli - re-checked absent this pass; tree clean
after). serve/qfn_engine.py's diff over the whole range is 0 lines, so no extract run is due. This pass ran
no test, built nothing, ran no GPU, no CUDA/HIP binary, no engine, no nvidia-smi.

## GPU tests owed to the manager

None from this job and none from this pass: no GPU test was added or run, nothing was built with CUDA/HIP,
no engine was run, no nvidia-smi was touched. The engine-side pins listed "remains for -b" in REPORT
section 1 (rows 1, 2, 6-17, 23-26, 33, 39-41, 48, 51-52, 54) are the ones that need P1 item 8's gpu::fake
/ models/fake / saguaro-fake or a card; they are listed there for -b and untouched. The bench-pipeline
harness (rows 45-47), if green-lit, must mock every card-touching path (S.gpus(), S.amd_gpus(),
S.intel_gpus(), MB.machine_quiet - saguaro.py:7711, 7745, 7750 above) before it may run on this box.