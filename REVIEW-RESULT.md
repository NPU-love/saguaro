# REVIEW-RESULT int-1311c - v1.3.11-rc2 integration

Verdict: MERGE-WITH-NITS

Independent review of `git diff 2b17107757..HEAD` (24 files, +2552/-74; HEAD 5674a83888) against
PLAN-int-1311c.md and REPORT-int-1311c.md, every checkable claim re-verified first-hand against the tree,
the git history and the scratch evidence. No FIX-FIRST finding: the five merges are in and textually clean,
the plan's conflict rule holds after the coder's one fix, the failed checks are listed-not-fixed per the
plan's rule, and no test was weakened or turned from answered to refused. One new trivial nit (the design
doc's line cites are stale in the merged tree) plus the inherited items and observations below. No GPU work
of any kind was done or run here: no CUDA/HIP binary, no engine, no nvidia-smi; the plan names no test
modules, so none were run (the one tool check below is the generated-table verifier, read-only).

## What was verified, and how

**Merge structure.** The five merge commits (6c3bcf6b8f sm61, f7bea5a619 root-ckpt, 07c0a81ef1 bench-gen,
e900d35bfa spec-pipe, 492ce01293 stop-save) each have the documented branch tip as second parent; all five
tips (5954381d9e, 0f016a464a, f357dd89a3, 1282527da1, 84c8a61419) are ancestors of HEAD; the base
2b17107757 is the rc1 commit (int-1311b's tip). No conflict markers in any tracked file (git grep, rc=1).
The branch agent task files (REPORT-sm61-*, REPORT-root-ckpt-batch, REPORT-bench-gen-batch,
REPORT-port-spec-pipe, FIX-REPORT.md, the branches' REVIEW-RESULT.md) were kept out at the merge: the only
task-pattern file tracked is REPORT-int-1311c.md itself (the report's own commit, disclosed - see plan
conformance item 5). PLAN-int-1311c.md and REVIEW-BRIEF.md stay out via the shared exclude.

**Both-sides files are clean auto-merges.** Recomputed with `git merge-file` (the int-1311b method): all
eight both-sides files are byte-identical to a clean 3-way merge at their merge commit - CHANGELOG.md at
f7bea5a619 and at e900d35bfa, docs/SETTINGS.md, engines/qfn/src/core/verify.cpp,
engines/qfn/src/program/generate.cpp, serve/env_switches.py, tools/test_repeatable_switches.py at e900d35bfa,
engines/qfn/CMakeLists.txt at 492ce01293 (all rc=0, no conflict hunks). Single-owner files are byte-identical
to their branch tips (checked per file). The merged verify.cpp carries the rc1-lineage session_backed_cells
bound (verify.cpp:4768-4775) AND the spec-pipe state (spec_wait_commits :5092, spec_spans :5101, spec_commit
:5118, spec_rollback :5179, ~Verifier's spec_gdn_/spec_tail_/spec_hist_ frees :770-772); the merged
generate.cpp carries 8 root_scan/root_boundary references and 22 SAGUARO_SPEC_PIPE references (the report's
exact counts), and every added line of both branches is present (multiset check: root-ckpt 121/121,
spec-pipe 219/219, session_backed 11/11 missing none). Structural invariants unchanged from rc1: #if/#endif
169/169 (generate.cpp) and 58/58 (verify.cpp), brace depth 1 and 0 (the depth-1 string-literal brace is
pre-existing, identical to rc1).

**CHANGELOG conflict rule (the plan's). Holds after b40b91c297.** The diff against rc1 is pure insertions
(zero deleted lines), both hunks inside the 1.3.11 section; the 1.3.11 section carries twelve bullets (the
base's nine plus sm61's, root-ckpt's and the spec-pipe one, last); the released `### Saguaro 1.3.10
(2026-12-16)` section is byte-identical to rc1; the moved spec-pipe bullet is byte-identical to the
saguaro/q1-port-spec-pipe branch's copy (15 lines, compared). The coder's diagnosis is right: the port-spec-pipe
branch carries its own `### Saguaro 1.3.10 (unreleased)` from the pre-rc1 base (aaf9e5805a), and the auto-merge
mapped the bullet into the released 1.3.10 section's end; the fix is a pure relocation.

**Feature-OFF byte-identical paths.** spec-pipe (off by default): the startup line is behind the env read
(generate.cpp:7420-7433 - silent when the env is unset), the batch summary's SPEC_PIPE line and the
stage-by-rows loop are behind `if (spec_pipe)` (:20274-20284, the fix-pass gates), the verdict/launch/regroup
branches all key on the same const (:19301, :19505-19536, :19663-19680, :19763, :19781, :19798, :19910,
:20050-20126, :20244); the two ERR printfs (:19514 region) are reachable only when on and ride the engine's
existing ERR channel the bench already parses. root-ckpt: the batch admission's root save is gated
(o.prompt_cache > 0 && j.resume == 0 && j.turn_at > 0, generate.cpp:22347-22349) and root_scan's own gates
(root_boundary.hpp:90) are identical to the pre-refactor solo code (diffed against rc1's inline scan at
rc1 generate.cpp:28048-28056: same gates, same loops, same bounds - the solo refactor is faithful); the
sm_61 table change is the intended #16 default change on P40 only (the sm_75 table still carries the row -
arch_kernel_map_test.cpp:125 pins it at 9); bench-gen changes nothing for an engine that did not say
batch_slots= (maya_bench.py:775, :1068); stop-save is test-only (CMakeLists + one test file, no production
code). sm61's dev_class code is untouched (native_mmvq.cu:1324-1327 comment-only).

**Locks, threads, stdout.** No new mutex/lock/atomic/thread in any production file of the diff (grep over
the added lines; the only <thread>/<atomic> includes are the stop-save test's). The bench's gen_batch is
sequential subprocess I/O (maya_bench.py:801-870). New engine output is stderr-only and gated (above); no
new stdout surface when any feature is off, so no interleaving change.

**Generated files.** serve/qfn_engine.py and serve/server.py are byte-identical to rc1 and absent from the
diff; in this tree qfn_engine.py IS the hand-written source and the generator is deleted (docs/DIVERGENCE.md
item 2, :716-717; tools/saguaro/extract_qfn_engine.py and engines/qfn/serve/ do not exist), so the extract
rule is moot and honoured. The merge's only serve/ file is serve/env_switches.py (+9 names, pure insertion,
:1794-1802, matching the nine getenv literals at generate.cpp:7406-7417); `python3
tools/gen_env_switch_table.py --check` passes at HEAD (rc=0) - the table matches the source. The rc1-lineage
switches the spec-pipe branch never saw are intact in the merged table (the --check is bidirectional).

**Tests really exercise the change.** root_batch_test.cpp (20 checks) runs the real pure functions
(root_scan, leading_run_end, root_length, admit_turn_cut, message_checkpoint_boundary) over the reporter's
6.3K/10K shapes, both switch semantics, the save/pin agreement and the folded shape; stop_save_backlog_test
(626 checks) models the serve loop's save decisions over the real session_dir code; nv_defaults_test.cpp:54-59
and arch_kernel_map_test.cpp:122-123 pin the five-row sm_61 table, the row's absence and the re-read;
test_spec_pipe_rollback.py (19 tests) models the rollback state off-card and pins the shipped source's shapes
including the cardrun.max_context_of regression (:469-473 - the tool's own max_context_of at
tools/card_tests/spec_pipe_exact.py:81, called at :147; the card tool's two regexes match the engine's print
sites exactly, generate.cpp:7422/:7426 vs :20275); test_bench.py's BenchBatchRequests (:876-1036) speaks the
compiled engine's lines word for word, refusal included, and reproduces the reporter's warm-up failure.
Nothing answered->refused, no assertion weakened: the one changed assertion (test_bench.py:1071,
(8,40)->(1,40)) is forced by the intended #18 path change - the decode request now rides BGEN and MOCK_QFN's
slot 0 ends at its admission with produced=1 (tools/test_bench.py:644-666) - the assertion stays exact and
the comment explains it.

**Failed checks - the plan's rule applied correctly.** MERGE-STATUS.md (the script's artifacts, untracked):
configure/build/ctest/check_hip_compat/check_pre75/env-switch-table PASS; serve-tests FAIL (errors=2 of
2060) and tools-tests FAIL (7F/2E of 3008). All eleven failing tests are either int-1311b's disclosed state
(the glm_oracle/shards loader errors with ref/ absent, test_api_doc.test_no_unmapped_route_families, the
three test_rename_upstream.RealTree checks - six) or the five-test timing-flake family int-1311b's script run
hit identically (serve.test_load_crash + serve.test_starting 15 s waits, test_p40_sweep_disk + the two
test_setup_tui Ctrl+C/screen - REPORT-int-1311b.md:43-47 names the same five), each passing on an individual
re-run at HEAD (logs under scratch/int1311c/, all present and matching the report's numbers: 1.8/2.8/0.02/
3.0/4.8 s, test_update 31 OK, docs_new_engines 7 OK, root_batch_test 20 OK, stop_save_backlog_test 626 OK).
None of the eleven is a module the merge touches. Nothing was fixed for them - correct per the plan.

**No out-of-repo paths, no secrets.** Scanned the added lines: no absolute paths outside the repo, no
keys/tokens/passwords (the one "api_key" hit is a docstring saying the card tool uses none). The card tool
takes its paths from CLI args and writes under --out; the stop-save test writes under temp_directory_path()
with the documented TMPDIR=scratch convention. No attribution trailers (Co-Authored-By / Claude-Session /
Assisted-by) in any commit of the range - the single grep hit is a review commit's own "no ... lines"
disclosure sentence.

## Findings by severity

FIX-FIRST: none.

Nits (new, this review):

- N1 (trivial, doc-only) DESIGN-spec-pipe-ncards.md:5-7,15,17,25,65,115,183 cite generate.cpp/verify.cpp
  line numbers that were accurate on the spec-pipe branch but are stale in the merged tree: the gate at
  :7236 is now generate.cpp:7406, the verdict at :18926 is now ~:19505, sp_pick at :19470 is now :20049,
  the last-stage verdict at :18559 has drifted; the verify.cpp range :5088-5210 is near-accurate (now
  :5092-5210+). Inherent to merging a doc whose cites were branch-local; a future N-card reader should grep
  SAGUARO_SPEC_PIPE rather than trust the numbers. No behaviour impact.

Inherited (from the branch reviews, not from this merge - listed so they are not lost, matching the report's
open questions):

- root-ckpt review N1: root_at missing from align_grid's cut set (a rare duplicate checkpoint at root_at
  under a non-default grid knob; the one-liner follow-up the review suggested).
- root-ckpt review N2: the CHANGELOG's "today's batch path unchanged" clause holds for the reporter's shape
  only - past the 2,048 floor, SAGUARO_CACHE_ROOT_RUN=0 now saves a first-boundary root the rc1 batch path
  never saved (the plan's "port as-is, same switch" line mandates it, root_batch_test pins it, the report
  discloses it).
- spec-pipe review nit 8: the copy prompt's arm carries the unverified mechanism assumption; settled only
  by the card run.
- sm61 review N1: the "+0.0 to +1.3 %" comment range in nv_defaults.cpp is off one evidence cell
  (EXPERT_V2K=0 is -0.2 %).

Observations:

- The merged engine C++ has never been compiled - the integration's real exposure, disclosed accurately
  (REPORT open question 1, GPU list item 1) and owed to the manager by the plan's own scripted-merge scope
  (no nvcc in this worktree; the CPU-only configure skips the qfn sub-build; the spec-pipe port was in this
  state on its branch - its review: "the build ... owed to the manager"). What can be checked without a
  compiler was checked here and is as clean as it gets (merge structure section above): byte-identical
  auto-merges, both intents verbatim, structural invariants unchanged. The clean auto-resolution is not a
  compile - the manager's build is the real gate.
- test_no_task_files_tracked (tools/test_repo_tidy.py:12, TASK regex) will flag REPORT-int-1311c.md at this
  tree until the rc final commit untracks it - the report discloses exactly this, and 2b17107757 did the
  same for the rc1 reports; the drop belongs to the release owner (house pattern, aaf9e5805a's description).
- The bench-gen and stop-save branches carry no review commit on the branch itself (the plan says all five
  were reviewed, Ken 12-17 - reviewed outside the branch trees). This review covered both diffs directly:
  maya_bench.py's gen_batch routing/BRA-0 terminal handling and test_bench.py's fake-engine tests are sound
  (the refusal raise, the BADM 0 ram/solo raise vs terminal split, the decode_ms>0 guards at :129/:157 keep
  the zero-token edges from dividing); stop-save is a single test commit (84c8a61419) over the real
  session_dir code - the plan's "(#17 stop-save fix)" describes the branch's subject, the branch's
  deliverable is the test, and the report says so plainly.
- The five timing flakes are load artifacts on a box serving other work (the report's open question 2
  agrees; the wait budgets are the place if the manager wants them gone for good - not this integration).

## Plan conformance (the plan's items, each done or missing)

1. **Base: int-1311b (= v1.3.11-rc1)** - DONE. The diff's base 2b17107757 is the rc1 commit, int-1311b's
   tip; every merge's first parent chains from it.
2. **Merge the five reviewed branches** (sm61-q8rows1-off, root-ckpt-batch, bench-gen-batch #18,
   port-spec-pipe #17, stop-save-backlog #17) - DONE. Five merge commits, all five branch tips ancestors of
   HEAD, each branch's content present (per-file byte-identity / auto-merge verification above).
3. **Conflicts keep both intents (CHANGELOG: both bullets in the 1.3.11 section)** - DONE. Eight both-sides
   files byte-identical to clean auto-merges; the one violation the auto-merge created (the spec-pipe bullet
   landing in the released 1.3.10 section) was found and fixed by the coder (b40b91c297, pure relocation,
   byte-identical to the branch's bullet); after it the rule holds (twelve bullets, pure insertions, 1.3.10
   byte-identical - verified).
4. **A check failing also on int-1311b is listed, not fixed** - DONE. The script's two failed checks are
   listed per test in REPORT-int-1311c.md with individual re-run evidence; all eleven failing tests are
   int-1311b's disclosed state or its script-run flake family; no code was fixed for them (the only code
   change of the run, b40b91c297, is item 3's conflict rule, not a check fix).
5. **REPORT-int-1311c.md untracked** - DEVIATION, disclosed, not FIX-FIRST. The report is committed
   (5674a83888, force-added past the shared info/exclude by named path - the house way). The substance of
   the item (the report exists for the manager) is met; the tracking state follows the run instruction
   ("until the report is committed") and the documented house pattern - aaf9e5805a describes it as "the
   integration commits its report, the final commit untracks it", int-1311b took the same course
   (bc098bcf74) and the manager accepted it as a disclosed deviation (review 4cc4fce4e6, in this tree's
   history; the root-ckpt and sm61 reviews in this range treated it identically). The untracking belongs to
   the rc final commit (the release owner's job, per 2b17107757's pattern), and the report discloses that
   test_no_task_files_tracked will flag its own file until then. Flagged here for the manager to overrule;
   not a missing or deferred item, so not FIX-FIRST under the brief's rule.

No PLAN-UPDATE or RCA files exist in the tree or are named by the plan (checked).

## GPU work left to the manager (the report's list - verified accurate, nothing owed here)

1. The engine build on a card box - the merged engine C++ (generate.cpp with root-ckpt + spec-pipe combined,
   verify.cpp, nv_defaults.cpp, native_mmvq.cu) has never been compiled; this is the integration's real gate.
2. spec-pipe (#17, opt-in): the start line on each box (ACTIVE / not taken + reason), spec_pipe_exact.py on
   mangonel's two-card arm (byte-identical answers, kept rate), the tok/s A/B and the no-regression arms,
   the watch items (no stage-by-rows lines on the off arm; the copy prompt's arm settles inherited nit 8).
3. root-ckpt-batch (#26): the reporter's three new chats at --parallel 8 and 1 ("N reused" ~= the system
   prompt's length where they showed 0, the 10K row's reuse kept), the speed arm (ROOT_RUN off byte-identical
   to rc1, on showing the saved re-read in chats 2/3's TTFT).
4. sm61-q8rows1-off (#16): the confirming P40 A/B, the two opt-in routes, the optional T4 pin, other quants'
   writing A/B if wanted.
5. bench-gen-batch (#18): the reporter's repro on the 2x T4 box (the bench past the warm-up, real decode
   numbers, the several-at-once section measured), the issue's second setup, --bench --compare/--bench-smoke,
   the CI lane's t1.py, the engine log watched for the refusal shapes.
6. stop-save-backlog (#17): none owed (the CPU-only test passes on the merged tree, 626 checks); optionally
   the real #17 shape on a card box.

## Rules checked

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md and tools/review_lint.py absent from the worktree).

## Disclosures

- Read-only review: no code edited; REVIEW-RESULT.md is the only file written (named-path force-add past the
  shared info/exclude that names it at line 42 - git's own check-ignore output, the house way; no git add -A).
- No test modules run: the plan names none, and the instruction is to run only plan-named modules. The one
  tool run is `python3 tools/gen_env_switch_table.py --check` (read-only generated-table verification, the
  brief's generated-file item). No GPU, no engine, no CUDA/HIP binary, no nvidia-smi.
- MERGE-STATUS.md, .merge-rc and scratch/int1311c/ (the coder's evidence) were read inside the worktree;
  the shared exclude's path appears only in git's own check-ignore output. Relative paths only; no cd;
  no git stash; no pkill -f/pgrep -f; no sub-agents; no questions asked; scratch only under scratch/
  (scratch/review-int1311c/ for this review's temp files); no Co-Authored-By / Claude-Session /
  Assisted-by lines in the commit.