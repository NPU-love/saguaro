# REPORT-gfx12-q8-onecopy - the Q8 one copy is safe on gfx12 (RDNA4): opt-in, per-matrix, default off; the card test is the manager's on mortar

Task: PLAN-gfx12-q8-onecopy.md (role: coder, host mangonel). Branch `saguaro/q1-gfx12-q8-onecopy`, cut at cde67168cb.
Commits: ef91731d47 (the selection rules + their unit test), 45e2c7a629 (the wiring: HIP one copy, the per-matrix
guard, the load log), fac327253e (the SETTINGS.md row), this report. No GPU was touched: mangonel is the 4x T4 CUDA
box and every check below is CPU-only or static. The plan's three DO items map to: DO 1 = the coverage table (§2),
DO 2 = §3, DO 3 = §4 (the decision: default OFF, and what is missing), with the bitwise proof from the code in §5,
the expected expert slots back in §6, the off-card checks in §7, the 5-minute mortar card test in §8 and the GPU
tests left to the manager in §9.

## 1. What changed, and why

1.3.7 turns `SAGUARO_Q8_PACKED` on for gfx12 (engines/qfn/src/core/arch_defaults.cpp:41). On mortar's RX 9070 XT
that keeps a second, packed copy of the 50 dense Q8_0 matrices (+510 MiB), cutting the expert cache 3922 -> 3658
slots. The one-copy mode (the packed planes as a matrix's ONLY copy) already existed for the Pascal CUDA path
(`native_q8_0_one_copy()`, SAGUARO_Q8_ONE_COPY, pk1/pk1b) but hard-returned false on HIP - the old header doc said
"false where a reader could still need the GGUF blocks (HIP, ...)". This run finds that reader (§2 row 4), makes the
per-matrix choice safe on gfx12, and leaves the gfx12 default off pending the manager's card test.

Files (4 code/doc + this report):

- `engines/qfn/include/strata/kernels/q8_one_copy_rule.hpp` - two new pure functions beside the model gate:
  `q8_one_copy_prompt_safe(hip, dense_mmq)` (the prompt-MMQ guard: inert on CUDA; on HIP unsafe only while
  SAGUARO_DENSE_MMQ=1) and `q8_one_copy_matrix_ok(...)` - the one place the per-matrix decision is written
  (packable && one-copy mode && not a merged parent && the model gate && the prompt guard). With `hip` false it is
  exactly the condition native_dense.cpp used before.
- `engines/qfn/src/core/q8_one_copy_rule_test.cpp` - 29 checks: the 7 model-gate checks unchanged, 8 for the prompt
  guard, 14 for the combined decision (CUDA == HIP whenever the MMQ path is off; the guard fires only on HIP with
  SAGUARO_DENSE_MMQ=1).
- `engines/qfn/src/kernels/cuda/native_mmvq.cu:2404-2425` - `native_q8_0_one_copy()`'s HIP branch: opt-in only -
  `SAGUARO_Q8_ONE_COPY=1` AND `native_q8_0_packed_enabled()` (the packed kernel is the planes' decode reader; on
  gfx12 SAGUARO_Q8_PACKED is the arch default). Default off. The CUDA branch is untouched.
- `engines/qfn/src/core/native_dense.cpp` - `kHipBuild` (:43-51, from SAGUARO_USE_HIP, the same define
  hc_q8_env() reads); the per-matrix `one_copy` now goes through `q8_one_copy_matrix_ok` (:395-397, adding the
  prompt-MMQ guard); the load-time log (:582-604): on HIP `saguaro: Q8 one-copy: N of M dense Q8_0 matrices kept as
  packed planes only (decode and prompt read them), X MiB of VRAM freed for the expert cache`, on CUDA the old line
  plus "N of M"; and on HIP, when one copy was asked for but no matrix took it, one line saying why (the MMQ guard
  or no eligible matrix). The upload itself is unchanged: a one-copy matrix's planes replace its GGUF upload
  (:398-412) and the second allocation is skipped (:422-436 runs only for the two-copy packable matrices).
- `engines/qfn/include/strata/kernels/native_mmvq.hpp:125-134` - the doc comment now describes the HIP opt-in and
  the guard (the old "false ... (HIP, ...)" sentence is gone).
- `docs/SETTINGS.md:2487` - the `SAGUARO_Q8_ONE_COPY` row carries the HIP semantics (fac327253e).

Behaviour matrix:

| build / env | dense Q8_0 matrices | what decode / prompt read |
|---|---|---|
| CUDA, any env | unchanged (the guard is inert; `native_q8_0_one_copy()`'s CUDA branch untouched) | unchanged; the only CUDA-visible change is the log's "N of M" |
| HIP, 1.3.7 defaults (SAGUARO_Q8_PACKED=1, no SAGUARO_Q8_ONE_COPY) | unchanged: two copies | unchanged: packed kernel (decode), GGUF dequant (prompt) |
| HIP + SAGUARO_Q8_ONE_COPY=1, SAGUARO_DENSE_MMQ unset (the intended mortar arm) | the 50 go up as planes only; the +510 MiB second copy is not made | planes via the packed kernel (decode), planes via the dequant planes kernel (prompt) |
| HIP + SAGUARO_Q8_ONE_COPY=1 + SAGUARO_DENSE_MMQ=1 | ALL stay two-copy (the guard) + the "asked for but no matrix took it" line | unchanged |

No new switch: SAGUARO_Q8_ONE_COPY and SAGUARO_DENSE_MMQ both pre-exist and are already classified in
tools/test_repeatable_switches.py (:101, :172). Nothing in the tree, the setup or the configs sets
SAGUARO_DENSE_MMQ (verified: serve/env_switches.py:96 only forwards it; gemm.cu:1620-1623 is the only reader);
only an operator can turn it on.

## 2. DO 1 - the coverage table: every call site that touches the 50 on the HIP path

The 50: the dense Q8_0 (type 8) matrices NativeDense::load uploads that are `packable` on gfx12 - not
blk.1.ple_key.weight, not the merged parent attn_qkv_gate, and `native_q8_0_packed_eligible`'s shape range
(native_mmvq.cu:2118-2121: n_in a multiple of 32, 1024 <= n_in <= 4096, n_out >= 2048; Qwen4's n_embd is 2048,
compiled_geo.hpp:54). Merged parents and layers >= n_layers never reach it (native_dense.cpp:163, :386-389). The count on mortar is the plan's/CHANGELOG's 50; the load log prints the real M either way.

| # | call site | where it reads | reader on HIP | packed/planes path? |
|---|---|---|---|---|
| 1 | decode mat-vec, single token | layer.cpp:206 (gemv_quantized) -> native_mmvq case 8 (native_mmvq.cu:3352) -> native_q8_0_mmvq (:3273) -> q8_packed_mmvq (:2123) | native_q8_0_packed_kernel (:2037; HIP's streaming load at :2027-2031) | YES - the very kernel 1.3.7's two-copy gfx12 decode already runs; one copy changes nothing here (the registry holds the matrix either way: two-copy keys the GGUF pointer -> the packed copy, one-copy keys the planes pointer -> the planes, :2427-2430) |
| 2 | decode mat-vec, verify window / batch | verify.cpp:1320 (mmvq_columns) -> :1745/:1758, and the direct :1747/:1760 -> native_mmvq | same dispatch | YES |
| 3 | prompt, the default path | prefill.cpp:3137 (native_proj) -> Gemm::native (gemm.cu:1710) -> dequant_f16 / dequant_f16_ld / dequant_bf16 (dequant_bf16.cu:465-496) -> launch (:370) | launch checks native_q8_0_planes_of (:384) -> dequant_q8_0_planes_kernel (:329-350) | YES - bitwise the GGUF blocks' dequant (§5) |
| 4 | prompt, the quantized MMQ (opt-in) | gemm.cu:1757-1758 (`SAGUARO_PREFILL_MMQ && __HIPCC__`) -> Gemm::native_mmq (:1616; SAGUARO_DENSE_MMQ=1, gemm.cu:1620-1623) | the llama.cpp MMQ kernel reads `p.w` as GGUF blocks (gemm.cu:1662-1676) | **NO - the gap.** This is the reader the old header doc meant. The per-matrix guard keeps every matrix two-copy while it is =1 (§3) |
| 5 | shared expert (ffn_*_shexp, when Q8_0) | shared_expert.cu:253-257, :269 | native_mmvq_pair DECLINES a registered key (native_mmvq.cu:3254; the pair is type-8-only, :3240) -> falls back to native_mmvq | YES - via the pair's decline + the fallback |
| 6 | drafter (MTP / DFlash2 / DMTP) | mtp.cpp:1213-1518, dflash2.cpp:612-615, dmtp.cpp:687 | the MTP block (blk.40 - eligible() drops layers >= n_layers, native_dense.cpp:163) and the draft/output head (NativeHead's own upload) | n/a - never reads the 50. The drafter's own Q8_0 packing is Pascal-only: mtp.cpp:100-103 (mtp_q8_sm60 false on HIP), native_mmvq.cu:2335-2339 (q8_sm60_pack_impl false on HIP), so on gfx12 it stays GGUF-layout either way |
| 7 | vision (--vision) | generate.cpp:1000-1001, :5132-5155 | picture embeddings come from strata-vision (GENI requests); the engine side is the mrope tables + the PLE | n/a - never reads the 50 |
| 8 | PLE | ple.cu:312, :328; wired at generate.cpp:5369-5383 | key = blk.1.ple_key.weight (excluded from packing, native_dense.cpp:386); value = wv->hc_q8 (a separate upload, native_dense.cpp:439-468) | n/a - never reads the 50 |
| 9 | output head | native_head.cpp:80-83, :101 | NativeHead's own upload (Q6_K/Q5_K; a Q8_0 head would take native_q8_0_sm60_pack - a no-op on HIP) | n/a - a separate matrix, not one of the 50 |
| 10 | merged views (attn_qkv / attn_gate over attn_qkv_gate) | native_dense.cpp:568-577 | the views point into the parent's GGUF rows at a row offset - arithmetic that is only valid for the GGUF layout | excluded BY DESIGN: the parent is not packable (:386-389) and `q8_one_copy_matrix_ok`'s not_merged_parent refuses any merged parent |
| 11 | (note) the interleaved-rows path | native_mmvq_il | CUDA-only; on HIP it falls back to native_mmvq (native_mmvq.cu:3769-3785) | n/a on HIP |

Verdict: every reader of the 50 on HIP has a planes/packed path EXCEPT row 4, the opt-in prompt MMQ. With
SAGUARO_DENSE_MMQ off (the default - nothing in the tree sets it) the coverage of the 50 is complete; the guard
makes that true by construction even when it is on.

## 3. DO 2 - making the one copy safe on gfx12

The per-matrix choice is `q8_one_copy_matrix_ok` (q8_one_copy_rule.hpp), called once per tensor at load
(native_dense.cpp:395-397): a matrix takes the one copy only when it is packable, one-copy mode is on
(`native_q8_0_one_copy()`: HIP = SAGUARO_Q8_ONE_COPY=1 + the packed kernel), it is not a merged parent, the model
gate passes, AND no reader needs its GGUF blocks (`q8_one_copy_prompt_safe`: false only on a HIP build with
SAGUARO_DENSE_MMQ=1). A matrix whose caller lacks a planes reader therefore stays two-copy - row 4's caller is the
only one, and the guard is global because the MMQ path is chosen per call from one env switch plus llama.cpp's tile
table (mmq::fits), which native_dense.cpp cannot faithfully evaluate at load; staying two-copy for all of them is
the safe direction and costs nothing in the default configuration.

Logged once at load (:582-604), the plan's line: `saguaro: Q8 one-copy: N of M dense Q8_0 matrices kept as packed
planes only (decode and prompt read them), X MiB of VRAM freed for the expert cache (SAGUARO_Q8_ONE_COPY=0 keeps
both copies)` - N the one-copy count, M = N + the two-copy packed count (every packable matrix is one or the
other), X the granule-rounded bytes not uploaded twice. On HIP, asked-for-but-none fires one explanatory line
(:595-604). The two throw guards stay as the last resort: a one-copy key reaching a kernel with no packed path
stops the engine instead of misreading planes as GGUF blocks (native_mmvq.cu:3277, :3297).

Bitwise-safety argument for the choice itself: on HIP the one-copy matrices are read by exactly the kernels
two-copy gfx12 already runs (row 1/2: the same packed kernel) plus the dequant planes kernel (row 3), whose output
is bitwise the GGUF blocks' (§5). The merged views (row 10) and the PLE/drafter/head/vision (rows 6-9) never see a
one-copy matrix. So with the guard, "every caller either has a packed kernel or the matrix stays two-copy" holds
by construction, and the unit test pins the decision (29 checks, §7).

## 4. DO 3 - the gfx12 default: OFF, and what is missing

Step 1 does NOT show unconditional full coverage: row 4 (the prompt MMQ, gemm.cu:1616-1679) is a real call site
for the 50 - its own header says so (moe_mmq.hpp:17-18: "the dense GGUF projections of the mixed-quant packs
through Gemm::native's SAGUARO_DENSE_MMQ path (HIP)") - and it has no planes reader. Per the plan, the default
stays OFF: on HIP the one copy is opt-in (SAGUARO_Q8_ONE_COPY=1). Three reasons beyond the letter of step 3:
(a) the guard makes =1 safe, but a default flip is a behaviour change on a shipping card with no card test behind
it yet; (b) the pk1b precedent - a reader that still expected the GGUF layout changed Qwen3.8-Flash-Next's output
on a P40 and was never found (q8_one_copy_rule.hpp:5-8) - argues for a card check before any default; (c) this
host has no GPU and the plan puts the card test with the manager.

What is missing for a default-ON on gfx12, in order of cost:
1. The manager's card test (§8) passing on mortar - the gate for flipping the arch-defaults row or writing
   SAGUARO_Q8_ONE_COPY=1 into mortar's config. (Flipping it in arch_defaults.cpp's gfx12 table would also need the
   arch_defaults_test row count updated - not done here, the default is off.)
2. For coverage WITHOUT the guard's caveat: a planes reader for Gemm::native_mmq - either dequantize the planes
   into the MMQ's FP16/quantized staging, or have Gemm::native route a planes-only key (native_q8_0_planes_of)
   away from native_mmq - after which row 4 joins rows 1-3 and the caveat disappears.
 3. A CHANGELOG line for the opt-in (deferred: 1.3.7-rc1 is cut and there is no unreleased section on this branch;
    the 1.3.7 section already carries the cost side, CHANGELOG.md:38-46).

## 5. The bitwise proof, from the code

Claim: with SAGUARO_Q8_ONE_COPY=1 on gfx12, every output the 50 matrices feed is bitwise the two-copy layout's.

1. Same bytes. `native_q8_0_pack_host` (native_mmvq.cu:2379-2388) memcpy's each GGUF block's 32 int8 values and
   its fp16 scale into the qs/d planes - no requantization, the same bytes in a different order. The planes
   therefore unpack to the GGUF blocks byte-for-byte (q8_one_copy_parity.cpp:102-117 checks exactly that, on CUDA).
2. Decode (rows 1-2). Both layouts route through q8_packed_mmvq into the SAME kernel launch: two-copy registers
   GGUF-pointer -> packed copy (native_dense.cpp:553-556), one-copy registers planes-pointer -> planes
   (:547-548 via native_q8_0_planes_register, native_mmvq.cu:2427-2430). Same kernel, same plane bytes, same
    stream order -> identical bits, trivially. And that kernel is bitwise the GGUF-layout exact kernel by
    construction: native_mmvq.cu:2016-2022 - every thread owns exactly the ncols=1/multi-column EXACT layout's
    bytes (block kbx = tid/4 + 32i, ints 2(tid%4) and +1), the same STRATA_DP4A chain, the same
    `d0 * d1 * float(sumi)` accumulation, the same cross-warp partials and warp_sum/TSUM reduction. That identity
    is the property 1.3.7's gfx12 default already ships on (upstream: "measured these token-for-token identical",
    CHANGELOG.md:42) - one copy changes no kernel, no expression, no order.
3. Prompt (row 3). Two-copy dequantizes the GGUF blocks (dequant_q8_0_kernel, dequant_bf16.cu:304-323:
   `(float)(int8_t)(w & 0xFF) * d`); one-copy dequantizes the planes (dequant_q8_0_planes_kernel, :329-350:
   `(float) q[k] * d`). The int8 values are the same bytes (point 1), the scale is the same fp16 widened to
   float, and each output is one multiply - no contraction or reordering room - so the outputs are bitwise equal
   (:325-327 says exactly this; q8_one_copy_parity.cpp:147-201 checks dequant_f16/dequant_bf16/dequant_f32 whole,
   row-sliced and padded-stride bitwise vs the GGUF blocks, plus dequant_f32 vs a CPU reference, on CUDA - the
   source is shared by both backends).
4. No silent misread is possible: a one-copy key that reaches a kernel with no packed path throws instead of
   reading planes as GGUF blocks (native_mmvq.cu:3277 decode, :3297 f32), and the dequant launch() takes the
   planes kernel for any planes-only key at any row slice (dequant_bf16.cu:384-396, refusing a shape it cannot
   serve, :385-389).

What the change alters is only WHICH copy is uploaded (native_dense.cpp:398-412) - the math, the kernels and the
order are the two-copy gfx12 ones throughout.

## 6. Expected expert slots back on mortar

The +510 MiB is the second (packed) copy 1.3.7 added; it cut mortar's expert cache 3922 -> 3658 slots (264 slots;
the 1.3.7 CHANGELOG's "~7% fewer experts"). One copy does not shrink the 50 below their 1.3.6 size - the planes
ARE 510 MiB, replacing the GGUF upload 1:1 - it removes the second copy entirely. So with SAGUARO_Q8_ONE_COPY=1
mortar's dense footprint returns to the 1.3.6 level and the cache should gain back up to 264 slots (3658 -> ~3922).
Read it off the start line `saguaro generate: expert cache auto: ... -> N slots` (generate.cpp:8465-8467) on both
arms; the exact N depends on the day's free VRAM. Consequence for answers, stated plainly: the dense math is
bitwise unchanged (§5), but with ~264 more experts VRAM-resident, expert rounding returns to the 3922-slot
behaviour - answers may differ IN WORDING from the 3658-slot 1.3.7 run exactly where an expert flips between VRAM
and CPU, the trade the 1.3.7 CHANGELOG documents (CHANGELOG.md:42-45), in reverse. That is the point of giving the
card its 510 MiB back, not a regression.

## 7. Off-card checks run here (mangonel), one at a time

- `q8_one_copy_rule_test` (the plan's "unit tests for the selection logic"): rebuilt from the committed source
  (`g++ -std=c++20 -Wall -Wextra -Iengines/qfn/include engines/qfn/src/core/q8_one_copy_rule_test.cpp`), run:
  `q8_one_copy_rule_test: ok`, rc 0, no warnings. 29 checks (§1).
- `tools/check_non_linux.py`: "30 of 31 source(s) checked (the Linux and non-Linux worlds compile and define the
  same strata:: symbols), 1 skipped", rc 0. native_dense.cpp is among the 30 (a Metal host source,
  engines/qfn/metal/CMakeLists.txt:97) - so the committed file compiles in both worlds and its strata:: symbols
  match. The skip is mtp.cpp, pre-existing (no third_party/llama.cpp checkout on this box; the tool names it, hides
  nothing).
- `tools/test_settings_doc.py` (after the SETTINGS.md row): 5 tests OK, rc 0.
- Parse check of the added HIP-guarded code (scratch/q8oc/hip_branch_parse.cpp - a scratch copy of
  native_q8_0_one_copy()'s HIP lambda, kHipBuild, the guard call, both log branches and the asked-for-but-none
  note, with stubs for the kernel functions): compiled `g++ -std=c++20 -Wall -Wextra` in BOTH worlds
  (`-D__HIPCC__ -DSAGUARO_USE_HIP` and plain), rc 0, zero warnings; the HIP run prints the new log line, the CUDA
  run the old one. This is a parse/type check of the added code, NOT a HIP compile.
- `hipcc -fsyntax-only`: NOT available - this box has no ROCm (mangonel is the 4x T4 CUDA host; no hipcc, no
  nvcc). The repo's engines/qfn HIP compile check is `tools/qfn/build_hip.sh` - "the engine-internal HIP compile
  check the qfn-hip-compile CI job runs" (docs/DIVERGENCE.md:736-738) - which needs ROCm, so the HIP compile of
  native_mmvq.cu and native_dense.cpp's HIP branch is card-list item 1 below. The top-level
  tools/check_hip_compat.py / tools/hip_syntax_check.py do not cover engines/qfn (the former scans the top tree's
  src/include/tests with MAYA_USE_HIP; the latter needs ROCm's clang).

## 8. The 5-minute mortar card test (the manager's, on the RX 9070 XT)

Prereq: Qwen4 UD-Q4_K_XL as mortar serves it; the engine rebuilt from this branch for HIP.

1. HIP compile (~2-3 min, the first compile of the changed files off this box):
   `tools/qfn/build_hip.sh scratch/qfn-hip-gfx12` (or the qfn-hip-compile CI job). Must print
   `QFN HIP BUILD OK`. This is the only check of native_mmvq.cu's HIP branch and native_dense.cpp's HIP log
   branch that exists off a ROCm box.
2. Arm A (1.3.7 default, two-copy): start as usual (SAGUARO_Q8_PACKED=1 from the arch defaults, no
   SAGUARO_Q8_ONE_COPY). Note the two lines: `native dense: SAGUARO_Q8_PACKED=1 packed 50 Q8_0 matrices for decode
   (+510.0 MiB)` and `saguaro generate: expert cache auto: ... -> 3658 slots` (the slot count is the day's).
   Run one short greedy (temp 0) prompt; keep the answer.
3. Arm B (one copy): restart with `SAGUARO_Q8_ONE_COPY=1` (leave SAGUARO_DENSE_MMQ unset). Expect:
   `saguaro: Q8 one-copy: 50 of 50 dense Q8_0 matrices kept as packed planes only (decode and prompt read them),
   510.0 MiB of VRAM freed for the expert cache` (M is whatever the load counts; on mortar the plan says 50) and
   the expert-cache line back at ~3922 slots (§6). Run the SAME greedy prompt.
4. Pass: no throw anywhere (a `native MMVQ: a one-copy Q8_0 matrix ... has no kernel` or `native_q8_0_f32: ... has
   no GGUF blocks` throw would mean a reader gap - §2 says there is none on this configuration); coherent answer;
   the cache line gained the slots. Arm B vs Arm A may differ in WORDING where an expert flips VRAM<->CPU (§6) -
   expected, not a fail; the dense math itself is bitwise per §5. If a clean bitwise A/B is wanted on the card,
   the synthetic tool is q8_one_copy_parity - but it is CUDA-only (engines/qfn/CMakeLists.txt:1364) and its shape
   list is Pascal-wide; see open question 4.
5. Negative check (~1 min, the guard): restart with `SAGUARO_Q8_ONE_COPY=1 SAGUARO_DENSE_MMQ=1`. The log must show
   `saguaro: Q8 one-copy: asked for but no matrix took it (SAGUARO_DENSE_MMQ=1: ...)` and the cache stay at Arm A's
   count - the guard holds and nothing misreads.

## 9. GPU tests left to the manager (none run here)

1. The HIP compile of this branch (item 1 above) - the first compile of the changed native_mmvq.cu /
   native_dense.cpp HIP branches.
2. The mortar A/B + negative check (§8).
3. (Optional, if a synthetic bitwise check on gfx12 is wanted) q8_one_copy_parity adapted for HIP - see open
   question 4; not attempted here (untestable off-card, and outside the plan's named tests).
4. (Unchanged from 1.3.7) the 9070 XT stack A/B the gfx12 defaults owe (solo + 2 chats, greedy tokens equal -
   arch_defaults.cpp:38-40): one copy does not touch it, but a run with SAGUARO_Q8_ONE_COPY=1 would re-measure it
   with the expert cache at ~3922 slots.

## 10. Open questions

1. The default flip: after §8 passes, does the manager want SAGUARO_Q8_ONE_COPY=1 in mortar's config, or a row in
   arch_defaults.cpp's gfx12 table (that row's addition would need arch_defaults_test's gfx12 count updated -
   engines/qfn/src/core/arch_defaults_test.cpp)? Left to the manager; the code is ready either way.
2. The pk1b reader was never found (it changed Flash-Next's output on a P40; the model gate still shields the
   CUDA default). On HIP, SAGUARO_Q8_ONE_COPY=1 is hunt-mode for ANY model (q8_one_copy_model_ok's env=1 branch,
   as on CUDA) - Flash-Next on HIP with =1 carries the same unquantified risk; the default (off) is safe for every
   model. If Flash-Next ever runs on gfx12 with =1, its answers need the pk1b check first.
3. The 50: the plan/CHANGELOG say 50 on mortar; the load log prints the real M. If M != 50 on the card, nothing
   in the reasoning changes (the choice is per-matrix) - only the log's numbers.
4. q8_one_copy_parity is CUDA-only (CMakeLists.txt:1364 `if(SAGUARO_ENABLE_CUDA)`) and its 14-shape list is
   Pascal-wide: on HIP 9 of the shapes fall outside native_q8_0_packed_eligible (n_out < 2048 or n_in < 1024 or
   n_in > 4096) and would throw at registration. Adapting it (build under HIP too; set SAGUARO_Q8_ONE_COPY=1 +
   SAGUARO_Q8_PACKED=1; skip shapes the eligible check declines - the 5 that remain are {2560,10240}, {2560,6144},
   {2560,12288}, {2048,8192}, {4096,2048}, which are the Qwen4-relevant ones) was NOT done here: it is a GPU test
   change this box cannot compile or run, and the plan names no such test. Recorded so the manager or a follow-up
   can do it with a card in hand.
5. The guard's granularity: with SAGUARO_DENSE_MMQ=1 ALL matrices stay two-copy, though MMQ would decline the ones
   whose K is not a 256-multiple or over 8192 (gemm.cu:1631) or whose shape has no tile (mmq::fits). A per-shape
   guard would need mmq::fits at load (a device query + the ggml sources' library in native_dense.cpp) - judged
   not worth the coupling for a switch that is off by default and unset everywhere in the tree.

## 11. Hygiene

No GPU: no engine run, no CUDA/HIP binary, no nvidia-smi (mangonel's 4x T4 untouched). serve/qfn_engine.py
untouched (no server change; the generated-file rule is moot - and per docs/DIVERGENCE.md:715-716 the generator
pair no longer exists in this tree). Relative paths only; scratch files under scratch/ (gitignored):
scratch/q8oc/{q8_one_copy_rule_test,hip_branch_parse.cpp,hip_parse_hip,hip_parse_cuda}. No new switch, so
tools/test_repeatable_switches.py needed no row. Commits touch exactly their named files (ef91731d47: the rule
header + its test; 45e2c7a629: native_mmvq.cu + native_dense.cpp + native_mmvq.hpp; fac327253e: docs/SETTINGS.md;
this report, force-added past the shared info/exclude that names REPORT-gfx12-q8-onecopy.md, the house way);
PLAN-gfx12-q8-onecopy.md left untracked as the plan says; no attribution trailers; no git add -A; no cd, no
git stash. The CUDA path is behaviour-identical (the guard is inert, native_q8_0_one_copy()'s CUDA branch
untouched; the only CUDA-visible change is the one-copy log line gaining "N of M"). The run was interrupted once
(host move) after 45e2c7a629 and resumed here: nothing was redone, §7's checks were re-run against the committed
state.