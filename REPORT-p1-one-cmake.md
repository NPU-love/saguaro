# REPORT-p1-one-cmake.md - PLAN-migration P1 item 3: QFN out of ExternalProject into the one CMake

The plan (`PLAN-p1-one-cmake.md`, four steps) asked for `engines/qfn` to leave its `ExternalProject_Add` and join the
top build with `add_subdirectory`, replicating every flag, define and arch list the ExternalProject passed exactly
(old vs new per target); no behaviour change - the same targets, outputs and install paths, with the `saguaro.py` /
`tools/` build paths kept working; a CPU check configuring both ways and diffing the compile flags per TU; and this
report. The gate is **G1 + G3, not G0, because the flags change** (`ref/PLAN-migration.md` P1.3, "review minor 4") -
and the flags do change in one place the diff makes plain: the ggml library the engine links (section 5.1). Nothing
here ran on a card; every configure is CPU-only and no engine binary was built or run.

The migration is committed as one step (`47ab908bcd`, three files, plus the comment fix `715edea2bc`); steps 2 and 3
are verification and changed no tracked file, so they have no commit of their own (section 1). The headline of the CPU check: of the 436 translation
units the old sub-build compiled, 416 appear in the new build with **every flag identical except two defines the top
project hands down** (`-DDS4_CUDA_PEER_AR=1 -DMAYA_VERSION="0.1.27"`, both inert for engines/qfn's sources - section
4.2); the other 20 TUs belong to target names the top project defines first and yield to it - each of those 20 has a
top-level counterpart that the new build compiles from the top tree's own sources (section 4.3).

## 1. What changed (commits, one per numbered step)

### Step 1 - `47ab908bcd` (+ `715edea2bc`, the HIP comment fix) - the two ExternalProject branches (plan item 1)

Three files, `git add` by name:

- **`CMakeLists.txt`** - the CUDA branch (`if(SAGUARO_QFN AND MAYA_ENABLE_CUDA)`, now `CMakeLists.txt:2743`) and the
  HIP branch (`elseif(SAGUARO_QFN AND MAYA_ENABLE_HIP)`, now `:2848`). Before this change the branches were an
  `ExternalProject_Add(qfn_engine ...)` at `CMakeLists.txt:2824` and `:2859` in `47ab908bcd`'s parent (the plan's
  "~2811, ~2845") plus
  `add_custom_target(saguaro-qfn DEPENDS qfn_engine)`. Each is now the ExternalProject's arguments as directory-scope
  variables plus `add_subdirectory(engines/qfn ${CMAKE_CURRENT_BINARY_DIR}/qfn EXCLUDE_FROM_ALL)`
  (`:2846`, `:2867`) plus a `saguaro-qfn` target naming the outputs the old `BUILD_COMMAND` built
  (`DEPENDS strata saguaro_kq saguaro_kq_tab` at `:2847`; `DEPENDS strata` at `:2868`, as the HIP
  `BUILD_COMMAND` built strata alone). The arch-list block, the `_qfn_isa` / `_qfn_tests` / `_qfn_extra` computation
  and both branch markers are untouched; the dead `include(ExternalProject)` came out of both branches (nothing
  pins it). The old ninja-finding block (`:2725-2742`, `_qfn_ninja` /
  `_qfn_make`) is now unused by both branches but stays - `tools/test_qfn_cmake.py:26-27` pins its text (open
  question 4).
- **`engines/qfn/CMakeLists.txt`** - four changes: (a) the in-parent block after `project()` (`:17-30`) reads the two
  `SAGUARO_QFN_*` markers and sets `CMAKE_BUILD_TYPE` / `CMAKE_CUDA_ARCHITECTURES` as normal variables **in this
  tree's scope only** - a normal variable in the top scope would reach the top's own targets at generate time too;
  (b) the ggml block is guarded with `if(TARGET ggml-base)` (`:2318`): in the top build the ggml library is the top
  project's (added at `CMakeLists.txt:2369` from the same checkout, `MAYA_GGML_DIR` / the pinned commit
  `3cf03257f219afbe7334045ff7c6a06ac68c627d` - the same pin both trees name); standalone, this tree's ggml with its
  flags, exactly as before (`:2325-2371`); (c) 42 `if(NOT TARGET ...)` guards - the target names the two trees share
  (the analysis in `scratch/p1-one-cmake/collisions.txt`; every colliding name verified guarded by
  `scratch/p1-one-cmake/check_guards.py`, "missing guards: none", block opens 276 / closes 276); (d) three
  `_own` flags (`:687`, `:1665-1676`, `:1943`, `:2933`, `:2961`) so the tests whose binaries the top project took
  are not registered against the top's binary under this tree's name. The generated-file paths
  (`ggml-tq-overlay`, `mmq_tab/`, `mmq_tab_kq/`) moved from `${CMAKE_BINARY_DIR}` to `${CMAKE_CURRENT_BINARY_DIR}` -
  the same folder inside the build tree, now spelled from this tree's side.
- **`engines/qfn/cmake/strata_ggml_tq_overlay.cmake`** - one line (`:17-22`): the trellis overlay's source moved from
  `${CMAKE_SOURCE_DIR}/third_party/ggml-tq` to `${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../third_party/ggml-tq`.
  `CMAKE_SOURCE_DIR` is the **top** project's since this tree joined it with `add_subdirectory`, and the first
  in-parent configure failed on it (`file failed to open for reading .../third_party/ggml-tq/iq1m-mmq-tiles.cuh`);
  the function's own directory is this tree's `cmake/` in every build shape that calls it - standalone and
  in-parent (the only two callers: `engines/qfn/CMakeLists.txt` and `cmake/ggml_tq_overlay_test.cmake`; the Metal
  project adds ggml directly - `metal/CMakeLists.txt:101` - and does not include this file; REVIEW-RESULT F-6).

### Step 2 - no commit (plan item 2: no behaviour change)

Verification by reading, recorded in section 3 and section 5. The production build path is untouched and still
resolves: `saguaro.py`'s `compile_engine` / `compile_engine_hip` configure the top project with
`-DSAGUARO_QFN=ON ... -DMAYA_BUILD_TESTS=OFF -DCMAKE_BUILD_TYPE=Release -DMAYA_NATIVE_EXPERTS=ON` and build
`cmake --build BUILD --target saguaro-qfn`; `qfn_exe()` is `BUILD/qfn/saguaro-qfn` and the kq libraries are the
executable's folder neighbours - all three still come out of `<build>/qfn/` (verified in `cfg-new/build.ninja`: the
`qfn/saguaro-qfn` phony resolves to `qfn/saguaro-qfn qfn/libsaguaro_kq.so qfn/libsaguaro_kq_tab.so`).
`tools/build.py`, `tools/qfn/build.sh`, `fresh_qfn_build`'s and `stamp_clean_rebuild`'s move-aside of `BUILD/qfn`
need no change: the output folder is the same folder.

### Step 3 - no commit (plan item 3: the CPU check)

Both ways configured in `scratch/p1-one-cmake/`, `compile_commands.json` dumped and diffed per TU - section 4.

### Step 4 - this report (committed with `git add -f`, past the shared `info/exclude` that names `REPORT-*.md`, the house way)

## 2. Files

| file | state | commit |
| --- | --- | --- |
| `CMakeLists.txt` | both branches: ExternalProject -> markers + `add_subdirectory` + `saguaro-qfn` target; dead `include(ExternalProject)` out; the HIP branch's stale "part of the default build" comment corrected | `47ab908bcd`, `715edea2bc` |
| `engines/qfn/CMakeLists.txt` | in-parent block, ggml guard, 42 collision guards, 3 `_own` flags, `CMAKE_CURRENT_BINARY_DIR` paths | `47ab908bcd` |
| `engines/qfn/cmake/strata_ggml_tq_overlay.cmake` | the overlay source path off `CMAKE_SOURCE_DIR` | `47ab908bcd` |
| `REPORT-p1-one-cmake.md` | this file | this commit |

Nothing else. `serve/qfn_engine.py`, `saguaro.py`, `tools/` and the docs are untouched. `PLAN-p1-one-cmake.md` and
`ref/` stay untracked; `scratch/` stays out (gitignored).

## 3. The ExternalProject's arguments, one by one (plan item 1's old-vs-new table)

CUDA branch - old `CMAKE_ARGS` at `CMakeLists.txt:2828-2834` in `47ab908bcd^` (the block `:2824-2839`) vs new at
`CMakeLists.txt:2831-2846`:

| the ExternalProject passed | now | where |
| --- | --- | --- |
| `-DCMAKE_BUILD_TYPE=Release` (every list) | `set(SAGUARO_QFN_BUILD_TYPE Release)` -> normal variable in this tree's scope | `:2832`; `engines/qfn/CMakeLists.txt:24-26` |
| `-DCMAKE_CUDA_ARCHITECTURES=${_qfn_archs}` (the filtered list, `$<SEMICOLON>`-joined) | `set(SAGUARO_QFN_CUDA_ARCHS ...)` -> normal variable in this tree's scope; the join is un-escaped first | `:2833-2834`; `engines/qfn/CMakeLists.txt:27-29` |
| `-DCMAKE_CUDA_COMPILER=${CMAKE_CUDA_COMPILER}` | nothing to forward: one CMake instance, one cache - the same nvcc | section 5.4 |
| `-DCMAKE_MAKE_PROGRAM=${_qfn_make_arg}` (the sub-build's own ninja) | nothing to forward: one instance, one generator, one ninja | section 5.4 |
| `CMAKE_GENERATOR ${_qfn_gen}` (Ninja on the modern list, the outer generator on the all-pre-Turing list) | the one build's generator | section 5.4 |
| `-DSAGUARO_ENABLE_CUDA=ON` | `set(SAGUARO_ENABLE_CUDA ON)` | `:2835` |
| `${_qfn_isa}` (`-DSAGUARO_ISA_FLOOR=avx` / the setup's floor / empty) | the `-D` string split into `SAGUARO_ISA_FLOOR` by the `foreach` at `:2841-2845` | `:2841-2845` |
| `${_qfn_tests}` (`-DSAGUARO_BUILD_TESTS=... -DSAGUARO_BUILD_CONVERSATION_TESTS=...`) | the same split: `SAGUARO_BUILD_TESTS`, `SAGUARO_BUILD_CONVERSATION_TESTS` | `:2841-2845` |
| `-DSAGUARO_GGML_DIR=${SAGUARO_QFN_GGML_DIR}` | `set(SAGUARO_GGML_DIR "${SAGUARO_QFN_GGML_DIR}")` | `:2836` |
| `-DSAGUARO_MMQ_TAB=ON` | `set(SAGUARO_MMQ_TAB ON)` | `:2837` |
| `-DSAGUARO_BUILD_STAMP=${SAGUARO_BUILD_STAMP}` | nothing to forward: the top cache's entry is this tree's entry (the top's own `add_compile_definitions(SAGUARO_BUILD_STAMP=...)` at `CMakeLists.txt:36` reaches this tree's targets; CMake dedupes the identical define - the per-TU diff shows no stamp difference) | section 4.2 |
| `-DSAGUARO_MMQ_TAB_TYPES=` (empty) | `set(SAGUARO_MMQ_TAB_TYPES "")` | `:2838` |
| `-DSAGUARO_MMQ_TAB_KQ_TYPES=q4_k;q5_k;q5_1;q6_k;q8_0` | `set(SAGUARO_MMQ_TAB_KQ_TYPES "q4_k;q5_k;q5_1;q6_k;q8_0")` | `:2839` |
| `${_qfn_extra}` (`-DCMAKE_CUDA_HOST_COMPILER=...`; on Windows / the all-pre-Turing list `-DCMAKE_C_COMPILER=... -DCMAKE_CXX_COMPILER=...`) | nothing to forward - the compilers are this build's cache already; the `foreach` re-applies the same values on top, so the pinned text and the pinned behaviour both stand | `:2841-2845`; the block itself `:2784-2795` untouched |
| `BUILD_COMMAND ... --target strata saguaro_kq saguaro_kq_tab` | `add_custom_target(saguaro-qfn DEPENDS strata saguaro_kq saguaro_kq_tab)` | `:2847` |
| `INSTALL_COMMAND ""`, `EXCLUDE_FROM_ALL ON` | nothing to install; `EXCLUDE_FROM_ALL` on the `add_subdirectory` | `:2846` |
| `BUILD_ALWAYS ON` | gone with the ExternalProject: one configure, ninja's own incremental semantics - the `saguaro-qfn` target rebuilds what changed, as the always-on sub-build did | section 5.4 |

HIP branch - old `CMAKE_ARGS` at `CMakeLists.txt:2863-2867` in `47ab908bcd^` (the block `:2859-2871`) vs new at
`CMakeLists.txt:2859-2867`:
`-DCMAKE_BUILD_TYPE=Release` -> `SAGUARO_QFN_BUILD_TYPE` (`:2860`); `${_qfn_make}` -> nothing to forward;
`-DCMAKE_HIP_COMPILER / -DCMAKE_HIP_ARCHITECTURES / -DCMAKE_PREFIX_PATH` -> this build's cache entries already
(`:2858` comment); `-DSAGUARO_ENABLE_HIP=ON -DSAGUARO_PREFILL_MMQ=ON -DSAGUARO_BUILD_TESTS=${MAYA_BUILD_TESTS}
-DSAGUARO_GGML_DIR=... -DSAGUARO_BUILD_STAMP=...` -> `set(...)` at `:2861-2866`; the Windows extras
(the compilers, `CMAKE_HIP_COMPILER_ROCM_ROOT`, `CMAKE_HIP_FLAGS`) -> cache entries, nothing forwarded;
`BUILD_COMMAND --target strata` -> `add_custom_target(saguaro-qfn DEPENDS strata)` (`:2868`). The HIP path is
verified by reading only - no ROCm on this box (open question 5).

Targets and outputs, old vs new: the same three - `strata` (OUTPUT_NAME `saguaro-qfn`), `saguaro_kq`,
`saguaro_kq_tab` - at the same paths `<build>/qfn/saguaro-qfn`, `<build>/qfn/libsaguaro_kq.so`,
`<build>/qfn/libsaguaro_kq_tab.so` (the `add_subdirectory` binary dir is the old ExternalProject's `BINARY_DIR`,
`${CMAKE_CURRENT_BINARY_DIR}/qfn`). `tools/maya_bench.py`'s `--compare` logic for QFN (`other_build_paths`,
`tools/maya_bench.py:1310-1322`: the cache and the `saguaro-qfn` target one level above the exe) is unchanged in
shape: `<build>` still holds `CMakeCache.txt` and the target, `<build>/qfn` still holds the engine.

## 4. The CPU check (plan item 3)

Environment: cmake 3.31.6, `/usr/bin/ninja`, gcc/g++ 14.2 (Debian), nvcc `/usr/local/cuda-13.1/bin/nvcc`
(cuda_13.1.r13.1), no ROCm. Three
configures, all `-G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CUDA_COMPILER=/usr/local/cuda-13.1/bin/nvcc
-DCMAKE_CUDA_ARCHITECTURES=75 -DSAGUARO_BUILD_STAMP=cpu-check-stamp`, none built, none run on a device (CMake's
compiler identification compiled its trivial host probes; no device code ran):

- `scratch/p1-one-cmake/cfg-old-parent` - the top project **at `47ab908bcd^`** (its `build.ninja` still carries the
  38 `qfn_engine` ExternalProject references), with the production shape `-DSAGUARO_QFN=ON -DMAYA_ENABLE_CUDA=ON
  -DMAYA_BUILD_TESTS=OFF -DMAYA_NATIVE_EXPERTS=ON -DSAGUARO_QFN_GGML_DIR=<worktree>/scratch/llama.cpp`.
- `scratch/p1-one-cmake/cfg-old-qfn` - `engines/qfn` standalone **at `47ab908bcd^`**, with the ExternalProject's exact
  arguments for the modern-arch (T4) path: `-DSAGUARO_ENABLE_CUDA=ON -DCMAKE_CUDA_ARCHITECTURES=75
  -DSAGUARO_GGML_DIR=<worktree>/scratch/llama.cpp -DSAGUARO_MMQ_TAB=ON -DSAGUARO_MMQ_TAB_TYPES=
  -DSAGUARO_MMQ_TAB_KQ_TYPES=q4_k;q5_k;q5_1;q6_k;q8_0 -DSAGUARO_ISA_FLOOR=avx -DSAGUARO_BUILD_TESTS=ON
  -DSAGUARO_BUILD_CONVERSATION_TESTS=ON` (the caches confirm each: `SAGUARO_ENABLE_CUDA=ON`, `SAGUARO_ISA_FLOOR=avx`,
  `SAGUARO_BUILD_TESTS=ON`, arch 75, nvcc, Release).
- `scratch/p1-one-cmake/cfg-new` - the migrated tree, the same top-project shape as `cfg-old-parent`.

The diff (`scratch/p1-one-cmake/ccdiff3.py`, output `scratch/p1-one-cmake/ccdiff-final.txt`) compares every TU whose
source is under `engines/qfn/`, normalising only the two build-layout artefacts (each build's own `-o` object prefix
and the overlay's folder under `qfn/`):

| | count |
| --- | --- |
| old sub-build TUs | 436 |
| new build's qfn-tree TUs | 416 |
| only in old | 20 (section 4.3) |
| only in new | 0 |
| common TUs | 416 |
| common TUs differing after normalisation | 416 - **all by the same two added defines, nothing removed, nothing else** |

### 4.1 The ggml library (the flag change the plan anticipated)

The old sub-build compiled its own ggml from the same pinned checkout with **this tree's** flags - on the modern-arch
(T4) path `SAGUARO_ISA_FLOOR=avx`, i.e. `GGML_NATIVE=OFF` + `GGML_SSE42` + `GGML_AVX` and everything else off (the
block is unchanged; `engines/qfn/CMakeLists.txt:2238-2253` in `47ab908bcd^`, now `:2338-2353` inside the guard's
else branch); on the all-pre-Turing path with the setup's floor, the same shape.
The new build links the **top project's** ggml (`engines/qfn/CMakeLists.txt:2318`'s guard), configured by the top's
block (`CMakeLists.txt:2341-2381`): `GGML_NATIVE=ON` on this x86 non-portable host (`:2361`), the ARM arch set off
x86 (`:2350-2354`), the AVX floor only under `MAYA_PORTABLE` (`:2355-2359`). The top has no P40-style cross-build
floor for ggml - that is the one real flag change, and the reason the gate is G1 + G3 and not G0
(`ref/PLAN-migration.md` P1.3). This tree's own CPU kernels keep the floor: `SAGUARO_ISA_FLOOR` still reaches them
(`engines/qfn/CMakeLists.txt:2319-2324`'s note); it is only the shared ggml-cpu library that changes. Section 8 and
open question 2 carry the consequence.

### 4.2 The two inherited defines

Every one of the 416 common TUs gains exactly `-DDS4_CUDA_PEER_AR=1 -DMAYA_VERSION="0.1.27"` - the top project's
directory-level `add_compile_definitions` (`CMakeLists.txt:23` `MAYA_VERSION="${PROJECT_VERSION}"`, `:236`
`DS4_CUDA_PEER_AR=1` under the `DS4_CUDA_PEER_AR` option, default ON) reach the subtree `add_subdirectory` pulls in.
The old sub-build was a separate project and had neither. Neither macro is referenced anywhere in engines/qfn's
sources (`grep -rn "DS4_CUDA_PEER_AR\|MAYA_VERSION" engines/qfn/src engines/qfn/include engines/qfn/tests` - no
hits): they sit inert in the preprocessor namespace. `SAGUARO_BUILD_STAMP` is defined in both worlds identically
(the top's `:36` define and this tree's own reach the same value; CMake emits it once - the diff shows no stamp
difference). Whether the two inert defines matter at run time is for G1/G3 to answer if they do.

### 4.3 The 20 yielded TUs

The two trees define 42 target names in common (`scratch/p1-one-cmake/collisions.txt`). In this configure
(`MAYA_BUILD_TESTS=OFF`, CUDA, sm_75) 20 of the sub-build's TUs belong to names the top project defines first, so
the guards keep the qfn side out and the top's own target - compiled from the top tree's sources - stands for it.
Each of the 20 was checked to have its top-level counterpart in `cfg-new`'s compile commands (all 20 present, from
`src/...` / `tests/core/...`):

`strata-device` (src/core/device_main.cpp), the 15 `*_parity` programs (bf16_gemv, dequant_s2, elementwise, iq,
kv_q4, native_expert, quantize_act, rope, router_top10, s2_gemv, s2_gemv_q8, s_gemv, s_gemv_q8k, sampler,
shared_expert), `platform_memory_test` (src/platform/memory_test.cpp), `expert_profile_save_test`,
`expert_profile_version_test`, `file_expert_source_test`.

These are the engine tree's own diagnostic / parity-test programs - dev tools, not shipped binaries; the shipped
artifacts (`saguaro-qfn`, the two kq libraries) are untouched by the yield. The test-registration surface moves with
them: the old sub-build's ctest knew 292 tests, the in-parent tree registers 258 - the 34 that left are the 18 the
top project registers under the same names already (bf16_gemv_parity ... shared_expert_parity, cuda_device_selftest,
platform_memory_test, the three expert-profile / file-expert tests - the old top's 65-test list is unchanged) plus
16 qfn-only registrations with no top counterpart: `iq_parity`, `iq_parity_fixtures`, the 12
`native_expert_parity_*` quant combinations (bf16_embd, q4_0_q4_0, q4_0_q4_1, q4_K_q5_0, q4_K_q5_1, q4_K_q8_0,
q5_0_offset, q5_0_q8_0, q5_1_min, q5_K_q8_0, q6_K_q8_0, q8_0_q8_0), `sampler_parity_old`,
`sampler_parity_one_block`. Their binaries' top-level namesakes are still built; what is gone is the qfn-side
registration of the qfn-specific variants. The top build's `ctest` now also descends into `qfn/` (258 more tests;
0 name collisions with the top's 65 - the `_own` flags hold), where the old world's `ctest` at the top never saw
the sub-build's. Section 8 / open question 1.

## 5. Differences that remain, and why

### 5.1 ggml-cpu's flags (section 4.1) - the one real change; G1 + G3 gate it
### 5.2 The two inert defines (section 4.2)
### 5.3 The 20 yielded targets and the 16 qfn-only test registrations (section 4.3)
### 5.4 The build's own machinery, gone by design

One CMake instance means one generator, one cache, one compiler detection: the sub-build's ninja-finding
(`_qfn_ninja` / `_qfn_make`, now dead but kept for the pinned text - open question 4), the `CMAKE_GENERATOR`
hand-off (the old branch forced Ninja on the modern list and the outer generator on the all-pre-Turing list; now
whatever the one build uses - production uses Ninja, `saguaro.py`), the compiler forwarding (`_qfn_extra`'s values
are re-applied on top of the shared cache, the same values again), `BUILD_ALWAYS` (ninja's incremental semantics
cover it), `INSTALL_COMMAND ""` (nothing was ever installed), and the ExternalProject's stamp / prefix folders
under `<build>/qfn/` - all gone. The output folder, the target names and the `saguaro-qfn` build line are the same.

### 5.5 The shared cache's surface

The top cache now carries engines/qfn's `option()` entries (`SAGUARO_MMQ_TAB_TYPES`, `SAGUARO_PORTABLE`,
`SAGUARO_WERROR`, `SAGUARO_PLE_FIXTURE_DIR=<absolute worktree path>`, ... - the old world kept them in the
sub-build's own cache). Two consequences, both narrow: `maya_bench.py --compare <ref>`'s `cmake_options`
(`tools/maya_bench.py:1381-1420`, every non-`CMAKE_`-bookkeeping cache entry forwarded) now also forwards
`SAGUARO_PLE_FIXTURE_DIR` as this worktree's absolute path - the other checkout's PLE fixture reads would come
from here (open question 3); and the values the branches compute (`SAGUARO_BUILD_TESTS`, `SAGUARO_ISA_FLOOR`,
`SAGUARO_MMQ_TAB_KQ_TYPES`, ...) are normal variables that shadow the cache defaults inside this tree's scope -
verified by the per-TU diff (the effective flags matched the old sub-build's on all 416).

### 5.6 The HIP branch's default build

The old HIP ExternalProject had no `EXCLUDE_FROM_ALL` (the CUDA branch's had it) and so was part of the default
build - the branch's own comment said as much, and a scratch probe confirms the default: an `ExternalProject_Add`
without the option lands in ninja's `all` target (`scratch/p1-one-cmake/ep-probe/`). The new HIP branch is
`EXCLUDE_FROM_ALL` like the CUDA branch's: a bare `cmake --build <build>` no longer builds the engine on HIP;
`--target saguaro-qfn` does (the production path's line). The branch's comment now says so (`715edea2bc`). The "a
HIP break shows up" property now rests on the HIP CI job naming the target (open question 5).

## 6. Plan conformance

| plan requirement | state | where |
| --- | --- | --- |
| 1. Replace the ExternalProject include (CMakeLists.txt ~2811, ~2845) with add_subdirectory | done - both branches; `47ab908bcd^`'s `:2824` / `:2859` -> `:2846` / `:2867` | step 1, `47ab908bcd`; section 3 |
| 1. Replicate every flag, define and arch list the ExternalProject passed exactly | done for everything the branches compute - the per-argument table above; the per-TU diff proves it (416/416 identical but the two inert defines); the two deviations the one-CMake shape forces (shared ggml, inherited defines) are explained, not hidden | sections 3, 4 |
| 1. List old vs new per target | done - section 3's table is per argument; per target: the same three targets, the same outputs | section 3 |
| 2. No behaviour change: same targets, outputs, install paths | done - `strata`/`saguaro_kq`/`saguaro_kq_tab` at `<build>/qfn/`, verified in `cfg-new/build.ninja`; the differences that remain are listed and gated, section 5 | step 2; sections 3, 5 |
| 2. saguaro.sh --setup/--update build paths keep working | done by reading - `compile_engine` / `compile_engine_hip` / `qfn_exe()` / `fresh_qfn_build` / `stamp_clean_rebuild` and the `tools/` wrappers need no change; the output folder and the `saguaro-qfn` target line are the same | step 2; section 3 |
| 3. CPU check: configure both ways in a scratch dir, dump compile_commands, diff per TU | done - three configures, none built, none run on a device; 436 vs 416 TUs, every difference explained | step 3; section 4 |
| 4. REPORT maps 1-3 + "Plan conformance" + "Rules checked" | done - this file | section 6, 7 |
| 4. Gate later G1 + G3 (card, manager) | deferred - section 8 | section 8 |
| No GPU | honoured - configure-only; no engine built or run, no `nvidia-smi`, no CUDA/HIP test binary | sections 4, 7 |

## 7. Rules checked

- **No GPU of any kind** - no CUDA / HIP binary run, no engine built or started, no `nvidia-smi`; the three
  configures are compile-free (CMake's compiler identification ran nvcc's host-side probes only - no device code,
  no card touched).
- **The worktree only** - every path relative except the one interpreter (`/opt/llm/saguaro/.venv/bin/python`);
  all build dirs, scripts and outputs under `scratch/p1-one-cmake/`; the pinned llama.cpp checkout
  (`scratch/llama.cpp`, commit `3cf03257f219afbe7334045ff7c6a06ac68c627d`, the pin both trees name) under
  `scratch/`; nothing read, listed or written outside it.
- **No `cd`, no `git stash`, no `pkill -f` / `pgrep -f`** - the old-way configures ran against the tree as it
  stood (the pre-migration `build.ninja` in `cfg-old-parent` proves it); the migration was verified by
  re-configuring, never by moving the working tree.
- **No sub-agents; no questions asked** (unattended run).
- **Only the plan's scope** - the three CMake files plus this report; `serve/qfn_engine.py` never touched; the test
  modules were not run (the plan names none) and not edited - the two pinned assertions that cannot survive the
  migration are reported, not silenced (open question 1).
- **A commit per numbered step, named paths only** - step 1 `47ab908bcd` + the comment fix `715edea2bc`
  (`git add CMakeLists.txt engines/qfn/CMakeLists.txt engines/qfn/cmake/strata_ggml_tq_overlay.cmake`, then
  `git add CMakeLists.txt`), this report `git add -f` past the shared `info/exclude`; no `git add -A`, no
  attribution lines.

## 8. GPU work owed to the manager (nothing here ran on a card)

1. **G1 - `tools/card_tests/p40_repeatability.py` + report** (`ref/ARCH-saguaro.md:1061`: a fixed greedy prompt
   set - short, 32K, 120K, picture - tokens identical). The gate that answers section 5.1 on the P40's side: the
   shared ggml-cpu no longer carries the all-pre-Turing build's pinned floor when the build is cross-built
   (open question 2), and the engine's decode path is what G1 measures.
2. **G3 - `tools/maya_bench.py` (interleaved arms) + `needle_bench.py`** (`ref/ARCH-saguaro.md:1063`: the PERF-3
   arm list, 2 loads per arm, rotation). The gate that answers section 5.1 on the T4's side: ggml-cpu moves from
   the pinned `SAGUARO_ISA_FLOOR=avx` shape to the build host's `GGML_NATIVE=ON` detection, and G3 is the speed
   row that would show it.
3. **A real `saguaro.py compile_engine` cycle** on a CUDA box - the configure shape here mirrors it, but the full
   build (nvcc's device side for sm_75, the link, the `--help` / `--version` smoke) is card-box work; and the
   HIP half of section 3 / open question 5 on a ROCm box (none on this one - the HIP branch is verified by
   reading only).
4. **The 16 qfn-only test registrations** (section 4.3) - whether the qfn-specific `native_expert_parity_*`
   combinations and `iq_parity_fixtures` still need a home (they were reachable only through the sub-build's
   ctest) is a maintainer call; the G1/G3 runs do not touch them.

## 9. Open questions

1. **Two pinned test assertions cannot survive the migration.** `tools/test_qfn_cmake.py:28` pins
   `text.count("${_qfn_make_arg}") == 1` and `:29` pins the HIP `CMAKE_ARGS -DCMAKE_BUILD_TYPE=Release
   ${_qfn_make} -DCMAKE_HIP_COMPILER` string - both are ExternalProject machinery this plan removes (the counts
   are now 0). Every other pinned assertion stands: `:25-27` (the ninja-finding text - kept, though now dead,
   open question 4), `:31-42` (the host-compiler forwarding - untouched), the whole `QfnArchList` class (its
   `set(_qfn_gen Ninja)` ... `if(_qfn_gen MATCHES "Makefiles")` slice is intact and still runs under `cmake -P`),
   `tools/test_setup_clangcl.py:232-264` (the forwarding block, its order, and the `${_qfn_extra}` literal - the
   `foreach` at `CMakeLists.txt:2841` keeps the literal by expanding the variables into `IN ITEMS`), and
   `tools/test_setup_qfn.py:671`. The test files were not edited and the modules not run (the plan names no test
   module); whoever owns the suite should retire `:28-29` with this change.
2. **The P40 cross-build floor (section 5.1's sharp edge).** The setup names `SAGUARO_QFN_ISA_FLOOR` on an
    AVX1-only PC precisely so "ggml and the engine stay correct even when the build happens on a newer PC" (the
    comment at `CMakeLists.txt:2801-2803`). The engine's own kernels keep that floor; the shared ggml-cpu does not -
   it is the top build's, `GGML_NATIVE=ON` against the build host. If G1 on a cross-built P40 engine fails, the
   one-line shape of the fix is the guard at `engines/qfn/CMakeLists.txt:2318` (`if(TARGET ggml-base AND NOT
   SAGUARO_ISA_FLOOR)` - this tree builds its own ggml with its floor when a floor is named, the top's ggml serves
   the rest); that is a behaviour decision for the gate's owner, not a silent change here.
3. **`--compare` now forwards `SAGUARO_PLE_FIXTURE_DIR`** (section 5.5): the entry is an absolute path into this
   worktree, and `cmake_options` forwards every non-`CMAKE_` cache entry. Harmless when the other checkout is the
   same commit; wrong-commit fixtures when it is not. The alternative - teaching `CMAKE_SKIP` about engine
   `option()` entries - touches `tools/maya_bench.py` and its pinned compare tests, outside this plan's scope.
4. **The dead ninja-finding block** (`CMakeLists.txt:2725-2742`): `_qfn_ninja` / `_qfn_make` are computed and used
   by nothing now, but `tools/test_qfn_cmake.py:26-27` pins the text. It goes with the test's `:28-29` when the
   suite is updated (open question 1); until then it stays, harmless.
5. **The HIP branch is unexercised** (section 5.6): no ROCm on this box - the HIP configure was never run, and the
   default-build nuance (a bare `cmake --build` no longer pulls the engine on HIP) wants a HIP-CI decision when
   P1.5's Windows CI lands.

## 10. Scratch artifacts (untracked, gitignored - `scratch/p1-one-cmake/`)

`cfg-old-parent/`, `cfg-old-qfn/`, `cfg-new/` (the three build dirs, caches and `compile_commands.json`);
`ccdiff.py` / `ccdiff2.py` / `ccdiff3.py` (the per-TU diff, final = `ccdiff3.py`); `ccdiff-final.txt` (the result
section 4 quotes); `collide.py` / `collisions.txt` (the 42-name collision analysis with both trees' guards);
`check_guards.py` (all 42 names guarded, blocks balanced); `ninja_targets.py` / `targets.py` / `qfn_targets.txt` /
`parent_targets.txt` / `collide_names.txt` (the target inventories); `old-parent-artifacts.txt` /
`old-qfn-artifacts.txt` (the old build's output lists); `ep-probe/` (the ExternalProject / `all`-target probe of
section 5.6); `probe/`, `refs.py`, `par_funcs.py`, `qfn_funcs.py` (working notes). `scratch/llama.cpp/` is the
pinned checkout both trees name.