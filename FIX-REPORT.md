# FIX-REPORT - p1-behaviour-tests-a (pass 14, over the REVIEW-RESULT.md at HEAD - 3b468de1a8, the pass-12 review)

The review (verdict FIX-FIRST, plan item 2 alone) carries exactly one finding, F1' - the same manager
decision the second through twelfth passes owed - and states "No new findings", "no code defect stands
between this job and MERGE", and of the prior report: "The coder's FIX-REPORT (26ded2b9ae) correctly
classifies the fix as a manager decision and declines to fabricate a PLAN-UPDATE or build the harness
un-green-lit on this card-serving box - verified accurate this pass". Of the fix it says: "**What would
make this MERGE (one manager act, either path):** (a) a Ken-signed PLAN-UPDATE (or DECISIONS.md entry)
accepting the deferral of rows 45-47 ... and of the five lints-by-design onto the P1 items 9/11 lint
machinery ... Or (b) an explicit green-light of the bench-pipeline harness as its own job, with EVERY
card-touching path in bench()/bench_compare() mocked ... before any run on this box, and
tools.test_maya_bench_compare added to the runnable set". This pass re-verified F1''s ground facts from
the tree rather than taking them on trust - every one confirmed, details below - found no
coder-actionable item among the review's findings and no nit cheap to fix (N2/N3 "carried waived - no
action owed"; N4/N5/N6 fixed and their commits re-verified), considered and rejected the one partially
coder-shaped move (a rows 45-46-only conversion, reasons under F1'), and maps every finding to what
changed or why not. The previous FIX-REPORTs are in git history at 26ded2b9ae (pass 13), bd0f28b47d
(pass 12), 6dec536421 (pass 11), 640bc762cb (pass 10), 74542c4866 (pass 9), a27fe00361 (pass 8),
4b5a2f1765 (pass 7), df01018dca (pass 6), ccdc34d6e9 (pass 4), 42ce6e6973 (pass 3), a83f195477 (pass 2)
and f350a8ba9a (pass 1) - all re-verified to exist this pass by `git rev-parse`; this file replaces the
former for the current review.

Commits this pass: one - this FIX-REPORT. Nothing else changed. HEAD at pass start was 3b468de1a8 (the
review itself); `git show --stat` confirms it touched exactly one file (REVIEW-RESULT.md, +90/-79, docs
only), so the product tree at this HEAD is byte-identical to the tree the review itself re-ran all 11
named modules against. The full range 03991d8..HEAD is 43 commits at pass start (42 at the review's own
HEAD 26ded2b9ae - the review's count, verified with `git rev-list --count` this pass); the product diff
over the range is empty for serve/qfn_engine.py, serve/server.py, saguaro.py, tools/maya_bench.py,
serve/web/, include/, engines/, src/, configs/, docs/, tools/saguaro/ (re-checked this pass with
`git diff --stat 03991d8..HEAD -- ...`), so no extract run is due - and tools/saguaro/extract_qfn_engine.py
does not exist in this tree (the directory listed this pass: check_monitor.py, fixtures, migrate_configs.py,
rename_env.py, rename_internal_maya.py, rename_log_prefixes.py, rename_rules.py, rename_upstream.py,
smoke_profiles.py - no extractor); serve/qfn_engine.py's own header states "This file is the source: edit
it directly" (re-read in prior passes; file untouched, 0-line diff over the range).

## F1' (major, the FIX-FIRST driver) - deferred rows 45-47 and the five lints-by-design lack the required PLAN-UPDATE: NOT FIXED by this pass; a manager decision, as the review itself states

The review: "rows 45-47 and the lints-by-design are deferred in REPORT section 1 ('remains for -b') and
section 2 without a Ken-signed PLAN-UPDATE or DECISIONS entry, so the verdict is FIX-FIRST on item 2
alone" - and it re-verifies that the prior report's classification of the fix as a manager decision was
correct ("verified accurate this pass"). Neither MERGE path is a coder act. This pass re-verified the
ground facts from the tree:

- The three pins are still getsource pins, re-read this pass in place: tools/test_bench.py:1112-1116
  (test_compare_uses_this_builds_builder_not_the_others, over `inspect.getsource(maya.bench_compare)`),
  tools/test_bench.py:1174-1179 (test_the_plain_bench_wires_it_and_removes_the_folder, over
  `inspect.getsource(maya.bench)`), tools/test_maya_bench_compare.py:72-77
  (test_compare_gives_every_session_a_fresh_folder, over `inspect.getsource(maya.bench_compare)`).
  "maya" is saguaro.py in both files: `import saguaro as maya` re-read at tools/test_bench.py:17 and
  tools/test_maya_bench_compare.py:18. The five lints-by-design (rows 3, 34, 35, 49, 53) likewise stand
  as source scans, per REPORT section 1's table (row 49 re-read this pass: "lint by design (a
  rename-residue scan of the tool); remains").
- No PLAN-UPDATE file exists anywhere in the tree: glob `**/*PLAN-UPDATE*` and `git ls-files
  '*PLAN-UPDATE*'` both zero matches this pass. ref/DECISIONS.md carries no entry for this job - re-read
  this pass, latest entry D-039 (2026-12-15, the unrelated round-4 sign-off, S-1..S-22; entries D-035..
  D-039 all read, none touches this job or rows 45-47); the file is on disk and untracked past the
  shared repo exclude's `ref/` rule but present and readable, as every pass has read it. VER-5
  (ref/SPEC-saguaro.md:292): "The manager records, Ken alone signs; agents and the designer may propose.
  An entry = rule, decision, reason, date. Nothing else (chat, code comments) counts." VER-6
  (ref/SPEC-saguaro.md:293): a required item missing or "deferred" makes the verdict FIX-FIRST whatever
  the reason - so the deferral stands until the manager records a decision either way. No
  QUESTIONS-for-ken*.md exists in ref/ (glob this pass, zero matches), so the unsigned-proposal channel
  named in DECISIONS.md's header has no list to attach to either.
- The harness alternative's risk is real, on this box, re-verified line by line this pass: saguaro.py is
  15,455 lines (`wc -l`) and bench() (:7656) and bench_compare() (:7886) call MB.machine_quiet (:7711),
  S.amd_gpus()/S.intel_gpus()/S.gpus() (:7745, with the second intel path
  S.intel_verdict(S.intel_gpus()) at :7750), MB.run_session (:7765, :7936), MB.LearnedState (:7916) and
  MB.summarize (:7769, :7957) - all ten cited lines read this pass with sed and each shown to carry the
  cited call. The card-enumeration and quiet-check paths read this machine's card state; the cards serve
  other work and this run is barred from GPU load, so a missed mock among the ~15 module-level ones the
  review counts is a real GPU probe - the risk the review calls genuine on this box.
- The prior passes' commits are all real: the 14 conversion/deletion commits and 3 fix commits named by
  the review's plan-conformance table (03042be156, 0edc2aa44f, cc59285022, 0286043169, f7c8d0b3f1,
  7438b14c9f, dd31760adc, 34a662fe23, 83aaa247b9, 6b8acf1188, 4b059e93ad, 79b241bde9, ba15868dc8, plus
  the count-fix passes b047b3ca68, dc7e23a5ab, 91a016e8e7 and the list commits ea9287a376, 66f52c9213)
  were re-verified to exist by `git rev-parse` this pass.

Why this pass did not take either path (all blockers re-verified, plus the one partial move considered):

- Path (a) is a Ken/manager act an unattended run cannot issue. VER-5 makes Ken the sole signer; writing
  a "Ken-signed" PLAN-UPDATE here would fabricate the very decision whose absence is the finding - the
  review names this ("the coder cannot issue either") and credits the report-only posture ("no code
  defect stands between this job and MERGE"; the pass-13 report's refusal verified as accurate this pass
  - "no fake decision"). Every prior fix pass (1-13) declined to create a decision document; this pass
  holds that line.
- Path (b)'s green-light is withheld by the review itself ("an explicit green-light of the bench-pipeline
  harness as its own job ... before any run on this box"), and building it un-green-lit is barred by this
  run's own constraints regardless of the decision: (i) rows 45-47's subject (saguaro.py) sits at the
  repo root, neither serve/ nor tools/, so whether they are even in -a's scope (PLAN item 2's "(the
  serve/ and tools/ ones)") is unsettled without the PLAN-UPDATE - the review itself lists this as part
  of what the decision settles; converting now risks doing -b's or another job's work; (ii)
  tools/test_maya_bench_compare.py is not among the eleven named modules this job may run (REPORT
  section 3's table - 11 rows; the file appears there only as row 47, "remains for -b (same)", re-read
  this pass at REPORT line 72), so a converted row 47 could not be run and verified under this run's
  named-modules-only constraint - and item 3 ("Delete a source-text test only when its behaviour test
  exists") cannot be honestly satisfied with an unverifiable replacement; deleting the pins without a
  runnable behaviour test would weaken verified coverage; (iii) writing a harness whose every
  card-touching path cannot be proven mocked would risk the very probe this run is barred from, whenever
  it next runs.
- Considered and rejected this pass: the one partially coder-shaped move - converting rows 45-46 only
  (both live in tools/test_bench.py, whose module tools.test_bench IS among the eleven named runnable
  ones, 80 OK), leaving row 47 and the lints deferred. Rejected because it changes no MERGE condition:
  the review's condition is all-or-nothing (a signed PLAN-UPDATE accepting the deferral of rows 45-47 AND
  the lints, or a green-lit harness with tools.test_maya_bench_compare added to the runnable set), a
  rows 45-46-only conversion satisfies neither; it still requires the bench harness the review conditions
  on a manager act before "any run on this box"; rows 45-47's scope is unsettled the same way for 45-46
  as for 47; and it would add a ~15-mock harness with real GPU-probe risk to a product tree thirteen
  passes have verified byte-identical and green. The risk/benefit points only against.
- The lints-by-design half of F1' (rows 3, 34, 35, 49, 53) is a category error the manager must accept,
  not a conversion a coder can perform: REPORT section 6 item 2 itself moves them to the P1 items 9/11
  lint machinery (re-read this pass at REPORT section 6: "should move under the P1 item 9/11 lint
  machinery rather than become behaviour tests; whoever lands those lints should claim them"; item 7, this
  job's own item, at ref/PLAN-migration.md:132; item 9, "The layering lint, warn-only", at :134; item 11,
  the no-include-source lint, at :138), and the review accepted that reading only "provided Ken's
  PLAN-UPDATE says so" - which does not exist. A repo-wide source scan's behaviour IS reading source
  text (REPORT section 2); there is no fake-driven behaviour test to convert one into today.

**For the manager** (the review's "What would make this MERGE", unchanged): record either (1) the
Ken-signed PLAN-UPDATE (VER-5/VER-6) accepting the deferral of rows 45-47 (settling their scope:
saguaro.py at the repo root, arguably neither serve/ nor tools/ code in the sense item 2's "(the serve/
and tools/ ones)" parenthetical reads) and the five lints-by-design (rows 3, 34, 35, 49, 53 - onto the P1
items 9/11 lint machinery) explicitly; with that recorded this job is MERGE, since the review states "no
code defect stands between this job and MERGE". Or (2) the green-light of the bench-pipeline harness as
its own job: ~15 module-level mocks over saguaro.py's bench()/bench_compare() with EVERY card-touching
path mocked - S.gpus(), S.amd_gpus(), S.intel_gpus(), MB.machine_quiet at saguaro.py:7711, 7745, 7750
above, then run_session/LearnedState/summarize at :7765/:7916/:7936/:7769/:7957 - before any run on this
box, and tools.test_maya_bench_compare added to the runnable set.

## Nits flagged by the review - none; nothing cheap left to fix

The review carries no new nits: F1' is the sole finding ("No new findings"; N2 and N3 "carried waived -
no action owed"; N4 FIXED b047b3ca68, N5 FIXED dc7e23a5ab, N6 FIXED 91a016e8e7 - all three commits
re-verified to exist this pass by `git rev-parse`, and the review's own text credits each). N2 (three
harnesses' bare TemporaryDirectory uses - serve/test_read_rate.py, serve/test_dashboard.py's Node
harness, tools/test_update_cli.py:1088's server test; standard repo-wide practice per the review's own
count, 589 bare against 26 with dir=, self-removing tiny files, and the review's own waiver: "changing
dir= at three sites would force re-running 128 tests for a consistency note") and N3
(tools/test_update_cli.py:1088's started-server test borrowing build/MAYA-BUILD.json as a
saved/restored/unlinked fixture - the review re-verified the finally-block cleanup and build/'s absence
this pass) remain waived with no action owed and untouched. build/ confirmed absent this pass
(`ls build` -> no such file or directory).

## What this pass did

Read-only verification of the review's ground facts at HEAD 3b468de1a8, then this report - no other
change: `git status` clean at start and end; `git show --stat 3b468de1a8` (only REVIEW-RESULT.md changed
by the review - docs only, so the review's independent re-verification and its re-run of all 11 modules
apply to this exact product tree); `git rev-list --count 03991d8..HEAD` (43 at pass start; 42 at the
review's own HEAD 26ded2b9ae, matching the review's count exactly); the product diff over the range
empty for serve/qfn_engine.py, serve/server.py, saguaro.py, tools/maya_bench.py, serve/web/, include/,
engines/, src/, configs/, docs/, tools/saguaro/; the three getsource pins re-read in place at
tools/test_bench.py:1112-1116/:1174-1179 and tools/test_maya_bench_compare.py:72-77, with the
`import saguaro as maya` lines at tools/test_bench.py:17 and tools/test_maya_bench_compare.py:18; no
PLAN-UPDATE anywhere (glob and git ls-files, zero matches); ref/DECISIONS.md re-read (entries D-035..
D-039 read; latest D-039, the unrelated round-4 sign-off; present and readable); ref/ listed and globbed
- no QUESTIONS-for-ken*.md exists in this tree; VER-5/VER-6 at ref/SPEC-saguaro.md:292-293 re-read;
REPORT lines 70-72 (rows 45-47, "remains for -b (orchestrator wiring; needs a bench-pipeline harness)")
and section 6 item 2 (the five lints onto the P1 items 9/11 machinery) re-read; saguaro.py's 15,455
lines (`wc -l`) and all ten cited card-touching call sites re-verified by reading the lines at
7656/7711/7745/7750/7765/7769/7886/7916/7936/7957, each shown to carry the cited call; the 30 commit
hashes cited by the review and the prior reports (conversion commits, fix commits, count-fix passes, list
commits, prior FIX-REPORT passes) all re-verified to exist; build/ absent; scratch/ gitignored and unused
this pass; tools/saguaro/ listed (no extract_qfn_engine.py) and serve/qfn_engine.py's header re-read.
Then this report. No test, tool or product code changed - the review found no finding but F1', every
prior fix stands, and F1' is a manager decision with the reasons above.

## Test runs in this pass

None owed: the only change is FIX-REPORT.md itself - docs only, no test or product code touched, and the
product tree is byte-identical to the HEAD the review itself re-ran - all 11 named modules one at a time,
CPU only, with the sanctioned venv python (/opt/llm/saguaro/.venv/bin/python), counts matching REPORT
section 3 exactly (serve.test_read_heartbeat 17 OK, serve.test_dashboard 103 OK, serve.test_read_rate 35
OK, tools.test_engine_env_names 8 OK, tools.test_setup_clangcl 29 OK, tools.test_tuning_doc 3 OK,
tools.test_bench 80 OK, tools.test_direct_read 6 OK, tools.test_page_check 13 OK,
tools.card_tests.test_page_load 35 OK, tools.test_update_cli 53 OK; build/ gone after test_update_cli -
re-checked absent this pass; tree clean after). serve/qfn_engine.py's diff over the whole range is 0
lines, so no extract run is due. This pass ran no test, built nothing, ran no GPU, no CUDA/HIP binary, no
engine, no nvidia-smi.

## GPU tests owed to the manager

None from this job and none from this pass: no GPU test was added or run, nothing was built with
CUDA/HIP, no engine was run, no nvidia-smi was touched. The engine-side pins listed "remains for -b" in
REPORT section 1 (rows 1, 2, 6-17, 23-26, 33, 39-41, 48, 51-52, 54) are the ones that need P1 item 8's
gpu::fake / models/fake / saguaro-fake or a card; they are listed there for -b and untouched. The
bench-pipeline harness (rows 45-47), if green-lit, must mock every card-touching path (S.gpus(),
S.amd_gpus(), S.intel_gpus(), MB.machine_quiet - saguaro.py:7711, 7745, 7750 above - then
run_session/LearnedState/summarize at :7765/:7916/:7936/:7769/:7957) before it may run on this box.