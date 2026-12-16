# REPORT-p1-delete-sycl - 1.4 P1 item 2 (ref/PLAN-migration.md P1; D-016 / PLAT-8)

Base `03991d8aa7` on `saguaro/q1-p1-delete-sycl`. Two code commits + this report; every numbered plan item below
is done. No GPU anything: no CUDA/HIP test binary, no engine, no nvidia-smi (the configures named an explicit
arch, so native detection never ran; compiler checks compile and link only, nothing executes on a card).

## 1. What the plan required, and what each item did

**Item 1 - delete the SYCL `maya-ik2` build target and its private CPU-lane copy (CMake + sources only it uses);
keep docs/INTEL_ARC.md.** Commit `246f15fe56`, -2275 lines:

- `CMakeLists.txt` -153 lines, two blocks:
  - the whole `MAYA_ENABLE_SYCL` block (was :72-211, 140 lines): `maya_sycl_runtime` (INTERFACE), the oneMKL
    search + `maya-onemkl` (the Linux shim library), the SYCL `ik2_kernels` static library and its
    `ik2_kernels_test` / `ik2_off_test`, `maya-ik2` itself with its private CPU-lane copy `_ik2_sycl_lane`
    (`src/ik2/ik2_lane.cpp`, `src/hy4/hy4_lane.cpp`, `src/hy4/ds4/ds4_iq_cpu.cpp`,
    `src/hy4/ds4/ds4_gguf_cpu.cpp` - the same four sources saguaro-ik2 links, compiled privately into the SYCL
    target; the files themselves stay, they are not SYCL-only), and `sycl_compat_test`. The block's three
    `add_test` registrations went with it - all three were inside `if(MAYA_ENABLE_SYCL)`, so no no-CUDA configure
    ever registered them.
  - the icx-on-Windows VNNI/VBMI block gated on `MAYA_ENABLE_SYCL` (was :2721-2733, 13 lines) - dead with the
    option gone (icx exists only for the SYCL backend).
- the seven files the SYCL build alone used (2122 lines): `src/platform/sycl_onemkl_shim.cpp` (16),
  `tests/sycl_compat_test.cpp` (552), `include/maya/sycl_compat/cublas_v2.h` (760), `cuda_fp16.h` (43),
  `cuda_fp8.h` (2), `cuda_runtime.h` (621), `intrinsics.hpp` (128). Verified before deleting: the only
  references to them anywhere were inside the deleted block, `include/maya/gpu_kernel.h`'s `MAYA_USE_SYCL`-guarded
  include, and the two deleted files themselves; no CMake target outside the block adds `include/maya/sycl_compat`
  to an include path; no workflow, script or CI file mentions `MAYA_ENABLE_SYCL`.
- kept, per the plan and D-016's "keep the door open": `docs/INTEL_ARC.md` (untouched); the `MAYA_USE_SYCL` hooks
  in the shared engine sources (`src/ik2/ik2_main.cu`, `ik2_off.cu`, `ik2_off.cuh`, `ik2_kernels.cuh`,
  `ik2_iq_tables.h`, `src/core/device.cu`, `include/maya/gpu_kernel.h`) - the CHANGELOG v1.1.90 intake pattern
  ("unused by our .cu until the port, harmless for the CUDA and HIP builds"); every CUDA-side ik2 target
  (`saguaro-ik2`, `ik2_kernels`, `ik2_kernels_test`, `ik2_off_test`, `ik2_cpu_test`, the CPU-only ik2 tests)
  untouched; setup.py's Intel detection and saguaro.py's recognition side untouched.

**Item 2 - setup keeps refusing `--backend intel` with its one-line message pointing to docs/INTEL_ARC.md
(test it).** Commit `c503a8c651`:

- `saguaro.py:1938` `INTEL_NO_ENGINE` is now: "Intel Arc is not supported by this version's engines yet (the SYCL
  port of Inkling 2 Mini's engine is not in this build - docs/INTEL_ARC.md has what runs on an Arc card today)" -
  PLAT-8's "setup keeps refusing `--backend intel` with a pointer to docs/INTEL_ARC.md until it is built". The
  refusal's two call sites (`check_pc` :2478, `_set_up` :8124), the hint and `INTEL_STOPPED` are unchanged; the
  X1 comment above the constant records the build block's deletion and that the port re-adds it. The recognition
  side stays in place per X1 (`check_intel_pc`, `first_run_backend`, `compile_engine_intel`, the build folder).
- `tools/test_setup_intel.py`: `test_backend_refused` (all three model/family pairs) and `test_setup_refused` now
  also assert the line contains `docs/INTEL_ARC.md` and that the file exists (`m.ROOT / "docs" / "INTEL_ARC.md"`).

**Item 3 - every other target still configures (cmake configure dry run for CUDA; list what you ran).**
Verification only - no file changed, so no commit for this step (the build trees and logs are under gitignored
`scratch/`). Four configures, all rc=0, all CPU-only. Toolchain: nvcc 13.1.115 (V13.1.115) put on PATH from
`/usr/local/cuda-13.1/bin` - the folder saguaro.py's own `nvcc_candidates()` scans - with host GNU 14.2.0;
generator Unix Makefiles; cmake 3.31.6; venv python 3.13.5. `-DCMAKE_CUDA_ARCHITECTURES=75` named explicitly in
the CUDA runs, so the `native` branch (and any nvidia-smi) never ran. The CUDA configure's FetchContent fetched
the pinned llama.cpp `3cf03257f` (the pin CI and int-1310e use) into `scratch/build-p1sycl-cuda/_deps`.

1. `cmake -S . -B scratch/build-p1sycl-cuda -DMAYA_ENABLE_CUDA=ON -DCMAKE_CUDA_ARCHITECTURES=75`
   -> rc=0 (log `scratch/configure-cuda.log`): "Saguaro: CUDA enabled, arch 75", "Saguaro: maya-mm3 for 75",
   "Saguaro: saguaro-ik2 for 75". 832 targets (`scratch/targets-cuda.txt`, via `make help`): maya (saguaro-glm),
   maya-ds4, maya-hy4, maya-mm3, saguaro-ik2, saguaro-ling, the ik2/CPU test programs, strata_fmt + tests - and
   zero `maya-ik2` / `sycl` / `onemkl` targets (grep over the list: no match). `ctest -N`: 65 registrations, the
   CUDA-side ik2 ones (`ik2_kernels_test`, `ik2_wgmma_test`, `ik2_attn_rows_test`) among them - the CUDA block's
   own, untouched.
2. `cmake -S . -B scratch/build-p1sycl-default` -> rc=0 (`scratch/configure-default.log`): 113 targets
   (`scratch/targets-default.txt`), no SYCL names; `ctest -N` 0 - `MAYA_BUILD_TESTS` defaults OFF here because
   `tests/CMakeLists.txt` was never committed (the CI job says it explicitly; see run 3).
3. `cmake -S . -B scratch/build-p1sycl-cputests -DMAYA_BUILD_TESTS=ON` (the CI `cpu-ctest` job's shape,
   `.github/workflows/tests.yml:133`) -> rc=0 (`scratch/configure-cputests.log`); `ctest -N` 86 registrations
   (`scratch/tests-cputests.txt`). The workflow comment's "84 on a Linux runner" is the GitHub runner's count -
   an environment delta that predates this run (this host's configure also differs from CI's: no `MAYA_GGML_DIR`,
   no Ninja, no Release). Nothing here moved: the three deleted `add_test`s were SYCL-gated and this configure
   never registered them, and none of the 86 names is a SYCL target (the seven ik2 names in it - `ik2_convs_test`,
   `ik2_tier_test`, `ik2_slot_persist_test`, `ik2_lane_tune_test`, `ik2_metal_ref_test`, `ik2_gguf_ik2_test`,
   `ik2_metal_engine_test` - are the CPU block's own).
4. `cmake -S . -B scratch/build-p1sycl-qfn -DMAYA_ENABLE_CUDA=ON -DCMAKE_CUDA_ARCHITECTURES=75 -DSAGUARO_QFN=ON
   -DSAGUARO_QFN_GGML_DIR=scratch/build-p1sycl-cuda/_deps/maya_llamacpp-src` -> rc=0
   (`scratch/configure-qfn.log`): "Saguaro: saguaro-qfn for sm_75 (this build's arch list)" - the opt-in QFN
   ExternalProject wiring still configures (its sub-build runs at build time, not configure).

Not run, and why: a HIP configure (no ROCm on this host - pre-existing, and the deleted block was orthogonal to
HIP: its only HIP contact was the "enable only one of CUDA, HIP and SYCL" guard that went with it); a Metal
configure (Apple-only); any build or test binary (the plan asks for configure dry runs; compiles and card runs
stay with the manager's CI and cards).

**Item 4 - this report**, with the rules checked and the deleted-files list.

## 2. Rules checked

- **PLAT-8** (the rule this item implements, ref/SPEC-saguaro.md:249): the SYCL `maya-ik2` target and its
  CPU-lane copy are deleted (commit `246f15fe56`); setup keeps refusing `--backend intel` with a pointer to
  docs/INTEL_ARC.md (commit `c503a8c651`, tested); the backend interface still lets a SYCL backend plug in
  without touching families - the `MAYA_USE_SYCL` seams in the shared engine sources are untouched, and the
  deleted block was ik2-only anyway.
- **PLAT-1** (first class: CUDA sm_61/70/75/120, HIP RDNA4, Metal - a break is a regression): no CUDA/HIP/Metal
  target's sources, flags or registrations changed; the CUDA configure dry run configures every engine target
  (item 3, run 1).
- **PLAT-6** (two CUDA toolchains): untouched - the dry runs used the host's 13.1 with an explicit sm_75; nothing
  in the diff touches toolkit selection or the arch guards.
- **VER-6 / D-017**: every numbered plan item is listed above with its commit; the rules checked are named here;
  no test was weakened - the two test edits add assertions to existing tests.
- **D-016** (the decision behind the item): implemented as written - delete in P1, door open, refusal stays.

## 3. Deleted-files list (plan item 1's required list)

CMake (edited, not deleted): `CMakeLists.txt` -153 lines (the `MAYA_ENABLE_SYCL` block, was :72-211, and the
icx-on-Windows block gated on it, was :2721-2733).

Files deleted (7, 2122 lines):

| file | lines | used by |
|---|---:|---|
| `src/platform/sycl_onemkl_shim.cpp` | 16 | `maya-onemkl` only |
| `tests/sycl_compat_test.cpp` | 552 | `sycl_compat_test` only |
| `include/maya/sycl_compat/cublas_v2.h` | 760 | the SYCL build only |
| `include/maya/sycl_compat/cuda_fp16.h` | 43 | the SYCL build only |
| `include/maya/sycl_compat/cuda_fp8.h` | 2 | the SYCL build only |
| `include/maya/sycl_compat/cuda_runtime.h` | 621 | the SYCL build only |
| `include/maya/sycl_compat/intrinsics.hpp` | 128 | the SYCL build only |

Totals for the run: 10 files changed, 9 insertions(+), 2278 deletions(-) (`git diff 03991d8aa7..HEAD --stat`;
`git diff --check` clean). The four CPU-lane sources the SYCL target compiled privately (`src/ik2/ik2_lane.cpp`,
`src/hy4/hy4_lane.cpp`, `src/hy4/ds4/ds4_iq_cpu.cpp`, `src/hy4/ds4/ds4_gguf_cpu.cpp`) are NOT in the list - they
are shared with saguaro-ik2, maya-hy4 and the ik2 tests; what went is the SYCL target's private compilation of
them. `docs/INTEL_ARC.md` kept per the plan.

## 4. Tests run and their results

The plan names one test surface (item 2's "(test it)"); its module, run once, one at a time, CPU-only,
`TMPDIR=scratch`, `/opt/llm/saguaro/.venv/bin/python` (3.13.5):

- `python -m unittest tools.test_setup_intel -v` -> **14 tests OK** in 0.93 s. Includes the two extended tests
  (`Backend.test_backend_refused`, `Backend.test_setup_refused` - now asserting the `docs/INTEL_ARC.md` pointer
  and the file's existence) and the untouched recognition-side tests (`test_first_run`, `test_build_folder`,
  `test_integrated_refused`, `test_two_gpus_refused`, `test_oneapi_found`, `test_monitor_card`, the six
  `IntelGpus` detection tests).

No other test module was run (the plan names none). Inspection-only notes on modules that read what changed:
`tools/test_changed.py`'s `src/hy4/hy4_lane.cpp` -> {Hy4, Inkling} classification still holds through
saguaro-ik2's `_ik2_lane_sources` (the SYCL block was a second route to the same set); `tools/test_docs_new_engines.py`
checks user-facing doc pages, none of which changed.

## 5. GPU

Nothing run on a card, nothing owed to the cards for this change: the deleted target never built or ran here (it
needed IntelLLVM and an Arc), and no shipped target's sources or flags moved - the CUDA configure dry runs (item 3)
are the build-side check this work can owe. The CI build matrix (CUDA 12.x/13.x, HIP, Windows, the cpu-ctest job)
re-runs untouched on merge. The manager's card lists (int-1310e REPORT section 5's nine items and later) are
unaffected by this diff.

## 6. Open questions

1. `saguaro.py:2076` (`compile_engine_intel`) still passes `-DMAYA_ENABLE_SYCL=ON` to cmake. Kept per X1's design
   ("the recognition side ... stays in place, and the port takes the two fails below out to flip it on"): the path
   is unreachable (setup refuses first), and after the deletion the flag is an unused cache variable CMake
   accepts silently. The SYCL port re-adds the block and the flag means something again. One-line removal if the
   manager prefers it gone now - not done, since item 2 keeps the refusal and its surrounding side.
2. `include/maya/gpu_kernel.h:25`'s `#if defined(MAYA_USE_SYCL)` include now names the deleted
   `include/maya/sycl_compat/cuda_runtime.h`. Unreachable (nothing defines `MAYA_USE_SYCL` after the deletion;
   the macro's only definer was `maya_sycl_runtime`), kept as part of the port seam with the other dormant hooks -
   the CHANGELOG v1.1.90 pattern. Same category: `ik2_kernels.cuh`'s `xe_*` declarations, the `ik2_main.cu` /
   `ik2_off.cu` / `ik2_off.cuh` / `ik2_iq_tables.h` hooks, `device.cu`'s guard.
3. The `cpu-ctest` workflow comment's "84 on a Linux runner" vs this host's 86 registrations under
   `MAYA_BUILD_TESTS=ON` - environment delta, pre-existing (see item 3, run 3); the comment is the runner's count,
   not an assertion, and this work moved no CPU registration.
4. Name maps and records that still say `maya-ik2`, left per the plan's scope (CMake + exclusive sources + the
   kept doc): `tools/ci/t1.py:45` and `tools/card_tests/cardrun.py:87` (exe-name -> family maps; the binary is no
   longer built, so the entries simply never match), `serve/server.py:1793`'s exe-name check,
   `tools/test_bench.py`'s fixtures, `docs/RELEASE-CHECKS.md`'s example output, and the `docs/design/arch14/`
   records (legacy-names.md :301/:304/:37/:70-78, gpuless-ci.md :74, cpu-simd.md :216 - design records of the
   12-15 audit whose line numbers now point at deleted code; a docs sweep if the manager wants them current).
5. `engines/qfn`'s own experimental `SAGUARO_ENABLE_SYCL` option (engines/qfn/CMakeLists.txt:24-31, the PR #423
   community port, `add_subdirectory(sycl)` - the directory is not in this tree) is untouched: a different project
   from the root `maya-ik2` SYCL target, and the plan names only maya-ik2. Enabling it would fail at
   `add_subdirectory` - pre-existing.
6. CHANGELOG.md and the release notes were not touched (historical records; the 1.4.0-rc1 notes' wording is the
   manager's at release time).

## 7. Commits

- `246f15fe56` - item 1: the CMake block + the icx block + the seven files (-2275 lines).
- `c503a8c651` - item 2: the refusal message's pointer + the two test assertions.
- item 3: verification only, no file change, no commit (trees and logs under gitignored `scratch/`:
  `build-p1sycl-{cuda,default,cputests,qfn}`, `configure-*.log`, `targets-*.txt`, `tests-*.txt`,
  `sycl_block_deleted.txt` - the deleted block verbatim, `delete_sycl_block.py` - the asserted line-range delete).
- this report - force-added past the shared `info/exclude` that names `REPORT-*.md` (the house way);
  `PLAN-p1-delete-sycl.md` and the plan's `ref/` copies stay untracked per the house pattern.

Housekeeping: unattended, no sub-agents, no questions asked; relative paths only (the sanctioned venv python the
one absolute interpreter path; the nvcc PATH export read the toolkit folder saguaro.py's own candidate scan names);
no `git stash`, no `git add -A` (named paths only); no GPU, no engine, no nvidia-smi; no attribution lines.