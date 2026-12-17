# REPORT-int-1311b - the 1.3.11-rc1 integration (scripted): int-1311a + setup-peer-device-mismatch

2026-12-17, unattended coder run. Base refs/heads/saguaro/q1-int-1311a = `264f6ecf4b` (passed review 12-17
02:09, release/1.3.x line); merged saguaro/q1-setup-peer-device-mismatch = `1aebd21068` (passed 03:29). The merge
commit `211fe52d47` and the scripted checks (MERGE-STATUS.md, logs under `scratch/merge/`) were already in place
when this run started; the run verified the merge, resolved the script's two failed checks (serve-tests,
tools-tests) per the plan's rule, re-ran both suites at HEAD, and commits this report. **No code was changed**:
neither failed check comes from this merge. No GPU was touched: no CUDA/HIP test binary, no engine, no
`nvidia-smi` load.

## The merge, verified (`211fe52d47`)

- Both parents are ancestors of HEAD (`git merge-base --is-ancestor` for `264f6ecf4b` and `1aebd21068`): int-1311a
  and the peer branch are both fully in the tree.
- The only conflict was CHANGELOG.md (the merge's combined diff `-c` shows it alone), resolved keeping both sides'
  intent as the plan says: the `### Saguaro 1.3.11 (unreleased)` section now carries **nine distinct bullets** -
  int-1311a's eight (p40 dense-f32, single-card-HIP setup, ctx-bar, overalloc notice, wait-forever, no mid-answer
  503, Metal ctx-check, Metal slotgive) plus the peer-device bullet - no duplicates, and the peer branch's whole
  CHANGELOG content is in HEAD (`git diff 1aebd21068 HEAD -- CHANGELOG.md` shows only int-1311a-side additions).
- No conflict markers in any tracked file (`git grep "^<<<<<<< "` clean).
- The merge's ten files (+606/-6): `CHANGELOG.md`, `REPORT-setup-peer-device-mismatch.md` (force-added past the
  shared `info/exclude`, the house way), `docs/FEATURES.md`, `docs/SETTINGS.md`, `docs/TUNING.md`, `saguaro.py`
  (the peer rule wired into `write_config_qfn` and `write_config_qwen4`), `tools/qfn_fit.py` (PEER_MISMATCH 0.60,
  PEER_MIN_EXPERT_GIB 1.0, `peer_pair`, `peer_holds`, `split_args_out`), and the three test modules
  `tools/test_qfn_fit.py`, `tools/test_setup_qfn.py`, `tools/test_setup_qwen4.py` (the branch's 18 PeerTier CPU
  tests; the suite count moves 2966 -> 2984). **No engine C++, no `serve/` change, no generated file touched** -
  `serve/qfn_engine.py` and `VERSION` (1.3.10) are byte-identical to the base.

## The script's checks (MERGE-STATUS.md, 03:50)

PASS configure, build, ctest, check_hip_compat, check_pre75, env-switch-table; FAIL serve-tests (errors=2 of
2060) and tools-tests (failures=8, errors=2 of 2984). The six passes were not re-run: the script ran them on the
post-merge tree and nothing in the tree has changed since (the working tree carries only untracked scratch and
the script's own artifacts).

## The two failed checks resolved - neither comes from this merge

Five failures are new against int-1311a's disclosed seven issues. All five are timing- or signal-sensitive and
all five pass on an individual re-run at HEAD:

| test | script-run failure | individual re-run |
|---|---|---|
| `serve.test_load_crash.RealCrash.test_a_direct_start_stands_with_the_crash_page` | `TimeoutExpired`: the wrapper.py `p.wait(15)` | OK, 1.7 s |
| `serve.test_starting.RealStart.test_a_failed_load_stands_with_the_error_and_offers_the_last_config` | same | OK, 2.4 s |
| `test_p40_sweep_disk.SweepDiskTest.test_ctrl_c_trap_removes_every_session_folder` | returncode 0 != 130 | OK, 0.02 s |
| `test_setup_tui.Screen.test_ctrl_c_twice_stops_the_setup_and_the_running_command` | the bridge thread still alive | OK, 3.7 s |
| `test_setup_tui.Screen.test_maya_runs_on_the_screen_after_the_setup_and_ctrl_c_stops_it_as_without_it` | the SIGINT marker missing | OK, 3.1 s |

Why load flakes, not merge breakage:

- The merge's diff touches none of these four modules and nothing under `serve/` (the file list above); the only
  runtime code it brings is `saguaro.py`'s peer rule in the two config writers, gated on a two-card CUDA box with
  mismatched VRAM and an expert profile - it cannot fire in these tests' fake/no-GPU environment, and the branch's
  own PeerTier tests cover it (all pass, below).
- Each failure is a wall-clock or signal assertion (a 15 s subprocess wait; Ctrl+C/SIGINT handling) while the host
  was running the full 2060-test serve suite (951 s) and the 2984-test tools suite (711 s).
- The same pattern is already disclosed on int-1311a: the flaky `test_vision_elastic` idle-thread poll, which
  "passes in isolation" (REPORT-int-1311a.md, open item 9).

Per the plan's rule - a failed check is fixed only if it comes from this merge; a check that also fails on
int-1311a is listed, not fixed - no code was changed. The seven remaining tools issues all fail on int-1311a
identically (REPORT-int-1311a.md: the six pre-existing plus the disclosed seventh); the five flakes are not caused
by the merge (above).

## Tests run in this run, and their results

1. The five individual re-runs above (the plan-named suites' own failing tests) - **all OK**.
2. **serve-tests at HEAD** - `python -m unittest discover -s serve -p "test_*.py" -t .` (the release-check
   command, docs/RELEASE-CHECKS.md:141) on the .venv python: **2060 OK (skipped=24)** in 957.5 s, rc=0 - green,
   identical to int-1311a's final pass (log `scratch/int-1311b/serve-tests-rerun.log`).
3. **tools-tests at HEAD** - `python -m unittest discover -s tools -p "test_*.py"`: **2984 tests, failures=5,
   errors=2 (skipped=33)** in 712.3 s, rc=1 (log `scratch/int-1311b/tools-tests-rerun.log`) - exactly int-1311a's
   disclosed seven issues, unchanged: `ERROR test_glm_oracle` and `ERROR test_shards` (ModuleNotFoundError -
   `ref/` absent in 1.3.10), `FAIL test_api_doc.test_no_unmapped_route_families`, the three
   `test_rename_upstream.RealTree` worktree checks, and `FAIL test_repo_tidy.test_no_task_files_tracked`. The
   script's run's three extra timing failures (the table) pass here. The `FAIL: the on arm's mean KL 0.009000 ...`
   line in both logs is the ds4_w4a8 harness's own output, not a unittest failure (as disclosed in int-1311a).
4. Merge verification - ancestry, CHANGELOG both-entries-kept, conflict-marker scan: **all pass** (above). The
   merge's 18 new PeerTier tests are inside the tools re-run (2966 -> 2984, no failure in their three modules).

## test_no_task_files_tracked, for the release owner

The test now lists four tracked task files: `FIX-REPORT.md`, `REPORT-int-1311a.md`,
`REPORT-setup-peer-device-mismatch.md`, `REVIEW-RESULT.md`. The merge added the peer branch's force-added REPORT
(its own commit message calls it "the house way"). int-1311a's addendum assigned dropping the tracked task files
to the merge into release/1.3.x ("or the tools suite goes red there"); left to the manager - the plan's rule says
list, not fix, and dropping the peer branch's REPORT would undo that branch's deliberate force-add. This report
itself is committed per the manager's live instruction, force-added past the shared `info/exclude` that names it -
both prior integration reports went in the same way; the plan's "untracked: do not commit" note is recorded here
for the manager to overrule if it prefers.

## GPU tests left to the manager (none run here - no GPU touched)

This merge is setup Python only - no engine C++ change, so no new build or card check beyond the branch's own
list, which stands (REPORT-setup-peer-device-mismatch.md, "GPU tests left to the manager"):

1. **Paul's box through the stock setup** (P40 + GTX 1080, Qwen4 UD-Q4_K_XL): the setup must write the peer tier
   (the one plain line why, `gpu [1, 0]`, `"gpu_order": "as_given"`, `--peer-device 1` beside `--expert-profile`,
   no `--layer-split` / `--trim-stage-weights` / `--prefill-pipe`) and the bench must land near the peer arm's
   numbers (reads 1071/1084/1019, decode 64.6/59.8).
2. **A 2x P40 box** (or any equal pair): the setup must still write the "22" split with the split's env and args,
   byte for byte as 1.3.10 - no peer keys anywhere.
3. **`"no_peer": true` on a mismatched box**: the split comes back and a setup again keeps the key.
4. **Qwen3.8-Flash-Next on a mismatched pair** (if a box has one): the same rule fires in `write_config_qfn` (the
   plan's [24,8] case); no Flash-Next mismatched-pair measurement exists in the tree.
5. **Session saves under a peer**: confirm on Paul's box that the engine's one `--session-dir off: does not
   support --peer-device` line is what shows, and that the owner accepts conversations not persisting across
   restarts on that layout.

int-1311a's owed card/real-box lists (REPORT-int-1311a.md, per branch) are unchanged by this merge and stand as
written. No CUDA/HIP test binary, no engine, no `nvidia-smi` was run in this run.

## Open questions

1-4 are carried from REPORT-setup-peer-device-mismatch.md: batch + peer is unmeasured and `"parallel"` is
deliberately untouched (the manager's call whether a mismatched box keeps parallel at 1); session saves are off
with a peer - an engine limit (generate.cpp:19769-19771), the setup still writes `--session-dir` harmlessly; the
60 % / 1.0 GiB thresholds are the plan's and err to the proven split, boundary pairs unmeasured either way; the
1.3.11 heading is shared with the sibling branches and VERSION (1.3.10 here) settles at the release owner's
commit. Plus, from this run:

5. **The release gate and the red tools suite.** If the gate wants a green tools suite, the seven disclosed issues
   must be settled by the release owner (the task-file drop is the assigned action). Nothing in this merge blocks
   it: serve is green (2060 OK) and the tools red is exactly int-1311a's disclosed state.
6. **Whether the five flakes deserve a test-side fix** (longer waits / quieter signal handling in
   `test_load_crash`, `test_starting`, `test_p40_sweep_disk`, `test_setup_tui`) is the manager's call - not done
   here: the plan scopes this run to the merge's own breakage, and rewriting timing tests is not merge resolution.

## Rules checked

Unattended (nothing asked or confirmed); no GPU work; stayed inside the worktree (only
`/opt/llm/saguaro/.venv/bin/python` absolute); relative paths in bash, no `cd`; no `git stash`, no
`pkill -f`/`pgrep -f`; scratch only under `scratch/` (this run's logs in `scratch/int-1311b/`); no `git add -A`
(named paths only); `serve/qfn_engine.py` untouched (no code change at all); no Co-Authored-By / Claude-Session /
Assisted-by lines; no sub-agents; `ref/` kept absent; only the plan-named suites run (serve-tests, tools-tests),
one at a time, plus the five named failing tests inside them.

## Final state

- `saguaro/q1-int-1311b`: HEAD is the merge `211fe52d47` plus this report's commit; the working tree is clean
  (untracked: `.merge-rc`, `MERGE-STATUS.md` - the script's artifacts, left as they are; the `scratch/` logs).
- CHANGELOG: `### Saguaro 1.3.10 (2026-12-16)` top (== VERSION), `### Saguaro 1.3.11 (unreleased)` with nine
  distinct bullets; `ref/` absent.
- serve **2060 OK (skipped=24)**; tools **2984, failures=5 errors=2** = the seven disclosed issues.