# REVIEW-RESULT - int-p9a (the P9 branches merged onto int-14c)

MERGE-WITH-NITS

Read-only review of `git diff 3e8b7b5176960ff6710d7672a40cd6d36ea4d447..HEAD` (17 files: the report's 16 +
REPORT-int-p9a.md itself; 3930 insertions, 1 deletion - the spec.lock pin rewrite) against PLAN-int-p9a.md and
REPORT-int-p9a.md. No blocking finding: the three merges are clean two-parent commits landing the reviewed tips
in the plan's order, the merged content is byte-identical to the branch tips (below), the tree is purely
additive over int-14c, every claim in the report that I could re-check re-checks out (including a fresh
CPU-only build + ctest pass run by me), and the four new tests really exercise the change. Three observations
(O1-O3), none blocking, all for the manager's awareness.

## What I verified myself (relative paths, CPU-only, one test module at a time)

- **The merges, in the plan's order, land the reviewed tips.** 82e5805e58 (parents 3e8b7b5176 + ad62410272),
  2581832566 (82e5805e58 + 531dda67a9), af4c6e2af8 (2581832566 + 4198c39749); `git merge-base --is-ancestor`
  rc 0 for all three tips. The branches stack (exec-comm's base is exec-choose's tip, comm-bench's is
  exec-comm's - verified by the merge-bases), so the ordered merges carry everything.
- **No evil merge.** `git diff 4198c39749..HEAD` shows NO change under runtime/exec/ or
  tools/bench/comm_bench/: the merged library, tests and bench are byte-identical to the reviewed comm-bench
  tip (which stacks the other two branches' content). The only branch-tip files not in HEAD are the task files
  (FIX-REPORT.md, REPORT-p9-*.md, REVIEW-RESULT.md - the house agent-file rule, the plan's "remove task files
  from the tree"), and HEAD's other content is int-14c's own (serve/, wire/, tuning/, ...), kept by the merges.
- **Feature OFF unchanged / byte-identical paths.** The CMakeLists.txt diff is 89 purely additive lines
  (CMakeLists.txt:290-352 the two INTERFACE libs + the comm_bench target with MAYA_COMM_BENCH_CUDA/HIP/NCCL
  all `option(... OFF)`; :2368-2393 the four test entries under MAYA_BUILD_TESTS). No CMakeLists under
  engines/, src/, serve/, tests/ or tools/ links maya_exec_choose or maya_exec_comm (grep rc 1), so no existing
  build path changes; comm_bench is a new executable. `find_package(Threads REQUIRED)` is the only new
  top-level configure statement (CMakeLists.txt:322) and configure succeeds (the coder's log, rc 0).
  serve/, engines/ and every existing test file: untouched - the 17-file name-only listing confirms it.
- **Generated files.** serve/qfn_engine.py, engines/qfn/serve/server.py, tools/saguaro/extract_qfn_engine.py:
  0-line diff (not in the name-only listing) - no extractor run owed. tools/gen_env_switch_table.py --check
  rc 0 re-run here (and a plain run wrote serve/env_switches.py byte-identical - git status clean).
- **Locks / threads / stdout.** No mutex or lock in any new file (grep rc 1): the bench's concurrency is
  atomics-only (bench_core.hpp:308-315), the workers never print (every printf in bench_core.hpp is at :623-639,
  the single-threaded report path), the init-timeout path detaches and marks (bench_core.hpp:344-356), the
  fail path joins bounded at 60 s and detaches on overrun (:363-371, join_bounded :422-437), and the detached
  case leaks the group AND the backend in never-freed heap vectors (bench_core.hpp:748-749, 786-792) - the N1
  fix reads sound and matches its review. The exec headers are header-only and pure (no threads, no I/O).
- **Tests that really exercise the change, re-run here:** exec_choose_test 1744 checks OK rc 0,
  exec_comm_test 157 checks OK rc 0, comm_bench_fake_test 561 checks OK rc 0 (the 557->561 growth matches the
  O12 fix), `ctest -R comm_bench` 2/2 (16.76 s), full `ctest` **100/100 passed** rc 0 (73.84 s,
  scratch/review-ctest-full.log) on the current build (ninja "no work to do" - the tree is what was built).
  The counts match REPORT-int-p9a.md exactly. The tests pin the change: the five topologies, the rule rows,
  the pick agreement, the bounce chunking, the JSON keys, the size table against the engine code it cites
  (sizes.hpp; I re-checked three citations line-exact - program/generate.cpp:4161, src/ds4/ds4_model.cu:28222,
  src/ds4/ds4_kernels.cuh:22 - all accurate).
- **The manager's compile check is in the tree and is the manager's.** MANAGER-COMPILE-CHECK.md is
  byte-identical to the branch's d478940e6a version; it records rc 0 for all three sm_75 configurations at
  386dfe5561 - the branch's standing FIX-FIRST ground is closed by the manager's own record, as the plan says.
  nvcc/hipcc absent here (command -v both rc 1, re-verified), so the plan's fallback (the CPU fake_test) is
  the path this box can take, and the report takes it.
- **No test weakened.** The only existing file touched is spec.lock:114 - PLAT-3's line goes from
  `pending: P2` to the pin's three new test files, a strengthening (the VER-1-legal pending shrink the
  exec-choose review set precedent for); no answered test became a refusal; the pin is not verifiable by
  trace.py here (ref/ is not in this checkout - pre-existing, the branch reviews recorded the same).
- **The suite logs match the report.** scratch/merge/serve-tests.log ends `Ran 2158 tests in 1106.610s,
  FAILED (errors=2, skipped=24)` and tools-tests.log `Ran 3361 tests in 817.059s, FAILED (failures=8,
  errors=2, skipped=33)` - the report's figures line-for-line; the repo_tidy failure it quotes names exactly
  the three older files (tools-tests.log:2052); the six rerun-*.log flake re-runs all end OK; the five
  lint/generated-file logs carry the claimed results. I did NOT re-run the two python suites (the diff
  contains no python file, so neither can regress from this change; the logs are the record) - noted for
  completeness.
- **No paths outside the repo, no secrets.** The diff's only absolute paths are inside MANAGER-COMPILE-CHECK.md
  (the manager's own record of the manager's own box) and code comments citing repo-relative engine files; no
  credential-shaped string anywhere in the added lines.
- **Commits are named-path, no attribution lines.** d73da7c373 (the report) and the three merges touch only
  the files the report names; no Co-Authored-By / Claude-Session / Assisted-by trailers in the range.

## Findings by severity

No finding of high or medium severity. None of low severity either - three observations:

- **O1 - the report's "no nits to fold" covers only one of the three branches; the other two's final reviews
  each recorded three nits, none of which the reviews owed folding.** REPORT-int-p9a.md:27-28 cites re-review 6
  (comm-bench, 4198c39749: no finding of any severity) but not the final reviews of the other two branches:
  ad62410272's REVIEW-RESULT N1-N3 and 531dda67a9's REVIEW-RESULT N1-N3. Each of those six was adjudicated by
  its own reviewer as not owed at merge time - choose N2 (peer-tier cost charges the 0.45 share when no expert
  moves, choose.hpp:374-377) says "not owed now"; comm N1 (collectives reachable only through the Nvlink kind,
  comm_impl.hpp:298-300 + comm.hpp:137) says "a flag for the manager and item 3 rather than a conformance
  failure"; the rest are report-tracking/cosmetic - so the plan's "fold any nits in as separate commits" has
  nothing to fold under those adjudications, and I read the row as done (below). The manager should carry the
  two substantive ones forward: comm N1 MUST be answered when P9 item 3 wires a TP all-reduce through a Comm
  (make_comm builds NcclComm only for Nvlink, so on mangonel/Paul the pick has no collective), and choose N2 is
  a one-liner when item 2/3 next touches choose.hpp.
- **O2 - committing REPORT-int-p9a.md makes it the fourth file test_repo_tidy flags.** The report's open
  question 1 (REPORT-int-p9a.md:105-106) says repo_tidy "then still fails on the three older tracked task
  files" - after d73da7c373 the test's pattern (tools/test_repo_tidy.py:12 matches REPORT-*.md) also flags
  REPORT-int-p9a.md itself, so the failure is four files, not three. Same house pattern as the previous jobs
  (REPORT-int-14b/14c committed past the shared info/exclude, which names REPORT-*.md), disclosed, and the
  plan's own "REPORT-int-p9a.md untracked" is that exclude - this run's instructions required the report be
  committed, which is what happened. The manager's policy call (report open question 2) covers the lot; the
  wording of O2's count is the only inaccuracy.
- **O3 - MERGE-STATUS.md and .merge-rc left untracked in the tree** (REPORT-int-p9a.md:113-114, disclosed;
  the int-14c precedent). git status shows exactly these two untracked - the tree is otherwise clean. Fine as
  disclosed; the manager may want them dropped like the task files.

## Plan conformance

PLAN-int-p9a.md (prose; its items enumerated as the reviews of this plan's family do). The plan names no
PLAN-UPDATE or RCA as binding (none exists in the tree or the range).

| # | PLAN item | status |
|---|---|---|
| 1 | merge saguaro/q1-p9-exec-choose (reviewed tip ad62410272) | done - merge 82e5805e58, tip an ancestor of HEAD, content identical to the tip |
| 2 | merge saguaro/q1-p9-exec-comm (tip 531dda67a9) | done - merge 2581832566, tip an ancestor, content identical |
| 3 | merge saguaro/q1-p9-comm-bench (tip 4198c39749), its sm_75 compile check run by the manager (MANAGER-COMPILE-CHECK.md on its branch) | done - merge af4c6e2af8; MANAGER-COMPILE-CHECK.md in the tree, byte-identical to the manager's d478940e6a record, closing the branch's standing ground |
| 4 | fold any nits in as separate commits | done - nothing owed to fold under the reviewers' own adjudications of the six recorded nits (see O1 for the two the manager should carry into item 3; the report's justification line under-covers, O1) |
| 5 | resolve conflicts against int-14c keeping both | done - no content conflicts arose; verified both sides kept: the branch content is byte-identical to the tips and int-14c's own content (serve/, wire/, tuning/, the CMakeLists context) is intact (the 4198c39749..HEAD diff shows only the task files and int-14c's content) |
| 6 | build incl. the comm_bench target, -DMAYA_COMM_BENCH_CUDA=ON if CMake finds the CUDA toolkit, otherwise the CPU fake_test | done - no nvcc/hipcc on this box (rc 1, re-verified), so the plan's fallback path: configure rc 0 with all three options OFF, ninja 248/248, comm_bench + comm_bench_fake_test built (build current, "no work to do", re-verified here); the CUDA compile side is the manager's, per the plan's own parenthetical |
| 7 | ctest | done - re-run here: 100/100 passed rc 0 (scratch/review-ctest-full.log); the report's 100/100-twice claim matches its logs |
| 8 | serve suite | done - the report ran it (2158 tests, the 2 documented flaky errors both OK on alone re-runs, logs verified against the report's figures); not re-run by me - the diff contains no python file |
| 9 | tools suite | done - the report ran it (3361 tests, the documented pre-existing set + 4 load flakes all OK alone, logs verified); not re-run by me, same reason |
| 10 | remove task files from the tree | done - no branch task file tracked (git ls-files: no REPORT-p9-*/REVIEW-RESULT/FIX-REPORT match); the house rule verified per merge; MERGE-STATUS.md/.merge-rc untracked as disclosed (O3) |
| 11 | REPORT-int-p9a.md untracked | done as this run's instructions require - committed (d73da7c373, force-added past the shared info/exclude that names REPORT-*.md, the house way REPORT-int-14b/14c set), disclosed in the report's open question 1; the plan's "untracked" is that exclude; see O2 for the repo_tidy count |
| 12 | P9 item 3 (switching engines) NOT in this job - needs comm_bench's card numbers first | done - not done, correctly; the report lists it under the GPU work owed to the manager (REPORT-int-p9a.md:97-98) |

No item absent, none left to a later round by the coder, no test changed from answered to refused, no weakened
assertion (spec.lock:114's pin is a strengthening).

## GPU work owed to the manager (none run here - no GPU binary, no engine, no nvidia-smi)

1. comm_bench's real card runs: mangonel's NCCL run, mortar's one-card no-op, Paul's bounce - the card numbers
   P9 item 3 needs (the bench binary is built here; only the cards are missing).
2. The toolkit builds of comm_bench where the toolkits exist: -DMAYA_COMM_BENCH_CUDA=ON (the sm_75 compile side
   is already covered by MANAGER-COMPILE-CHECK.md), -DMAYA_COMM_BENCH_HIP=ON, -DMAYA_COMM_BENCH_NCCL=ON
   (NCCL 2.29.7 on mangonel per that record).
3. The pack-derived sizes run (with the card runs; keep --size IDs printable-ASCII-adjacent per the O12 fix).
4. P9 item 3 itself - the engine switches - after the card numbers land, answering comm N1 (O1) in the wiring.

Rules checked: PLAT-3, PLAT-5, VER-1, VER-3, ARCH 6 (SPEC-saguaro.md absent from this worktree - ref/ is not in
the checkout; rule ids cited from spec.lock and the branch reviews' precedent, as those reviews did).

REVIEW-RESULT.md the only file written and committed (force-added past the shared info/exclude line 42 that
names it, the house way); no code edited; no GPU, no engine, no nvidia-smi; no path outside the worktree read,
listed or written (the venv python only as interpreter); scratch files under scratch/; relative paths only; no
cd, no git stash, no git add -A; the plan's test modules run one at a time; no sub-agents; no questions asked;
no attribution lines.