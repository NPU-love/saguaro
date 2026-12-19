# REPORT-p7-glm-kernels-merge-1 - the GLM kernels merge (A9 2.1), part 1 of 2, off-card

PLAN-p7-glm-kernels-merge-1.md on base int-14d (dc22ce06f7), branch saguaro/q1-p7-glm-kernels-merge-1.
Read ref/REPORT-p7-prep-glm-kernels.md and the design it delivered (DESIGN-p7-glm-kernels.md, commit
128fcf88f5 on saguaro/q1-p7-prep-glm-kernels - not an ancestor of this tree; copied to
scratch/DESIGN-p7-glm-kernels.md for study) and ref/PLAN-migration.md P7 (:331, preregistered G3;
a slower file stays in models/glm; R5 :414, per-file fallback). This is the first half of the prep's
list: the GLM kernel files that duplicate the shared kernel set leave the GLM-side build behind ONE
compile-time list (cmake/glm_kernel_merge.cmake) the G3 can flip per file; the copies the prep says
may be faster stay. No card ran: no GPU test, no engine, no nvidia-smi.

## What switched (step 1, commit 5520f9a521)

`cmake/glm_kernel_merge.cmake` - the one compile-time list, 15 kernel sources + their 8 parity
harnesses - and the CMakeLists.txt wiring: the `maya_kernels` source list is now a variable filtered
through `MAYA_GLM_MERGE_EXCLUDED_KERNELS` (a `list(FILTER ... EXCLUDE REGEX)` per entry), and the
eight parity harnesses that exist only for the excluded kernels are gated off with them (a harness
for an unbuilt kernel cannot link). No new env knob; a G3 per-file fallback (R5) is deleting one
entry from that one file, not an edit in CMakeLists.txt. The files stay on disk - physical deletion
is the follow-up after the card batch confirms the merge (the list is the seam).

The 15 (all re-verified caller-by-caller on this tree before the switch: header-include grep across
src/ tests/ tools/ serve/ for every header, function-name grep for the headerless ones, plus the
transitive-closure check - the prep's §3.4 table, re-run here):

| File | Verified no-caller evidence |
|---|---|
| bf16_gemv.cu | only callers were native_bf16.cu + shared_expert.cu (both excluded); bf16_gemv_parity |
| dequant_s2.cu | no caller; s2_expert_grouped.cu (live) does NOT call it (comment-only mentions); dequant_s2_parity |
| native_bf16.cu | inert `--native-bf16` / `--native-bf16-extra` flags only (generate.cpp:114-115, 6037-6038 - parsed, never consumed; the option fields are read nowhere) |
| native_flash_attn.cu | inert `--native-flash-attn-short` flag only |
| native_moe.cu | inert `--native-moe-combine` flag only |
| native_rope.cu | inert `--native-rope` flag only |
| native_router.cu | inert `--native-router` flag only |
| rope.cu | only rope_parity.cpp (GLM's RoPE is inline in the family files) |
| s2_gemv.cu | only s2_gemv_parity + the other excluded s2_gemv_* files |
| s2_gemv_fast.cu | only s_gemv_parity |
| s2_gemv_q8.cu | only its consumer shared_expert.cu (excluded) + s2_gemv_q8_parity |
| s2_gemv_quads.cu | only s2_gemv_q8.cu + s_gemv_parity (both excluded) |
| s_gemv.cu | only consumers (s2_gemv_fast/quads, shared_expert) are excluded; s_gemv_parity, s_gemv_q8k_parity |
| shared_expert.cu | no production caller - the `moe_combine` hits in ds4/ik2/ling/prefill/hy4 are each engine's OWN local function with a different signature (verified: prefill/kernels.cu:726 defines its own; expert_source.cpp's are comments); shared_expert_parity |
| verify_kernels.cu | GDN verify windows - GLM-5.3-Flash uses KDA, not GDN; its header is included only by the file itself; the qfn_fit.py:149 reference is to engines/qfn's own verify_kernels.cu |

The four inert CLI flags stay as-is: they are behaviorally neutral no-ops today, and deleting shipped
CLI surface is only warranted together with the physical file deletion (a later step, after G3).

## What stayed, and why

- **exl3_legacy.cu - the design's one wrong verdict, corrected here.** DESIGN §3.4 lists it as dead
  ("nothing"); it is NOT: `exl3.cu`'s `use_legacy()` (:2985-3010) dispatches to
  `maya::kernels::exl3::legacy` (`mv` / `moe_gate_up` / `moe_down` / `win_experts`, declared
  exl3.cu:44-52) on every NVIDIA GPU below sm_80 - i.e. on T4 (sm_75), a G3 gate host - where
  v1.1.8's kernels are the FASTER decode path (`SAGUARO_GLM_EXL3_DECODE=legacy|new` A/Bs on any
  GPU). It is exactly the plan's "keep the GLM copy where it may be faster" case; it stays in the
  build and in the G3's per-file fallback set. (It is CUDA-only by construction - HIP builds stub
  the macros.)
- **The 7 glm_* family files + headers** (glm_fast, glm_batch, glm_dsa, glm_hc, glm_kda, glm_ffn,
  glm_kv_stream + the .cuh internals): family-owned glm5-next arithmetic (DESIGN §3.1); glm_fast
  stays whole per R5's decode-speed risk. They move to models/glm at port time, not here.
- **The 2 prompt registry-variant sources** (src/prefill/moe_mmq.cu, moe_fused_rdna4.cu): per-card
  performance variants registered as `glm_prompt_experts` data in the follow-up (DESIGN §3.2); they
  stay until the card G3 decides.
- **The 5 glmd_* files**: Ling's lineage, out of scope (DESIGN §3.5).
- **The 14 shared merge files** (exl3, sampler, iq_kernels, native_mmvq, dequant_bf16, elementwise,
  quantize_act, s2_expert_grouped, router_top10, router_sigmoid, cvec, kv cluster): already single
  shared sources in `maya_kernels` that GLM calls - nothing to switch; the BLD-4 check + API freeze
  is unit 2 (DESIGN §3.3/§5).
- **The KDA_GRAPH seam**: untouched (no source in the graph path changed); the live
  `SAGUARO_GLM_KDA_GRAPH=0` pin stays config-owned (DESIGN §5).

## Files changed

- `cmake/glm_kernel_merge.cmake` - new: the one compile-time list (15 kernels + 8 parity harnesses),
  with the per-file reasoning and the exl3_legacy correction recorded in it.
- `CMakeLists.txt` - the `maya_kernels` source list becomes a filtered variable; the eight parity
  harness registrations (dequant_s2, s2_gemv, s2_gemv_q8, s_gemv, s_gemv_q8k, bf16_gemv, rope,
  shared_expert) gated on the list. Commit 5520f9a521 (named-path add).
- `REPORT-p7-glm-kernels-merge-1.md` - this file, force-added past the repo's `REPORT-*.md`
  info/exclude line (the mechanism the prep report documents; the brief's "commit it" wins).
- `scratch/DESIGN-p7-glm-kernels.md` + build trees + logs - scratch only, not committed.

## Tests run and results (all CPU-only, CUDA_VISIBLE_DEVICES empty, TMPDIR=scratch)

1. **CPU host build** (Release, MAYA_BUILD_TESTS=ON): configure rc 0, ninja rc 0 (277 steps).
2. **ctest 112/112** (78.5 s) - after building the 11 EXCLUDE_FROM_ALL targets by name (the house
   pattern from int-14d; the 11 "Not Run" before that step are the pre-existing exclude behavior,
   unrelated to this change - none of the 11 touches maya_kernels).
3. **CUDA sm_75 build of saguaro-glm**: `-DMAYA_ENABLE_CUDA=ON -DCMAKE_CUDA_COMPILER=
   /usr/local/cuda-13.1/bin/nvcc -DCMAKE_CUDA_ARCHITECTURES=75` (nvcc V13.1.115), target `maya`
   (OUTPUT_NAME saguaro-glm): rc 0 (115 steps, log scratch/build-cuda-sm75.log). Verified: the
   binary carries `-arch sm_75`; the reduced library compiled exactly its 22 retained kernel TUs
   (maya_kernels.dir holds 22 .cu.o - 37 minus the 15 excluded; exl3_legacy, glm_fast and
   s2_expert_grouped among them; the build graph holds zero references to any excluded .cu); `nm`
   shows no shared_expert/s_gemv symbols and the glm/exl3 kernels present.
4. **GPU test configure + link check** (no execution): MAYA_BUILD_TESTS=ON over CUDA configures rc 0
   with 194 tests - the 8 gated harnesses are absent, the rest unchanged; 16 GPU test targets that
   link maya_kernels (exl3_test, glm_rows_kernels_test, glm_layer_graph_test, glm_hc/kda/ffn/dsa/
   kv_stream/lat8 parity, dp4a_sm60_test, sampler/elementwise/quantize_act/router_top10/
   router_sigmoid/kv_q4/iq parity) compile AND link rc 0 against the reduced library - the link
   closure of every live consumer is proven without a card.
5. **HIP syntax check**: the tree has no syntax-check seat (no hipcc, no ROCm on this host, nothing
   in cmake/hip_backend.cmake or tools/hip that checks without a toolchain) - per the plan's "if the
   tree has one", none ran; the HIP build is owed to the manager (below).

## The preregistered G3 the card batch must run

Mechanics (DESIGN §4): `tools/gate/g3.py` over `tools/maya_bench.py --compare`, round-robin, 2
loads/arm (`--g3-rounds 2`), judge tolerance 0.05; `tools/needle_bench.py` for the read arms.
Hosts: **mangonel** (4x T4, sm_75, locked 1590 MHz) and **mortar** (RX 9070 XT, gfx1201 RDNA4,
measured UNLOCKED - clocks recorded per run, attempt the amdgpu power lock; PERF-6 caveat).

1. **Baselines first, clean stamped builds (PERF-8), live GLM config including the
   `SAGUARO_GLM_KDA_GRAPH=0` pin** - the bar is "no slower than today". The mangonel T4 rows in
   SPEEDS.md are old and must be re-captured; **the mortar/RX 9070 XT GLM baseline does not exist at
   all** (SPEEDS.md's RDNA4 GLM column is empty) - capturing it is the card batch's first step and a
   hard prerequisite for the RDNA4 arm.
2. **Arms (the measured COVERAGE set; the not-yet arms - 32K read, TTFT under load,
   decode-during-65K-read, lone chat, resume, edits - are reported as gaps per run, never silently
   passed):** decode 1 / 2 / 4 conversations and 8K read; engine arms for the merge set plus
   `tests/glm_mv_bench.cu` + `tests/glm_mv_nt_test.cu --bench` (Q6_K 4096x12288 GEMV, 1-8
   activations, `SAGUARO_GLM_MV_GENERIC=1` variant) and `tests/hip/glm_mv_bench.cu` for
   micro-attribution.
3. **Prompt lengths** (the prompt families, when their registry arms land - unit 2+): Maya-S prompt
   geometry, batched reads 8K + 32K (the 32K arm is not-yet in COVERAGE - reported as a gap), pack
   head geometry; experts at E=4096 / FF=2048, prompt batch 1-4 conversations (the rdna4_fused arm
   is HIP-only). Benches: `tests/hip/glm_attn_bench.cu`, `tests/hip/glm_prefill_attention.cpp`,
   `tests/glm_prefill_probe.cpp`, `tests/hip/prefill_fused_bench.cpp`, `prefill_mmq_parity.cpp`,
   `tests/glm_mmq_glu_test.cu`.
4. **Pass bar**: every measured arm >= baseline x 0.95 on BOTH hosts (clean stamped builds, live
   config, clocks recorded). This merge removed only dead TUs, so the expected result is identical
   numbers; any arm slower beyond the 0.05 band on either host triggers the per-file fallback.
5. **Per-file fallback (R5)**: a regressing file comes back by deleting its entry from
   `cmake/glm_kernel_merge.cmake` (or, for a kept file, it stays in models/glm) - one line, no env
   knob; the fallback is recorded in the batch's REPORT with the arm and numbers.
6. **Correctness gate (not speed)**: the graph-seam parity under the live pin -
   `tests/glm_pack_graph_test.cpp` (192 logit rows bit-identical on/off) and
   `tests/glm_layer_graph_test.cu` - plus the retained kernels' parity harnesses (glm_hc/kda/ffn/
   dsa/kv_stream/layer parity, sampler, iq, iq1_s, elementwise, quantize_act, kv_q4, router_top10,
   router_sigmoid, dequant_bf16, native_expert, pf_wmma, exl3_test incl. the exl3_exllamav3 bits).

## GPU work owed to the manager (none run here)

- The HIP build + HIP syntax check of the reduced maya_kernels (gfx1201 first - mortar; the
  exl3_legacy correction is CUDA-only, HIP already stubs it).
- Clean stamped baseline capture on mangonel + mortar (PERF-8, live config, KDA_GRAPH=0 pin; the
  RDNA4 GLM baseline is wholly new).
- The preregistered G3 arms above, both hosts, with the per-file fallback rule applied.
- The graph-seam parity + the retained parity harnesses on card (the GPU test seats this run proved
  only compile + link).
- The unit-1 remainder (registry data: the gen_kernel_registry.py family parameter + the GLM variant
  table for glm_prompt_attn / glm_prompt_experts, regenerated header/cmake, registry tests - the P6
  generator IS on this tree since int-14d) and unit 2 (BLD-4 consolidation, models/glm destination
  marking, the G3 runbook).

## Open questions

1. **exl3_legacy.cu's fate** - the design says dead, the tree says live-on-sm_75-faster; this run
   kept it (the plan's own keep-rule). If A9 2.1's text (absent - design §6.1) or the manager wants
   it gone from the T4 path, that is a behavior change (T4 decode would switch to the new kernels),
   not a merge cleanup - it needs its own G3 arm.
2. **The four inert CLI flags** stay parsed-as-no-op until the physical deletion; if the manager
   prefers them gone now, they can be deleted independently (behaviorally neutral, design §6.7).
3. **Physical deletion of the 15 files** is deferred past G3 by design of this run (the list is the
   fallback seam); after the batch confirms, the follow-up deletes files + headers + the gated
   harness registrations + the flags in one pass.
4. **The oracle parity loop** (CMakeLists.txt:999's `native_*_parity` ITEMS) references
   bench/micro/*_parity.cpp files that do not exist in this tree - pre-existing dead config, left
   untouched (it cannot build with or without this change).
5. **RDNA4 GLM baseline unmeasured** (design §6.3) - unchanged; the card batch's first step.
6. **A9 absent** (design §6.1) - the framework stands without it; individual verdicts (exl3_legacy
   above) are what A9's text could amend.

## Rules checked

No SPEC/plan file touched; no serve/qfn_engine.py edit (not applicable); no GPU, no engine, no
nvidia-smi, no CUDA/HIP test binary run; no path outside the worktree except the plan-named nvcc
(/usr/local/cuda-13.1/bin/nvcc) and the documented venv python; all scratch under scratch/; relative
paths only; no sub-agents; no questions asked; no cd / cd .., no git stash, no pkill -f / pgrep -f;
no git add -A (named-path adds); the plan's verification commands run one at a time; no test
weakened (the 8 gated harnesses test only excluded kernels); no Co-Authored-By / Claude-Session /
Assisted-by lines; no push.