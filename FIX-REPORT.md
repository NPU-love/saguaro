# FIX-REPORT - p1-behaviour-tests-a (pass 13, over the REVIEW-RESULT.md at HEAD - 48d688cccb, the pass-11 review)

The review (verdict FIX-FIRST, plan item 2 alone) carries exactly one finding, F1' - the same manager
decision the second through eleventh passes owed - and states "No new findings", "no code defect stands
between this job and MERGE", and of the prior report: "The coder's FIX-REPORT (bd0f28b47d) correctly
classifies the fix as a manager decision and declines to fabricate a PLAN-UPDATE or build the harness
un-green-lit on this card-serving box - verified accurate this pass". Of the fix it says: "**What would
make this MERGE (one manager act, either path):** (a) a Ken-signed PLAN-UPDATE (or DECISIONS.md entry)
accepting the deferral of rows 45-47 ... and of the five lints-by-design onto the P1 items 9/11 lint
machinery ... Or (b) an explicit green-light of the bench-pipeline harness as its own job, with EVERY
card-touching path in bench()/bench_compare() mocked ... before any run on this box, and
tools.test_maya_bench_compare added to the runnable set". This pass re-verified F1''s ground facts from the
tree rather than taking them on trust - every one confirmed, details below - found no coder-actionable item
among the review's findings and no nit cheap to fix (N2/N3 "carried waived - no action owed"; N4/N5/N6
fixed and re-verified), and maps every finding to what changed or why not. The previous FIX-REPORTs are in
git history at bd0f28b47d (pass 12), 6dec536421 (pass 11), 640bc762cb (pass 10), 74542c4866 (pass 9),
a27fe00361 (pass 8), 4b5a2f1765 (pass 7), df01018dca (pass 6), ccdc34d6e9 (pass 4), 42ce6e6973 (pass 3),
a83f195477 (pass 2) and f350a8ba9a (pass 1) - all re-verified to exist this pass; this file replaces the
former for the current review.

Commits this pass: one - this FIX-REPORT. Nothing else changed. HEAD at pass start was 48d688cccb (the
review itself); `git show --stat` confirms it touched exactly one file (REVIEW-RESULT.md, +117/-119, docs
only), so the product tree at this HEAD is byte-identical to the tree the review itself re-ran all 11
named modules against (and, since bd0f28b47d, to the tree bd0f28b47d's report described). The full range
03991d8..HEAD is 41 commits at pass start (40 at the review's HEAD bd0f28b47d - the review's own count,
verified with `git rev-list --count` this pass; 41 with the review's commit, 42 with this report's); the
product diff over the range is empty for serve/qfn_engine.py, serve/server.py, saguaro.py,
tools/maya_bench.py, serve/web/, include/, engines/, src/, configs/, docs/, tools/saguaro/ (re-checked this
pass with `git diff --stat 03991d8..HEAD -- ...`), so no extract run is due - and
tools/saguaro/extract_qfn_engine.py does not exist in this tree (the eight files under tools/saguaro/
listed this pass carry no extractor); serve/qfn_engine.py's own header states "This file is the source:
edit it directly" (re-read).

## F1' (major, the FIX-FIRST driver) - deferred rows 45-47 and the five lints-by-design lack the required PLAN-UPDATE: NOT FIXED by this pass; a manager decision, as the review itself states

The review: "rows 45-47 and the lints-by-design are deferred in REPORT section 1 ('remains for -b') and
section 2 without a Ken-signed PLAN-UPDATE or DECISIONS entry, so the verdict is FIX-FIRST on item 2
alone" - and it re-verifies that the prior report's classification of the fix as a manager decision was
correct ("verified accurate this pass"). Neither MERGE path is a coder act. This pass re-verified the
ground facts from the tree:

- The three pins are still getsource pins, re-read this pass at the cited lines: tools/test_bench.py:1114
  (test_compare_uses_this_builds_builder_not_the_others, over `inspect.getsource(maya.bench_compare)`),
  tools/test_bench.py:1176 (test_the_plain_bench_wires_it_and_removes_the_folder, over
  `inspect.getsource(maya.bench)`), tools/test_maya_bench_compare.py:74
  (test_compare_gives_every_session_a_fresh_folder, over `inspect.getsource(maya.bench_compare)`).
  "maya" is saguaro.py in both files: `import saguaro as maya` re-read at tools/test_bench.py:17 and
  tools/test_maya_bench_compare.py:18. The five lints-by-design (rows 3, 34, 35, 49, 53) likewise stand as
  source scans, re-read in REPORT section 1's table.
- No PLAN-UPDATE file exists anywhere in the tree: glob `**/*PLAN-UPDATE*` and `git ls-files
  '*PLAN-UPDATE*'` both zero matches this pass. ref/DECISIONS.md carries no entry for this job - re-read
  this pass, latest entry D-039 (2026-12-15, the unrelated round-4 sign-off, S-1..S-22); the file is on
  disk and untracked past the shared repo exclude's `ref/` rule but present and readable, as every pass has
  read it. VER-5 (ref/SPEC-saguaro.md:292): "The manager records, Ken alone signs; agents and the designer
  may propose. An entry = rule, decision, reason, date. Nothing else (chat, code comments) counts." VER-6
  (ref/SPEC-saguaro.md:293): a required item missing or "deferred" makes the verdict FIX-FIRST whatever the
  reason - so the deferral stands until the manager records a decision either way. The proposal channel does
  not resolve it either: DECISIONS.md's own header re-read this pass ("Proposed amendments awaiting
  signature are on the sign-off list in QUESTIONS-for-ken-r4.md ...; they are not entries until signed"),
  and no QUESTIONS-for-ken*.md file exists in ref/ (listed this pass).
- The harness alternative's risk is real, on this box, re-verified line by line this pass: saguaro.py is
  15,455 lines (wc -l) and bench() (:7656, re-read) and bench_compare() (:7886) call MB.machine_quiet
  (:7711), S.amd_gpus()/S.intel_gpus()/S.gpus() (:7745, with the second intel path
  S.intel_verdict(S.intel_gpus()) at :7750), MB.run_session (:7765, :7936), MB.LearnedState (:7916) and
  MB.summarize (:7769, :7957) - every cited line read this pass and shown to carry the cited call. The
  card-enumeration and quiet-check paths read this machine's card state; the cards serve other work and
  this run is barred from GPU load, so a missed mock among the ~15 module-level ones the review counts is a
  real GPU probe - the risk the review calls genuine on this box.

Why this pass did not take either path anyway (all blockers re-verified):

- Path (a) is a Ken/manager act an unattended run cannot issue. VER-5 makes Ken the sole signer; writing a
  "Ken-signed" PLAN-UPDATE here would fabricate the very decision whose absence is the finding - the review
  names this ("the coder cannot issue either") and credits the report-only posture ("no code defect stands
  between this job and MERGE"; the pass-12 report's refusal verified as accurate this pass - "no fake
  decision"). Every prior fix pass (1-12) declined to create a decision document; this pass holds that
  line.
- Path (b)'s green-light is withheld by the review itself ("an explicit green-light of the bench-pipeline
  harness as its own job ... before any run on this box"), and building it un-green-lit is barred by this
  run's own constraints regardless of the decision: (a) rows 45-47's subject (saguaro.py) sits at the repo
  root, neither serve/ nor tools/, so whether they are even in -a's scope (PLAN item 2's "(the serve/ and
  tools/ ones)") is unsettled without the PLAN-UPDATE - the review itself lists this as part of what the
  decision settles; converting now risks doing -b's or another job's work; (b)
  tools/test_maya_bench_compare.py is not among the eleven named modules this job may run (REPORT section
  3's table - 11 rows; the file appears there only as row 47, "remains for -b (same)", re-read at REPORT
  line 72), so a converted row 47 could not be run and verified under this run's named-modules-only
  constraint - and item 3 ("Delete a source-text test only when its behaviour test exists") cannot be
  honestly satisfied with an unverifiable replacement; deleting the pins without a runnable behaviour test
  would weaken verified coverage; (c) writing a harness whose every card-touching path cannot be proven
  mocked would risk the very probe this run is barred from, whenever it next runs.
- The lints-by-design half of F1' (rows 3, 34, 35, 49, 53) is a category error the manager must accept,
  not a conversion a coder can perform: REPORT section 6 item 2 itself moves them to the P1 items 9/11
  lint machinery (re-read at REPORT line 267; item 7, this job's own item, at ref/PLAN-migration.md:132;
  item 9, "The layering lint, warn-only", at :134; item 11, the no-include-source lint, at :138), and the
  review accepted that reading only "provided Ken's PLAN-UPDATE says so" - which does not exist. A
  repo-wide source scan's behaviour IS reading source text (REPORT section 2); there is no fake-driven
  behaviour test to convert one into today.

**For the manager** (the review's "What would make this MERGE", unchanged): record either (1) the
Ken-signed PLAN-UPDATE (VER-5/VER-6) accepting the deferral of rows 45-47 (settling their scope:
saguaro.py at the repo root, arguably neither serve/ nor tools/ code in the sense item 2's "(the serve/
and tools/ ones)" parenthetical reads) and the five lints-by-design (rows 3, 34, 35, 49, 53 - onto the P1
items 9/11 lint machinery) explicitly; with that recorded this job is MERGE, since the review states "no
code defect stands between this job and MERGE". Or (2) the green-light of the bench-pipeline harness as its
own job: ~15 module-level mocks over saguaro.py's bench()/bench_compare() with EVERY card-touching path
mocked - S.gpus(), S.amd_gpus(), S.intel_gpus(), MB.machine_quiet at saguaro.py:7711, 7745, 7750 above,
then run_session/LearnedState/summarize at :7765/:7916/:7936/:7769/:7957 - before any run on this box, and
tools.test_maya_bench_compare added to the runnable set.

## Nits flagged by the review - none; nothing cheap left to fix

The review carries no new nits: F1' is the sole finding ("No new findings"; N2 and N3 "carried waived -
no action owed"; N4 FIXED b047b3ca68, N5 FIXED dc7e23a5ab, N6 FIXED 91a016e8e7 - all three re-verified to
exist this pass by git rev-parse, and the review's own text credits each). N2 (three harnesses' bare
TemporaryDirectory uses - standard repo-wide practice, 589 bare against 26 with dir=, self-removing tiny
files) and N3 (tools/test_update_cli.py:1088's started-server test borrowing build/MAYA-BUILD.json as a
saved/restored/unlinked fixture - the review re-verified the finally-block cleanup and build/'s absence
this pass) remain waived with no action owed and untouched. build/ confirmed absent this pass.

## What this pass did

Read-only verification of the review's ground facts at HEAD 48d688cccb, then this report - no other
change: `git status` clean at start and end; `git show --stat 48d688cccb` (only REVIEW-RESULT.md changed
by the review - docs only, so the review's independent re-verification and its re-run of all 11 modules
apply to this exact product tree); `git rev-list --count 03991d8..HEAD` (41 at pass start; 40 at the
review's own HEAD bd0f28b47d, matching the review's count exactly); the product diff over the range empty
for serve/qfn_engine.py, serve/server.py, saguaro.py, tools/maya_bench.py, serve/web/, include/, engines/,
src/, configs/, docs/, tools/saguaro/; the three getsource pins at tools/test_bench.py:1114/:1176 and
tools/test_maya_bench_compare.py:74 re-read in place, with the `import saguaro as maya` lines at
tools/test_bench.py:17 and tools/test_maya_bench_compare.py:18; no PLAN-UPDATE anywhere (glob and git
ls-files, zero matches); ref/DECISIONS.md re-read (header's VER-5 wording and the unsigned-proposal rule;
latest D-039, the unrelated round-4 sign-off; present and readable); VER-5/VER-6 at ref/SPEC-saguaro.md
:292-293 re-read; ref/ listed - no QUESTIONS-for-ken*.md exists in this tree; ref/PLAN-migration.md P1
items 7/9/11 re-read at :132/:134/:138; saguaro.py's 15,455 lines (wc -l) and all cited card-touching
call sites re-verified by reading the lines at 7656/7711/7745/7750/7765/7769/7886/7916/7936/7957, each
shown to carry the cited call; REPORT lines 70-72 (rows 45-47, "remains for -b (orchestrator wiring;
needs a bench-pipeline harness)") and line 267 (section 6 item 2, the five lints) re-read; b047b3ca68,
dc7e23a5ab, 91a016e8e7, bd0f28b47d, 6dec536421, 640bc762cb, 74542c4866, a27fe00361, 4b5a2f1765,
df01018dca, ccdc34d6e9, 42ce6e6973, a83f195477, f350a8ba9a re-verified to exist; build/ absent; scratch/
gitignored and unused this pass; tools/saguaro/extract_qfn_engine.py absent (directory listed) and
serve/qfn_engine.py's header re-read. Then this report. No test, tool or product code changed - the review
found no finding but F1', every prior fix stands, and F1' is a manager decision with the reasons above.

## Test runs in this pass

None owed: the only change is FIX-REPORT.md itself - docs only, no test or product code touched, and the
product tree is byte-identical to the HEAD the review itself re-ran - all 11 named modules one at a time,
CPU only, with the sanctioned venv python (/opt/llm/saguaro/.venv/bin/python), counts matching REPORT
section 3 exactly (serve.test_read_heartbeat 17 OK, serve.test_dashboard 103 OK, serve.test_read_rate 35
OK, tools.test_engine_env_names 8 OK, tools.test_setup_clangcl 29 OK, tools.test_tuning_doc 3 OK,
tools.test_bench 80 OK, tools.test_direct_read 6 OK, tools.test_page_check 13 OK,
tools.card_tests.test_page_load 35 OK + 1 environment-dependent skip, tools.test_update_cli 53 OK; build/
gone after test_update_cli - re-checked absent this pass; tree clean after). serve/qfn_engine.py's diff
over the whole range is 0 lines, so no extract run is due. This pass ran no test, built nothing, ran no
GPU, no CUDA/HIP binary, no engine, no nvidia-smi.

## GPU tests owed to the manager

None from this job and none from this pass: no GPU test was added or run, nothing was built with CUDA/HIP,
no engine was run, no nvidia-smi was touched. The engine-side pins listed "remains for -b" in REPORT
section 1 (rows 1, 2, 6-17, 23-26, 33, 39-41, 48, 51-52, 54) are the ones that need P1 item 8's gpu::fake
/ models/fake / saguaro-fake or a card; they are listed there for -b and untouched. The bench-pipeline
harness (rows 45-47), if green-lit, must mock every card-touching path (S.gpus(), S.amd_gpus(),
S.intel_gpus(), MB.machine_quiet - saguaro.py:7711, 7745, 7750 above) before it may run on this box.