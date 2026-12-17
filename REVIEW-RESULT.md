# REVIEW-RESULT.md - review of the int-1311a integration

Verdict: **FIX-FIRST** - one plan-required item is missing: the CHANGELOG bullet for the
merged, plan-listed `q1-mac-slotgive-review` branch (finding 1). Everything else conforms: the
nine `--no-ff` merges are structurally exactly as REPORT-int-1311a.md describes, every conflict
resolution I checked is correct, no test was weakened, and the suites reproduce (serve 2060 OK;
tools - one deviation, finding 2). No GPU was touched by this review.

## What I reviewed (disclosed deviation from the brief's diff)

The brief names `git diff 84a81a62e8c653d7147b586b2893d9c32ee22b8a..HEAD`. That hash is merge 1's
**second parent** - the `q1-p40-dense-f32-thresholds` tip, which sits on the 1.3.9 line, not this
integration's base. `git diff 84a81a62e8..HEAD` is 317 files, +23987/-72345, dominated by
unrelated 1.3.10-vs-1.3.9 tree differences (the `bench/card-1310`, `bench/card-138` trees,
`tools/test_build_stamp.py` etc. exist in 1.3.10 but not on the p40 line; the -72345 is the
reverse of that) - it is not the integration's work. The plan's and report's base is
`d252157ace` (v1.3.10), so I reviewed **`git diff d252157ace..HEAD`** (43 files, +2706/-68),
which contains merge 1's p40 content too (`engines/qfn/src/prefill/gemm.cu`,
`gemm_f32_parity.cu`, `tools/test_dense_f32_thresholds.py`, `docs/SETTINGS.md`'s row) plus all
eight later merges and the two integration fixes. If the brief's hash was deliberate, note there
is no integration work in the 1.3.9-line direction to see.

Verification of the report's structure, all reproduced: nine `--no-ff` merges
(`05ed1d581e`, `5c252087d0`, `9037982383`, `8febc176ba`, `871568f146`, `b8fc09379c`,
`eb7723d31f`, `bce3e137d6`, `4f84ea4a1e`), first-parent chain intact, merge 1's first parent is
`d252157ace`, every second parent matches the report's table, plus two `int-1311a integration
fix:` commits (`41b282235a`, `8ad0519fe3`) and the REPORT commit `742c3ec1aa`. No contributor
PRs in the first-parent history. No merge commit carries a REPORT-/REVIEW-/PLAN-/FIX-REPORT file
(all nine merge trees checked); HEAD tracks only `REPORT-int-1311a.md`.

## Plan conformance (binding)

PLAN-int-1311a.md is one paragraph of requirements (no numbered items); no PLAN-UPDATE or RCA
file exists in the worktree and the plan names none. Each requirement, done (commit) or missing:

1. **Merge the enumerated branches, one `--no-ff` each, checking the review gate before each;
   skip any not yet reviewed and list it.** The gate `../../sup/STATUS.md` is unreadable from
   this worktree; the coder disclosed the proxy (a branch tip's own tip-level `REVIEW-RESULT.md`)
   and I verified it: all nine merged tips carry one, the three skipped branches do not, and the
   grow tip's is inherited (last touched by `5db2616294`, not its own). Per branch:
   - `q1-p40-dense-f32-thresholds` - **done** (`05ed1d581e`).
   - `q1-hip-batch-fault-grow` (contains `hip-batch-fault-226k`) - **done with disclosed
     adaptation**: the grow half is skipped and listed (its tip `87360d57d4` has no review of its
     own), and the reviewed 226k **core** was merged instead (`5c252087d0`, tip `5db2616294`).
     The plan's own review gate supports the split; `5db2616294` is an ancestor of `87360d57d4`
     (verified), so the later grow-half merge applies cleanly, as the report claims.
   - `q1-setup-single-gpu-keep` - **done** (`9037982383`).
   - `q1-ctx-bar-unbacked` - **done** (`8febc176ba`).
   - `q1-ctx-overalloc-notice` - **done** (`871568f146`).
   - `q1-bench-gen-batch`, `q1-gate-tmp-cleanup`, `q1-stop-save-backlog` - **done** (skipped and
     listed, per the gate; no tip-level review - verified).
   - `q1-wait-forever-refusal` - **done** (`b8fc09379c`).
   - `q1-grow-or-wait-1311`, `q1-metal-ctx-check-1311`, `q1-mac-slotgive-review` (the "if
     reviewed by then" three) - **done** (`eb7723d31f`, `bce3e137d6`, `4f84ea4a1e`).
2. **Not the contributor PRs (#19-#23).** - **done** (none in the history).
3. **After each merge: the CPU test suites (serve + tools) + the CUDA QFN build.** - **done with
   disclosed adaptations.** The Python suites ran after every merge that touched `serve/` or
   `tools/` (1, 3, 4, 5, 6, 7); merges 2, 8, 9 changed nothing under `serve/` or `tools/`
   (verifiable from each merge's file list - engine C++/Metal and CHANGELOG only) and the coder
   ran the pure-header CPU tests for the changed engine code instead (`batch_rows_test`,
   `grow_wait_test`, `ctx_check_test`, `arena_budget_test`). The CUDA QFN build is impossible on
   this host (no `nvcc` - verified) and the plan says "No GPU"; the coder ran the CPU-only QFN
   build instead and owed the real builds to the manager. I re-ran all of it at HEAD (below):
   serve 2060 OK, the four header tests pass warning-free, the CPU build configures and builds
   rc=0.
4. **Fix merge breakage in "int-1311a integration fix:" commits.** - **done** (`41b282235a`,
   `8ad0519fe3`; prefixes exact; neither is a test weakening - see check 5).
5. **Never weaken a test.** - **done.** The three changed test files, checked line by line:
   `serve/test_think_budget.py:13` binds `serve.models` by package instead of the bare name -
   the same module (`serve/models.py`, `own_defaults` at :1227) the bare import bound before the
   wait-forever branch's top-level `models/` package existed, matching the eleven existing
   `from serve import models` sites; `serve/test_qfn_vram_finish.py` is docstring-only;
   `serve/test_paul_kv_180k_2.py:416` searches `session_zero` past the trim - all five order
   pins (`assertGreater(i_save, 0)`, the four `assertLess`) and the "resumes from there, nothing
   lost" pin remain, and the pin now finds the CUDA branch's zero (the one in the same path as
   the trim) instead of mac-slotgive's Metal-branch zero earlier in the lambda - a strengthening,
   not a weakening. `serve/test_setup_qwen4.py`'s changed assertions track the setup branch's own
   reviewed behaviour change (single card kept as `a.gpu`) and add `assertIsNone` checks. The
   `test_saguaro_fake.py` refused-to-answered change rode in with the reviewed wait-forever merge
   (the branch's intent, and the opposite direction of the FIX-FIRST trigger).
6. **One CHANGELOG section "### Saguaro 1.3.11 (unreleased)" with each branch's bullet,
   deduplicated.** - **MISSING for one merged branch** (finding 1). The section exists
   (CHANGELOG.md:150, seven distinct bullets, no duplicates), placed below 1.3.10 - forced by
   `serve/test_update.py`'s `test_version_file_is_the_changelog_s_release` pin (verified: the top
   `### Saguaro X.Y.Z` heading must equal VERSION), and disclosed. But `q1-mac-slotgive-review`
   was merged and has no bullet.
7. **VERSION stays 1.3.10.** - **done** (VERSION untouched in the diff; content `1.3.10`).
8. **REPORT-int-1311a.md: merged/skipped, conflicts, test results, the card tests still owed per
   branch, "Rules checked".** - **done** (all present; one accuracy caveat - finding 2).
9. **No GPU.** - **done** (nothing GPU-bound in the run; no `nvcc` on the host either).

## Findings by severity

### Blocking (FIX-FIRST)

1. **The CHANGELOG's 1.3.11 section has no bullet for `q1-mac-slotgive-review`** - a merged,
   plan-listed branch with a user-visible (Metal) change: an idle conversation's K/V gives way
   past the footprint cap or under critical pressure, and a parked slot gives back its last turn
   save's whole capture (commits `71a5ac6e76`, `114e782fc6`, merged at `4f84ea4a1e`). The branch
   carries no CHANGELOG change of its own (verified: `git diff d252157ace..848c16b4b4 --
   CHANGELOG.md` is empty), and the coder declined to author one - disclosed decision 4, whose
   stated reason ("the plan says assemble, never author") appears nowhere in PLAN-int-1311a.md's
   text (finding 3). The plan's requirement is unconditional: "one CHANGELOG section ... with
   each branch's bullet, deduplicated". Under the binding rule a required item missing or
   declined is FIX-FIRST whatever the reason given. The fix is small: one bullet assembled from
   the two commits' own messages and merge 9's message. The related 226k-core gap (also disclosed,
   decision 4) is a different case and for the manager to rule on with it: 226k is not a
   plan-listed branch (the plan lists `q1-hip-batch-fault-grow`, which was skipped and listed per
   the gate), and its bullet lives on the unmerged grow branch describing the whole grow+wait+bound
   outcome - adopting it would describe unmerged content, while a core-only bullet would have to
   be authored. If the manager reads "each branch's bullet" as assembly-only (branches without a
   bullet contribute nothing), this finding drops to a nit - but the brief's rule resolves the
   ambiguity toward completion, so the verdict follows it.

### Non-blocking

2. **The tools suite at HEAD reports seven issues, not the six the report claims.** My run:
   `Ran 2966 tests ... FAILED (failures=5, errors=2, skipped=33)`. The seventh is
   `test_repo_tidy.RepoTidy.test_no_task_files_tracked` (tools/test_repo_tidy.py:16): it fails
   because `REPORT-int-1311a.md` is tracked - added by the run's own final commit `742c3ec1aa`
   (force-added past `info/exclude`, the house way), i.e. **after** the report's "final pass" run,
   whose numbers (failures=4 + errors=2) hold at `8ad0519fe3` (no task file tracked there -
   verified) but not at HEAD. This is the established house pattern on task branches (the test's
   own message says "drop them at the merge"; sibling tips track their REPORT-/REVIEW-RESULT.md
   files too, and this review's own `REVIEW-RESULT.md` will be the same), and the plan does not
   require the tools suite green at HEAD (the baseline itself carries six pre-existing issues).
   But the report's "Final state" claim is stale at the commit the manager will read: it should
   say the final pass predates the REPORT commit, and the task file must be dropped when this
   branch merges into release/1.3.x, or the tools suite goes red there. The other six match the
   report exactly: `test_glm_oracle` + `test_shards` ERROR (`ref/` absent - verified absent),
   `test_api_doc` FAIL, three `test_rename_upstream.RealTree` FAILs; the `FAIL: the on arm's mean
   KL ...` line in the log is ds4_w4a8 harness output, not a unittest failure, as the report
   explains.
3. **The report's "assemble, never author" claim is not in the plan.** Disclosed decision 4 cites
   the plan as saying "assemble, never author"; PLAN-int-1311a.md contains no such clause (it
   neither requires nor forbids authoring a bullet). Cited so the manager can see the reason
   offered for finding 1 does not come from the plan's text.

### Nits carried over from the branch reviews (not introduced by the integration; listed for
completeness - each was disclosed in the branch's own review)

4. `engines/qfn/include/strata/program/grow_wait.hpp:54` and `models/__init__.py:6` lack a
   trailing newline.
5. `engines/qfn/src/program/generate.cpp` - `slot_yarn`'s wait branch returns 2 before
   `device_fatal_if_sticky("a slot's move to YaRN")` (the `device_fatal_if_sticky("elastic slot
   grow")` check runs before the wait in `slot_grow_or_end`): a dead context waits to the
   serve-loop guard or the watchdog instead of aborting at once. Pacing/diagnosis only.
6. `engines/qfn/src/program/generate.cpp:18657` - `GrowWait::next/said` are not reset across
   slot reuse: a reused slot's new wait's first give-way run is delayed up to `kRetryMs`.
   Pacing-only.
7. The pre-existing flaky serve test (`test_vision_elastic`'s idle-thread window, disclosed
   decision 9) passed in my full-suite run; no merge touched it.

## The brief's other checks

- **Correctness bugs in the integration's conflict resolutions: none found.** Checked:
  `serve/server.py` - both sides kept at the two `/health` sites (the `eng_stamp` block at
  :10318 and `ub = svc._context_unbacked()` at :10321, correctly indented) and
  `_context_unbacked` added beside `clear_conversation_cache` (:6462); `engines/qfn/CMakeLists.txt`
  - both `vram_park_pick_test` (:2138-2140) and `grow_wait_test` (:2144-2146) kept;
  `engines/qfn/src/program/generate.cpp` merge 7 - the wait preamble plus 1.3.10's **five-argument**
  `slot_fit(b, need, false, quiet, 0)` (signature at :17830 takes five; call sites :18739/:18748)
  plus the branch's `Reclaim` declaration; `engines/qfn/metal/src/engine/window.cpp` merge 8 -
  `footprint_parts` and `ctx_figures` both kept (declaration :235 area, include :19); CHANGELOG
  and VERSION resolutions match the report (rerere's `1.3.11-dev` forced back each time).
- **Behaviour with the feature OFF unchanged: stands.** Each branch's own review proved its OFF
  paths byte-identical, and the integration keeps every guard: the Metal sites are all under
  `#if defined(SAGUARO_GPU_METAL)` with the CUDA `#else` lines verbatim (mac-slotgive's review
  proved this by preprocessing at v1.3.10 and the branch tip); `batch_row_bound`
  (batch_rows.hpp:53-57) falls back to `slot_cells` when there is no session bound and to -1 for
  a whole-backed session (verify.cpp:4772); `room_idle` only acts on the refusal path
  (qfn_engine.py:2865-2878) and the `_leave_slot` parameter is optional (:2831). The one
  always-visible change - `/health` now carries `over_allocated` (false when nothing is reported)
  (serve/server.py:10343) - is the overalloc branch's intended, reviewed design.
- **Locks, threads, stdout interleaving: clean.** No new locks anywhere in the integration diff;
  `grow_waits` is pump-thread-local (generate.cpp:18657, sized once from `bs.size()`); `room_idle`
  is per-request local (qfn_engine.py:2424); the new Metal HMEM/KMEM stdout lines are single
  `fwrite` + `fflush` (one write per line, generate.cpp's `metal_kv_note`); every other new engine
  line is a single stderr `fprintf`. No nested acquire of a non-reentrant lock introduced.
- **Generated file `serve/qfn_engine.py`: the rule is moot in this tree.** The generator
  (`tools/saguaro/extract_qfn_engine.py`) and `engines/qfn/serve` were deleted at `3b064de7d9`
  ("serve/qfn_engine.py is the source") before 1.3.10; there is no generated copy and nothing to
  regenerate. Its wait-forever change (`room_idle`, `ROOM_IDLE_REFUSALS_MAX = 2`) rode in via
  merge 6 from the reviewed branch - the integrator hand-edited nothing (verified: the only
  qfn_engine.py history in the range is the branch's own `d07d9fa2c3`).
- **Tests really exercise the changes: yes.** `tools/test_grow_or_wait.py` (9 source pins over
  generate.cpp's grow/yarn/end_slots_vram bodies), `tools/test_dense_f32_thresholds.py` (7, parses
  and evaluates gemm.cu's table), `serve/test_paul_kv_180k_2.py` (source pins), the four header
  tests (pure logic, all re-run here), `serve/test_saguaro_fake.py` (5, the fake engine's
  behaviour incl. the new refusal bound).
- **No paths outside the repo, no secrets: clean.** Diff scanned: the only absolute paths are the
  sanctioned `/opt/llm/saguaro/.venv/bin/python` inside REPORT files and `/opt/rocm/lib` as test
  fixture data; no keys, tokens or URLs added.

## Tests run in this review (CPU-only, one at a time)

- serve: `/opt/llm/saguaro/.venv/bin/python -m unittest discover -s serve -p "test_*.py" -t .`
  -> **Ran 2060 tests, OK (skipped=24)**, 0 failures - matches the report exactly (log:
  `scratch/review-int/serve.log`).
- tools: `... -m unittest discover -s tools -p "test_*.py"` -> **Ran 2966, failures=5 + errors=2**
  (the report's six + finding 2; log: `scratch/review-int/tools.log`).
- QFN CPU build (CUDA/HIP off): `cmake -S engines/qfn -B scratch/review-int/build-qfn-cpu` rc=0,
  full build rc=0, zero errors (`scratch/review-int/build.log`). (A plain configure has
  `SAGUARO_BUILD_TESTS=OFF`, so the ctest targets are not in it; the header tests below cover the
  changed pure logic, and the new `grow_wait_test` CMake block mirrors the adjacent
  `vram_park_pick_test` verbatim.)
- Header tests, `g++ -std=c++20 -Wall -Wextra`, all rc=0: `batch_rows_test` (ok),
  `grow_wait_test` (all passed), `ctx_check_test` (all checks passed), `arena_budget_test`
  (all passed).
- No GPU: no CUDA/HIP test binary built or run, no engine started, no `nvidia-smi`, no Metal
  toolchain used; the host has no `nvcc` (verified - the plan's "CUDA QFN build" is impossible
  here, which the report discloses).

## GPU / real-box tests owed to the manager (none run here - the report's per-branch lists stand,
repeated so this review carries them)

- **p40**: `gemm_f32_parity` on the P40 (both sets or `--qwen4`, exit 0); engine read A/B at the
  batch with the PR #19/#20 card set (`tools/card_tests/p40_sweep.sh --only SAGUARO_DENSE_F32=1`,
  8K/32K and short-chunk reads); the real pre-sm_75 CUDA 12.x sm_61 build (host has no nvcc);
  optional P100 (sm_60) smoke.
- **226k core**: the step-4 card repro on mortar's gfx1201 with and without the fix; a real
  HIP/ROCm-7.1 compile of `verify.cpp` + the engine and a CUDA compile for parity; the parity set
  (`verify_parity`, `verify_batch_parity`, `kv_stream_parity`, `kv_window_parity`,
  `qsa_scores_parity`/`qsa_scores_gfx1100_parity`, `rope_parity`); a single-conversation decode
  past 226K on the fix build.
- **setup**: the bug's own box (mortar, RX 9070 XT + iGPU, HIP): `--setup --yes` again with no
  flag and with `--gpu 0`, then engine start on the kept card; a two-card HIP box; the
  display-state notice end to end; the CUDA regression on a multi-GPU NVIDIA box.
- **ctx-bar**: Paul's box (2 x 512K, `SAGUARO_ELASTIC_SLOTS`): the red tail ~2.2 GiB over and
  `/metrics/prometheus` `saguaro_context_unbacked_bytes` at that figure; the browser CSS layout
  in both themes; a roomy box hides the tail.
- **overalloc**: Paul's box `/health` `over_allocated: true` with the ~17.0/~14.8 GiB figures; the
  browser layout; a roomy box hides the notice with `"over_allocated": false`; the ctx-bar base
  list stands.
- **wait-forever**: none owed (driver Python, CPU-tested against the stand-in); optional: the real
  engine's hopeless shape on a small card.
- **grow-or-wait**: the engine build (**CUDA and HIP**) with `generate.cpp` + `grow_wait.hpp`,
  zero errors/warnings; the card repro the fix is for; the RAM give-way on a card; the
  impossible-RAM end; the watchdog under a long wait; the YaRN path; the happy-path A/B against
  the PR #19/#20 card set.
- **metal-ctx-check**: the Mac Metal build (the qfn-metal CI job; a real Mac build +
  `saguaro-qfn --help`); the M2 Max 2 x 1M load (the 30.4 GB warning line, the HMEM/KMEM lines,
  the roomy box's guaranteed line); `ctx_check_test` through macos.yml; optional long-context run.
- **mac-slotgive**: Metal runtime - `served-smoke`, `restart-saves` (`vision_smoke --saves`),
  `tools/qwen4/long_ctx_check.py` (grow-200k / grow-ctx / restore / pair), the M2 Max 32 GB
  memory measurements; optional a full `strata` CUDA build + runtime suite.
- **From this review, additionally**: the real CUDA/HIP/Metal compiles the CPU build could not
  cover - `generate.cpp` and `verify.cpp` are not in the CPU build, and no Metal file compiles
  here (merges 2/7/8/9's engine C++ was validated only by the pure-header tests).

## Rules checked

none touched (plans/arch-next/SPEC-saguaro.md and tools/review_lint.py are both absent from this
worktree; the integration reuses the existing machinery - MEM-7/D-002/CTX-1, the give-way order,
the watchdog beat - and adds no new SPEC rule).

This review wrote only REVIEW-RESULT.md (and `scratch/review-int/` artifacts), committed nothing
else, touched no GPU, ran no sub-agents, asked nothing, used relative paths only (the one absolute
path is the sanctioned venv python), and added no attribution lines.