# REPORT-dp4a-tab-byvalue

**Plan:** `PLAN-dp4a-tab-byvalue.md` (GitHub issue ksanislo/saguaro#13; base `cde67168cb`, Saguaro 1.3.7-rc1).
**Branch:** `saguaro-q1-dp4a-tab-byvalue`.  **Commits:** `f1c9f6d7f2` (the fix), `a2b9fce640` (the test),
`ba039976fe` (the docs).  7 files, +244/-24.  No GPU touched; nothing outside the worktree read, written or listed.

## The bug (verified in the tree, not taken on trust)

The reporter's analysis is right, and every line of it checks out here:

- `engines/qfn/src/prefill/prefill.cpp:5813` declares `mmq::WeightTab tgu, td;` - **host stack locals** in the prompt
  path's streamed walk; `:5863-5864` / `:5869-5870` fill them (the resident blob's own address, or the gathered ring
  slot), and `:5946` / `:5975` hand their addresses to the products (`if (direct) gu.tab = &tgu;`).
- `engines/qfn/src/prefill/moe_mmq.cu`'s llama.cpp branch copies the 16 addresses into a by-value kernel argument
  (`mmq_x_tab tab{}` at what is now :643, then `STRATA_MMQ_TAB_ARGS(tab)` expands to 16 separate `const char*`
  parameters - `moe_mmq_tab.cuh:76-87`).
- The dp4a branch (now :602-612) did `l.tab = p.tab ? (const void* const*) p.tab->p : nullptr;` - the HOST array's
  address - and `dp4a_mmq.cu`'s `tile_kernel` dereferenced `tab[e]` on the device.  First direct-mode product reads a
  host virtual address from the GPU: Xid 31 `FAULT_PDE ACCESS_TYPE_READ`, and the next `check()` reports the sticky
  error as `prefill copy_i32: an illegal memory access`.
- The reporter's "confirmed on the card" (MMQ_DIRECT=0 + DP4A=1 runs) fits: without DIRECT the table is never set and
  the kernel takes the `w + e * expert_bytes` arm.

## What changed

**1. The table rides by value** (`f1c9f6d7f2`)

- `engines/qfn/include/strata/kernels/dp4a_mmq.hpp`: `Launch::tab` is no longer a `const void* const*` but an owned
  `Tab { const void* p[kTabMax]; }` (kTabMax = 16) plus `bool has_tab`.  Two new helpers, both `STRATA_HD` and both
  outside the CUDA-only block so the CPU test sees them:
  - `set_tab(Launch&, const void* const* p, int n)` - copies the caller's addresses into the launch;
  - `expert_base(w, tab, use_tab, e, expert_bytes)` - **the addressing expression itself**, which `tile_kernel` now
    calls, so the kernel and the test cannot drift apart.
  `Launch` / `Tab` / `kTabMax` moved out of the `#if defined(__CUDACC__) || defined(__HIPCC__)` block (pure data, no
  CUDA names; the HIP stub in `dp4a_mmq.cu` still sees `Launch`).
- `engines/qfn/src/kernels/cuda/dp4a_mmq.cu`: `tile_kernel` takes `Tab tab, bool use_tab` as parameters and computes
  its base through `expert_base`; `run()` passes `l.tab, l.has_tab`.  The parameter list grows from 96 to 224 bytes -
  nowhere near sm_61's 4 KB kernel-parameter limit.
- `engines/qfn/src/prefill/moe_mmq.cu`: the dp4a branch copies through `set_tab`, and applies the same
  `p.n > kGatherGroupMax` refusal the pointer-table launch below it makes (the tiles' table holds exactly 16).  A
  `static_assert` at :27 ties `kGatherGroupMax` to `dp4a::kTabMax`.

Bitwise unchanged: the kernel reads the same addresses, from parameter space instead of through a host pointer.

**2. No other host-pointer table reaches a kernel** (no code change)

Scanned every `__global__` signature in the tree (`scratch/scan_kernel_tables.py`, a pointer-to-pointer parameter
regex over the parameter list) plus every struct with a pointer-array member:

- 40 pointer-to-pointer kernel parameters, all in `src/ik2/` (the Inkling 2 engine) and `tests/ik2_pascal_bench.cu`.
  None in `engines/qfn/`.  They are safe by construction: the table is **built on the device** (`grp_fill_kernel`
  writes `blob[off + g] = blob_e`, `ik2_kernels.cu:9009`) or `cudaMemcpy`'d up before the launch
  (`ik2_main.cu:2692`, `:5841`, `:15086` - `Layer::tab_blob`).
- Every pointer-table-bearing struct in the engine is passed **by value**: `GroupArgs`
  (`moe_mmq.cu:89`, `copy16_group_kernel`), `GuardTab` (`prep_group_kernel`), `mmq_x_tab`
  (`moe_mmq_tab.cuh`, unrolled into 16 `const char*` parameters), `QsaIndexerLayers`
  (`native_qsa_indexer.cu:151`), `QsaScoreRows` (`qsa_select.cu:1448`), `GdnGroups` (`verify_kernels.cu:351`),
  `Runs` (`kv_stream.cu:172/314/322`).  `ActStage` (`moe_f16_common.cuh:116`) is built on the device.
- The dp4a branch was the only offender.

**3. The CPU test** (`a2b9fce640`)

`engines/qfn/src/kernels/dp4a_tab_test.cpp` (new, header-only, no CUDA, no device; registered with the other
header-only CPU tests in `engines/qfn/CMakeLists.txt` so a CPU-only configure builds it - the GPU block at :619 is
where `dp4a_tile_parity` sits, and that block needs a GPU backend):

- `set_tab` copies the n addresses and sets `has_tab`; entries n..kTabMax are left alone; a smaller second group
  overwrites only its own;
- the table **outlives its source** - read back after the caller's array is out of scope, and after the array is
  overwritten;
- nothing points into the caller: `&tab.p[0]` lies inside the `Launch` object;
- `expert_base` - the very function `tile_kernel` calls - picks `tab.p[e]` under the table and `w + e * expert_bytes`
  without it, through a copy of the table and of the whole launch;
- the shape: `kTabMax == mmq::kGatherGroupMax == 16`, `sizeof(Tab) == 16 pointers`, `Tab` trivially copyable,
  `sizeof(WeightTab) == sizeof(Tab)`.

**4. The docs (second finding, report only - no default changed)** (`ba039976fe`)

`docs/SETTINGS.md`'s `SAGUARO_MMQ_DP4A` row and the CHANGELOG both said the tiles replace "the FP16 dequant path".
On a compute-6.1 card that is not what they replace:

- `SAGUARO_MMQ_KQUANTS` is ON by default (`engines/qfn/CMakeLists.txt:101`) and on CUDA the K-quants are a library of
  their own, `libsaguaro_kq` (`:2357-2362`, `:2452-2475`), opened by `SAGUARO_MMQ_KQ` which has been on since PA9
  (`moe_mmq.cu:55`: `v == nullptr || v[0] != '0'`).
- llama.cpp's MMQ on Pascal **is itself an int8 dp4a kernel**: `mmq-config-pascal-dp4a.cuh` (selected for
  `cc >= GGML_CUDA_CC_DP4A`, `mmq.cuh:255-257`) carries tile configs for Q4_K, Q5_K, Q5_1, Q6_K and Q8_0 - exactly
  the five types `dp4a::kind_of()` covers.  `mmq::fits()` passes on a P40 with room to spare (the Q6_K Pascal config
  is nthreads 256 / I 64 / J 8..64; the dp4a tile's shared use is `(qs + dm + sc) * 4` plus `J * sizeof(block_q8_1_mmq)`
  - order 22-29 KB against Pascal's 48 KB per block), so the layer really is on MMQ, not on the FP16 fallback.
- The FP16 dequant path the tiles were aimed at is what a **compute-6.0** card takes (`hgemm_sm60_for(cc)` is
  `cc == 60` by default, `gemm.cu:1123-1126`, so `SAGUARO_HGEMM_SM60` sends a P100's experts to the FP16 route), or
  `SAGUARO_MMQ_KQ=0` / `SAGUARO_PREFILL_MMQ=0`, or an install with no `libsaguaro_kq` beside the engine
  (`mmq_kq_loader.cpp:114` logs it).

So `SAGUARO_MMQ_DP4A=1` on a P40 trades one dp4a implementation for another, and the reporter measured it about 5x
slower (8K read 1260 -> 250 tok/s on UD-Q6_K).  Both documents now say which path each configuration is on and tell a
P40 owner to leave the switch off for K-quant models.  `docs/DIVERGENCE.md:613` ("aimed at the FP16-dequant read path
the sm_61 audit found compute-bound") is left as it is - it describes the intent, and the plan named SETTINGS.md and
the CHANGELOG.

## Tests + results (off-card, one module at a time)

Build: `scratch/build-dp4a-tab` (`cmake -S engines/qfn -B scratch/build-dp4a-tab -G Ninja -DCMAKE_BUILD_TYPE=Release
-DSAGUARO_BUILD_TESTS=ON`; `scratch/` is git-ignored).  No GPU touched, no engine build, no CUDA.

| check | result |
|---|---|
| `ctest -R ^dp4a_tab_test$` | **Passed** - 97 checks, rc 0 |
| the same test, `g++ -std=c++20 -Wall -Wextra -Werror` | clean, 97 checks |
| the same test under `-fsanitize=address,undefined` | clean, 97 checks |
| `python3 tools/check_non_linux.py` | **rc 0** - 30 of 31 sources checked, 1 skipped (`src/core/mtp.cpp`: no llama.cpp checkout at `third_party/llama.cpp`) |
| `g++ -fsyntax-only` on `dp4a_tile_parity.cpp`, `dp4a_tile_bench.cpp` (the changed header's other consumers) | clean |
| `g++ -fsyntax-only` on the changed host half of `Context::run`'s dp4a branch (`scratch/moe_mmq_dp4a_branch_check.cpp`: the branch's statements verbatim against the real headers, `-D__HIPCC__` with `__host__`/`__device__`/`__global__` stubbed) | clean |
| `cmake` configure of `engines/qfn` | clean; `dp4a_tab_test` is test #67 |

The kernel-parameter count was checked by hand (13 parameters, 13 arguments at `dp4a_mmq.cu:242-245`), not by a
compiler.

## GPU tests left to the manager (none run here)

1. **The engine build** - `nvcc -fsyntax-only -arch=sm_61` (or the real build) on `engines/qfn/src/kernels/cuda/dp4a_mmq.cu`
   and `engines/qfn/src/prefill/moe_mmq.cu`.  **Not run here:** this box has no CUDA toolkit and nothing outside the
   worktree may be read, so the plan's `nvcc -fsyntax-only` could not be executed; the host half is syntax-checked
   above and the launch is hand-checked.  The card box must compile it.
2. **The crash is gone** - the reporter's failing configuration: 2x Tesla P40, UD-Q6_K, context 1048576,
   `SAGUARO_MMQ_DIRECT=1 SAGUARO_SIDE_MIXER=2 SAGUARO_ARGMAX_ROWS_SM61=1 SAGUARO_MMQ_DP4A=1`, then a >= 2K-token
   prompt.  Expect the `saguaro: prompt expert products on int8 dp4a tiles` line, no `prefill copy_i32` and no Xid 31
   in `dmesg`.  Then the same with `SAGUARO_MMQ_DIRECT=0`.
3. **The per-quant A/B** on Paul's P40 (the plan's second finding).  Daily config throughout; each cell: 8K and 32K
   prompt read tok/s, decode tok/s, and the greedy answer judged with `tools/qfn/kl.py`:

   **A. what DP4A costs on the five types it can touch** (baseline = the switch unset):

   | quant | MMQ_DIRECT=1 | +MMQ_DP4A=1 | MMQ_DIRECT=0 | +MMQ_DP4A=1 |
   |---|---|---|---|---|
   | Q4_K (UD-Q4_K_XL) | | | | |
   | Q5_K | | | | |
   | Q6_K (UD-Q6_K_XL - the reporter's 1260 -> 250) | | | | |
   | Q5_1 | | | | |
   | Q8_0 | | | | |

   Expected: every DP4A cell far slower (one token per lane, a 64-row tile, and a MoE prompt chunk's small per-expert
   row counts leave the card idle).  The value of the run is (a) no crash anywhere in it and (b) the cost per quant.

   **B. the case the tiles were aimed at** - put the experts on the FP16 dequant path first, then A/B:

   | configuration | FP16 path | +MMQ_DP4A=1 |
   |---|---|---|
   | Q6_K, `SAGUARO_MMQ_KQ=0` | | |
   | Q6_K, `SAGUARO_PREFILL_MMQ=0` | | |
   | a P100 (cc 6.0) at the defaults, if one is to hand | | |

   These say whether the tiles earn their place anywhere at all.

   **C. no A/B owed** - `dp4a::kind_of()` covers only the five types above, so Q2_0, IQ2_XXS/XXS/S, IQ3_XXS/S,
   IQ4_NL/XS, IQ1_S/M, TQ2_T/TQK6/TQK7, Q5_0, Q2_K/Q3_K/Q4_0/Q4_1 are untouched by the switch and keep whatever path
   they take today.
4. Optionally `dp4a_tile_parity` on the card box (it is in the GPU-configured CMake block, so a normal build has it);
   the arithmetic is unchanged by this run, so it is a regression check, not a new one.

## Open questions

- **The engine build and the link are unverified off-card** (no nvcc here; see GPU list 1).  `dp4a_mmq.cu`'s kernel
  signature and launch were checked by hand only.
- **Why the tiles are 5x slower is not diagnosed** - out of this plan's scope (report only).  The reporter's guess
  (one token per lane, a 64-row tile, small per-expert row counts in a MoE prompt chunk) is plausible and matches the
  kernel's shape (`TILE_ROWS 64`, `TILE_TOK 32`, `blockIdx.y` = expert, `blockIdx.z` = 32-token tile), but nothing
  here measures it.  `tools/qfn/kl.py` was not run.
- **Should the switch stay?**  It is off by default and the docs now warn, but if the manager's B A/B shows the tiles
  lose everywhere, removing `dp4a_mmq.cu` (and its two CPU tests) is the honest option; if they win on the FP16
  cases, the row should say so with numbers.
- **`tools/test_settings_doc.py` and `tools/test_qfn_cmake.py` were not run** - the plan names only `dp4a_tab_test`
  and `tools/check_non_linux.py`, and the run was told to execute only the plan's modules.  Both cover the files this
  run edited (the settings table and `engines/qfn/CMakeLists.txt`) and are worth a pass on the card box.
- `docs/DIVERGENCE.md:613` still describes the tiles as "aimed at the FP16-dequant read path"; left alone (see above).