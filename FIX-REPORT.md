# FIX-REPORT - p1-behaviour-tests-a (pass 9, over the REVIEW-RESULT.md at HEAD - 20197785bc, the seventh-pass review as re-committed)

The review (verdict FIX-FIRST) carries exactly one finding, F1' - the same manager decision the second
through seventh passes owed - and states "No new findings" and "No coder work is owed; the tree is
otherwise complete and clean". Of the fix it says: "The fix is one manager decision, with two paths ...
The coder cannot issue either; faking one would be exactly what the prior passes refused." This pass
re-verified F1''s ground facts from the tree rather than taking them on trust, found no coder-actionable
item among the review's findings, found one self-found cheap nit while verifying F1''s lints half (fixed
this pass, N5 below), and maps every finding to what changed or why not. The previous FIX-REPORTs are in
git history at a27fe00361 (pass 8), 4b5a2f1765 (pass 7), df01018dca (pass 6), ccdc34d6e9 (pass 4),
42ce6e6973 (pass 3), a83f195477 (pass 2) and f350a8ba9a (pass 1); this file replaces the former for the
current review.

Commits this pass: two - the REPORT nit fix (dc7e23a5ab) and this FIX-REPORT. Nothing else changed. HEAD
at pass start was 20197785bc; `git diff --stat 20197785bc~1..20197785bc` shows exactly one file changed
(REVIEW-RESULT.md, +115/-137, docs only), so the product tree at this HEAD is byte-identical to the tree
the review itself re-ran all 11 named modules against. The full range 03991d8..20197785bc is 31 commits
over 14 files - 3 docs (FIX-REPORT.md, REPORT-p1-behaviour-tests-a.md, REVIEW-RESULT.md) and 11 test
files; zero product code (0-line diff for serve/qfn_engine.py, serve/server.py, saguaro.py,
tools/maya_bench.py; empty diff for serve/web/, include/, engines/, src/, configs/, docs/), so no
extract_qfn_engine.py run is due.

## F1' (major, the FIX-FIRST driver) - deferred rows 45-47 and the lints lack the required PLAN-UPDATE: NOT FIXED by this pass; a manager decision, as the review itself states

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
- No PLAN-UPDATE file exists anywhere in the tree: glob `**/*PLAN-UPDATE*` and `git ls-files
  '*PLAN-UPDATE*' '*PLAN_UPDATE*'` both zero matches (3097 tracked files searched). ref/DECISIONS.md
  carries no entry for this job - re-read in full this pass; its latest is D-039 (2026-12-15, the
  unrelated round-4 sign-off). VER-5 (ref/SPEC-saguaro.md:292): "The manager records, Ken alone signs;
  agents and the designer may propose." VER-6 (ref/SPEC-saguaro.md:293): a required item missing or
  "deferred" makes the verdict FIX-FIRST whatever the reason - so the deferral stands until the manager
  records a decision either way.
- The harness alternative's risk is real, on this box, re-verified this pass: saguaro.py is 15,455 lines
  (wc -l) and bench() (:7656) and bench_compare() (:7886) call MB.machine_quiet (:7711),
  S.amd_gpus()/S.intel_gpus()/S.gpus() (:7745, with the second S.intel_gpus() path at :7750),
  MB.run_session (:7765, :7936), MB.LearnedState (:7916) and MB.summarize (:7769, :7957) - every cited
  line re-checked this pass and shown to carry the cited call. The card-enumeration and quiet-check paths
  read this machine's card state; the cards serve other work and this run is barred from GPU load, so a
  missed mock among the ~15 module-level ones the review counts is a real GPU probe - the risk the review
  calls genuine on this box.

Why this pass did not take either path anyway (all blockers re-verified):

- Path (a) is a Ken/manager act an unattended run cannot issue. VER-5 makes Ken the sole signer; writing a
  "Ken-signed" PLAN-UPDATE here would fabricate the very decision whose absence is the finding - the
  review names this ("faking one would be exactly what the prior passes refused") and confirms the
  report-only posture ("No coder work is owed; the tree is otherwise complete and clean"). Every prior fix
  pass (1-8) declined to create a decision document; this pass holds that line. The proposal channel
  (VER-5's QUESTIONS files) does not resolve it either: unsigned proposals are not entries, and the
  finding's MERGE condition is a signed PLAN-UPDATE or the harness green-light.
- Path (b)'s green-light is withheld by the review itself, "as its own job", and building it
  un-green-lit is barred by this run's own constraints regardless of the decision: (a) rows 45-47's
  subject (saguaro.py) sits at the repo root, neither serve/ nor tools/, so whether they are even in -a's
  scope (PLAN item 2's "(the serve/ and tools/ ones)") is unsettled without the PLAN-UPDATE - converting
  now risks doing -b's or another job's work; (b) tools/test_maya_bench_compare.py is not among the
  eleven named modules this job may run (REPORT section 3's table; the file appears there only as row 47,
  "remains for -b"), so a converted row 47 could not be run and verified under this run's
  named-modules-only constraint - and item 3 ("Delete a source-text test only when its behaviour test
  exists") cannot be honestly satisfied with an unverifiable replacement; deleting the pins without a
  runnable behaviour test would weaken verified coverage; (c) writing a harness whose every card-touching
  path cannot be proven mocked would risk the very probe this run is barred from, whenever it next runs.
- The lints-by-design half of F1' (rows 3, 34, 35, 49, 53) is a category error the manager must accept,
  not a conversion a coder can perform: REPORT section 6 item 2 itself moves them to the P1 items 9/11
  lint machinery (item 9, "The layering lint, warn-only", exists at ref/PLAN-migration.md:134; item 11,
  the no-include-source lint, at :138), and the review accepted that reading only "provided Ken's
  PLAN-UPDATE says so" - which does not exist. (The report's own count for this set was corrected this
  pass - N5 below - so the decision the manager records cites all five.)

**For the manager** (the review's "What would make this MERGE", unchanged): record either (1) the Ken
PLAN-UPDATE (VER-6) accepting the deferral of rows 45-47 (settling their scope: saguaro.py at the repo
root, arguably neither serve/ nor tools/ code in the sense item 2's "(the serve/ and tools/ ones)"
parenthetical reads) and the five lints-by-design (rows 3, 34, 35, 49, 53 - onto the P1 items 9/11 lint
machinery) explicitly, which also confirms the subject reading of item 2; with that recorded, the job is
MERGE, since the review states "no code defect stands between this job and MERGE". Or (2) the green-light
of the bench-pipeline harness as its own job: ~15 module-level mocks over saguaro.py's bench()/
bench_compare() with EVERY card-touching path mocked - S.gpus(), S.amd_gpus(), S.intel_gpus(),
MB.machine_quiet at saguaro.py:7711, 7745, 7750 above, then run_session/LearnedState/summarize at
:7765/:7916/:7936/:7769/:7957 - before any run on this box, and tools.test_maya_bench_compare added to
the runnable set.

## N5 (nit, self-found this pass; not flagged by the review) - REPORT section 6 item 2's lint count: FIXED at dc7e23a5ab

The review carries no nits ("No new findings"); this was found while re-verifying F1''s lints half from
the tree. Section 6 item 2 said "The four lints by design (test_nothing_loaded_from_the_network,
test_no_bare_reads, test_every_switch_read_is_classified, test_port_pins)" - but the report's own
canonical set is five rows: the Count paragraph ("the lints by design (5, rows 3, 34, 35, 49, 53 - the
set section 2 lists)", from which the 53-pure arithmetic 62 - 4 hybrids - 5 lints = 53 is re-derived by
the review itself: "53 pure once the 4 hybrids and 5 lints-by-design are set aside"), section 2 ("The
lints by design (rows 3, 34, 35, 49, 53)"), and the review's own text ("the five lints-by-design (rows
3/34/35/49/53)", "the five lints remain as accepted pins with reasons"). The missing fifth was row 34,
test_ds4_w4a8_switch.py::test_no_config_pins_the_switch_on ("the scan half is a repo audit", REPORT line
59). The defect bears on F1': the manager's path (a) accepts "the five lints" as they stand, so the
open-questions item the decision will cite must name all five. Fix (dc7e23a5ab): item 2 now reads "The
five lints by design (rows 3, 34, 35, 49, 53 - test_nothing_loaded_from_the_network,
test_no_config_pins_the_switch_on, test_no_bare_reads, test_every_switch_read_is_classified,
test_port_pins) should move under the P1 item 9/11 lint machinery rather than become behaviour tests";
the five names re-read from the table rows; wording, meaning and disposition unchanged otherwise.
Section 2's illustrative parenthetical (four scan kinds for five rows) was left alone - its row list is
correct and governs, and no arithmetic depends on it; minimal diff kept. Same class as N4 (b047b3ca68),
which the manager fixed when flagged; the precedent for correcting a same-class unflagged stale count is
b047b3ca68 itself. Docs only - no test or product code touched.

## Nits flagged by the review - none

The review carries no nits: F1' is the sole finding. Prior passes' observations stand as they were - N4
fixed at b047b3ca68 and re-verified by the review's own re-derivation, N2 (bare TemporaryDirectory uses)
and N3 (the started-server fixture) waived with "no action owed" and untouched since. Nothing owed;
nothing done.

## What this pass did

Read-only verification of the review's ground facts at HEAD 20197785bc, then the one fix above, then this
report: `git status` clean; `git diff --stat` HEAD~1..HEAD (only REVIEW-RESULT.md changed since the
pass-8 fix report - docs only, so the review's independent re-verification and its re-run of all 11
modules apply to this exact HEAD); `git diff --stat` and `git rev-list --count` over 03991d8..HEAD (31
commits, 14 files: 3 docs + 11 test files, zero product code); the three getsource pins at
tools/test_bench.py:1114/:1176 and tools/test_maya_bench_compare.py:74 re-read in place, with the
`import saguaro as maya` lines at tools/test_bench.py:17 and tools/test_maya_bench_compare.py:18; no
PLAN-UPDATE anywhere (glob and git ls-files, zero matches); ref/DECISIONS.md re-read in full (latest
D-039, the unrelated round-4 sign-off); VER-5/VER-6 at ref/SPEC-saguaro.md:292-293 and P1 items 7/9/11 at
ref/PLAN-migration.md:132/134/138 re-read; saguaro.py's 15,455 lines (wc -l) and all cited card-touching
call sites in bench()/bench_compare() re-verified by search at 7656/7711/7745/7750/7765/7769/7886/7916/
7936/7957, each shown to carry the cited call; build/ absent; scratch/ present and gitignored
(.gitignore:22). Then dc7e23a5ab (REPORT section 6 item 2, the N5 fix above) and this report. No test,
tool or product code changed beyond that one docs paragraph - the review found no finding but F1', every
prior fix stands, and F1' is a manager decision with the reasons above.

## Test runs in this pass

None owed: the only changes are the one REPORT paragraph (dc7e23a5ab) and FIX-REPORT.md itself; no test
or product code was touched, and the product tree is byte-identical to the HEAD the review itself re-ran
- all 11 named modules one at a time, CPU only, with the sanctioned venv python
(/opt/llm/saguaro/.venv/bin/python), counts matching REPORT section 3 exactly (serve.test_read_heartbeat
17 OK, serve.test_dashboard 103 OK, serve.test_read_rate 35 OK, tools.test_engine_env_names 8 OK,
tools.test_setup_clangcl 29 OK, tools.test_tuning_doc 3 OK, tools.test_bench 80 OK, tools.test_direct_read
6 OK, tools.test_page_check 13 OK, tools.card_tests.test_page_load 35 OK + 1 environment-dependent skip,
tools.test_update_cli 53 OK; build/ gone after test_update_cli - re-checked absent this pass; tree clean
after). serve/qfn_engine.py's diff over the whole range is 0 lines, so no extract_qfn_engine.py run is
due. This pass ran no test, built nothing, ran no GPU, no CUDA/HIP binary, no engine, no nvidia-smi.

## GPU tests owed to the manager

None from this job and none from this pass: no GPU test was added or run, nothing was built with CUDA/HIP,
no engine was run, no nvidia-smi was touched. The engine-side pins listed "remains for -b" in REPORT
section 1 (rows 1, 2, 6-17, 23-26, 33, 39-41, 48, 51-52, 54) are the ones that need P1 item 8's gpu::fake
/ models/fake / saguaro-fake or a card; they are listed there for -b and untouched. The bench-pipeline
harness (rows 45-47), if green-lit, must mock every card-touching path (S.gpus(), S.amd_gpus(),
S.intel_gpus(), MB.machine_quiet - saguaro.py:7711, 7745, 7750 above) before it may run on this box.