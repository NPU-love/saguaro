# DESIGN-p7-glm-kernels - the GLM kernels merge (A9 2.1) as a concrete unit plan

PLAN-p7-prep-glm-kernels.md on base int-p5b (HEAD 0befbe9e0d): design only, no code changes. This
document is the plan's three deliverables - the per-file fate table (§3), the preregistered G3 per
merged kernel (§4), and the two L-sized units with the KDA_GRAPH answer (§5) - plus the verified
current state (§1) and the open questions (§6).

**A9 is not in this tree.** The plan cites "A9 2.1 kernels merge"; `plans/arch-next/` is outside the
worktree and the document exists nowhere in git history. It survives only as a cross-reference
(ref/ARCH-saguaro.md:1098, §17: "GLM-5.3-Flash (CUDA/HIP) | glm | kernels merge first (A9 2.1, speed
risk); section 19 for read beside"; ref/PLAN-migration.md:276, P7: "GLM kernels merge (A9 2.1) |
L x2 | 16-24 | preregistered G3; a slower file stays in models/glm"; R5 at :359: "GLM decode loses
speed in the kernel merge | P7 | med/high | preregistered A/B; per-file fallback"). The fates
below are therefore reconstructed from those anchors plus the P7 exit criteria
(ref/PLAN-migration.md:284-289, "its per-model kernel copies on `saguaro_kernel_variants` or
templates"), BLD-4/CFG-5 (ref/ARCH-saguaro.md:398-423, :997-1009) and the P6 registry mechanism.
Where A9's text would decide a close call, §6 lists it; the framework below does not depend on the
missing document, only individual verdicts might be amended by it.

## 1. Current state (verified on this tree)

### 1.1 The engine and its kernel build

The maya engine (binary `saguaro-glm`, CMakeLists.txt:855-1000) is **GLM-only today**: the qwen4exp
driver is gone (src/program/generate.cpp:6239, "**THE QWEN DRIVER IS GONE.**"; the glm5-next pack
path runs the verified `Glm5Model` runner, generate.cpp:6191-6192). Its GPU kernel library is
`maya_kernels` (CMakeLists.txt:705-741), linked by maya (GLM, :868), maya-ds4 (:1042) and
saguaro-ling (:1773). maya-mm3, maya-hy4 and saguaro-ik2 do **not** link it (they compile their own
GPU kernels and link only `maya_kernels_cpu`).

Kernel files live in three places:

- `src/kernels/cuda/` - the `maya_kernels` static lib: 7 `glm_*` files and the qwen4exp-era non-glm
  set (dequant/GEMV/rope/sampler/router/KV/expert kernels). The directory also holds 5 `glmd_*` files
  (Ling's), which live there but are **not** in `maya_kernels` - they compile directly into the
  saguaro-ling target (CMakeLists.txt:705-741 vs :1758 sources; §3.5).
- `src/prefill/` - the prompt path: `gemm.cu` (444), `kernels.cu` (750), `moe_mmq.cu` (338, the
  llama.cpp MMQ wrapper; HIP requires `-DMAYA_PREFILL_MMQ=ON`, CMakeLists.txt:84-92),
  `moe_fused_rdna4.cu` (833, the RDNA4 int8-WMMA fused MoE, GLM E=4096/FF=2048),
  `ggml_cuda_host.cu` (232, host glue).
- `src/core/glm_prefill.cu` - prompt-attention selection (the `MlaAttnPath` family, :176-240).

Usage of every `maya_kernels` file was verified by header-include grep across `src/ tests/ tools/
serve/ saguaro.py` (excluding the file itself, parity harnesses and tests), plus a function-name
grep for the headerless `.cu`-only files and the transitive closure of their consumers. Results are
the basis of §3.

### 1.2 The selection code today

GLM's per-card kernel choice is env switches + arch guards, not a registry:

- **Prompt attention** (src/core/glm_prefill.cu:176-240): `MlaAttnPath {F32, F16Q, WMMA2}`.
  `f16q` = rocWMMA on FP16 `q_abs` (gfx11/gfx12 only); `wmma2` = wave32 WMMA on F32 with an MFMA
  twin for CDNA3/4 (gfx942/gfx950, opt-in); `F32` portable. Switches `SAGUARO_GLM_MLA_WMMA`,
  `SAGUARO_GLM_MLA_F16`, `SAGUARO_GLM_PREFILL_ATTN`; defaults: gfx12/gfx1151 -> `wmma2`, other
  gfx11 -> `f16q`.
- **Prompt experts**: llama.cpp MMQ (`moe_mmq.cu`, CUDA+HIP), RDNA4 fused int8 WMMA
  (`moe_fused_rdna4.cu`, gfx12 only), Volta grouped-WMMA `SAGUARO_PF_WMMA` (the FP16-TC path, in
  `iq_kernels.cu`, parity src/kernels/pf_wmma_parity.cpp), dp4a for sm_61.
- **Decode GEMV/MV** (glm_fast.cu): compile-time `__CUDA_ARCH__` spellings - `>= 700` (TC/`mla_decode_v70`
  path), `< 610` (cc-6.0 vmad), `dp4a.hpp` (sm_60 `__dp4a` -> vmad fallback), `MAYA_HAS_WMMA=1` on HIP.
  These are per-target fat-binary spellings inside one source (BLD-4 territory), not runtime choices.

### 1.3 The kernel registry (P6)

The P6 registry lives on branch `saguaro/q1-p6-kernel-registry` - **not an ancestor of HEAD**; this
tree has none of its files (`include/saguaro/config/kernel_registry_generated.hpp` is absent, only
`tuning_table_generated.hpp` exists here). What the branch carries (read there, copied to
scratch/gen_kernel_registry_p6.py for study): `tools/gen_kernel_registry.py` (601 lines) +
`tools/test_kernel_registry.py`, emitting `include/saguaro/config/kernel_registry_generated.hpp` +
`cmake/kernel_targets_generated.cmake`; 5 ops, all QFN (interleaved decode `mmvq_il`, AMD
`prompt_wmma` gfx11/gfx12, `prompt_mma_f16`, `prompt_mma_i8`, Metal `decode_simdgroup`); the class
tree is read from `tuning/qfn.toml` via `tools/tuning_schema.py`. The registry is **inert**: it pins
picks and fat targets but no launch path reads it yet (wiring is card work). int-p5b carries the
QFN selection code the registry would pin: `engines/qfn/src/kernels/arch_kernel_map_test.cpp` +
`mmvq_il_table.hpp` + `nv_defaults.cpp`, `gfx_arch.hpp`, `arch_defaults.cpp`
(engines/qfn/CMakeLists.txt:2225-2228).

`tuning/glm.toml` already carries the identical CFG-5 class tree (pinned identical to qfn's) with
**zero `[[row]]` entries** ("nothing to move yet"). The registry needs no rows - fat targets come
from the class tree - so the GLM extension reads `tuning/glm.toml` as-is.

## 2. Fate semantics (the three fates, defined)

- **merge (shared kernel)** - the file's kernels are a generic op consumed by GLM and/or DS4/Ling.
  It becomes (or stays) one shared source in the `maya_kernels` shared set that the family binaries
  link; per-model/per-engine geometry goes through `saguaro_kernel_variants` (BLD-4) or templates,
  never `#include` of a `.cu` (ref/ARCH-saguaro.md:997-1009). Consumers keep the same API. This is
  the P7 exit's "per-model kernel copies on `saguaro_kernel_variants` or templates".
- **variant on the registry** - the file exists to be a per-card performance variant of a shared op
  family. Its kernels are registered in the P6 registry (extended for GLM, §3.2) with declared
  `needs` (capabilities); `pick(op, quant, device)` selects from the device's OWN caps + fat-binary
  targets, never a tested-card list. The file's code stays put (family-owned or shared per its other
  fate); the launch-path wiring to `pick()` lands with the GLM port, so the registration itself is
  additive and feature-OFF byte-identical (the registry is inert until wired - P6's own posture).
- **stays in models/glm** - glm5-next model arithmetic or GLM fast-path composition: family-owned,
  physically moves under `models/glm/` at port time, no registration, no sharing. A merged kernel
  that regresses past the G3 bar on either gate host falls back here per-file (R5: "a slower file
  stays in models/glm").

## 3. Per-file fate table (plan item 1)

### 3.1 GLM-specific kernels - stays in models/glm

| File (lines) | Why |
|---|---|
| `glm_fast.cu` (7645) | The GLM decode fast-path composition: per-quant GEMV/MV, `mv_nt`, MoE window, DSA-indexer launches, prefetch. R5 names decode as the merge's speed risk, and the plan's own rule is per-file fallback - the riskiest file stays whole. Its one cross-engine touchpoint is `MoeWin`/`moe_win_group`/`moe_win_experts` (include/maya/kernels/glm_fast.hpp:413-439; kernels at glm_fast.cu:7257/7294) - a **GLM decode mechanism both engines call**: GLM itself (`gf::moe_win_group` at src/core/glm_window.cu:800 and src/core/glm_rows.cu:854; `gf::moe_win_experts` at glm_window.cu:858 and glm_rows.cu:890) and DS4 (src/ds4/ds4_model.cu:18116,18124,18657,18665,28402,28412). GLM's own use strengthens staying whole; if the port later wants that mechanism shared, it extracts as a small shared header+kernel pair behind its own G3 arm; default is it stays embedded. |
| `glm_batch.cu` (3211) | The batched-rows twin (prompt-read + rows-decode over hc/kda/dsa/gemv) and decode attention (`mla_decode_v70`, declared glm_batch.hpp, used by glm_fast.cu). GLM's rows composition; its attention family is registered (§3.2) but the file is family-owned. |
| `glm_dsa.cu` (215) | DSA indexer + absorbed attention. GLM's sparse-attention arithmetic (DS4 has its own `ds4_kernels` attention, QFN has QSA - no shared op). Parity pinned to ref/glm.py (src/kernels/glm_dsa_parity.cpp). |
| `glm_hc.cu` (214) | mHC (hyperconnections): `inv_rms`/pre/post. No other engine has mHC. Parity pinned (glm_hc_parity.cpp). |
| `glm_kda.cu` (209) | KDA conv/conv_slide/gate/recurrence/out_gate. GLM's linear attention (DS4/QFN use GDN - a different mixer). Parity pinned (glm_kda_parity.cpp). See §5 KDA_GRAPH. |
| `glm_ffn.cu` (33) | Clamped SwiGLU - GLM's FFN activation, clamp limit is GLM's contract. Parity pinned (glm_ffn_parity.cpp). |
| `glm_kv_stream.cu` (183) | KV-stream resolve for GLM's `--kv-streaming` / read-beside path (ARCH §19). The protocol is GLM's; QFN's diverged `kv_stream.cu` is engine-specific. Parity pinned (glm_kv_stream_parity.cpp). |
| headers: `glm_dsa_indexer.cuh` (949), `glm_prompt_dsa.cuh` (778), `glm_dense_mv.cuh` (441), `glm_prompt_dsa_engine.cuh` (169), `dsa_topk.cuh` (127), `glm_lat8.cuh` (92) | Move with the family; they are the family files' internals. |

### 3.2 Variant on the registry

Two ops are registered (the generator extension, §5 unit 1), covering these kernels; the selection
code they replace (§1.2) keeps working until the port wires `pick()` (R7: live configs lose tuned
switches - the resolved-table diff guards; the switches themselves are classified in names.csv, not
unilaterally deleted).

| Op | Variants (needs) | Source(s) | Today's choice |
|---|---|---|---|
| `glm_prompt_attn` | `f16q` (wmma_gfx11 or wmma_gfx12; rocWMMA on FP16 `q_abs`), `wmma2` (wmma_gfx11/wmma_gfx12; wave32 WMMA F32), `mfma` (mfma; CDNA3/4 opt-in), `f32` (portable), CUDA `tc` (FP16 TC) / `f32` | glm_batch.cu (`mla_attn_*`), glm_prefill.cu (:176-240), glm_prompt_dsa.cuh | `SAGUARO_GLM_MLA_WMMA` / `SAGUARO_GLM_MLA_F16` / `SAGUARO_GLM_PREFILL_ATTN` + arch defaults |
| `glm_prompt_experts` | `mmq` (portable; llama.cpp MMQ, CUDA+HIP), `rdna4_fused` (wmma_gfx12; int8 WMMA fused), `fp16_tc` (mma_f16; Volta grouped WMMA `SAGUARO_PF_WMMA`), `dp4a` (dp4a; sm_61) | src/prefill/moe_mmq.cu, src/prefill/moe_fused_rdna4.cu, iq_kernels.cu (PF_WMMA section), glm_fast.cu dp4a decode path | arch guards + `SAGUARO_PF_WMMA` + `MAYA_PREFILL_MMQ` |

Files whose whole reason to exist is to be a variant - their file fate is **variant on the
registry**:

| File (lines) | Why |
|---|---|
| `src/prefill/moe_mmq.cu` (338) | The MMQ variant source (llama.cpp wrapper + ggml-cuda template instances, CMakeLists.txt:2600-2680). Registered as `glm_prompt_experts/mmq`. |
| `src/prefill/moe_fused_rdna4.cu` (833) | The RDNA4 variant source (gfx12-only int8 WMMA fused MoE, from Niko1221/Strata). Registered as `glm_prompt_experts/rdna4_fused`, needs `wmma_gfx12`. |

`iq_kernels.cu` and `glm_batch.cu` also contribute registered kernels (PF_WMMA / `mla_attn_*`) but
their file fate is merge / stays respectively - the registration is a section of them, not their
whole.

### 3.3 Shared kernels - merge

The non-glm files the GLM engine actually calls. All are already single sources in `maya_kernels` (the
`exl3` pair being the one exception - two files that merge and stay coupled as one unit);
the merge's work for them is the BLD-4 check (one source, per-engine geometry only via
`saguaro_kernel_variants`/templates), an API freeze (the shared-kernel API carries no GLM-isms),
and keeping their parity harnesses green. Line counts from the usage table (§1.1).

| File | Consumers (verified) | Note |
|---|---|---|
| `exl3.cu` + `exl3_legacy.cu` (1092) | GLM (glm_prefill, glm_rows, glm_window, glm_fast) + DS4 (ds4_gguf.cuh, ds4_model.cu) + MM3 (mm3_exl3.hpp) | The canonical shared source across three engines, **merging as a pair**: exl3.cu:44-52 declares the headerless `maya::kernels::exl3::legacy` API (no header - it lives inside exl3.cu) and dispatches to it at :3110/:3115/:3120/:3311/:3340/:3352 via the `EXL3_LEGACY`/`EXL3_LEGACY_MOE` macros (:53-58); `use_legacy()` (:2989-3009) selects v1.1.8's kernels on every NVIDIA GPU with compute capability major < 8 (sm_75 T4 = mangonel, the G3 gate host) and on any GPU under `SAGUARO_GLM_EXL3_DECODE=legacy`. exl3_legacy.cu implements the six symbols and is **live**: deleting it breaks the CUDA link of `maya_kernels` and removes the documented A/B decode path. BLD-4 check on the pair: only platform defines (`MAYA_USE_HIP`), no per-model defines. |
| `sampler.cu` | GLM (glm_mtp, glm_mtp_rows, glm_rows, generate.cpp) + DS4 (ds4_kernels.cuh, ds4_model.cu) | Shared across two engines. |
| `iq_kernels.cu` | GLM (glm_dflash, glm_fast_path, glm_model, glm_prefill, remote_experts) + internal (dequant_bf16.cu, native_mmvq.cu) | The dequant/expert-GEMV family; carries the PF_WMMA prompt-expert variant (§3.2). The QFN-side counterpart (1361 lines, diverged) is out of scope (§6). |
| `native_mmvq.cu` | GLM (glm_model.cu) + internal (shared_expert.cu - dead) | The native-pack MMVQ source. |
| `dequant_bf16.cu` | GLM (glm_prefill.cu) + prefill (gemm.cu) | Shared bf16 dequant. |
| `elementwise.cu` | GLM (expert_source.cpp) + tests/hip/handoff.cpp | Shared elementwise ops. |
| `quantize_act.cu` | GLM (expert_source.cpp, remote_experts.cpp) + internal (s2_expert_grouped.cu, shared_expert.cu - dead) | Shared activation quantization. |
| `s2_expert_grouped.cu` | GLM (expert_source.cpp, remote_experts.cpp) | The grouped S2 expert GEMV. |
| `router_top10.cu` | prefill (kernels.cu) | Shared top-k router. |
| `router_sigmoid.cu` (95) | GLM (glm_model.cu) | Generic sigmoid router op. |
| `cvec.cu` | generate.cpp | Shared cvec op. |
| `kv_stream.cu` + `kv_q4.cu` + `kv_q8.cu` | GLM (glm_memory.hpp via kv_stream; kv_q4/kv_q8 internal to kv_stream) | The KV-quant/stream cluster. The QFN-side diverged `kv_stream.cu` is out of scope (§6). |

### 3.4 Dead closure - deletes (unit 1)

Files with **no production caller** in this tree (verified by header-include grep + function-name
grep + macro-name grep + transitive consumer closure; the `moe_combine(` hits in ds4/ik2/ling are each engine's own
local function with a different signature, not callers of `shared_expert.hpp`). **Correction (review F1):** the
header-include and function-name greps cannot see a headerless API declared inside another `.cu`, so the first
revision of this table misclassified `exl3_legacy.cu` (1092) as dead; the macro-name grep
(`EXL3_LEGACY` / `EXL3_LEGACY_MOE`) shows exl3.cu dispatching to it on six live paths (§3.3) - it merges as a
pair with `exl3.cu` and is **not** deleted here. The same macro-name grep was re-run over the remaining 15 files:
no live production reference to any of them. These are the
qwen4exp-era per-model kernel copies the P7 exit wants off the per-engine build: the GLM engine no
longer calls them (the qwen driver is gone), and they survive only on parity harnesses and inert
CLI flags.

| File (lines) | Survives only on |
|---|---|
| `verify_kernels.cu` (566) | nothing (GDN verify windows - GLM-5.3-Flash uses KDA, not GDN; the tools/qfn_fit.py:149 reference is to QFN's own file) |
| `shared_expert.cu` (346) | shared_expert_parity.cpp |
| `s_gemv.cu` (686) | s_gemv_parity.cpp, s_gemv_q8k_parity.cpp; its only consumers (s2_gemv_fast/quads, shared_expert) are themselves dead |
| `native_flash_attn.cu` (212) | inert CLI flag `--native-flash-attn-short` (generate.cpp:119,6042 - parsed, never consumed) |
| `native_bf16.cu` (186) | inert CLI flags `--native-bf16` / `--native-bf16-extra` (generate.cpp:114-115,6037-6038 - parsed, never consumed) |
| `s2_gemv_fast.cu` (153) | nothing |
| `bf16_gemv.cu` (141) | bf16_gemv_parity.cpp; its only consumers (native_bf16, shared_expert) are dead |
| `native_router.cu` (127) | inert CLI flag `--native-router` (generate.cpp:124,6047 - parsed, never consumed) |
| `native_rope.cu` (97) | inert CLI flag `--native-rope` (generate.cpp:122,396,6045 - parsed, never consumed; maps to this file) |
| `s2_gemv_q8.cu` (96) | s2_gemv_q8_parity.cpp; only consumer (shared_expert) is dead |
| `s2_gemv_quads.cu` (93) | nothing |
| `rope.cu` (95) | rope_parity.cpp (GLM's RoPE lives inline in the family files, not here) |
| `native_moe.cu` (86) | inert CLI flag `--native-moe-combine` (generate.cpp:117,6040 - parsed, never consumed) |
| `s2_gemv.cu` (63) | s2_gemv_parity.cpp |
| `dequant_s2.cu` (51) | dequant_s2_parity.cpp |

Total: **15 files, 2998 lines** (4090 minus the 1092-line `exl3_legacy.cu`, reclassified to §3.3), plus their exclusive parity harnesses (bf16_gemv, dequant_s2,
rope, s2_gemv, s2_gemv_q8, s_gemv, s_gemv_q8k, shared_expert), their `maya_kernels` CMake entries
(CMakeLists.txt:705-741), and the six inert CLI flags (`--native-bf16`, `--native-bf16-extra`,
`--native-moe-combine`, `--native-flash-attn-short`, `--native-rope`, `--native-router` - each parsed at
generate.cpp:6037-6047 with its `o.*` field never read; the first revision of this table listed four and
missed `--native-rope` and `--native-router`, review F3). The flags are shipped surface: deleting them
is behaviorally neutral (they do nothing today) but must be recorded in docs + REPORT; if the
manager prefers them kept as no-ops, the files stay and the deletion shrinks (§6). Before deleting,
the implementer re-runs the usage grep (the s2 family in particular must not orphan the live
`s2_expert_grouped.cu` - the table shows it does not call `dequant_s2`).

### 3.5 Ling-only `glmd_*` - out of scope

| File (lines) | Why out |
|---|---|
| `glmd_batch.cu` (1984), `glmd_dec.cu` (687), `glmd_rope.cuh` (96), `glmd_had.cuh` (80), `glmd_arch.cuh` (32) | Named `glm*` but **not GLM**: the Ling-3.2-air (bailingmoe3) MLA lineage, sole consumer `saguaro-ling` (src/ling/ling_model.cu; compiled into ling's exe, CMakeLists.txt:1773). `glmd_dec.cu`'s `mla_dec_rdna_kernel` is Ling's AMD decode attention. Ling's own merge/registry is separate engine work; the GLM merge leaves these untouched. (ling_model.cu:17 includes glm_batch.hpp but calls nothing from it - the `gb::` symbols there are `maya/platform/give_back.hpp`'s namespace, a collision.) |

### 3.6 The prompt layer (src/prefill)

| File (lines) | Fate |
|---|---|
| `gemm.cu` (444) | Stays with the prompt layer (models/glm at port time); the prompt GEMM. |
| `kernels.cu` (750) | Stays with the prompt layer; router_top10/moe_combine call sites + helpers. |
| `ggml_cuda_host.cu` (232) | Stays with `moe_mmq` (host glue for the MMQ variant). |

The `src/core/glm_*.cu` engine files (glm_model, glm_fast_path, glm_prefill, glm_rows, glm_window,
glm_mtp, glm_dflash, glm_multi) are engine code, not kernels - they move wholesale to models/glm at
port time and are not enumerated here.

## 4. Preregistered G3 (plan item 2)

### 4.1 Gate mechanics

`tools/gate/g3.py` drives `tools/maya_bench.py --compare`: round-robin alternation
(`--round_order`), 2 loads per arm (`--g3-rounds` default 2), judge tolerance 0.05
(`--g3-tolerance` default - the ~3-5% same-build noise band, ref/ARCH-saguaro.md G3),
`--g3-baseline` / `--g3-lines` for judge mode. `tools/needle_bench.py` covers the read arms.
COVERAGE (g3.py): decode 1/2/4 and 8K read are **measured**; 32K read, TTFT under load,
decode-during-65K-read, lone chat, resume, edits are **not-yet** - reported, never silently passed.
The GLM merge's G3 covers the measured arms; the not-yet arms are reported as gaps per run.

Hosts (the plan names T4 sm_75 and RDNA4): **mangonel** (4x T4, sm_75, clock-locked 1590 MHz) and
**mortar** (RX 9070 XT, gfx1201 RDNA4). PERF-6 caveat: mortar is measured **unlocked** - the runbook
must record clocks per run and attempt an `amdgpu` power lock; if the lock is unavailable the RDNA4
band is the same-build noise the judge already allows. Paul (2x P40, sm_61) is an optional third
host, not part of the pass bar.

### 4.2 Baselines to capture first

The pass bar is "no slower than **today**", so today's numbers must exist on both hosts before any
merge lands:

- **mangonel / 4x T4**: SPEEDS.md carries GLM rows (Maya-L IQ3_S 17.3 / 364 tok/s) but they are old
  - re-capture on a clean stamped build (PERF-8), same host + same config.
- **mortar / RX 9070 XT**: **no GLM cell exists** (SPEEDS.md's RDNA4 GLM column is empty) - the
  baseline is wholly new. This is the card batch's first step and a hard prerequisite for the RDNA4
  arm of the bar (§6).
- Both baselines run under the **live GLM config** (including the `SAGUARO_GLM_KDA_GRAPH=0` pin,
  §5) so the bar matches today's live numbers.

### 4.3 Per-kernel preregistration

| Family / files | Bench (host) | Shapes | Bar |
|---|---|---|---|
| `glm_prompt_attn` (f16q/wmma2/mfma/f32; tc/f32) | `tests/hip/glm_attn_bench.cu` + `tests/hip/glm_prefill_attention.cpp` (mortar); `tests/glm_prefill_probe.cpp` + engine arm (mangonel) | Maya-S prompt geometry: batched reads 8K + 32K, pack head geometry | every measured arm >= 0.95 x baseline, both hosts |
| `glm_prompt_experts` (mmq/rdna4_fused/fp16_tc/dp4a) | `tests/hip/prefill_fused_bench.cpp` + `prefill_mmq_parity.cpp` + `prefill_fused_parity.cpp` (mortar); `tests/glm_mmq_glu_test.cu` + engine arm (mangonel) | E=4096, FF=2048, prompt batch 1-4 conversations (rdna4 arm HIP-only) | every measured arm >= 0.95 x baseline |
| merge files (`iq_kernels`, `native_mmvq`, `exl3`, `sampler`, `quantize_act`, `s2_expert_grouped`, KV cluster, router/elementwise/cvec/dequant_bf16) | engine-level G3 arms (decode 1/2/4 + 8K read); micro-attribution: `tests/glm_mv_bench.cu`, `tests/glm_mv_nt_test.cu --bench` (Q6_K 4096x12288 GEMV, 1-8 activations, `SAGUARO_GLM_MV_GENERIC=1` variant), `tests/hip/glm_mv_bench.cu` | decode 1/2/4 conversations, 8K read | every measured arm >= 0.95 x baseline, both hosts |
| graph seam (all merged kernels) | `tests/glm_pack_graph_test.cpp` (192 logit rows bit-identical on/off) + `tests/glm_layer_graph_test.cu` - correctness, not speed | - | bit-identical (correctness gate) |

### 4.4 Pass bar and per-file fallback

- **Bar**: for every measured G3 arm on both hosts, candidate >= baseline x 0.95 (clean stamped
  builds, live config, clocks recorded). "No slower than today" is operationalized as the judge's
  0.05 tolerance - slower beyond same-build noise fails.
- **Per-file fallback (R5)**: a file whose merged form regresses any measured arm beyond the band on
  **either** host stays in `models/glm` - its merge is reverted, the fallback recorded in the REPORT
  with the arm and numbers. The registry variant sources (`moe_mmq.cu`, `moe_fused_rdna4.cu`) fall
  back the same way: an unregistered-but-working variant beats a registered slower one.
- The not-yet arms (32K read, TTFT under load, decode-during-65K-read, lone chat, resume, edits)
  are reported as gaps per run, never silently passed (g3.py COVERAGE).

## 5. The units (plan item 3), in order

### Unit 1 (L) - dead-closure deletion + registry data

**Deletes**: the §3.4 dead closure - 15 files / 2998 lines (`exl3_legacy.cu` is NOT in this list - it is live,
§3.3), their 8 exclusive parity harnesses,
their `maya_kernels` CMake entries (CMakeLists.txt:705-741), and the six inert CLI flags
(`--native-bf16`, `--native-bf16-extra`, `--native-moe-combine`, `--native-flash-attn-short`,
`--native-rope`, `--native-router`;
recorded in docs + REPORT as shipped-surface removals, behaviorally neutral).

**Adds** (no launch-path change - the registry is inert until the port wires `pick()`):
- Extend `tools/gen_kernel_registry.py` (from the P6 branch - it must land first, §6) with a
  family parameter and the GLM variant table: `glm_prompt_attn` (f16q/wmma2/mfma/f32/tc) and
  `glm_prompt_experts` (mmq/rdna4_fused/fp16_tc/dp4a), reading the identical pinned class tree from
  `tuning/glm.toml` (no `[[row]]` entries needed - fat targets come from the class tree).
- Regenerate `include/saguaro/config/kernel_registry_generated.hpp` + `cmake/kernel_targets_generated.cmake`.
- Extend `tools/test_kernel_registry.py` with GLM picks on the gate cards: mangonel sm_75 -> `tc`/`f32`
  attn, `mmq`/`dp4a` experts; mortar gfx1201 -> `wmma2` attn, `rdna4_fused` experts.

**Verification (CPU only)**: registry tests, the live files' parity harnesses unchanged, CUDA + HIP
compile of the reduced `maya_kernels`. Feature OFF is byte-identical (additive data, no launch path
reads it). GPU builds/tests are listed for the manager in the REPORT, not run here.

### Unit 2 (L) - consolidation + G3 runbook

**Deletes**: nothing new beyond unit 1 - the moves are renames. The P7 exit's "per-model kernel
copies on `saguaro_kernel_variants` or templates" is satisfied by unit 1's dead closure plus unit 2's
BLD-4 confirmation that the merge files carry no per-model duplicates (`exl3` has platform defines
only; the rest are API-stable single sources). If the BLD-4 check finds a per-engine define spelling
anywhere in the merge set, that spelling is what this unit deletes (replaced by a
`saguaro_kernel_variants` entry).

**Does**:
- The BLD-4 check + API freeze on the 14 merge files (§3.3); move them to the shared-set layout (or
  confirm they are already there).
- Mark the §3.1/§3.2/§3.6 files with their `models/glm` destination (the physical move happens at
  port time; this unit only registers the destination and updates CMake).
- Write the G3 runbook: §4 as a runnable document for the card batch - baseline capture on
  mangonel + mortar first (§4.2, clean stamped builds, live config), then the per-family arms in
  §4.3 with the 0.95 bar and the per-file fallback rule.
- Keep the graph-seam parity tests green (`tests/glm_pack_graph_test.cpp`,
  `tests/glm_layer_graph_test.cu`) - the correctness gate for every merged kernel.

### The KDA_GRAPH question

**The live GLM config pins `SAGUARO_GLM_KDA_GRAPH=0`** (docs/DIVERGENCE.md item 15; the config file
itself is outside this worktree - §6). Measured flat on T4 (both arms 14.8-16.5 tok/s) and exact
either way; `CONV_PREFETCH` disables graphs anyway. Upstream v1.1.72/75 defaults it on for NVIDIA
(#795 measured +8-9% on 3x V100 + RTX 3060; bench/results/2026-11-02-4gpu-4x128k/README.md ran with
`MAYA_GLM_KDA_GRAPH=1`), but our live config owns the choice.

**The merge leaves the graph path and the pin untouched:**
- The capture machinery stays: `glmf_launch_hook` (glm_fast.cu:12, weak symbol, :7450-7466; DS4's
  graphs install it, null = plain launch), `src/core/glm_layer_graphs.hpp` (decode-layer capture),
  `kda_graph_on` (glm_fast_state.hpp:1109), `kda_graph_wanted()` (glm_fast_path.cu:8636-8655: on in
  CUDA builds unless `SAGUARO_GLM_DEFER_CPU`, off in HIP unless `=1`).
- The env pin stays config-owned: the registry does not touch env switches (R7), and the switches
  are classified in names.csv, not deleted by the merge.
- **Merged kernels must stay capture-compatible**: the graph parity tests
  (`glm_pack_graph_test.cpp` 192 logit rows bit-identical on/off; `glm_layer_graph_test.cu`) are the
  check that a merged kernel captures cleanly - they are the correctness gate in §4.3.
- **G3 runs under the live pin (=0)** so the bar matches today's live numbers. The graph-on arm is
  optional and reported, never part of the pass bar: RDNA4/mortar defaults to direct launches anyway
  (`kda_graph_wanted()` HIP-off), and the pin is the config's decision, not the merge's. If a later
  card batch measures graphs-on faster on the merged kernels, that is a config change for the
  manager, not a merge blocker.

## 6. Out of scope / open questions

1. **A9 absent** - the fates are reconstructed from ARCH §17/§19, PLAN-migration P7 + R5 + exit
   criteria, BLD-4/CFG-5 and the P6 registry (§0). If A9 2.1's text names specific files or a
   different target structure, individual verdicts are amended, not the framework.
2. **P6 registry not an ancestor** - `saguaro/q1-p6-kernel-registry` is not merged into int-p5b; the
   GLM merge branch needs the generator to land first (rebase or re-land). The design assumes the
   P6 branch is ready to merge as-is.
3. **RDNA4 GLM baseline unmeasured** - SPEEDS.md has no RX 9070 XT GLM cell; the mortar baseline is
   wholly new and is the card batch's first step (§4.2). Until it exists, the RDNA4 arm of the bar
   cannot be run.
4. **Live GLM config outside the worktree** - `configs/` holds only Hy4-Flash and Inkling-2-Mini
   JSONs; `ref/live-stack-notes.md` is outside. The `SAGUARO_GLM_KDA_GRAPH=0` pin is known via
   docs/DIVERGENCE.md item 15; the manager should confirm the pin before the G3 run (the arms run
   under it).
5. **The 27 diverged files** - `src/kernels/cuda/` and `engines/qfn/src/kernels/cuda/` carry 27
   same-named but diverged files (iq_kernels 7173 vs 1361, native_mmvq 3575 vs 1493, sampler 1394 vs
   746, ...). Cross-engine reconciliation is **out of scope**: the QFN side has evolved further and
   is the reference; the GLM merge keeps the maya-side copies as the shared source for the Maya
   engines (GLM/DS4/Ling). Reconciling with QFN is shared-kernel-layer work (P9/exec or a dedicated
   unit), not a P7 GLM-merge item.
6. **`glmd_*` are Ling's** - out of scope (§3.5); Ling's own merge/registry is separate engine work.
7. **Inert CLI flags** - deletion is behaviorally neutral but shipped surface (§3.4); default is
   delete-and-record, alternative is keep-as-no-op if the manager prefers.
8. **`tuning/glm.toml` has no `[[row]]` entries** - the registry needs no rows (fat targets come from
   the class tree); if the port wants GLM tuning rows, that is tuning work, not merge work.
9. **No tests run by this design task** - design only. The implementation units run the CPU tests
   (registry tests, parity harnesses); GPU builds/tests are listed for the manager in the REPORT.