# REPORT-pr19-review.md - review + port of GitHub PR #19 (StrikeDeader, LLM-written) onto v1.3.10-rc4

Branch `saguaro/q1-pr19-review`; base = the PR's head as sent (`./ref/pr-19.md`, `./ref/pr-19.diff`, 11 files, +502/-1).
Commits: `56c0fa6a53` (step 1 merge), `f2283105c7` (step 4, the only code change), this report (steps 2/3/5/6 - analysis and tests, no tracked changes beyond it).
No GPU runs: nothing here executed a CUDA/HIP binary, the engine, or nvidia-smi. Verification is source-level, CPU-emulated, and compile-only.

## 1. Merge onto v1.3.10-rc4

`git merge v1.3.10-rc4` into the branch -> commit `56c0fa6a53`.

One conflict, in `docs/SETTINGS.md`: rc4 had reworded the `SAGUARO_Q8_ONE_COPY` row while the PR appended two new rows (`SAGUARO_HC_P40`, `SAGUARO_QKV_PACKED`) at the same spot. Resolution keeps BOTH sides' intent: rc4's updated `SAGUARO_Q8_ONE_COPY` row verbatim, then the PR's two new rows in their file order. (Step 4 later rewrote the PR's two rows' Default columns to carry the new VRAM gate - see item 4.)

Verified after the merge: `git diff v1.3.10-rc4` was exactly the PR's 11 files, +502/-1 - no rc4-side change lost, no PR-side change dropped.

## 2. "Same bits" - every changed kernel against the one it replaces

The PR's claim: the two new packed kernels are bitwise the GGUF-layout kernels they replace. Verified from the code (FP32 addition order, int8 products, reductions), file:line both sides:

**(a) `q8_sm60.cuh:143 kernel_exact` vs the GGUF-layout `native_mmvq.cu:1190 native_mmvq_multi_kernel<SmallTraits<Q80Block,8>, NCOLS, 4, ROWS>` - bitwise identical.**
- Mapping (traced): kernel thread `L`, column `v`, block index `it` correspond to the GGUF warp `v`, lane `l = 4*(L/2) + 2*(L%2) + s`; the kernel's `a[L] = v[2L]`, `b[L] = v[2L+1]` split reproduces the GGUF lane's even/odd accumulator pair.
- Per-32 products: both sides the byte-wise signed dp4a chain in the same order (`q8_sm60.cuh:181-182`: `__fmaf_rn(__fmul_rn(dw, sd[...]), float(STRATA_DP4A(wv.y, xv.y, STRATA_DP4A(wv.x, xv.x, 0))), t0)`, same for w/z; the GGUF side's `F::apply` + `tmp[j][i] +=` at `native_mmvq.cu:1242` is the same mul-scale-then-fma-int-dot structure once contracted - see flag F2).
- Reduction: the kernel's tree (offsets 8,4,2,1 then a+b) is the GGUF 32-lane xor butterfly (16,8,4,2,1) regrouped two-per-lane - same addend pairs, same order.
- CPU proof: `scratch/kernel_exact_parity.cpp` emulates both walks over random Q8_0 data (the GGUF walk is `q8sm60_order_test.cpp`'s `ref_row` verbatim): 1000/1000 cases bitwise equal. (`scratch/` is gitignored; this is review evidence, not an in-tree test - see flag F5.)

**(b) `s26_tsum.cuh tsum<P>` vs P independent `warp_sum` butterflies - bitwise identical.** The PR's `hc_p40.cuh:108` replaces each `warp_sum(ssp[k])` (e.g. `fused_gr.cu:687`, `:1720`) with one `s26ts::tsum<P>` call over P rows; `tsum<P>` runs P independent P-wide xor trees with the same pairing as `warp_sum`'s 16,8,4,2,1. Verified: `scratch/tsum_check.py`, P=1,2,4,8, bitwise.

**(c) `hc_p40.cuh:53/:153/:182/:212 hc_p40_down/mid/up/tail` vs the GR kernels they replace (`fused_gr.cu:1667 gr_down_q8_kernel`, `:1800 gr_up_q8_kernel`, `:243 gr_q8_tail`).** Same tile shapes, same byte-wise dp4a int chain (exact in both), same per-row accumulation order. The one FP-add-order risk is the hyper-connection norm sum:
- Original (`fused_gr.cu:680`, `:1714`): `ssp[k] += r.x * r.x + r.y * r.y + r.z * r.z + r.w * r.w;`
- PR (`hc_p40.cuh:102`): `ssp[k] = __fmaf_rn(r.w, r.w, __fmaf_rn(r.z, r.z, __fmaf_rn(r.x, r.x, __fmul_rn(r.y, r.y))));` - the PR's own comment at `:101` says it is "spelled out: the compiler is free to contract the plain sum another way".
- Verified: nvcc 13.1 compiles the original plain sum to exactly `mul.rn y*y; fma.rn x,x,.; fma.rn z,z,.; fma.rn w,w,.` (plus one extra `add.f32 …, 0f00000000`, a no-op on a sum of squares) - i.e. the PR's chain, bitwise. Evidence: `scratch/norm_sum_repro.cu` -> `scratch/norm_sum_repro.ptx` (sm_75). See flag F1.

**Flags - things that are NOT unconditionally bit-identical, or not pinned in-tree:**
- **F1 (contraction coupling, hc_p40 norm sum).** The original's plain `x*x+y*y+z*z+w*w` matches the PR's explicit fma chain only under nvcc's contraction choice. Verified identical with nvcc 13.1 (sm_75 PTX); the PR author built with CUDA 12.8 (`ref/pr-19.md:45`). The card check (item 6) should record the build toolkit's version.
- **F2 (contraction coupling, GGUF side).** `native_mmvq.cu:1242`'s `tmp[j][i] += F::apply(...)` reaches the PR's forced-`__fmaf_rn` form only because the TU is built with `--use_fast_math` / `-fmad=true` (forced contraction). Consistent in-tree; a `-ffp-contract=off` build of the GGUF side would not match. Same class as F1: contraction is the card's/build's gate, as `q8il.hpp:16-22` already documents.
- **F3 (`SAGUARO_SM61_Q8IL=1` + the new exact key).** The =1 arm declines the new exact registry keys (only the `q8_planes_only()` keys are declined, via `native_q8_0_planes_of`), so on sm_61 the =1 arm runs the old Pascal order against the new exact default - the documented "not token-identical" combination (`q8sm60_order_test` pins that the two orders differ: 283 of 384 rows, greedy flip demonstrated). =1 is off by default on sm_61; the combination is untested on a card. Left to the manager (item 6).
- **F4 (`hc_p40_mid` null guard).** `hc_p40.cuh:153` adds an `inject_out != nullptr` guard the original kernel lacked. Behavior-preserving where the pointer is non-null; a new null path the original did not have (it would not be called with null there).
- **F5 (no in-tree parity test for either new kernel).** The PR adds no host-side test pinning `kernel_exact` == the GGUF walk, nor `tsum` == `warp_sum`. The in-tree `q8sm60_order_test` pins the OLD Pascal order vs exact (the SAGUARO_SM61_Q8IL fact), not the new exact kernel. Recommend adding a `kernel_exact` case to `q8sm60_order_test` before merge (the CPU emulation in `scratch/` is the template).
- **F6 (byte accounting).** The PR does not add the second copies' bytes to the engine's `bytes_()`/`tensor_count()` accounting - the load lines report MiB, but the global accounting stays short by up to 632 MiB. Step 4's gate tracks the copies inside `NativeDense` (`second_copy_bytes()`), which is what the sizing needs; the global accounting remains approximate (pre-existing PR behavior, not worsened).

Nothing found that is bitwise DIFFERENT on the default path; F1/F2 are contraction couplings that hold under the tree's own build flags and the installed nvcc, F3 is a non-default combination, F4 is a guard addition, F5/F6 are test/accounting gaps.

## 3. Gating: Pascal-only, never HIP; sm_75+ / HIP compile unchanged

Confirmed from source:
- `q8_sm60_on()` (`native_mmvq.cu:1993` area) returns false under `__HIPCC__` and defaults on only for compute capability major 6; `SAGUARO_Q8_SM60=0` / `SAGUARO_HC_P40=0` / `SAGUARO_QKV_PACKED=0` turn each off.
- The `#include "q8_sm60.cuh"` itself is under `#if !defined(__HIPCC__)` in `native_mmvq.cu`; `launch_hc_p40`, its include, and its call site are `#if !defined(__HIPCC__)` in `fused_gr.cu`.
- `hc_p40_pack` returns nullptr when `major != 6` (runtime gate); the exact registry key is only registered where `q8_sm60_on()`.
- `tools/check_hip_compat.py` passes: every CUDA name/header the HIP build compiles has a mapping, no inline PTX, no CUDA-only declaration the HIP build uses.
- `tools/check_pre75.py` passes: 186 CUDA sources, every sm_70+ intrinsic in a guard the sm_61 pass does not compile; the sm_60 pass calls no raw `__dp4a`.

What changes on sm_75+ / HIP builds: nothing reachable. The new kernels compile (item 5: both TUs nvcc-clean for sm_75) but stay unreachable - the exact key is never registered (`q8_sm60_on()` false on major != 6) and `hc_p40_pack` returns nullptr. On HIP the code is excluded by the `__HIPCC__` guards; the only compile-level residue is a dead `Q8Packed::exact` field (harmless). The PR touches no CMake files.

## 4. VRAM-gated default (commit `f2283105c7` - the only code change)

The problem: the PR packs the second copies in `NativeDense::load` (before the expert cache is sized), so the auto sizing's `free_b` already lost them (~9 MiB/layer `SAGUARO_HC_P40` + ~19 MiB/layer `SAGUARO_QKV_PACKED`; 632/495 MiB on the author's 22/18-layer cards) and the cache silently shrank below every expert - on a card where experts fall out anyway, the copies bought speed by evicting experts the cache could have held, and the experts read from elsewhere can change the text (the PR's own report says so). A single 24 GB P40 that cannot hold every expert must not get the copies by default.

The change (default kept only when the cache still reaches its cap with the copies):
- `engines/qfn/include/strata/core/native_dense.hpp` + `src/core/native_dense.cpp`: `NativeDense` now tracks the copies - `hc_p40_copies_`, `qkv_packed_keys_`, `second_copy_bytes()`, `second_copy_default()` (true = at least one packed with its switch unset AND none forced), `second_copy_forced_`; new `release_second_copies()` (hc copies: `hc_p40_forget` + `cudaFree`, `weights_` slots nulled; qkv/gate planes: `native_q8_0_sm60_release`; counters reset). The destructor now also releases the qkv planes, which the PR left to the kernel-side registries at teardown (closes part of F6's leak window).
- Primary gate, `engines/qfn/src/program/generate.cpp:8788-8810` (right after `cap_auto_cache_slots` in the auto branch): if `slots < cap` (cap = every (layer, expert) pair), release the copies, re-read `cudaMemGetInfo`, re-size `slots` from the freed VRAM, and print one line: `saguaro generate: SAGUARO_HC_P40 / SAGUARO_QKV_PACKED off by default: their <N> MiB of packed second copies would leave the expert cache below every expert (<slots> of <cap> slots); ... - SAGUARO_HC_P40=1 / SAGUARO_QKV_PACKED=1 forces them on`.
- Stage gate (layer split), `generate.cpp:9386-9401` (after the first `fill_sized(room)`): if `sized.size() < st.profile.size()` on that card, release `st.dense`'s copies and re-fill with `room + freed`; one line per card (`layer split, CUDA%d: ...`). No profile -> no cache on that card -> vacuous, copies stay as loaded.
- Semantics: `=1` on either switch forces the copies (gate skipped for both - the operator opted into the VRAM cost); unset/empty = default (gated); `0` = off. An explicit `--expert-cache N` is the operator's own sizing and keeps the copies as loaded (gate not consulted).
- `docs/SETTINGS.md`: the two rows' Default columns now carry the gate ("on ... when the packed copies fit without shrinking the expert cache below every expert - off, said in one load line, when they would not; `1` forces"), validated by `tools/test_settings_doc.py`.

A single 24 GB P40 that cannot hold every expert: the default run releases the copies and sizes the cache as if they had never been packed, with one line saying why. The forced run (`=1`) still packs them - the operator's choice, recorded.

## 5. Tests run (CPU only, one at a time; `/opt/llm/saguaro/.venv/bin/python`)

Named CPU tests - all pass:
- `tools/test_repeatable_switches.py` - 5 tests OK.
- `tools/test_settings_doc.py` - 5 tests OK (validates the edited SETTINGS.md rows against the registry).
- `tools/test_engine_env_names.py` - 8 tests OK.
- `tools/check_hip_compat.py` - pass.
- `tools/check_pre75.py` - pass (186 CUDA sources).
- `tools/gen_env_switch_table.py --check` - rc=0, no drift.

Host-side parity tests - both pass (built `g++ -std=c++20 -ffp-contract=off -O2 -I engines/qfn/include`, no CUDA):
- `q8sm60_order_test` - OK: the old Pascal order differs from the exact order (283 of 384 rows bitwise), and the difference is wide enough to flip a greedy pick - the documented `SAGUARO_SM61_Q8IL` fact.
- `q8il_rows_test` - OK: the interleaved Q8_0 rows == the per-row exact walk (bitwise, up to n_in 8192), and `q8il_dot` == the byte-wise scalar reference (1e6 pairs, bitwise).
- Review-only (not in-tree, `scratch/`): `kernel_exact_parity.cpp` (1000/1000 bitwise, item 2a), `tsum_check.py`, `norm_sum_repro.cu` (item 2b/2c).

Compile-only:
- `fused_gr.cu` and `native_mmvq.cu` with `/usr/local/cuda-13.1/bin/nvcc --generate-code arch=compute_75,code=sm_75`: rc=0 each (only pre-existing warnings: unused `geo_flash` constexprs; an unreachable loop in a Q5K template instantiation - neither in the PR's code).
- `native_dense.cpp`, `generate.cpp` with `g++ -std=c++20 -fsyntax-only` (the CMake include set): rc=0 each.
- **sm_61: NOT buildable here.** CUDA 13.1 dropped sm_60/sm_70 (`nvcc fatal : Unsupported gpu architecture 'sm_61'`; the tree's own `engines/qfn/CMakeLists.txt:348-349` says Pascal needs a CUDA 12.x toolkit), and no older toolkit is present. What could be built: sm_75 only. The sm_61 pass is covered at source level by `check_pre75.py`; the real sm_61 compile is the first step of the card check (item 6).

## 6. Card check for the manager - Paul's Tesla P40 (GPU 1)

The exact runs, on the P40 box, after building this branch (`f2283105c7` or later):

**Build (step 0 - the sm_61 compile this box could not do).** CUDA 12.x toolkit (12.8 recommended - the author's; record `nvcc --version`, flag F1), `-DCMAKE_CUDA_ARCHITECTURES=61`, engine `engines/qfn`. A clean sm_61 build of `fused_gr.cu` / `native_mmvq.cu` (with `hc_p40.cuh`, `q8_sm60.cuh`) is itself a check.

**Setup.** Card: Paul's P40, GPU 1 - `--gpu 1` (sets `CUDA_VISIBLE_DEVICES` inside the engine, `generate.cpp:3372-3419`). Model: Qwen4-35B-A3B, both quants: UD-Q4_K_XL and UD-Q6_K (the manager's pack dirs). Prompts: the author's conversation (`ref/pr-19.md:8` - greedy, three questions, answers up to 500 tokens) or the manager's standard greedy set; identical prompts across every run. Single card: no layer split; `--expert-cache` auto; MTP drafting / int8 K/V as the manager's usual config (the author used `--mtp-q4 head`, int8 K/V).

**Runs per quant, in this order (thermal control, the author's before/after pattern):**
1. **OFF** - `SAGUARO_HC_P40=0 SAGUARO_QKV_PACKED=0`. Reference greedy outputs + decode tok/s at 4K and 60K context.
2. **DEFAULT** - both switches unset. Record: (a) the gate line - on a single 24 GB P40 that cannot hold every expert, `saguaro generate: SAGUARO_HC_P40 / SAGUARO_QKV_PACKED off by default: their <N> MiB ...` must appear exactly once, and the final cache slot count must equal the OFF run's (the cache sized as if the copies were never packed); (b) if the card DOES hold every expert with them, the copies stay (load lines `native dense: SAGUARO_HC_P40: ... MiB` / `SAGUARO_QKV_PACKED: ... MiB`) and the outputs must be byte-identical to run 1.
3. **FORCED** - `SAGUARO_HC_P40=1 SAGUARO_QKV_PACKED=1`. Outputs must be byte-identical to run 1 (the bit-identity claim); decode tok/s at 4K/60K (the author measured +7%: 72.0->77.2/77.3 at 4K, 63.7->68.0/68.1 at 60K). On a tight card the forced copies may evict experts or OOM - record what happens; that is the operator's forced choice, not the default.
4. **OFF again** (thermal control; must match run 1).

**Acceptance.**
- Bitwise: OFF == DEFAULT (when the copies stay) == FORCED, byte-for-byte, all prompts, both quants. Any difference blocks the merge.
- Gate: the DEFAULT run on a card that cannot hold every expert prints the line once and ends with the OFF run's slot count.
- Perf: FORCED decode tok/s >= OFF at 4K and 60K. A regression is investigated before merge.
- No OOM, no crash, no engine error line on any run.

**GPU tests left to the manager (not runnable here - no GPU):**
- The real sm_61 build (step 0) - this box has CUDA 13.1 only, which rejects sm_61.
- `mmvq_il_parity` on the card (the in-tree GPU parity target, Q8_0 cases).
- The engine's identity gate on the card (the `docs/ARCH-NV-GATING.md:63` pattern).
- The bitwise + tok/s runs above.
- The `SAGUARO_SM61_Q8IL=1` + new-exact-key combination (flag F3), if the manager wants it pinned; it is off by default on sm_61.

## Rules checked

- No GPU runs: no CUDA/HIP test binary, no engine, no nvidia-smi executed; all verification is source-level, CPU-emulated (`scratch/`), or compile-only.
- Stayed inside the worktree: every path relative except the two sanctioned absolutes (`/opt/llm/saguaro/.venv/bin/python`, the plan's `/usr/local/cuda-13.1/bin/nvcc`); nothing outside the worktree was read, listed, or written; no other `/data/llm` tree touched.
- No `cd`/`cd ..`, no `git stash`, no `pkill -f`, no `pgrep -f`.
- Temp files only in `./scratch/` (gitignored): `tsum_check.py`, `kernel_exact_parity.cpp`, `dbg_mapping.cpp`, `norm_sum_repro.cu`, `norm_sum_repro.ptx`, `bin/q8sm60_order_test`, `bin/q8il_rows_test`, `bin/fused_gr_sm75.o`, `bin/native_mmvq_sm75.o`.
- Ran only the test modules the plan names, one at a time (plus the host-side parity tests the plan allows).
- `serve/qfn_engine.py` never hand-edited (not needed: no `server.py` change; the switches were already registered by the PR/merge).
- Committed after each numbered step with explicit `git add <files>` (never `-A`): `56c0fa6a53` (step 1), `f2283105c7` (step 4), this report's commit (steps 2/3/5/6 documentation). Steps 2/3/5 produced no tracked changes by design (analysis + gitignored scratch).
- No Co-Authored-By / Claude-Session / Assisted-by lines in any commit.
- No questions asked; no sub-agents used.