# FIX-REPORT - port-grid-pad (response to REVIEW-RESULT.md, diff 6741fa17..HEAD)

All five REVIEW-RESULT findings are addressed: the one FIX-FIRST blocker (finding 1) and all four nits
(2-5) are fixed - none deferred. Five fix commits, one per finding, then this report's commit. No GPU was
touched: every check below is CPU-only (off-card simulations and the plan's named CPU tests); the GPU builds
and the A/B stay owed to the manager (listed at the end).

Fix commits: `2e3f1a1a0a` (finding 1, the blocker), `1de699dfef` (finding 2), `e87480e637` (finding 3),
`0e835838ea` (finding 4), `0e31956869` (finding 5), this report's commit.

## Finding 1 (BLOCKER) - `grid_pad.hpp:71`: `p.gcnArchName` not gated by `__HIPCC__`, CUDA builds fail to compile

**Fixed** - commit `2e3f1a1a0a`.

- **What changed**: the device-property query inside `grid_pad_apply` is now wrapped in
  `#if defined(__HIPCC__)`; the `#else` branch returns `blocks` unchanged - exactly the identity the header
  comment and REPORT section 2 already describe ("CUDA builds ... return `blocks` unchanged"). The doc
  comment's wrong claim ("gcnArchName is empty there" - the member does not exist at all on the toolkit's
  `cudaDeviceProp`) was corrected to say the probe is a ROCm extension, so the query is HIP-only.
- **Why this shape**: the review offered two options (gate the query, or narrow the whole `grid_pad_apply`
  guard to `__HIPCC__`). Gating the query keeps the function defined for CUDA builds, so the launch sites in
  `native_mmvq.cu` / `native_bf16.cu` (which include the header in both builds) need no change, and a CUDA
  build now exhibits the documented behaviour instead of failing to compile. It also matches every other
  `gcnArchName` user in the tree (`dev_class` native_mmvq.cu:1310-1317, `norm_fast_on` fused_gr.cu:1193-1206,
  `gfx1151_exp8` iq_kernels.cu:5854, `STRATA_SEL_GFX12` qsa_select.cu:577-585).
- **Off-card verification** (CPU-only, no nvcc/hipcc on this box):
  - `scratch/test_cuda_gate.cpp` compiles the header with `g++ -std=c++17 -Wall -Wextra -D__CUDACC__` against
    `scratch/stub/cuda_runtime.h`, a faithful stand-in whose `cudaDeviceProp` has **no** `gcnArchName` (as in
    the CUDA toolkit). The pre-fix header fails with exactly the reported error -
    `grid_pad.hpp:71: error: 'struct cudaDeviceProp' has no member named 'gcnArchName'` - and the fixed header
    compiles clean with `grid_pad_apply(4096) == 4096` (identity). This proves the fix at the point of failure
    without a GPU; the full nvcc build of `strata_kernels` is still owed (below).
  - `scratch/test_hip_sim.cpp` (`-D__HIPCC__` against `scratch/stub_hip/cuda_runtime.h`, whose
    `cudaDeviceProp` carries `gcnArchName` as `hipDeviceProp_t` does, gfx_arch.hpp:15): on a simulated
    gfx1201 device with 4096 wave slots, `SAGUARO_GRID_PAD=1` still pads 4096/4095/4094 -> 4099, leaves 4093
    and 50 unchanged, and `=0` is the identity - proving the new gate did not skip or break the HIP branch
    (the failure mode a gate typo would cause: padding silently dead on mortar).

## Finding 2 (nit) - REPORT-port-grid-pad.md:4 commit list omits `4c8aa7b938`

**Fixed** - commit `1de699dfef`. The commit list now reads `f76dc22068` (the port), `d22d8d5dd4` (the tests),
`4c8aa7b938` (the grid_pad_blocks below-one-slot fix), this report's commit - the fix whose behaviour the
report's own section 3 test table already describes (4095/4094 -> 4099).

## Finding 3 (nit) - `grid_pad.hpp:79` no trailing newline

**Fixed** - commit `e87480e637`. One-byte change; the file now ends with a newline.

## Finding 4 (nit) - REPORT's "deliberately NOT padded" list is not exhaustive

**Fixed** - commit `0e835838ea`. The list (REPORT section 2, `native_mmvq.cu`) now names the two missing
unpadded launches, with the citations verified against the tree before writing:

- `q2_0_warp_rows_kernel` - CUDA-only: the `#if !defined(__HIPCC__)` Q2_0 rows path at
  native_mmvq.cu:2757-2774 (launches at 2766-2769).
- `q8g_kernel` - the Turing row Q8_0 kernel, `SAGUARO_SM75_Q8G`, device-gated to sm75 by `q8g_on()` at
  native_mmvq.cu:3006-3036 (launch at 3172).

Neither can run on gfx12, so the A/B is unaffected - the list's completeness claim ("noted so the A/B reads
honestly") is what was wrong, and it is now true.

## Finding 5 (nit, informational) - `bf16_gemv_fp32_mmvf_multi` validates `n_out > 0` but not `n_out <= INT_MAX`

**Fixed** - commit `0e31956869`. The validation at native_bf16.cu:305 now rejects
`n_out > std::numeric_limits<int>::max()`, mirroring the single variant (native_bf16.cu:349-351); the
exception message names the bound. This closes the flagged gap exactly: the GRID_PAD entry guard is
`blockIdx.x >= (unsigned) n_out` (native_bf16.cu:84) and takes `(int) n_out` at the launches
(native_bf16.cu:329-335), so a negative cast would have silently disabled the new guard. `<limits>` is
already included (native_bf16.cu:9); the early single-token path (native_bf16.cu:304) delegates to the single
variant, which validates the bound itself.

- **Scope notes** (deliberately not changed, all unreachable at real sizes and none affecting the guard):
  `n_in > INT_MAX` is still unchecked in the multi variant (the single checks both) - the guard depends only
  on `n_out`, and the review scoped the nit to `n_out`; `bf16_gemv_fp32_mmvf_multi_aux` (native_bf16.cu:276)
  is a probe that returns `false` rather than throwing, left as-is.
- Not compiler-verified off-card - no nvcc/hipcc on this box, as with every `.cu` edit here (REPORT open
  question 4); it is a host-side one-line condition and its compile rides with the manager's HIP build.

## Tests run (CPU-only, the plan's named modules, one at a time)

| Test | How | Result |
|---|---|---|
| `engines/qfn/tests/core/grid_pad_test.cpp` | standalone `g++ -std=c++17 -Wall -Wextra -I engines/qfn/include -o scratch/grid_pad_test ...`, then run | **passed** ("grid_pad_test: ok") - re-run after the header edit; the host functions are untouched, but this re-parses the whole header |
| `tools/check_hip_compat.py` | `python3 tools/check_hip_compat.py` | **exit 0** - the gate added no new CUDA names and removed none |
| `scratch/test_cuda_gate.cpp` (finding-1 verification, not a plan-named test) | `g++ -D__CUDACC__` + faithful stub `cudaDeviceProp` | pre-fix header fails exactly at grid_pad.hpp:71 as reported; fixed header compiles clean, identity |
| `scratch/test_hip_sim.cpp` (finding-1 verification, not a plan-named test) | `g++ -D__HIPCC__` + stub with `gcnArchName`, simulated gfx1201 | **passed** - HIP path still pads (4096/4095/4094 -> 4099) |

Not run: `tools/gen_env_switch_table.py --check` and `tools.test_repeatable_switches` (the REPORT ran them
for the `serve/env_switches.py` regeneration; no fix here touches switches or generated files).

## GPU tests owed to the manager (not run here, per the no-GPU rule)

1. **CUDA build check** (REVIEW-RESULT's owed item 1, re-scoped after the fix): configure with
   `SAGUARO_ENABLE_CUDA=ON` and build `strata_kernels` - expected to **pass** now (gate in, `2e3f1a1a0a`).
   The stub check above reproduces the old failure and proves the gate off-card, but the full nvcc build of
   `native_mmvq.cu` / `native_bf16.cu` remains the first true CUDA compile of the header.
2. **HIP build of `engines/qfn`** - the first compile of the guarded/padded kernels, and of the finding-5
   one-liner in `native_bf16.cu` (`0e31956869`).
3. **The A/B** per REPORT section 4, unchanged: Qwen4-35B-A3B UD-Q4_K_XL, 32K ctx, int8 KV, `--spec 4`,
   `SAGUARO_GRID_PAD=0` vs `=1`, with and without MTP, chat + agent decode, ABBA, greedy; bar: tokens
   byte-identical arm-for-arm, prefill flat, decode up (upstream reference +14.6-22%); `--lock-clocks`
   caveat per the REPORT.

## Notes

- `FIX-REPORT.md` is on this repo's `.git/info/exclude` list (like `REVIEW-RESULT.md` and
  `PLAN-port-grid-pad.md`); it was committed here with `git add -f` per the task's explicit instruction,
  without touching the exclude file (which lives outside the worktree).
- Scratch artefacts (`scratch/stub/`, `scratch/stub_hip/`, `scratch/test_cuda_gate.cpp`,
  `scratch/test_hip_sim.cpp`, `scratch/oldcheck/`, binaries) are git-ignored and left in place for the
  manager's reference.