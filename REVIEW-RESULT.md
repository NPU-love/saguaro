# REVIEW-RESULT.md - review of git diff 02cdfa7147..HEAD (int-1311e) against PLAN-int-1311e.md / REPORT-int-1311e.md

VERDICT: MERGE-WITH-NITS

The diff is one commit (24db349ea2) adding REPORT-int-1311e.md and nothing else - no code, test, doc or build
file changed in this run. Every material claim in the report was re-verified first-hand below. The two nits are
report-wording inaccuracies; neither affects the tree. Nothing blocking.

## What the diff is

- `git diff --stat 02cdfa7147..HEAD`: REPORT-int-1311e.md +154, the only file. `git status`: MERGE-STATUS.md and
  .merge-rc untracked, as the plan asks.
- The plan's merge (saguaro/q1-hip-hide-igpu, 8422aebebd) is indeed already in the base:
  `git merge-base --is-ancestor 8422aebebd 02cdfa7147` -> yes, and MERGE-STATUS.md itself records
  "already-in saguaro/q1-hip-hide-igpu". The merge is a no-op; the coder was right not to make one.
- The merge's content is sound (reviewed here since the plan required it): `pick_hip_devices`
  (serve/qfn_engine.py:4541) now hides chips the build has no code for even when device 0 is already a good
  card (:4552-4559); the early-outs at :4567-4575 leave every non-HIP / no-probe / named-card start untouched,
  so feature-OFF behaviour is byte-unchanged (this run's diff is report-only anyway). CMakeLists.txt's stock HIP
  BUILD_COMMAND gains `strata-device` (the probe the automatic choice runs). serve/test_pick_hip_devices.py's 8
  tests really exercise the change - e.g. test_igpu_without_code_behind_the_card_is_hidden pins ([0], None),
  which the pre-merge code would have answered (None, None). I re-ran the module: 8/8 ok.
- No generated-file issue: this run edited no code, and serve/qfn_engine.py's change is the branch's own commit.
  The generator rule is moot here - engines/qfn/serve/server.py and tools/saguaro/extract_qfn_engine.py are
  absent from this tree (verified).
- No locks, threads or stdout-interleaving surface added by this run (no code). The merge's one print change
  (serve/qfn_engine.py:4589) is a single flushed line.
- No paths outside the repo, no secrets in the diff (the report names only the permitted
  /opt/llm/saguaro/.venv/bin/python). Commit 24db349ea2 carries no Co-Authored-By / Claude-Session /
  Assisted-by trailer (the commit body mentions those names only to state they are absent).

## Verification runs (mine, CPU-only, one at a time; the plan's named modules)

- `serve.test_pick_hip_devices` - Ran 8 tests, OK.
- `serve.test_load_crash` - Ran 18 tests, OK, including RealCrash.test_a_direct_start_stands_with_the_crash_page
  (the plan's first named flaky test).
- `serve.test_starting.RealStart.test_a_failed_load_stands_with_the_error_and_offers_the_last_config` - ok
  (the plan's second named flaky test). Both agree with the coder's rerun note (report section 3).

## The report's verification claims, checked against its logs (scratch/int1311e/, scratch/merge/)

- configure rc 0 (configure.log), ninja 206/206 (build.log), the 11 EXCLUDE_FROM_ALL tests 23/23
  (build-excl.log), ctest 86/86 with the scripted merge's 11 "Not Run" names matching one for one
  (ctest.log vs scratch/merge/ctest.log), serve 2068 OK skipped=24 (serve-tests.log; the 8
  test_pick_hip_devices lines and both flaky tests' "ok" found in it), tools 3008 with failures=5 errors=2
  (tools-tests.log).
- The tools 5+2 are a strict subset of the scripted merge's 9+2 (diffed the two logs; the four that did not
  reproduce are exactly the flaky ones the report names - test_p40_sweep_disk ctrl-C trap, test_setup_ling
  sha256, two test_setup_tui). Since MERGE-STATUS.md shows the scripted merge ran on the base with the branch
  already in, the base's own failures are identical - "none a merge artifact" is proven, not just argued.
- The pre-existing-cause traces spot-check: eb2dfd09fc (the /slots/ route, serve/server.py:10511, no
  docs/USING.md row) and df7ac3d323 are ancestors of the base; ref/ is absent (the two ERROR tests' sole
  cause); test_no_task_files_tracked flags the disclosed pre-existing task-file pattern.

## Plan conformance (PLAN-int-1311e.md - every requirement, done or missing)

1. Merge saguaro/q1-hip-hide-igpu (8422aebebd) onto int-1311d - DONE: the branch tip is already an ancestor of
   the base (verified), nothing missing; recorded in commit 24db349ea2 and report section 1.
2. The CHANGELOG bullet kept in the 1.3.11 section with the others - DONE: CHANGELOG.md:24, the first bullet of
   the section; the diff of the file against the branch tip is insertions-only (later int-1311 work added the
   others above/below it - see N1 on the report's wording).
3. Full CPU verification - configure + build (ninja) + ctest - DONE, CPU-only (logs above; the 11 tests the
   scripted merge left unbuilt were built and passed). The "stock CUDA 13.1 sm_75 flags" parenthetical was not
   used - a disclosed deviation, see O1; I judge it acceptable, not a missing item: all five named steps
   (configure, build, ctest, serve suite, tools suite) ran, and the plan's own frame is "the full CPU
   verification".
4. The serve suite - DONE: 2068 tests, OK (skipped=24).
5. The tools suite - DONE: ran; the 5+2 failures classified with evidence and reported, not fixed - which is
   what the plan prescribes ("any other failure ... otherwise report it"); none is a merge artifact (proved
   above).
6. The known-flaky serve tests: rerun once, note - DONE: both passed in the full run and on explicit rerun;
   I reran both independently (above).
7. MERGE-STATUS.md untracked - DONE (git status; .merge-rc likewise, disclosed in report section 5).
8. The report committed - DONE: 24db349ea2.
9. GPU work left to the manager, listed in the report - DONE: report section 6 (7 items, including this
   merge's AMD-box check and the GPU ctest registrations).

No required item is missing or silently deferred; no test changed from answered to refused; no assertion
weakened (this run changed no test at all).

## Findings by severity

Blocking: none.

N1 (Nit, report wording - REPORT-int-1311e.md:16-17): section 1 says "all four files the branch touches are in
the tree and byte-identical to the branch tip", but the cited diff covers only three paths and CHANGELOG.md is
not byte-identical - it carries +107 insertions from the later int-1311 work (insertions-only, the merge's own
bullet intact at CHANGELOG.md:24). The plan's requirement is met; the sentence overstates. No action owed.

N2 (Nit, commit wording - 24db349ea2's message): "force-added by named path past the shared info/exclude" -
`git check-ignore` matches no ignore rule for REPORT-int-1311e.md in this worktree, and the shared exclude file
lives outside the worktree so it cannot be checked here. The outcome is what the plan wants (the report
tracked, MERGE-STATUS.md and .merge-rc untracked); the mechanism claim is unverifiable at worst, unnecessary at
best. No action owed.

O1 (Observation for the manager - the disclosed CUDA-flags deviation, REPORT-int-1311e.md:48-64 and :141-143):
the plan's build parenthetical "(ninja, the stock CUDA 13.1 sm_75 flags)" was executed CPU-only. The coder's
three reasons hold and I verified their premises: the merge adds no GPU code (no .cu in 8422aebebd; the
CMakeLists change is in the MAYA_ENABLE_HIP branch), a CUDA configure would register the GPU parity tests this
run's standing rule forbids running (so the plan's ctest item could not run as written on a no-GPU box), and
the project's own cpu-ctest recipe is deliberately toolkit-free. The real gates (CUDA 12.x build, the AMD-box
hip-hide-igpu check) are listed for the manager in report section 6. If the manager wants a whole-tree CUDA
13.1 sm_75 compile pass anyway, report section 7's open question 3 states how.

## Rules checked

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md and tools/review_lint.py are absent from this
worktree and from its full history - `git log --all -- plans/arch-next/SPEC-saguaro.md` is empty; this diff
base..HEAD is report-only and adds no env/flag/protocol/config/wire surface).

## Review conduct

Read-only: REVIEW-RESULT.md is the only file written and it is left uncommitted per this brief's "read-only,
write REVIEW-RESULT.md only" (the reviewer commits nothing). No code edited. No GPU, no engine, no nvidia-smi;
no CUDA/HIP configured. Only the plan's named test modules ran, one at a time (serve.test_pick_hip_devices,
serve.test_load_crash, serve.test_starting's one named test), CPU-only. Relative paths only; nothing outside
the worktree read, listed or written; scratch under scratch/review/. No cd, no git stash, no pkill -f/pgrep -f;
no sub-agents; no questions asked.