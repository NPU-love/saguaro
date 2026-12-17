# REPORT-int-1311a - integrating the reviewed 1.3.11 hotfix branches onto release/1.3.x

Run: branch `saguaro/q1-int-1311a`, base `d252157ace` (Saguaro 1.3.10, `release/1.3.x`), plan
`PLAN-int-1311a.md`. Nine reviewed branches merged one `--no-ff` at a time, each followed by the CPU suites
(serve + tools) and the QFN CPU build, plus two `int-1311a integration fix:` commits for breakage the merges
surfaced. Final state: serve green, tools green modulo the six pre-existing issues, one `### Saguaro 1.3.11
(unreleased)` CHANGELOG section with seven deduplicated bullets, VERSION held at `1.3.10`, `ref/` absent.
(See the **Addendum** at the foot of this file for the post-review fix pass: the 1.3.11 section now carries eight
bullets after the merged `q1-mac-slotgive-review` branch's bullet was added, and the tools suite at HEAD reports a
seventh issue - the tracked task file - to be dropped at merge.)

No GPU was touched: no CUDA/HIP binary built or run, no engine started, no `nvidia-smi`. Everything ran under
`/opt/llm/saguaro/.venv/bin/python` (the only absolute path used) or `g++` 14.2 for the pure C++ header tests;
scratch only under `scratch/int-1311a/`.

## Review proxy (disclosed)

`../../sup/STATUS.md` is not readable from this worktree, so the plan's "reviewed by the manager" gate was
proxied by an in-git `REVIEW-RESULT.md` **of the branch tip's own** (a few branches carry a `REVIEW-RESULT.md`
inherited from an ancestor; those do not count). Every merged branch below has a tip-level verdict
(`MERGE` or `MERGE-WITH-NITS`); the four skipped items do not (see *Skipped*).

## Merged - nine `--no-ff` merges, in order

| # | merge commit | branch tip | branch | verdict |
|---|---|---|---|---|
| 1 | `05ed1d581e` | `84a81a62e8` | `q1-p40-dense-f32-thresholds` | MERGE-WITH-NITS |
| 2 | `5c252087d0` | `5db2616294` | `q1-hip-batch-fault-226k` (core only) | MERGE-WITH-NITS |
| 3 | `9037982383` | `adb00a77a9` | `q1-setup-single-gpu-keep` | MERGE-WITH-NITS |
| 4 | `8febc176ba` | `c6eeb5493b` | `q1-ctx-bar-unbacked` | MERGE-WITH-NITS |
| 5 | `871568f146` | `9551bd9a97` | `q1-ctx-overalloc-notice` | MERGE-WITH-NITS |
| 6 | `b8fc09379c` | `5e727bf276` | `q1-wait-forever-refusal` | MERGE-WITH-NITS |
| 7 | `eb7723d31f` | `7fe089b259` | `q1-grow-or-wait-1311` | MERGE-WITH-NITS |
| 8 | `bce3e137d6` | `a2dc14908f` | `q1-metal-ctx-check-1311` | MERGE-WITH-NITS |
| 9 | `4f84ea4a1e` | `848c16b4b4` | `q1-mac-slotgive-review` | MERGE |

Merge 1's first parent is the base `d252157ace`; each later merge's first parent is the previous merge. Merge
commits are single-line subjects (house style); the conflict detail below belongs here, not in the messages.
Each merge commit had its `REPORT-*.md` / `REVIEW-RESULT.md` / `PLAN-*.md` / `FIX-REPORT.md` stripped with
`git rm -f` (house practice: merge commits carry none of those).

### Per-merge conflicts and how each was resolved

- **Merge 1 (p40)** - CHANGELOG: the `### Saguaro 1.3.11 (unreleased)` heading + p40 bullet did not exist on
  this tree (it is on the 1.3.9 line); inserted the whole section above `### Saguaro 1.3.9` (scratch
  `resolve_merge1.py`). VERSION: rerere tried to resolve it to `1.3.11-dev`; forced back to `1.3.10`.
- **Merge 2 (226k core)** - clean. Took the **core only** (`batch_rows.hpp +17`, `verify.cpp +12/-1`,
  `batch_rows_test.cpp +22`); the branch's *grow* half was left unmerged (see *Skipped*). Python suites skipped
  (the change is engine C++ only; `serve/` untouched).
- **Merge 3 (setup)** - clean auto-merge, 9 files +258/-6.
- **Merge 4 (ctx-bar)** - two conflicts: `REVIEW-RESULT.md` modify/delete (`git rm -f`), and `serve/server.py`
  (HEAD's `clear_conversation_cache` vs the branch's `_context_unbacked` added at the same spot) - kept both.
- **Merge 5 (overalloc)** - three conflicts: `REVIEW-RESULT.md` (DU, `git rm -f`), and two `serve/server.py`
  `/health` conflicts (HEAD's `eng_stamp`/`engine_build_stamp` vs the branch's `ub = svc._context_unbacked()`,
  `over_allocated`, `unbacked_need_bytes`, `unbacked_room_bytes`) - kept both. The five-argument `ub = ...`
  indentation differs by one space between the two sides; resolved with an assertions-bearing Python heredoc.
- **Merge 6 (wait-forever)** - `serve/qfn_engine.py` (the `room_idle` bound, `ROOM_IDLE_REFUSALS_MAX = 2`)
  merged cleanly. Three conflicts: CHANGELOG (the branch put its 1.3.11 section *above* 1.3.10; took HEAD's
  empty slot and extracted the branch's 10-line bullet into the existing 1.3.11 section, scratch
  `resolve_merge6.py`), VERSION (rerere -> forced `1.3.10`), `REVIEW-RESULT.md` (DU, `git rm -f`). The branch
  also brings `models/`, `models/fake/` and `serve/test_saguaro_fake.py` (the fake stand-in).
- **Merge 7 (grow-or-wait)** - three conflicts: CHANGELOG (both-added bullets -> kept both),
  `engines/qfn/CMakeLists.txt` (HEAD's `vram_park_pick_test` vs the branch's `grow_wait_test` -> kept both),
  and `generate.cpp` twice: the top Metal include block (-> both), and the `slot_grow_or_end` region (-> the
  branch's grow-wait preamble + HEAD's **five-argument** `slot_fit(b, need, false, quiet, 0)` - 1.3.10 added the
  `floor` parameter - + the branch's `Reclaim reclaim` declaration).
- **Merge 8 (metal-ctx-check)** - `generate.cpp`'s Metal-guarded block merged cleanly. Two conflicts: CHANGELOG
  (kept both), and `engines/qfn/metal/src/engine/window.cpp` (HEAD's `footprint_parts` vs the branch's
  `ctx_figures` added at the same spot above a shared trailing `}` -> kept both, adding one `}`; the class body
  is inline in window.cpp, the declaration at :239, `#include "ctx_check.h"` at :19). No Python change -> the
  serve/tools suites were skipped (nothing under `serve/` or `tools/` changed).
- **Merge 9 (mac-slotgive)** - **clean auto-merge** (merge-base `d252157ace`, i.e. 1.3.10, not the p40 line):
  `arena_budget.h +21`, `window.cpp +68`, `arena_budget_test.cpp +14`, `generate.cpp +73` (all new `generate.cpp`
  sites under `#if defined(SAGUARO_GPU_METAL)`). Artifacts stripped. No Python change and no CHANGELOG change.

## Integration fixes (two)

- **`41b282235a`** - `serve/test_think_budget.py:13` `import models as M` -> `from serve import models as M`.
  Wait-forever's new top-level `models/` package, combined with `serve/test_saguaro_fake.py`'s `import
  models.fake`, caches `sys.modules['models']`; the bare `import models` then bound the *package* (which has no
  `own_defaults`, `serve/models.py:1227`) and `test_switch_writes_it` failed. The package-qualified form matches
  the eleven other `from serve import models` sites. This was breakage merge 6 surfaced, fixed in its own commit.
- **`8ad0519fe3`** - `serve/test_paul_kv_180k_2.py:416`, `EngineSourcePins.test_vram_reclaim_saves_before_it_
  parks_and_tells_the_server`: the `session_zero` token is now found **past the trim**
  (`body.find(tok, i_trim)`). Merge 9 restructured `vram_reclaim` into `#if defined(SAGUARO_GPU_METAL)` /
  `#else` branches; the Metal branch parks with `window_kv_give` and zeroes with its **own** `session_zero`
  earlier in the lambda body, so the test's first-occurrence `find` grabbed the Metal one (body offset 2358)
  and failed `assertLess(i_trim=3207, i_zero)`. The CUDA give-way is untouched and its order still holds -
  save 1885 < trim 3207 < CUDA zero 3274 < BIDLE 4565 < refill 4949 - so the fix pins the CUDA branch's zero
  (the one belonging to the same path as the trim) and keeps every ordering assertion. This breakage was latent
  in the mac-slotgive branch (its review ran GPU tests and a compile check, never the serve CPU suite); it is
  **not** a weakening - all five order pins and the "resumes from there, nothing lost" pin remain.

## Skipped (no tip-level REVIEW-RESULT, or out of scope)

- `saguaro/q1-bench-gen-batch`, `saguaro/q1-gate-tmp-cleanup`, `saguaro/q1-stop-save-backlog` - no
  `REVIEW-RESULT.md` of the tip's own.
- The **grow** half of `saguaro/q1-hip-batch-fault-grow` (tip `87360d57d4`) - its `REVIEW-RESULT.md` is
  inherited from `q1-hip-batch-fault-226k`, not its own; only the 226k **core** was merged (merge 2). A later
  `--no-ff` merge of the grow half applies cleanly (226k is its ancestor).
- Contributor PRs #19-#23 - not merged (out of this plan's scope).

## Test results

Commands: serve `/opt/llm/saguaro/.venv/bin/python -m unittest discover -s serve -p "test_*.py" -t .`; tools
`... -m unittest discover -s tools -p "test_*.py"` (no `-t`: `tools/__init__.py` is absent). One suite at a
time. Logs in `scratch/int-1311a/` (`final-serve.log`, `final-tools.log`, `merge*-*.log`).

| point | serve | tools | notes |
|---|---|---|---|
| baseline `d252157ace` | 2039 OK (skipped=24) | 2941, F4/E2 | qfn CPU build rc=0 (70 targets) |
| after merge 1 (p40) | 2039 OK | 2948 (+7) | +`tools/test_dense_f32_thresholds.py`; same 6 |
| after merge 2 (226k core) | - | - | engine C++ only; `batch_rows_test` ok standalone |
| after merge 3 (setup) | 2039 OK | 2957 (+9) | setup test modules; same 6 |
| after merge 4 (ctx-bar) | 2052 (+13) | 2957 | +`serve/test_context_panel.py` etc.; same 6 |
| after merge 5 (overalloc) | 2055 (+3) | 2957 | same 6; qfn no-op |
| after merge 6 + fix | 2060 OK | 2957 | +`serve/test_saguaro_fake.py` (5); fix `41b282235a` |
| after merge 7 (grow-or-wait) | 2060 OK | 2966 (+9) | +`tools/test_grow_or_wait.py`; `grow_wait_test` passes |
| after merge 8 (metal) | - | - | no Python change; `ctx_check_test` 26 checks pass |
| after merge 9 (mac-slotgive) | - | - | clean merge; `arena_budget_test` passes; no Python change |
| **final pass** | **2060 OK (skipped=24)** | **2966, F4/E2** | the six pre-existing, unchanged |

The six pre-existing tools issues (identical at baseline and every run, so not caused by the integration):
`ERROR test_glm_oracle` and `ERROR test_shards` (ModuleNotFoundError - `ref/` absent in 1.3.10);
`FAIL test_api_doc.ApiDocTests.test_no_unmapped_route_families`; and three
`test_rename_upstream.RealTree` worktree checks (`test_check_passes_over_the_worktree`,
`test_env_check_does_not_see_the_test_module_fixture`, `test_internal_tool_check_passes_over_the_worktree` -
`rename_upstream.py` reports the 1.3.10 release's own `strata` references "would change"; the new branch test
files are among the listed files but the check already failed on the base, so the pass/fail status is
unchanged). The `FAIL: the on arm's mean KL 0.009000 ...` line in the tools log is ds4_w4a8 harness output, not
a unittest failure (hence failures=4 + errors=2 = 6).

The QFN CPU build (`scratch/int-1311a/build-qfn-cpu`, CUDA/HIP off) does **not** compile `verify.cpp`,
`generate.cpp` or any Metal file, so merges 2/7/8/9's engine C++ was validated only by the pure-header CPU
tests (`batch_rows_test`, `grow_wait_test`, `ctx_check_test`, `arena_budget_test`, all built with `g++`
`-std=c++20 -Wall -Wextra`, all passing) - the real CUDA/HIP/Metal compile is deferred to the manager (owed
lists below). `generate.cpp`'s raw `{`/`}` count differs by one at the base and at every merge - a brace in a
string/comment, a false positive, not a code problem.

## Owed card / real-box tests, per branch (none run here - no GPU, no Metal toolchain, no nvcc)

- **p40 (1)**: (1) `gemm_f32_parity` on the P40, both sets or `--qwen4`, exit 0; (2) the engine read A/B at the
  batch with the PR #19/#20 card set - `tools/card_tests/p40_sweep.sh --only SAGUARO_DENSE_F32=1`, 8K/32K and
  short-chunk reads; (3) the real pre-sm_75 build (CUDA 12.x for sm_61; this host has only nvcc 13.1); (4)
  optional P100 (sm_60) smoke.
- **226k core (2)**: (1) the step-4 card repro on mortar's gfx1201, with and without the fix; (2) a real
  HIP/ROCm-7.1 compile of `verify.cpp` + the engine and a CUDA compile for parity; (3) the existing parity set
  (`verify_parity`, `verify_batch_parity`, `kv_stream_parity`, `kv_window_parity`, `qsa_scores_parity` /
  `qsa_scores_gfx1100_parity`, `rope_parity`); (4) a single-conversation decode past 226K on the fix build.
- **setup (3)**: (1) the bug's own box (mortar, RX 9070 XT + iGPU, HIP): `--setup --yes` again with no flag and
  with `--gpu 0`, then engine start on the kept card; (2) a two-card HIP box's setup again; (3) the
  display-state notice end to end (monitor moved to the iGPU); (4) the CUDA regression on a multi-GPU NVIDIA box.
- **ctx-bar (4)**: (1) Paul's box (2 x 512K, `SAGUARO_ELASTIC_SLOTS`): red tail ~2.2 GiB over, and
  `/metrics/prometheus` `saguaro_context_unbacked_bytes` at that figure; (2) the browser CSS layout (tail at the
  right edge growing leftwards, in-use drawn on top) in both themes; (3) a roomy box hides the tail.
- **overalloc (5)**: (1) Paul's box: the red notice carries the same ~17.0/~14.8 GiB figures and `/health`
  `"over_allocated": true` with `unbacked_need_bytes`/`unbacked_room_bytes`; (2) the browser layout (one red line
  above the first card, both themes, overlap case); (3) a roomy box hides the notice, `/health`
  `"over_allocated": false`; (4) the ctx-bar base list stands.
- **wait-forever (6)**: **none owed** (driver Python, CPU-tested against the stand-in). Optional: the real
  engine's hopeless shape on a small card (`SAGUARO_ELASTIC_SLOTS_MIB` small vs a long conversation) - the
  request ends with the driver's error within seconds instead of waiting; and, if the BADM-numbers follow-up is
  taken, that engine change's card A/B.
- **grow-or-wait (7)**: (1) the engine build (CUDA **and** HIP) with `generate.cpp` + `grow_wait.hpp`, zero
  errors/warnings; (2) the card repro the fix is for (K/V grow outruns the card's room mid-answer: wait line,
  heartbeats, resume, never a mid-answer 503); (3) the RAM give-way on a card (idle conversation parked, waiting
  slot resumes); (4) the impossible-RAM end (`BDONE ram` with the 1.3.10 message); (5) the watchdog under a long
  wait (past `SAGUARO_WATCHDOG_S` must not fire issue #29; a stopped wait answers `BSTOP` with `BDONE cancel`);
  (6) the YaRN path (a YaRN row's VRAM short waits; `SAGUARO_TEST_YARN_REFUSE` still ends); (7) the happy-path
  A/B against the PR #19/#20 card set's decode figures.
- **metal-ctx-check (8)**: (1) the Mac Metal build (the qfn-metal CI job; a real Mac build + `saguaro-qfn
  --help`); (2) the Mac load at 2 x 1M on the M2 Max - the warning line (30.4 GB of K/V against the room) and
  the HMEM/KMEM lines, a roomy box the guaranteed line; (3) `ctx_check_test` through the macos.yml CI; (4)
  optional long-context run on the Mac.
- **mac-slotgive (9)**: Metal runtime - `served-smoke`, `restart-saves` (`vision_smoke --saves`),
  `tools/qwen4/long_ctx_check.py` (grow-200k / grow-ctx / restore / pair), and the M2 Max 32 GB memory
  measurements (vmmap / footprint / idle give-way parks); optional: a full `strata` (saguaro-qfn) CUDA build +
  runtime suite beyond the `generate.cpp` CUDA compile + symbol check the branch already did.

## Disclosed decisions

1. **Base**: the branch was reset to `d252157ace` (v1.3.10) before merging, per the plan.
2. **226k core vs grow split**: only the 226k **core** was merged (merge 2); the branch's grow half is unmerged
   (no tip-level review). Its CHANGELOG bullet therefore has no home yet (see 4).
3. **CHANGELOG placement**: the `### Saguaro 1.3.11 (unreleased)` section sits **below** the
   `### Saguaro 1.3.10 (2026-12-16)` section (between 1.3.10 and 1.3.9), not above it as is conventional,
   because `serve/test_update.py`'s `Pieces.test_version_file_is_the_changelog_s_release` pin requires the top
   `### Saguaro X.Y.Z` heading to equal `VERSION` (`1.3.10`). Bumping VERSION to 1.3.11 is the release owner's
   call and would let the section move to the top.
4. **Two merged branches bring no 1.3.11 bullet** (gaps, not authored - the plan says assemble, never author):
   the **226k core** (its bullet lives in the skipped grow branch, describing the whole grow+wait+bound
   outcome) and **mac-slotgive** (the branch changes no CHANGELOG at all). The 1.3.11 section has seven
   bullets - p40, setup, ctx-bar, overalloc, wait-forever, grow-or-wait, metal-ctx-check - with no duplicates.
5. **VERSION** held at `1.3.10` throughout; rerere repeatedly tried to resolve it to `1.3.11-dev` and was
   forced back each time.
6. **Review proxy**: `../../sup/STATUS.md` unreadable -> a branch counts as reviewed only on a tip-level
   `REVIEW-RESULT.md` of its own (see *Review proxy*).
7. **No nvcc / no Metal toolchain**: the engine C++ (`.cu`, `generate.cpp`, `verify.cpp`) and the Metal files
   were not compiled here; only the pure-header CPU tests were. Real builds are in the owed lists above.
8. **models-package import collision** (fix `41b282235a`) and the **`vram_reclaim` source-pin** (fix
   `8ad0519fe3`) - both merge-surfaced breakage, fixed in dedicated commits, neither a test weakening.
9. **A pre-existing flaky serve test**: `serve.test_vision_elastic.ElasticVision.test_the_idle_thread_stops_an_
   idle_encoder` failed once under full-suite CPU load (`assertFalse(svc.vision_held)`: the idle thread appends
   the VRAM give-back to `vram_calls` and clears `vision_held` a few statements later, and the test's poll can
   land in that window). It passes in isolation and in its module, and **no merge touched** `test_vision_elastic.py`
   or the vision-idle path (`serve/server.py:4283-4751`, confirmed absent from every server.py hunk). It passed
   on the final re-run; the final serve pass is 2060 OK.

## Rules checked

Unattended (nothing asked or confirmed); no GPU work (no CUDA/HIP binary, no engine, no `nvidia-smi`); stayed
inside the worktree (only `/opt/llm/saguaro/.venv/bin/python` absolute); relative paths only in bash, no `cd`;
no `git stash`, no `pkill -f`/`pgrep -f`; scratch only under `scratch/int-1311a/`; never `git add -A` (each file
staged by name); `serve/qfn_engine.py` never hand-edited (its wait-forever change rode in via merge 6); no
Co-Authored-By / Claude-Session / Assisted-by lines; no sub-agents; `ref/` kept deleted; no code comments added
beyond the one inline note on the source-pin fix, matching that file's existing convention.

## Final state

- `git log`: nine merges + two integration fixes on `saguaro/q1-int-1311a`, head `8ad0519fe3`.
- CHANGELOG: `### Saguaro 1.3.10 (2026-12-16)` @22 (top, == VERSION), `### Saguaro 1.3.11 (unreleased)` @150
  (seven distinct bullets), `### Saguaro 1.3.9 (2026-12-14)` @255; no duplicates.
- VERSION `1.3.10`; `ref/` absent; no `REPORT-*`/`REVIEW-RESULT`/`FIX-REPORT`/`PLAN-*` tracked except this one
  (force-added past the shared `info/exclude`).
- Final pass: serve **2060 OK (skipped=24)**; tools **2966, failures=4 errors=2** = the six pre-existing.

## Addendum (int-1311a fix pass, post-review)

- **Finding 2 (stale final-pass claim).** The "Final pass" line above ran at `8ad0519fe3`, i.e. **before** this
  report's own commit `742c3ec1aa`. At HEAD the tools suite reports **seven** issues, not six: the seventh is
  `test_repo_tidy.RepoTidy.test_no_task_files_tracked`, which fails because `REPORT-int-1311a.md` is tracked
  (force-added past `info/exclude`, the house way) - the test's own message says "drop them at the merge". The six
  pre-existing are unchanged. **Action owed at merge into release/1.3.x:** drop the tracked task file
  (`REPORT-int-1311a.md`, and any sibling `REVIEW-RESULT.md`/`FIX-REPORT.md`) or the tools suite goes red there.
- **Finding 1 (FIX-FIRST, fixed).** The `### Saguaro 1.3.11 (unreleased)` section had no bullet for the merged
  plan-listed `q1-mac-slotgive-review` branch. Added one bullet, assembled from that branch's own two commit messages
  (`71a5ac6e76`, `114e782fc6`) and merge 9's message (`4f84ea4a1e`); the section now carries eight distinct bullets.
  See the `int-1311a integration fix:` commit that adds it.
- **Finding 3 (cited, not a code change).** Disclosed decision 4's stated reason ("the plan says assemble, never
  author") does not appear in PLAN-int-1311a.md's text; noted here so the manager can see the reason offered for the
  (now-fixed) finding 1 was not drawn from the plan. The related 226k-core gap is left for the manager to rule on, as
  the review recommends (226k is not a plan-listed branch; its bullet describes unmerged grow-branch content).
- **Nit 4 (fixed).** Trailing newlines added to `engines/qfn/include/strata/program/grow_wait.hpp` and
  `models/__init__.py`; `grow_wait_test` rebuilt (g++ -std=c++20 -Wall -Wextra, rc=0) and passed, `models` imports
  clean.
- **Nits 5, 6 (engine C++, pacing-only) not changed here.** `slot_yarn`'s wait branch returning before
  `device_fatal_if_sticky` and `GrowWait::next/said` not resetting across slot reuse are pacing/diagnosis behaviours
  in `generate.cpp`; changing them is a behavioural edit to engine C++ that this CPU-only pass cannot exercise (no
  GPU, no CUDA/HIP/Metal compile), so they are left for the manager's card tests rather than risk an unverified
  engine change. Nit 7 (the pre-existing flaky `test_vision_elastic`) passed in the review's full-suite run and no
  merge touched it; nothing to do.