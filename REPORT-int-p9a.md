# REPORT-int-p9a - the P9 branches merged onto int-14c

Base: `saguaro/q1-int-14c` = 3e8b7b5176. The plan's three merges, in the plan's order, all landed as two-parent
commits on `saguaro/q1-int-p9a`; the final tree is af4c6e2af8. This report picks up an interrupted first run of
this job (its record survives as the untracked MERGE-STATUS.md / .merge-rc and the logs under scratch/merge/):
the first run did the three merges and the full builds and suites, then stopped before the report; this run
verified every merge, finished the ctest pass (the 11 EXCLUDE_FROM_ALL targets it had left unbuilt), re-ran
every failing test alone, and wrote this report.

## The merges

| # | branch (reviewed tip) | merge commit | what it brings |
|---|---|---|---|
| 1 | saguaro/q1-p9-exec-choose (ad62410272) | 82e5805e58 | runtime/exec: exec::choose - the pure plan (layer split / tensor parallel / expert parallel per card set, the link each step takes, the cost model) + rules.hpp's measured-rule table + choose_test.cpp; the maya_exec_choose INTERFACE lib out of the MAYA_BUILD_TESTS guard |
| 2 | saguaro/q1-p9-exec-comm (531dda67a9) | 2581832566 | runtime/exec: the exec::Comm implementations (NCCL/RCCL, cudaMemcpyPeerAsync/hipMemcpyPeerAsync, the pinned host bounce, NullComm) behind their build flags + comm_test.cpp; the maya_exec_comm INTERFACE lib |
| 3 | saguaro/q1-p9-comm-bench (4198c39749) | af4c6e2af8 | tools/bench/comm_bench: the bench that decides where each engine switches to exec::Comm (sizes.hpp's engine-cited message sizes, bench_core.hpp, the --fake flow) + fake_test.cpp; the comm_bench target with MAYA_COMM_BENCH_CUDA/HIP/NCCL options (all default OFF); the manager's MANAGER-COMPILE-CHECK.md (its sm_75 compile check, run by the manager on mangonel at 386dfe5561 - the plan's one standing FIX-FIRST ground, closed) |

Each tip verified an ancestor of HEAD (`git merge-base --is-ancestor`: yes for all three). The branches stack
(exec-comm cut from exec-choose's tip, comm-bench from exec-comm's), so the merges applied in order exactly as
the plan lists them. No content conflicts: the final CMakeLists.txt diff against int-14c is 89 purely additive
lines (the three libs/targets/tests + the comm_bench options), spec.lock's one line is the p9-comm-bench
branch's PLAT-3 pin (pending: P2 -> the three new test files - a strengthening, per the branch's re-review).
The house agent-file rule was applied at every merge: each branch's own task files (REPORT-p9-exec-choose.md,
REPORT-p9-exec-comm.md, REPORT-p9-comm-bench.md, REVIEW-RESULT.md x3, FIX-REPORT.md) are NOT in the tree -
verified per merge by diffing the merge's change against its first parent with the branch's change against its
merge-base; the only files each merge left out are exactly those task files. MANAGER-COMPILE-CHECK.md IS in
the tree: the plan names it as the manager's record, and it matches no repo_tidy task pattern. No nits to
fold: the branch's re-review 6 (4198c39749's tip) found no finding of any severity.

## The tree vs int-14c

16 files changed, 3808 insertions(+), 1 deletion(-): CMakeLists.txt (+89), spec.lock (1 line),
MANAGER-COMPILE-CHECK.md (+10), runtime/exec/include/saguaro/exec/{choose,comm,comm_impl,device_api,facts,
plan,rules}.hpp (+1230), runtime/exec/tests/{choose,comm}_test.cpp (+835), tools/bench/comm_bench/
{bench_core.hpp,comm_bench.cpp,fake_test.cpp,sizes.hpp} (+1543). Nothing else: no serve/, no engines/, no
existing test touched. serve/qfn_engine.py 0-line diff (serve/ and engines/ untouched, so no
tools/saguaro/extract_qfn_engine.py run owed).

## Build and ctest (CPU-only; this box has no nvcc/hipcc - `command -v` both rc 1)

- configure: rc 0 (Release, Ninja, MAYA_BUILD_TESTS=ON; MAYA_COMM_BENCH_CUDA/HIP/NCCL all OFF - the CUDA
  toolkit is NOT found by CMake here, so the plan's fallback path is the CPU fake_test, exactly as it says;
  the CUDA-side compile is the manager's, recorded in MANAGER-COMPILE-CHECK.md). "maya: pack/full/experts.bin
  absent - the expert parity test is NOT registered" - the usual CPU-box note.
- build: ninja 248/248 rc 0, incl. comm_bench and comm_bench_fake_test (CPU flags).
- ctest first pass (first run's): 89/100 - the 11 "Not Run" are the pre-existing EXCLUDE_FROM_ALL targets
  (ds4_engram_reader_test ... granule_arena_test, all host-only, all present in int-14c's CMakeLists) that the
  first run had not built; the house pattern (REPORT-int-14c) builds them by name.
- ctest this run: the 11 built by name (rc 0), then ctest twice - **100/100 passed, 0 failed** both times
  (scratch/merge-ctest-final.log). The four new p9 tests all pass: exec_choose_test, exec_comm_test,
  comm_bench_fake_test (5.4s), comm_bench_fake (the bench binary's own --fake --iters 5 --warmup 2 run, 12.9s).
- the five generated-file/lint checks + env-switch-table, run by the first run on the merged tree, all rc 0
  (scratch/merge/{no_include_source,layering,stdout_lint,check_hip_compat,check_pre75,env-switch-table}.log;
  layering is warn-only with its three pre-existing edge classes unchanged).

## serve suite (2158 tests, 1106.6s, errors=2, skipped=24 - log scratch/merge/serve-tests.log)

The two errors are the plan's known flaky pair (int-14c's report documents the same two):
- serve.test_load_crash.RealCrash.test_a_direct_start_stands_with_the_crash_page - re-run alone: OK (1.8s)
- serve.test_starting.RealStart.test_a_failed_load_stands_with_the_error_and_offers_the_last_config -
  re-run alone: OK (2.4s; the full-suite error was a 15s TimeoutExpired on the wrapper's wait)

Both OK on the alone rerun; the merge touches no serve/ file, so neither can be a regression of this job.

## tools suite (3361 tests, 817.1s, failures=8, errors=2, skipped=33 - log scratch/merge/tools-tests.log)

Pre-existing, documented in int-14c's report, unchanged by this merge (the diff adds no tools/ test):
- ERROR test_glm_oracle, test_shards - `from glm import Glm5Next (ref/glm.py)`: ModuleNotFoundError, the
  ref/ package is not in this checkout.
- FAIL test_api_doc.test_no_unmapped_route_families - the documented POST /slots/ unmapped family.
- FAIL test_rename_upstream x2 (test_check_passes_over_the_worktree,
  test_internal_tool_check_passes_over_the_worktree) - the documented rename pair.
- FAIL test_repo_tidy.test_no_task_files_tracked - flags the PREVIOUS jobs' force-added task files still
  tracked: REPORT-int-14b.md, REPORT-int-14c.md, docs/REVIEW-LINT.md (the test's own message: "drop them at
  the merge" - see open questions 2).

Load flakes, each re-run alone this run, all OK:
- FAIL test_p40_sweep_disk...test_ctrl_c_trap_removes_every_session_folder - OK alone (documented flake)
- FAIL test_setup_tui.Screen.test_ctrl_c_twice_stops_the_setup_and_the_running_command - OK alone (documented)
- FAIL test_setup_tui.Screen.test_maya_runs_on_the_screen_after_the_setup_and_ctrl_c_stops_it_as_without_it
  - OK alone (documented)
- FAIL test_setup_ling.Steps.test_model_step_checks_the_sha256 - OK alone (0.009s; the full-suite failure was
  a missing SystemExit - a download/sha timing flake). NOT in int-14c's documented set - new here, but the
  merge touches no setup/ling file; see open questions 3.

(The "FAIL: the on arm's mean KL 0.009000..." line in the log is the ds4_w4a8_kl scratch tool's own stdout,
not a test failure - its unittest result line is a pass.)

## GPU work owed to the manager (none run here - no GPU binary, no engine, no nvidia-smi)

1. comm_bench's real card runs (the bench's REPORT items 2-4, per the branch's re-review): mangonel's NCCL
   run, mortar's one-card no-op, Paul's bounce - the card numbers P9 item 3 needs.
2. The toolkit builds of comm_bench on a box with the toolkits: -DMAYA_COMM_BENCH_CUDA=ON (the manager's
   sm_75 compile check already covers the compile side at 386dfe5561), -DMAYA_COMM_BENCH_HIP=ON,
   -DMAYA_COMM_BENCH_NCCL=ON (NCCL 2.29.7 on mangonel per MANAGER-COMPILE-CHECK.md).
3. The pack-derived sizes run (the re-review lists it as owed with the card runs).
4. P9 item 3 (switching the engines one at a time to exec::Comm) - the plan itself says it needs the card
   numbers from comm_bench first; not in this job.

## Open questions for the manager

1. The plan says "REPORT-int-p9a.md untracked"; this run's instructions say to commit the report. I committed
   it (force-added past the shared info/exclude, the house way REPORT-int-14b.md edc1808e66 /
   REPORT-int-14c.md 3e8b7b5176 set). If the intent was to keep it out of history, `git rm --cached
   REPORT-int-p9a.md` drops it - but note repo_tidy then still fails on the three older tracked task files
   (question 2).
2. repo_tidy fails on the previous jobs' tracked task files (REPORT-int-14b.md, REPORT-int-14c.md,
   docs/REVIEW-LINT.md - the last is the review-lint doc, a regex false positive on its name). Dropping them
   at this merge would turn repo_tidy green; left alone as prior jobs' deliberate artifacts. The manager's
   call which way house policy runs.
3. test_setup_ling.Steps.test_model_step_checks_the_sha256 joined the flaky set (passes alone, failed in the
   loaded suite) - not documented in int-14c's report; worth adding to the documented set or hardening.
4. MERGE-STATUS.md and .merge-rc (the first run's scaffolding) are left untracked in the tree, the way
   int-14c left its own; the report supersedes MERGE-STATUS.md's content.

## Rules checked

No GPU, no engine, no nvidia-smi (builds only; the card runs are the manager's list above); worktree
containment - every path read/listed/written relative to the worktree, logs and temp files under scratch/
(the venv python only as interpreter); named-path commits only, never git add -A; no git stash; no sub-agents;
the plan's test modules run one at a time (the suites in the first run, every failure re-run alone here); no
test weakened; serve/qfn_engine.py untouched (0-line diff, no extractor run owed); no attribution lines.