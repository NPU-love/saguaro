# REPORT-int-1311e.md - rc2's last step: hip-hide-igpu onto int-1311d + the full CPU verification int-1311d skipped

Base `02cdfa7147` (int-1311d's tip, passed review). VERSION stays `1.3.11-rc1` - the rc2 bump and the report-untracking
belong to the release owner's final commit. This run changed no code: the plan's merge was already in the base and the
full CPU verification found no merge artifact to fix. The only new file is this report.

## 1. The merge: saguaro/q1-hip-hide-igpu is already in the base

The plan's merge - `8422aebebd` "serve/build: hide HIP devices the engine has no code for on automatic starts; build
strata-device in the stock HIP build (its probe never ran)" - was **already an ancestor of the base** before this run
started. int-1311d's review carried it as the sole FIX-FIRST (UPDATE 4) and int-1311d's fix chain merged it as
`a04d0265a4`. Verified here, first-hand:

- `git merge-base --is-ancestor saguaro/q1-hip-hide-igpu HEAD` -> yes; `git log HEAD..saguaro/q1-hip-hide-igpu` is
  empty (the branch tip `8422aebebd` is HEAD's ancestor, nothing missing).
- All four files the branch touches are in the tree and **byte-identical to the branch tip**
  (`git diff 8422aebebd HEAD -- serve/qfn_engine.py serve/test_pick_hip_devices.py CMakeLists.txt` is empty):
  - `serve/test_pick_hip_devices.py` - in the tree; its **8 tests ran in this run's serve suite, all ok**
    (test_igpu_first_still_picks_the_card, test_card_without_code_hidden_beside_one_with_code, test_igpu_only_machine_unchanged, ...).
  - `serve/qfn_engine.py` - `pick_hip_devices` (qfn_engine.py:4541) and the `HIP_VISIBLE_DEVICES` logic present.
  - `CMakeLists.txt` - the stock HIP build now runs `--build <BINARY_DIR> --target strata strata-device` (the probe
    the automatic card choice runs, which it had not built).
  - `CHANGELOG.md` - the bullet ("AMD: the engine no longer opens the integrated chip it cannot run on") is the
    **first** bullet of the 1.3.11 section, as the plan asks.
- The generator rule is moot and honoured: `tools/saguaro/extract_qfn_engine.py` and `engines/qfn/serve/server.py`
  are absent from this tree; `serve/qfn_engine.py` was not hand-edited (the merge applied the branch's own commit).

No new merge commit was made - the branch is already an ancestor, so a merge is a no-op. **No code changed in this run.**

## 2. The full CPU verification (what the scripted merge stopped before)

The scripted merge (MERGE-STATUS.md, `.merge-rc` 4) ran a CPU-only configure/build/ctest and the serve and tools
suites, then stopped on the suite failures. It left the ctest's `EXCLUDE_FROM_ALL` registrations unbuilt (11 "Not
Run") and did not classify the suite failures. This run completed it, following the project's own CPU-verification
recipe (`.github/workflows/tests.yml`'s `cpu-ctest` and `python` jobs). Every step CPU-only; no GPU, engine or
`nvidia-smi` was run; ctest ran with `CUDA_VISIBLE_DEVICES=` (the GPU hidden). Logs and the build tree under
`scratch/int1311e/` (gitignored).

| step | command | result |
|---|---|---|
| configure | `cmake -B scratch/int1311e/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DMAYA_BUILD_TESTS=ON -DMAYA_GGML_DIR=<cached llama.cpp fetch>` | **rc 0**, 5.3 s, CPU backend only, no CUDA/HIP, ggml commit `3cf03257f` (the pinned one). `-DMAYA_GGML_DIR` points at the fetch the scripted merge already made (`scratch/merge/build/_deps/maya_llamacpp-src`) so no multi-minute re-clone. |
| build | `ninja -C scratch/int1311e/build -j 24` | **rc 0**, 206 targets, 3 m 48 s, zero errors/FAILED. |
| build (EXCLUDE_FROM_ALL) | `ninja -C ... ds4_engram_reader_test ... granule_arena_test` (the 11 by name, per CI) | **rc 0**, 23 targets, 7 s. |
| ctest | `CUDA_VISIBLE_DEVICES= ctest --test-dir scratch/int1311e/build --output-on-failure` | **rc 0 - 100% passed, 0 failed out of 86**, 61.7 s. The 11 the scripted merge left "Not Run" (ds4_engram_reader, ds4_multi_attn_plan, ds4_prompt_mem, ds4_cpu_prepare_rows, ds4_cpu_prepare_stub, hipblaslt_table_list, env_report, env_switch, idle_gate, glm_live_pf, granule_arena) all **built and passed** here. |
| serve suite | `python -m unittest discover -s serve -p "test_*.py" -t . -v` | **rc 0 - Ran 2068 tests, OK (skipped=24)**, 1010.9 s. No failures, no errors. |
| tools suite | `python -m unittest discover -s tools -p "test_*.py"` | **rc 1 - Ran 3008 tests, FAILED (failures=5, errors=2, skipped=33)**, 742.5 s. See section 4. |

### On "the stock CUDA 13.1 sm_75 flags"

The plan words the build as "ninja, the stock CUDA 13.1 sm_75 flags". This verification **configures no CUDA/HIP**, for
three reasons, and the GPU build is left to the manager (section 6):

1. The standing rule for this run is "build GPU code, run CPU-only tests, leave GPU tests to the manager". A
   `MAYA_ENABLE_CUDA=ON` configure registers the GPU parity tests in ctest (glm_layer_graph_test, exl3_test,
   glm_moe_rows_test, glm_rows_kernels_test, glm_rows_attn_test, glm_lat8_test, dp4a_sm60_test, pf_wmma_parity,
   glm_dflash_test, glm_mv_bench, the native_*_parity set) - running those is exactly what is forbidden, and with the
   cards busy they could not run anyway.
2. The project's own CPU verification (`.github/workflows/tests.yml`'s `cpu-ctest` job) is deliberately CPU-only:
   "configured with no CUDA/HIP and run with the GPU hidden ... this job never configures a toolkit, so it cannot
   reach them." This run follows that recipe.
3. The plan's merge adds **no GPU kernel**: hip-hide-igpu touches a CHANGELOG bullet, the HIP build's target list
   (CMakeLists), `serve/qfn_engine.py` (Python) and its test. There is no new `.cu` for a sm_75 pass to check, and
   int-1311d already did the compile-only sm_75 pass of the engine files the rc2 merges touch (REPORT-int-1311d.md
   section 3). The real GPU gate - a CUDA 12.x / ROCm build on a card box - is the manager's.

## 3. The known-flaky serve tests: rerun once, they pass

The plan names two flaky serve tests. Both **errored in the scripted merge's run** (MERGE-STATUS.md shows
`test_starting`'s `TimeoutExpired`; the second was `test_load_crash`'s) and both **passed in this run**:

- `serve.test_load_crash.RealCrash.test_a_direct_start_stands_with_the_crash_page` - ok in the full serve run, and ok
  again on an explicit one-test rerun.
- `serve.test_starting.RealStart.test_a_failed_load_stands_with_the_error_and_offers_the_last_config` - ok in the
  full serve run, and ok again on the explicit rerun (`Ran 2 tests in 4.1 s, OK`).

The full serve suite is green (2068 tests, OK), so nothing else in serve needs noting. The 24 skips are the suite's
own (GPU/card-gated cases).

## 4. The tools suite: 5 failures + 2 errors - all pre-existing, none a merge artifact

The scripted merge had 9 failures + 2 errors here; this run has 5 + 2. The **four that did not reproduce**
(test_p40_sweep_disk's ctrl-C trap, test_setup_ling's sha256, two test_setup_tui screen/ctrl-C cases) are the flaky
ones - they passed here. The **5 + 2 that remain are identical to the scripted merge's** (consistent, not flaky) and
each was traced to a cause that predates this run's merge; none is a merge artifact of hip-hide-igpu, so per the plan
they are reported, not fixed:

| failure | what it is | why it is not a merge artifact |
|---|---|---|
| ERROR test_glm_oracle | `ModuleNotFoundError: No module named 'glm'` - the test adds `ref/` to sys.path and imports `ref/glm.py`. | The optional `ref/` directory is absent from this worktree (the task brief itself says "and ./ref/ **if present**"). The test file is an ancestor of the rc2 base. Environmental. |
| ERROR test_shards | `ModuleNotFoundError: No module named 'load'` - via strata_pack -> canonical_xcheck's `from load import _dequant_flat` (also `ref/`). | Same: `ref/` absent; pre-existing test file. Environmental. |
| FAIL test_no_unmapped_route_families (test_api_doc) | `POST /slots/*` (serve/server.py:10511) has no docs/USING.md row and no PREFIX_ROUTES entry. | The route came from `eb2dfd09fc` (port-slots-save-restore part 1, 2026-12-13), an **ancestor of the rc2 base** `df7ac3d323`; that commit touched only serve/server.py and never added the doc row. A pre-existing doc gap in an earlier feature. |
| FAIL test_check_passes_over_the_worktree (test_rename_upstream) | `rename_upstream.py --check` rc 1: "17 file(s) would change" (16 internal + 1 settings) + a MAYA_GLM_SPLIT collision. | The plan's merge files are **not** flagged. Of the 17, only docs/SETTINGS.md was touched by int-1311d, and its STRATA_/MAYA_ mentions are pre-existing (6 at `df7ac3d323`, 6 now, int-1311d added none); the other 16 predate `df7ac3d323`. The rename tool/test date to 1.3.6. Pre-existing residue. |
| FAIL test_env_check_does_not_see_the_test_module_fixture (test_rename_upstream) | `rename_env.py --check` rc 1. | Same rename layer, same pre-existing residue. |
| FAIL test_internal_tool_check_passes_over_the_worktree (test_rename_upstream) | `rename_internal_maya.py --check` rc 1. | Same rename layer, same pre-existing residue. |
| FAIL test_no_task_files_tracked (test_repo_tidy) | Flags tracked agent task files: FIX-REPORT.md, REPORT-int-1311c.md, REPORT-int-1311d.md, REVIEW-RESULT.md. | Pre-existing and disclosed: REPORT-int-1311d.md's open question 2 records that this test "already flags the base's REPORT-int-1311c.md", and the house pattern commits each run's report (manager-accepted for int-1311b/c/d) with the untracking deferred to the rc final commit. This run's REPORT-int-1311e.md will be the fifth such file. |

The rename-tool check was run read-only (`--check`, writes nothing) only to classify these; it is the gate the
failing test itself invokes. No file was changed by it.

## 5. What changed, and the files

- **Code: nothing.** The plan's merge was already in the base (section 1); the verification found no merge artifact
  (section 4); the flaky serve tests pass (section 3). No source, test, doc or build file was edited.
- **New file:** `REPORT-int-1311e.md` (this report), committed per the run instruction.
- **Left untracked, per the plan:** `MERGE-STATUS.md` (the scripted merge's record) and `.merge-rc`. `scratch/`
  (this run's build tree and logs) is gitignored.

## 6. GPU work left to the manager (nothing here ran a GPU, the engine or nvidia-smi)

Carrying int-1311d's list (REPORT-int-1311d.md section 4) forward, plus this run's merge's own check:

1. **The engine build on a card box with CUDA 12.x** - the real gate. The new rc2 kernels are sm_60 / sm_61 only and
   nvcc 13.1 here cannot compile for them; int-1311d's sm_75 passes prove the merged tree parses, not that the Pascal
   kernels compile or run.
2. **The hip-hide-igpu check on an AMD box** (this run's merge): an automatic HIP start on a Ryzen-with-iGPU-beside-a-
   9070-XT box must show the engine only the devices the build has code for (`HIP_VISIBLE_DEVICES`), keep an iGPU the
   build was compiled for, and use a card named in the config / env as named; and the stock HIP build must now build
   and run the `strata-device` probe. `serve/test_pick_hip_devices.py` (8 tests) pins the pure logic CPU-side; the
   device side needs the AMD card.
3. **The AMD / HIP build** - resolves pr25's H-1 (`__funnelshift_r` in expert_p40.cuh); check_hip_compat.py is blind
   to device intrinsics.
4. **sm61_expert_grp_parity on the P40, both arms** - pr25's H-2 rework (the fb-1B case moved Q5_K -> Q4_K) has never
   run on a card.
5. **PR #19's card check** (the bitwise A/B and the VRAM gate's one load line), **PR #20's three kernels**, **PR #21's
   router fusion**, **SAGUARO_TSUM's P40 A/B**, **issue #27's end-to-end check** - as listed in REPORT-int-1311d.md.
6. **The GPU ctest registrations** a CUDA/HIP configure adds and this CPU-only run cannot reach: glm_layer_graph_test,
   exl3_test (+ exl3_exllamav3; exl3_mv1/mv_generic on HIP), glm_moe_rows_test, glm_rows_kernels_test,
   glm_rows_attn_test, glm_lat8_test, dp4a_sm60_test, pf_wmma_parity, glm_dflash_test, glm_mv_bench, and the
   native_*_parity set (with an oracle build).
7. **The full ctest on a card box**, which subsumes 4-6's test-side arms.

## 7. Open questions

1. **The tools suite's 5 + 2 are reported, not fixed** - none is a merge artifact of this plan's merge (section 4).
   The manager's call: whether the rename residue (17 files + the MAYA_GLM_SPLIT collision) and the `/slots/` doc gap
   are due a product pass now, and whether `ref/` should be present on verification boxes (its absence is the sole
   cause of the two ERROR tests). Fixing any of these here would have been a change beyond the plan's merge.
2. **This report is committed, so test_no_task_files_tracked will flag it** (with the four pre-existing task files)
   until the rc final commit untracks them - the disclosed deviation int-1311b/c/d took on the manager's acceptance.
   The plan's only untracked line is MERGE-STATUS.md, which is left untracked.
3. **"the stock CUDA 13.1 sm_75 flags" vs this run's CPU-only configure** (section 2): if the manager wants a CUDA
   compile pass of the whole tree on this box, it needs `CMAKE_CUDA_ARCHITECTURES=75` named (no GPU for `native`
   detection) and would still leave the GPU tests to the cards; the plan's merge itself adds no GPU kernel to check.
4. **MERGE-STATUS.md / .merge-rc left untracked** per the plan; if the rc final commit should record or remove them,
   that is the release owner's step.

## 8. Rules

No GPU, no engine, no `nvidia-smi`; no CUDA/HIP configured; ctest ran with `CUDA_VISIBLE_DEVICES=`. Only the plan's
test modules ran (ctest, the serve suite, the tools suite), one at a time; the rename tools were run read-only
(`--check`) solely to classify the tools-suite failures. No file outside the worktree was read, listed or written
(the one absolute path is the permitted `/opt/llm/saguaro/.venv/bin/python`); relative paths only. No `cd`, no
`git stash`, no `pkill -f` / `pgrep -f`; scratch under `scratch/int1311e/`; no sub-agents; no questions asked; no
`Co-Authored-By`, `Claude-Session` or `Assisted-by` lines in any commit; `git add` by named path only, never `-A`.