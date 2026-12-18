# REPORT-p7-prep-glm-kernels - the GLM kernels merge design (A9 2.1), design only

PLAN-p7-prep-glm-kernels.md on base int-p5b (0befbe9e0d), branch saguaro/q1-p7-prep-glm-kernels.
Design only, no code changes: the deliverable is DESIGN-p7-glm-kernels.md (committed 128fcf88f5,
named-path add). This report is force-added past the `REPORT-*.md` exclude pattern in the repo's
info/exclude (the exclude lives in the main repo's gitdir - outside this linked worktree, so its line
numbers are not citable from here; the mechanism is corroborated by this file's force-add and the
precedents below) because the task brief requires it committed - the plan line says "untracked",
the brief says commit; the brief wins and the reconciliation is noted here (house precedent:
b70a4af776 REPORT-int-p5b.md, and the force-added REPORTs 3bcd9c2af7 / b07ca3e4cc / 012ed94f2c).

## What I read

- The plan (PLAN-p7-prep-glm-kernels.md) and its anchors: ref/ARCH-saguaro.md §0/§3/§4.1/§17/§17.1
  and the BLD-4/CFG-5 block (:398-423, :997-1009), ref/PLAN-migration.md P7 (:276, exit :284-289,
  R5 :359), ref/SPEC-saguaro.md PERF rules, docs/design/arch14/arch14-kernel-libs.md.
- The P6 kernel registry on branch saguaro/q1-p6-kernel-registry (not an ancestor of HEAD):
  tools/gen_kernel_registry.py (601 lines, copied to scratch/gen_kernel_registry_p6.py for study),
  tools/test_kernel_registry.py, the emitted kernel_registry_generated.hpp +
  kernel_targets_generated.cmake, and its 5 QFN ops. int-p5b's QFN selection code that the registry
  would pin: engines/qfn/src/kernels/arch_kernel_map_test.cpp + mmvq_il_table.hpp + nv_defaults.cpp,
  gfx_arch.hpp, arch_defaults.cpp (engines/qfn/CMakeLists.txt:2225-2228).
- The whole GLM engine kernel surface: every src/kernels/cuda/*.cu in the maya_kernels list
  (CMakeLists.txt:705-741), the 7 glm_* + 5 glmd_* files and headers, src/prefill/* (gemm, kernels,
  moe_mmq, moe_fused_rdna4, ggml_cuda_host), src/core/glm_prefill.cu:176-240 (MlaAttnPath family),
  glm_fast.cu's arch spellings and the glmf_launch_hook graph seam (:12, :7450-7466),
  glm_fast_path.cu:8636-8655 (kda_graph_wanted), glm_fast_state.hpp:1109, glm_layer_graphs.hpp.
- Consumer verification: header-include grep across src/ tests/ tools/ serve/ saguaro.py for every
  maya_kernels file, function-name grep for the headerless .cu-only files, and the transitive
  consumer closure (this is the basis of the design's fate table and dead-closure list).
- The graph/KDA evidence: docs/DIVERGENCE.md item 15, docs/GLM-KDA-GRAPHS.md, docs/SETTINGS.md:85-86,
  tests/glm_pack_graph_test.cpp, tests/glm_layer_graph_test.cu, docs/SPEEDS.md,
  bench/results/2026-11-02-4gpu-4x128k/README.md.
- The G3 tooling: tools/gate/g3.py (round order, --g3-rounds 2, --g3-tolerance 0.05, COVERAGE map),
  tools/maya_bench.py --compare, tools/needle_bench.py.
- House format: DESIGN-qwen4-dflash2.md (structure precedent), tuning/glm.toml + tuning/qfn.toml
  (the identical pinned class tree; glm has zero [[row]] entries).

## What I did

Wrote and committed DESIGN-p7-glm-kernels.md (359 lines) with the plan's three deliverables:

1. **Per-file fate table** (§3): 7 glm_* files + 6 headers stay in models/glm (glm5-next arithmetic;
   glm_fast.cu stays whole per R5's decode-speed risk, its one cross-engine touchpoint MoeWin noted);
   2 prompt sources are registry variants (moe_mmq.cu -> glm_prompt_experts/mmq, moe_fused_rdna4.cu
   -> rdna4_fused); 2 ops registered (glm_prompt_attn f16q/wmma2/mfma/f32/tc, glm_prompt_experts
   mmq/rdna4_fused/fp16_tc/dp4a) replacing today's env-switch + arch-guard selection; 14 non-glm
   files merge as shared kernels (exl3, sampler, iq_kernels, native_mmvq, dequant_bf16, elementwise,
   quantize_act, s2_expert_grouped, router_top10, router_sigmoid, cvec, kv_stream/kv_q4/kv_q8);
   **16 files / 4090 lines are a dead closure with no production caller** (exl3_legacy,
   verify_kernels, shared_expert, s_gemv, native_flash_attn, native_bf16, s2_gemv_fast, bf16_gemv,
   native_router, native_rope, s2_gemv_q8, s2_gemv_quads, rope, native_moe, s2_gemv, dequant_s2) -
   the qwen4exp-era per-model copies the P7 exit wants off the build, surviving only on parity
   harnesses and four inert CLI flags; the 5 glmd_* files are Ling's (out of scope, named glm* but
   sole consumer saguaro-ling).
2. **Preregistered G3** (§4): g3.py over maya_bench --compare, 0.95 bar (the 0.05 tolerance), on
   mangonel (4x T4 sm_75, locked 1590) and mortar (RX 9070 XT gfx1201 RDNA4, PERF-6 unlocked caveat -
   clocks recorded per run); baselines captured first on clean stamped builds (PERF-8) under the live
   config; per-family bench/shape table (glm_attn_bench + glm_prefill_attention + glm_prefill_probe;
   prefill_fused_bench + prefill_mmq_parity + glm_mmq_glu_test; engine arms + glm_mv_bench/glm_mv_nt
   for the merge set); per-file R5 fallback (a regressing file stays in models/glm); the not-yet
   COVERAGE arms reported as gaps, never silently passed.
3. **Two L units in order** (§5): unit 1 = dead-closure deletion + registry data (generator family
   parameter + GLM variant table + regenerated header/cmake + registry tests; inert, feature-OFF
   byte-identical); unit 2 = BLD-4 consolidation of the 14 merge files + models/glm destination
   marking + the G3 runbook + graph-seam parity. **KDA_GRAPH answer**: the graph path and the live
   `SAGUARO_GLM_KDA_GRAPH=0` pin stay untouched (the registry doesn't touch env switches; R7);
   merged kernels must stay capture-compatible (the graph parity tests are the correctness gate);
   G3 runs under the pin so the bar matches today's live numbers; the graph-on arm is optional and
   reported, never part of the pass bar (RDNA4 defaults to direct launches anyway).

## Files changed

- DESIGN-p7-glm-kernels.md - committed (128fcf88f5), named-path add.
- REPORT-p7-prep-glm-kernels.md - this file, force-added (see the reconciliation note above).
- scratch/gen_kernel_registry_p6.py - study copy of the P6 generator (scratch only, not committed).
- No code, CMake, docs or test files touched.

## Tests run and results

None - the task is design only and the plan names no test modules. No build, no ctest, no engine, no
GPU, no nvidia-smi. The verification done here is read-only source analysis (the consumer/usage greps
above), all inside the worktree.

## GPU work owed to the manager (for the implementation units, not this task)

- Clean stamped baseline capture (PERF-8) on mangonel (4x T4, locked) and mortar (RX 9070 XT, clocks
  recorded; attempt the amdgpu power lock) under the live GLM config - the RDNA4 GLM baseline does not
  exist today (SPEEDS.md has no cell) and is the hard prerequisite for the RDNA4 arm of the bar.
- CUDA + HIP builds of the reduced maya_kernels (after unit 1's dead-closure deletion).
- The graph-seam parity on card: tests/glm_pack_graph_test.cpp (192 logit rows bit-identical on/off)
  and tests/glm_layer_graph_test.cu, under the live KDA_GRAPH pin.
- The preregistered G3 arms (DESIGN §4.3) per merged family, both hosts, with the per-file fallback
  rule applied.

## Open questions

1. **A9 absent** - plans/arch-next/ is outside the worktree and the document is nowhere in git
   history; "A9 2.1 kernels merge" survives only as a cross-reference (ARCH:1098, PLAN-migration:276).
   The fates are reconstructed from ARCH §17/§19, PLAN-migration P7 + R5 + exit criteria, BLD-4/CFG-5
   and the P6 registry. If A9's text names specific files or a different target structure, individual
   verdicts are amended, not the framework.
2. **P6 registry not an ancestor** - saguaro/q1-p6-kernel-registry is not merged into int-p5b; the GLM
   merge branch needs the generator to land first (rebase or re-land). The design assumes the P6
   branch is ready to merge as-is.
3. **RDNA4 GLM baseline unmeasured** - no RX 9070 XT GLM cell exists; the mortar baseline is wholly
   new and is the card batch's first step.
4. **Live GLM config outside the worktree** - configs/ holds only Hy4-Flash and Inkling-2-Mini JSONs;
   ref/live-stack-notes.md is outside. The SAGUARO_GLM_KDA_GRAPH=0 pin is known via
   docs/DIVERGENCE.md item 15; the manager should confirm the pin before the G3 run.
5. **The 27 diverged files** - src/kernels/cuda/ vs engines/qfn/src/kernels/cuda/ carry 27 same-named
   diverged files (iq_kernels 7173 vs 1361, native_mmvq 3575 vs 1493, sampler 1394 vs 746, ...).
   Cross-engine reconciliation is out of scope (QFN is the reference and has evolved further); the GLM
   merge keeps the maya-side copies as the shared source for the Maya engines.
6. **Inert CLI flags** - --native-bf16, --native-bf16-extra, --native-moe-combine,
   --native-flash-attn-short are parsed but never consumed (generate.cpp:114-119, 6037-6042); the
   design deletes them with the dead closure (behaviorally neutral, recorded); if the manager prefers
   them kept as no-ops, the files stay and the deletion shrinks.
7. **glmd_* scope** - named glm* but Ling-3.2-air's (bailingmoe3) lineage, sole consumer
   saguaro-ling; left untouched (Ling's own merge/registry is separate engine work).

## Rules checked

No SPEC/plan file touched (the diff adds DESIGN + REPORT only); no serve/qfn_engine.py edit (not
applicable - design only); no GPU, no engine, no nvidia-smi; no path outside the worktree except the
study copy under scratch/ (relative) and the read-only git show of the P6 branch; no sub-agents; no
questions asked; no cd .., no git stash, no pkill/pgrep -f, no git add -A (named-path adds only); no
Co-Authored-By / Claude-Session / Assisted-by trailers.