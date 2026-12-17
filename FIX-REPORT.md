# FIX-REPORT.md - fixes for the int-1311a review (REVIEW-RESULT.md)

Run: branch `saguaro/q1-int-1311a`, base at review `f56c6a3a13` (the review commit). This pass fixes every
FIX-FIRST finding and the cheap nits, commits each fix, re-runs the plan's CPU suites (serve + tools), and touches no
GPU. Three `int-1311a integration fix:` commits carry the changes (`3ddc50c7d0`, `22136fa676`, `1af1c7bba2`); this
report is force-added past the shared `info/exclude` the house way (the same way `REPORT-int-1311a.md` was).

## Finding -> what changed (or why not)

### Blocking (FIX-FIRST)

- **Finding 1 - the 1.3.11 CHANGELOG section had no bullet for the merged, plan-listed `q1-mac-slotgive-review`
  branch.** FIXED (`3ddc50c7d0`). Added one bullet to `### Saguaro 1.3.11 (unreleased)`, assembled from that branch's
  own two commit messages (`71a5ac6e76` - an idle conversation's K/V gives way past the footprint cap or under
  critical memory pressure, and a slot taking a shorter conversation trims its K/V; `114e782fc6` - a parked slot gives
  back its last turn save's whole capture, the Malloc Large growth the core's session carves were never) and merge 9's
  message (`4f84ea4a1e`). The bullet states the Metal-only scope (CUDA/HIP paths unchanged) and the branch's own
  measured numbers (M2 Max 32 GB: long_ctx_check PASS 6/6, K/V 12.1 -> 5.1 GB at grow-ctx's start, served-smoke and
  restart-saves PASS 6/6, lone-chat throughput unchanged). The section now carries **eight** distinct bullets (was
  seven). The review's note that this finding would drop to a nit if "each branch's bullet" were read as
  assembly-only is recorded in the report addendum for the manager, but the brief's rule resolves the ambiguity toward
  completion, so the bullet is added. The related **226k-core gap is NOT addressed here**: 226k is not a plan-listed
  branch (the plan lists `q1-hip-batch-fault-grow`, skipped and listed per the gate), and its bullet lives on the
  unmerged grow branch describing the whole grow+wait+bound outcome - adopting it would describe unmerged content, and
  a core-only bullet would have to be authored. Left for the manager to rule on, as the review recommends.

### Non-blocking

- **Finding 2 - the report's "Final state" tools claim is stale at HEAD (seven issues, not six).** FIXED in the record
  (`1af1c7bba2`). The report's "Final pass" ran at `8ad0519fe3`, before its own REPORT commit `742c3ec1aa`; at HEAD the
  tools suite reports **seven** issues - the seventh is `test_repo_tidy.RepoTidy.test_no_task_files_tracked`, which
  fails because `REPORT-int-1311a.md` (and now `REVIEW-RESULT.md`) are tracked, the established house pattern on task
  branches (the test's own message: "drop them at the merge"). An **Addendum** section was appended to
  `REPORT-int-1311a.md` (and the head summary noted) stating that the final pass predates the REPORT commit, that HEAD
  carries the seventh issue, and **the action owed at merge into release/1.3.x: drop the tracked task file(s)
  (`REPORT-int-1311a.md`, `REVIEW-RESULT.md`, `FIX-REPORT.md`) or the tools suite goes red there.** The other six
  issues are unchanged and match the report exactly (`test_glm_oracle` + `test_shards` ERROR - `ref/` absent;
  `test_api_doc` FAIL; three `test_rename_upstream.RealTree` FAILs); the `FAIL: the on arm's mean KL ...` line in the
  log is ds4_w4a8 harness output, not a unittest failure, as the report explains.
- **Finding 3 - the report's "assemble, never author" claim is not in the plan.** NOTED (`1af1c7bba2`), no code change.
  Disclosed decision 4's stated reason does not appear in PLAN-int-1311a.md's text (it neither requires nor forbids
  authoring a bullet). The addendum cites this so the manager can see the reason offered for the (now-fixed) finding 1
  was not drawn from the plan. Since finding 1 is fixed, the decision is moot for the mac-slotgive bullet; the
  226k-core case it touched on is left for the manager (see finding 1).

### Nits carried over from the branch reviews

- **Nit 4 - `grow_wait.hpp` and `models/__init__.py` lack a trailing newline.** FIXED (`22136fa676`). Added the
  trailing newline to `engines/qfn/include/strata/program/grow_wait.hpp` and `models/__init__.py`. Verified CPU-only:
  `grow_wait_test` rebuilt with `g++ -std=c++20 -Wall -Wextra` (rc=0, "all passed") and `models` imports clean.
- **Nit 5 - `slot_yarn`'s wait branch returns 2 before `device_fatal_if_sticky("a slot's move to YaRN")`, so a dead
  context waits to the serve-loop guard or watchdog instead of aborting at once.** NOT CHANGED. This is a pacing /
  diagnosis behaviour in `engines/qfn/src/program/generate.cpp`; reordering the sticky check is a behavioural edit to
  engine C++ that this CPU-only pass cannot exercise (no GPU, and `generate.cpp` is not in the CPU build - no CUDA/HIP/
  Metal compile here). Left for the manager's card tests rather than risk an unverified engine change.
- **Nit 6 - `GrowWait::next/said` are not reset across slot reuse, delaying a reused slot's first give-way run up to
  `kRetryMs`.** NOT CHANGED. Same reason as nit 5: a pacing-only behavioural edit in `generate.cpp` that cannot be
  exercised CPU-only. Left for the manager's card tests.
- **Nit 7 - the pre-existing flaky serve test (`test_vision_elastic`'s idle-thread window).** NO ACTION. It passed in
  the review's full-suite run and no merge touched it; nothing to fix.

## Tests run in this fix pass (CPU-only, one at a time; no GPU touched)

- serve: `/opt/llm/saguaro/.venv/bin/python -m unittest discover -s serve -p "test_*.py" -t .`
  -> **Ran 2060 tests, OK (skipped=24)**, 0 failures (log: `scratch/int-1311a-serve.log`). Matches the review.
- tools: `... -m unittest discover -s tools -p "test_*.py"`
  -> **Ran 2966, failures=5 + errors=2** = the seven issues (the report's six + `test_no_task_files_tracked`, finding
  2), unchanged by these fixes (log: `scratch/int-1311a-tools.log`).
- Header test: `g++ -std=c++20 -Wall -Wextra -Iengines/qfn/include engines/qfn/src/program/grow_wait_test.cpp`
  -> build rc=0, run "all passed" (nit 4 verification).
- `serve.test_update` (the CHANGELOG version pin) run directly after the finding-1 bullet: 31 tests OK.
- No GPU: no CUDA/HIP test binary built or run, no engine started, no `nvidia-smi`, no Metal toolchain used. The only
  absolute path is the sanctioned `/opt/llm/saguaro/.venv/bin/python`.

## GPU / real-box tests owed to the manager (none run here)

These fixes added no new engine code (the only C++ change is a trailing newline in a header), so the review's
per-branch owed lists stand unchanged and are repeated here so this report carries them:

- **p40**: `gemm_f32_parity` on the P40 (both sets or `--qwen4`, exit 0); engine read A/B at the batch with the PR
  #19/#20 card set (`tools/card_tests/p40_sweep.sh --only SAGUARO_DENSE_F32=1`, 8K/32K and short-chunk reads); the
  real pre-sm_75 CUDA 12.x sm_61 build (host has no nvcc); optional P100 (sm_60) smoke.
- **226k core**: the step-4 card repro on mortar's gfx1201 with and without the fix; a real HIP/ROCm-7.1 compile of
  `verify.cpp` + the engine and a CUDA compile for parity; the parity set (`verify_parity`, `verify_batch_parity`,
  `kv_stream_parity`, `kv_window_parity`, `qsa_scores_parity`/`qsa_scores_gfx1100_parity`, `rope_parity`); a
  single-conversation decode past 226K on the fix build.
- **setup**: the bug's own box (mortar, RX 9070 XT + iGPU, HIP): `--setup --yes` again with no flag and with `--gpu 0`,
  then engine start on the kept card; a two-card HIP box; the display-state notice end to end; the CUDA regression on a
  multi-GPU NVIDIA box.
- **ctx-bar**: Paul's box (2 x 512K, `SAGUARO_ELASTIC_SLOTS`): the red tail ~2.2 GiB over and
  `/metrics/prometheus` `saguaro_context_unbacked_bytes` at that figure; the browser CSS layout in both themes; a roomy
  box hides the tail.
- **overalloc**: Paul's box `/health` `over_allocated: true` with the ~17.0/~14.8 GiB figures; the browser layout; a
  roomy box hides the notice with `"over_allocated": false`; the ctx-bar base list stands.
- **wait-forever**: none owed (driver Python, CPU-tested against the stand-in); optional: the real engine's hopeless
  shape on a small card.
- **grow-or-wait**: the engine build (**CUDA and HIP**) with `generate.cpp` + `grow_wait.hpp`, zero errors/warnings;
  the card repro the fix is for; the RAM give-way on a card; the impossible-RAM end; the watchdog under a long wait;
  the YaRN path; the happy-path A/B against the PR #19/#20 card set. (Nits 5 and 6, if the manager chooses to act on
  them, land in `generate.cpp` and would be covered by this same CUDA/HIP build + card set.)
- **metal-ctx-check**: the Mac Metal build (the qfn-metal CI job; a real Mac build + `saguaro-qfn --help`); the M2 Max
  2 x 1M load (the 30.4 GB warning line, the HMEM/KMEM lines, the roomy box's guaranteed line); `ctx_check_test`
  through macos.yml; optional long-context run.
- **mac-slotgive**: Metal runtime - `served-smoke`, `restart-saves` (`vision_smoke --saves`),
  `tools/qwen4/long_ctx_check.py` (grow-200k / grow-ctx / restore / pair), the M2 Max 32 GB memory measurements;
  optional a full `strata` CUDA build + runtime suite. (The finding-1 bullet added here describes exactly this
  branch's behaviour; these are the measurements that validate it on a real Mac.)
- **From the review, additionally**: the real CUDA/HIP/Metal compiles the CPU build could not cover - `generate.cpp`
  and `verify.cpp` are not in the CPU build, and no Metal file compiles here (merges 2/7/8/9's engine C++ was validated
  only by the pure-header tests).

## Rules checked

none touched. PLAN-int-1311a.md requires: merge the enumerated branches `--no-ff` (done by the integration), run the
CPU suites + CUDA QFN build after each merge (the CPU suites re-run here; the CUDA build is impossible on this host -
no `nvcc` - and is owed to the manager), fix merge breakage in `int-1311a integration fix:` commits (the three commits
here use that exact prefix), never weaken a test (no test was touched), one CHANGELOG section with each branch's bullet
deduplicated (now eight bullets, finding 1 fixed), VERSION stays 1.3.10 (untouched), REPORT-int-1311a.md present
(addendum appended), no GPU (none used). `plans/arch-next/SPEC-saguaro.md` and `tools/review_lint.py` are both absent
from this worktree, so no SPEC rule was added or changed.

## Conduct

Stayed inside the worktree (relative paths only; the one absolute path is the sanctioned venv python); no `/tmp`, no
`/opt/llm` beyond the venv, no other `/data/llm` folders; temp files and logs under `scratch/`; no `cd`/`cd ..`, no
`git stash`, no `pkill -f`/`pgrep -f`; ran only the plan-named test modules (serve, tools) one at a time plus the
single header test and the version-pin module; never edited `serve/qfn_engine.py`; committed after each numbered fix
with `git add` of the named files (never `git add -A`); no sub-agents; no Co-Authored-By / Claude-Session /
Assisted-by lines; no GPU; asked nothing - decided and carried on through every step.