# REPORT - port-grid-pad (RDNA4 GRID_PAD, Strata #2492, 1.3.10, from up-sweep-1213b)

Base: saguaro/q1-rel-139 (= v1.3.9), branch `saguaro/q1-port-grid-pad`. Plan: PLAN-port-grid-pad.md.
Commits: `f76dc22068` (the port), `d22d8d5dd4` (the tests), `4c8aa7b938` (the grid_pad_blocks below-one-slot fix),
this report's commit.

## 1. Audit - the claim applies (DOES-APPLY)

Verified against OUR tree before porting, per the plan's rule:

- **The mechanism is absent**: zero `grid_pad` / `GRID_PAD` hits in `engines/qfn/src`, `engines/qfn/include`,
  `src`, `include`, `serve`, `tools` (grep, 0 matches).
- **The patch's file names are our file names**: the upstream PR's list is `grid_pad.hpp`, `native_mmvq.cu`,
  `native_bf16.cu`, `grid_pad_test.cpp`, `cpu.cmake`; our tree carries
  `engines/qfn/src/kernels/cuda/native_mmvq.cu` (3802 lines; the MMVQ family - the Q5_K/Q4_K/Q6_K/Q2_0/Q3_K/
  IQ4_XS/small single-column kernels, `native_mmvq_multi_kernel` for 2-8 columns, the Q8_0 pair) and
  `engines/qfn/src/kernels/cuda/native_bf16.cu` (the bf16 mmvf family: single, multi, rows/aux - the plan's
  `native_bf16.cu:269-340` is exactly the `bf16_gemv_fp32_mmvf_multi_aux` / `bf16_gemv_fp32_mmvf_multi`
  region). There was no `grid_pad.hpp` and no `cpu.cmake` in this tree (our CPU test wiring is
  `engines/qfn/CMakeLists.txt` beside `arch_defaults_test`).
- **The launch geometry matches the stall description**: our MMVQ decode launches are one workgroup per 1 row
  (single-column, grid = n_out) or per 2 rows (`native_mmvq_multi_kernel`, grid = ceil(n_out/2)), 128 threads
  (WARP x WARPS) - exactly the matvec launches an RDNA 4 wave-slot stall would hit; our HIP build of this
  family is what runs on mortar (gfx1201). The guard idiom the upstream patch adds already exists in the file
  (`native_mmvq_wave_kernel`'s `if (row0 >= n_out) return;`, and every row load's `row0 + i < n_out` guard),
  so the port lands on ground the tree already walks.
- **The hardware and the defaults table are ours**: mortar is gfx1201 HIP; the gfx12 exact-defaults table
  (`engines/qfn/src/core/arch_defaults.cpp:14-47`, `SAGUARO_GFX12_DEFAULTS`) is where a proved-exact-and-faster
  GRID_PAD would join (brief item 4), off until then.

## 2. What changed

### `engines/qfn/include/strata/kernels/grid_pad.hpp` (new)

- `grid_pad_on()` - `SAGUARO_GRID_PAD=1` only; **default off** (the port ships opt-in: upstream's numbers are
  ROCm 7.14.1 on their boxes, our A/B on our ROCm 7.1.0 stack is the decision gate - house rule: default-on
  only if exact AND faster). Read per call, so a test toggles it.
- `grid_pad_slots(mpc, max_threads_per_mp, wave_size)` - the device's wave slots from its OWN geometry
  (`multiProcessorCount` x wavefronts a CU holds); 0 (never pad) on missing/absurd input, clamped so it
  cannot wrap.
- `grid_pad_blocks(blocks, slots, window = 2)` - the pad rule: a grid sitting exactly on a whole multiple of
  the slots, or within `window` blocks below one, is padded to `window + 1` blocks PAST that multiple (past,
  not onto - or the stall point returns); every other grid keeps its geometry. The added workgroups never
  exceed one slot plus `window + 1` - the device-geometry bound the upstream description carries.
- `grid_pad_apply(blocks)` (device builds only, `__CUDACC__ || __HIPCC__`) - the switch AND a gfx12 runtime
  check (`gfx_arch_is_gfx12(gcnArchName)`, the slots queried once per device, the `dev_class` idiom): CUDA
  builds, other AMD archs, a failed query or the switch off all return `blocks` unchanged, so CUDA and other
  archs keep their launch geometry exactly as upstream does.

### `engines/qfn/src/kernels/cuda/native_mmvq.cu`

- Entry guards `if (row0 >= n_out) return;` on the eight launching kernels - the seven single-column ones
  (q5_k, q2_0, q3_k, iq4_xs, q4_k, q6_k, small) and `native_mmvq_multi_kernel` (after its PAIR remap, so the
  Q8_0 pair's second-matrix blocks are untouched): a padded workgroup exits before ANY row indexing, weight
  load included, so no output bit depends on the padding (the row loads were already guarded; the guard now
  retires the whole workgroup instead of walking its K loop with every load skipped).
- The pad applied at the launches: all seven single-column format launches (both the SmallK and the one-row
  variants), `launch_multi_n`'s three layouts (the non-exact 2-row one, the rows1 one, the exact 2-row one)
  and the Q8_0 pair's `2 * n_out` launches.
- Deliberately NOT padded (noted so the A/B reads honestly): the packed Q8_0 / Q6_K kernels
  (`native_q8_0_packed_kernel` etc. - our tree's own family, `SAGUARO_Q8_PACKED=1` is a gfx12 DEFAULT, so
  attention and the shared expert's Q8_0 matvecs take those, not the generic MMVQ); the gfx906 wave kernel
  (not gfx12); the interleaved IL kernels (CUDA-only); `q2_0_warp_rows_kernel` (CUDA-only - the
  `#if !defined(__HIPCC__)` Q2_0 rows path at native_mmvq.cu:2757-2774) and `q8g_kernel` (the Turing row
  Q8_0 kernel, `SAGUARO_SM75_Q8G`, device-gated to sm75 at native_mmvq.cu:3006-3036 - neither can run on
  gfx12, so the A/B is unaffected); `b6_mmvq_rows_kernel` (lab, `SAGUARO_B6_MMVQ_ROWS`
  default off); the quantize/pack setup launches (not matvecs). If the A/B shows the gain but short of
  upstream's, padding the packed family is the first follow-up.

### `engines/qfn/src/kernels/cuda/native_bf16.cu`

- `bf16_f32_mmvf_kernel` and `bf16_f32_mmvf_multi_kernel` gain an `n_out` parameter and the entry guard
  (`blockIdx.x >= n_out` returns) - their grids were exactly n_out with NO row guard (a padded block would
  have indexed weight rows out of bounds), so the guard is correctness, not just tidiness, here.
- `bf16_f32_mmvf_rows_kernel` gains the entry guard after its AUX remap (the aux block, last in the grid,
  keeps o0 = 0 / n_out = 1 and runs).
- The pad applied at every launch: the single, the multi (all seven block sizes x seven token counts) and
  the rows/aux launches (`grid_pad_apply(nb)` and `grid_pad_apply(nb) + 1`, the aux block still last).

### Wiring

- `serve/env_switches.py` regenerated (`python3 tools/gen_env_switch_table.py`, +1 switch: SAGUARO_GRID_PAD;
  `--check` green).
- `engines/qfn/CMakeLists.txt`: `grid_pad_test` registered beside `arch_defaults_test` (pure host, no CUDA).
- No change to `serve/qfn_engine.py` (untouched; the engine is re-extracted from `engines/qfn/serve/server.py`
  by `tools/saguaro/extract_qfn_engine.py` when the manager next builds - no server-side change was needed
  here).

## 3. Tests run (off-card, CPU-only) and results

| Test | How | Result |
|---|---|---|
| `grid_pad_test` (new, `engines/qfn/tests/core/grid_pad_test.cpp`) | standalone `g++ -std=c++17 -Wall -Wextra -I engines/qfn/include`, then `cmake --build scratch/gp-cfg --target grid_pad_test` + `ctest -R "^grid_pad_test$"` | **passed** (switch on/off semantics, slots incl. the clamp and the refusals, the pad rule incl. the bound `padded - blocks <= slots + window + 1` over 400 grids and the real decode shapes 4096/4095/4094/4093 blocks on 4096 slots landing at 4099/4099/4099/4093) |
| `tools/check_hip_compat.py` | `python3 tools/check_hip_compat.py` | **exit 0** - every CUDA name the new header introduces (`cudaGetDevice`, `cudaGetDeviceProperties`, `cudaDeviceProp`) has its HIP mapping (`strata_hip.h:38,85,88`) |
| `tools.test_repeatable_switches` | `python3 -m unittest tools.test_repeatable_switches` | **5 tests OK** (the switch is read in `engines/qfn/include`, outside the test's `src`-only scan; nothing to classify) |
| `tools/gen_env_switch_table.py --check` | run after regenerating | **green** |

Not run, owed (below): any GPU build or test. This box has no nvcc/hipcc, so the two `.cu` edits are
reviewed + hip-compat-checked but not compiler-verified off-card - the manager's HIP build is the first
compile of them.

## 4. Card test owed (manager, mortar - the decision gate)

HIP build of `engines/qfn` (first compile of the guarded/padded kernels), then the A/B on **Qwen4-35B-A3B
UD-Q4_K_XL**, 32K context, int8 KV, `--spec 4`, the engine's own decode tok/s lines:

- **Arms**: `SAGUARO_GRID_PAD=0` vs `=1`, each with and without MTP, on chat decode and agent decode
  (upstream's four arms; their follow-up covered the one-token Q5_K and multi-token launches - ours covers
  both in one switch). ABBA order, greedy.
- **Exactness bar**: the greedy tokens **byte-identical** arm-for-arm (the guards exit before row indexing;
  any divergence is a bug in the port, not a tuning difference). This is the `grid_pad_test`-style parity +
  greedy-identity A/B the plan's Exact line asks for.
- **Speed bar**: prefill flat expected; decode up. Upstream's reference (theirs, on our hardware): R9700
  +14.60% after a 22K prompt, +18.23% short GPU-resident; 9070 XT +21%/+20% chat/agent without MTP. Our
  stack is ROCm 7.1.0 (their numbers: 7.14.1) - the stall is hardware, but the A/B on OUR stack decides.
- **Clock caveat** (house rule, SWITCH-TABLE): without `--lock-clocks`, decode figures carry the two-clock-
  states caveat (an unchanged binary moved +-47% on an unlocked night sweep).
- **Default**: moves to on - joining the gfx12 defaults table beside the six exact switches
  (`arch_defaults.cpp:14-47`) - ONLY if byte-identical AND faster on our stack; otherwise it stays the
  opt-in it ships as.

## 5. Open questions

1. **The pad formula is a reconstruction.** The PR is open and unmerged; its diff is not in this tree, so
   `grid_pad_blocks`'s exact rule (pad PAST the nearest multiple by `window + 1`, window 2) is built from
   the description ("stall near a whole multiple", "padded grids win", "bounded by the gfx12 device
   geometry"), not from their code. If the A/B shows no gain with exact outputs, re-diff against the merged
   PR (the plan's status line: "re-diff if it merges") before concluding anything about the mechanism -
   the stall window and the pad target are the two free parameters most likely to differ.
2. **"Wave slots" derivation**: we compute them as `multiProcessorCount x maxThreadsPerMultiProcessor /
   warpSize` (the device's resident-wavefront capacity). If upstream's `grid_pad.hpp` uses a different
   per-CU wave count, the slots differ by a constant factor and the A/B's pad targets move with it - same
   re-diff item.
3. **The packed Q8_0/Q6_K family is unpadded** (section 2): with `SAGUARO_Q8_PACKED=1` on by default on
   gfx12, part of the decode matvec traffic never reaches the padded kernels. Upstream measured without
   our packed family, so their percentages are not directly comparable; if our gain lands short, extend
   the pad there (the kernels' row guards make it the same mechanical change).
4. **No compiler check off-card**: no nvcc/hipcc on this box; the HIP build on mortar is the first compile
   of the `.cu` edits (reviewed line by line; `check_hip_compat.py` green).