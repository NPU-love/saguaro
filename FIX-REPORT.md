# FIX-REPORT - p1-behaviour-tests-a (pass 16, over the REVIEW-RESULT.md at HEAD - 683a643c78, the pass-14 review)

The review (verdict FIX-FIRST, plan item 2 alone) carries exactly one finding, F1' - the same manager
decision the second through fifteenth passes owed - and states "No new findings", "no code defect
stands between this job and MERGE", and of the prior report: "The coder's FIX-REPORT (ec7d6b41db)
correctly classifies the fix as a manager decision and declines to fabricate a PLAN-UPDATE or build
the harness un-green-lit on this card-serving box - verified accurate this pass". Of the one partially
coder-shaped move it says: "The pass-14/15 reports' consideration and rejection of the one partially
coder-shaped move (a rows 45-46-only conversion) remains sound". Of the fix it says: "**What would
make this MERGE (one manager act, either path):** (a) a Ken-signed PLAN-UPDATE (or DECISIONS.md
entry) accepting the deferral of rows 45-47 - settling their scope (saguaro.py sits at the repo root,
arguably neither serve/ nor tools/ under item 2's '(the serve/ and tools/ ones)' parenthetical) - and
of the five lints-by-design onto the P1 items 9/11 lint machinery ... Or (b) an explicit green-light
of the bench-pipeline harness as its own job, with EVERY card-touching path in bench()/bench_compare()
mocked ... before any run on this box, and tools.test_maya_bench_compare added to the runnable set".
This pass re-verified F1''s ground facts from the tree rather than taking them on trust - every one
confirmed, details below - found no coder-actionable item among the review's findings and no nit cheap
to fix (N2/N3 "carried waived - no action owed"; the review itself prices the N2 change at "forcing
re-running 128 tests for a consistency note"), and maps every finding to what changed or why not. The
previous FIX-REPORTs are in git history at 1f7afca752 (pass 14), 26ded2b9ae (pass 13), bd0f28b47d
(pass 12), 6dec536421 (pass 11), 640bc762cb (pass 10), 74542c4866 (pass 9), a27fe00361 (pass 8),
4b5a2f1765 (pass 7), df01018dca (pass 6), ccdc34d6e9 (pass 4), 42ce6e6973 (pass 3), a83f195477
(pass 2) and f350a8ba9a (pass 1) - all re-verified to exist this pass by `git rev-parse` (with
03991d8aa7, b047b3ca68, dc7e23a5ab, 91a016e8e7, 159f8f1a57, 48d688cccb, 14d3c799f9, 7b9fc9cc96,
20197785bc, ea9287a376, 683a643c78 and ec7d6b41db, also re-verified); this file replaces the pass-15
content, which lives at ec7d6b41db.

## F1' (major) - rows 45-47 and the five lints-by-design deferred without the required PLAN-UPDATE

**NOT FIXED by this pass - and re-verified from the tree as a manager decision, not coder work.**
The review's own classification: "What would make this MERGE (one manager act, either path)"; "the
coder cannot issue either and the bench harness's card-probing risk on this box is genuine"; the
pass-15 report's identical refusal "verified accurate this pass, including the harness risk" and its
rejection of the rows 45-46-only partial conversion "sound". Each path and each reason, with this
pass's own re-verification:

**Path (a) - a Ken-signed PLAN-UPDATE (or DECISIONS.md entry).** This pass re-verified from the tree:
no PLAN-UPDATE or RCA exists anywhere (git ls-files re-checked, zero matches); ref/DECISIONS.md
carries no entry for this job (header and entries re-read; latest D-039, the unrelated round-4
sign-off); no QUESTIONS-for-ken*.md exists in ref/ (listed). VER-5 at ref/SPEC-saguaro.md:292 - "The
manager records, Ken alone signs; agents and the designer may propose" - and DECISIONS.md's own header
puts unsigned proposals on a QUESTIONS sign-off list, "not entries until signed", so neither a
fabricated signed entry nor an unsigned proposal is the fix the review names; writing one would be
exactly what the prior passes refused ("no fake decision"). The coder cannot issue path (a); only the
manager can.

**Path (b) - the bench-pipeline harness.** The risk is real on this box, re-verified line by line this
pass: saguaro.py is 15,455 lines (wc -l) and bench() (:7656) / bench_compare() (:7886) call
MB.machine_quiet (:7711), S.amd_gpus()/S.intel_gpus()/S.gpus() (:7745, second intel path
S.intel_verdict(S.intel_gpus()) :7750), MB.run_session (:7765, :7936), MB.LearnedState (:7916),
MB.summarize (:7769, :7957) - every cited line re-read this pass and shown to carry the call; a
missed mock among the ~15 module-level ones is a real GPU probe on a card-serving box, which this run
is barred from. Beyond the risk, path (b) as the review states it cannot be satisfied from inside this
job - the review itself says so this pass: "Path (b) as stated cannot be satisfied from inside this
job" - because it requires "tools.test_maya_bench_compare added to the runnable set": that module is
not among the eleven named in REPORT section 3 (the file appears only as row 47 "remains for -b
(same)", REPORT line 72), this run is constrained to the plan-named modules only, so a converted row
47 could not be run or verified and PLAN item 3 ("delete a source-text test only when its behaviour
test exists") could not be honestly satisfied. And the green-light itself ("as its own job") is a
manager act.

**The one partially coder-shaped move - a rows 45-46-only conversion (tools.test_bench being among
the runnable eleven) - considered and rejected again**, as the pass-14/15 reports did and this review
deems "sound": the MERGE condition is all-or-nothing, so a partial conversion changes no verdict; it
still needs the un-green-lit harness with the same card-probing risk; rows 45-47's scope is unsettled
the same way (saguaro.py sits at the repo root, arguably neither serve/ nor tools/ under item 2's
parenthetical - the very question path (a) exists to settle); and it would add a ~15-mock harness
whose card-touching paths cannot be proven mocked to a product tree fourteen review passes verified
byte-identical and green.

**The lints-by-design half (rows 3, 34, 35, 49, 53)** - re-read in REPORT section 1 (lines 21, 59,
60, 74, 78) - is the category error REPORT section 6 item 2 itself moves to the P1 items 9/11 lint
machinery (ref/PLAN-migration.md:132/134/138 re-read this pass), accepted by the review only
"provided Ken's PLAN-UPDATE says so" - which does not exist and which the coder cannot sign.

**The three pins stand, re-read this pass:** tools/test_bench.py:1112-1116
(test_compare_uses_this_builds_builder_not_the_others, over inspect.getsource(maya.bench_compare)),
tools/test_bench.py:1174-1179 (test_the_plain_bench_wires_it_and_removes_the_folder, over
inspect.getsource(maya.bench)), tools/test_maya_bench_compare.py:72-77
(test_compare_gives_every_session_a_fresh_folder); "maya" is saguaro.py in both files
(`import saguaro as maya` at tools/test_bench.py:17 and tools/test_maya_bench_compare.py:18, re-read).

The report therefore states both decision paths for the manager and the review's own MERGE
condition; nothing else in the review owes coder work ("No new findings"; "no code defect stands
between this job and MERGE").

## N2 (nit, carried waived - no action owed)

Untouched, per the review's own waiver ("Waived as in the prior passes"): the three new harnesses'
bare TemporaryDirectory() uses are standard repo-wide practice (589 bare vs 26 dir= across the
serve/ and tools/ tests, per the prior passes' count), self-removing tiny files, and the review
prices the change itself - "would force re-running 128 tests for a consistency note" - which is the
opposite of cheap, so it is not among "the nits that are cheap".

## N3 (nit, carried waived - no action owed)

Untouched, per the review's own waiver: tools/test_update_cli.py:1088's borrow of
build/MAYA-BUILD.json was re-verified by the review itself this pass - the stamp saved and restored
in a finally block, build/ rmdir'd if the test made it, the log unlinked, build/ confirmed absent
after the run. This pass confirms build/ is still absent (ls build -> no such directory). No action.

## What this pass did

Read-only verification of the review's ground facts at 683a643c78 before writing this report (all
inside the worktree, relative paths only): git status clean at start and end; git show --stat on
HEAD - the pass-14 review commit touched only REVIEW-RESULT.md, docs only, so the product tree this
report sits on is byte-identical to the one the review re-ran all eleven named modules against
(`git diff --stat 03991d8aa7..HEAD` empty for serve/qfn_engine.py, serve/server.py, saguaro.py,
tools/maya_bench.py, serve/web/, include/, engines/, src/, configs/, docs/, tools/saguaro/); the
review's range count verified exact (46 commits at its HEAD ec7d6b41db, git rev-list --count; 47 at
this HEAD, the review commit itself); the three getsource pins and both `import saguaro as maya`
lines re-read at the cited locations; no PLAN-UPDATE or RCA anywhere (git ls-files, zero matches);
ref/DECISIONS.md header and entries re-read (latest D-039, unrelated; unsigned proposals are "not
entries until signed"), no QUESTIONS-for-ken*.md in ref/; VER-5/VER-6 at ref/SPEC-saguaro.md:288-293
re-read; saguaro.py's 15,455 lines and all ten cited call sites (:7656, :7711, :7745, :7750, :7765,
:7769, :7886, :7916, :7936, :7957) re-read and shown to carry the call; REPORT section 1's rows
3/34/35/45-47/49/53 and section 3's eleven-module table re-read; ref/PLAN-migration.md items 7/9/11
at :132/:134/:138 re-read; the commit hashes cited across REVIEW-RESULT/FIX-REPORT/prior reviews
re-verified to exist (git rev-parse, all present); tools/saguaro/extract_qfn_engine.py absent and
serve/qfn_engine.py's header re-read ("This file is the source: edit it directly") - and no product
file was touched this pass, so no generator run is due; build/ absent; scratch/ gitignored; the
no-@rule-tag state confirmed (no @rule markers, no spec.lock, no tools/spec/ in the tree - P0 item 1
not landed, so item 2's tag clause stays vacuous). Then this report.

## Test runs

None owed: this pass is docs-only (FIX-REPORT.md), and the product tree is byte-identical to the one
the review re-ran independently at its own HEAD - all eleven named modules, one at a time, CPU-only
with /opt/llm/saguaro/.venv/bin/python (unittest; the venv has no pytest), counts matching REPORT
section 3 exactly (serve.test_read_heartbeat 17, serve.test_dashboard 103, serve.test_read_rate 35,
tools.test_engine_env_names 8, tools.test_setup_clangcl 29, tools.test_tuning_doc 3,
tools.test_bench 80, tools.test_direct_read 6, tools.test_page_check 13, tools.card_tests.
test_page_load 35 + 1 environment-dependent sandboxed-browser skip - the pass-12 run was fully green
with the same tree, tools.test_update_cli 53 - all OK). Re-running them against an unchanged product
tree for a docs-only pass would add no information.

## GPU tests owed to the manager

None from this job or pass: nothing was added, built or run with CUDA/HIP; no engine; no nvidia-smi.
The engine-side pins listed "remains for -b" in REPORT section 1 (rows 1, 2, 6-17, 23-26, 33, 39-41,
48, 51-52, 54) need P1 item 8's gpu::fake / models/fake / saguaro-fake or a card; they are listed
there for -b and untouched. If the bench-pipeline harness (rows 45-47) is green-lit, it must mock
every card-touching path - S.gpus(), S.amd_gpus(), S.intel_gpus() at saguaro.py:7745/:7750,
MB.machine_quiet at :7711, MB.run_session at :7765/:7936, MB.LearnedState at :7916, MB.summarize at
:7769/:7957 - before any run on this box, and tools.test_maya_bench_compare must be added to the
runnable set with it.

Rules checked: none touched (docs-only pass; no @rule tags or spec.lock in the tree - P0 item 1 not
landed, VER-1/VER-3 not engaged; VER-3 checked anyway across the branch's history - no weakening,
no "answered"->"refused"; VER-5/VER-6 plan conformance is the review's finding F1' and this report's
F1' entry). No GPU, no CUDA/HIP build, no engine, no nvidia-smi; no sub-agents; no questions asked;
relative paths only; nothing outside the worktree read, listed or written; no cd, no git stash, no
git add -A; FIX-REPORT.md the only file written and committed; no attribution lines.