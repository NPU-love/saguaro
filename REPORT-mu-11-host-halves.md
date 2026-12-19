# REPORT-mu-11-host-halves.md - MU-11 (PLAN-migration P4 item 7): the host halves of the QFN .cu kernels into backend-neutral .cpp

Branch `saguaro/q1-mu-11-host-halves`, base int-14d (dc22ce06f7). Plan: PLAN-mu-11-host-halves.md; design: ref/DESIGN-metal-unify.md MU-11
("host halves of iq_kernels/native_mmvq/gr/rope/... .cu into backend-neutral .cpp ... Deletes iq_host.cpp, mmvq_host.cpp, setup_host.cpp"),
ref/PLAN-migration.md P4 item 7, ref/DECISIONS-ken-metal-unify.md (no MU-11-specific decision; Q1's one-engine rule is the context).
No card ran, no engine ran, no GPU binary ran. Relative paths only; scratch/ for every log; named-path commits, one per move, no attribution lines, no push.

## 1. What this run did, and what it deliberately did not

**Did: the verbatim moves (the plan's "verbatim moves first, one commit per file").** Eleven .cu kernel files' host-only code -
everything that is not a `__global__`/`__device__` body or a `<<<>>>` launch and is backend-neutral by construction - moved verbatim into
eleven new files `engines/qfn/src/kernels/<name>_host.cpp`, seated in `strata_kernels` beside their .cu. The .cu files keep the kernels and
the launch wrappers; callers reach the moved code through the existing public headers exactly as before. Behaviour identical by construction:
the same definitions, now in translation units the CUDA, HIP and later Metal builds share; the only code added beyond the moves is one getter
(gr_fp32_activations_enabled, section 3) and the include scaffolding a standalone .cpp needs.

**Did not: the cleanup (the plan's "cleanup separate" - MU-11's "Deletes iq_host.cpp, mmvq_host.cpp, setup_host.cpp").** The three Metal host
copies in engines/qfn/metal/src/engine/ are untouched, for reasons that are findings, not hesitance (section 5): the copies have DRIFTED from
the .cu files they were copied from (iq_host.cpp's is_iq/gu_qk/d_qk/iq_row_bytes/native_expert_supported are not the .cu's versions), several
host halves are not movable verbatim at all (iq_kernels.cu and s2_expert_grouped.cu are SAGUARO_KGEO_TU - compiled once per model shape - and
their host halves ride the per-shape namespaces and dispatch macros), and several copy definitions are Metal ADAPTATIONS (stubs of CUDA-only
functions), not duplicates - deleting them would change Metal behaviour. A cleanup that deletes the copies must be decided per symbol (the
mapping is section 5) and gated on a Mac build, which this host cannot run. The moves are the structural half of MU-11; the deletion is the
remaining half, mapped and unblocked-but-unrun.

## 2. What moved, per file (lines from `git diff --numstat saguaro/q1-int-14d..HEAD`)

| source .cu | new .cpp (lines) | moved, verbatim | .cu delta |
|---|---|---|---|
| kernels/cuda/rope.cu | kernels/rope_host.cpp (79) | g_rope_scaling + rope_scaling_set/rope_scaling; g_rope_content/g_rope_content_on + rope_content_set/rope_content; rope_rows; both build_rope_table overloads; build_rope_table_range | -66/+3 (a pointer comment) |
| kernels/cuda/native_rope.cu | kernels/native_rope_host.cpp (34) | `enabled` + native_rope_set_enabled/enabled; g_rope_table_forced + rope_table_enabled/rope_table_force | -15 |
| kernels/cuda/gr.cu | kernels/gr_host.cpp (62) | fp32_activations/native_mmvf + gr_set_fp32_activations/gr_set_native_mmvf/gr_native_mmvf_enabled; gr_workspace_init; NEW gr_fp32_activations_enabled | -51/+5 (rewire, section 3) |
| kernels/cuda/shared_expert.cu | kernels/shared_expert_host.cpp (25) | native_bf16 + shared_expert_set_native_bf16/shared_expert_native_bf16_enabled; shared_expert_scratch_bytes | -16/+4 (rewire) |
| kernels/cuda/ple.cu | kernels/ple_host.cpp (30) | native_bf16/native_postops + the four setters/getters; ple_block_scratch_bytes | -19/+3 (rewire) |
| kernels/cuda/native_moe.cu | kernels/native_moe_host.cpp (17) | `enabled` + native_moe_combine_set_enabled/enabled | -3 |
| kernels/cuda/native_gdn.cu | kernels/native_gdn_host.cpp (17) | `enabled` + native_gdn_set_enabled/enabled | -4 |
| kernels/cuda/native_router.cu | kernels/native_router_host.cpp (17) | `enabled` + native_router_set_enabled/enabled | -3 |
| kernels/cuda/native_qsa.cu | kernels/native_qsa_host.cpp (17) | `enabled` + native_qsa_set_enabled/enabled | -4 |
| kernels/cuda/native_qsa_indexer.cu | kernels/native_qsa_indexer_host.cpp (18) | `enabled` + native_qsa_indexer_set_enabled/enabled | -3 |
| kernels/cuda/native_mmvq.cu | kernels/native_mmvq_host.cpp (18) | native_mmvq_supported | -7 |

Totals: 191 lines out of the eleven .cu files, 334 lines into the eleven new .cpp (moved code + the move-header comments + includes), 15 lines
back into the .cu files (12 rewire lines + rope.cu's 3-line pointer comment), +11 CMakeLists entries (each new .cpp seated beside its .cu in
strata_kernels' source list), +2 lines in gr.hpp.
The new .cpp files are plain host C++20: no CUDA/HIP headers, no `__HIPCC__`/`__CUDA_ARCH__` branches, no CUDA runtime calls - they compiled as
CXX objects in the CUDA build (proof of backend-neutrality) and reach their symbols through the public headers: rope.hpp/rope_scaling.hpp,
mrope.hpp, native_rope.hpp, gr.hpp, shared_expert.hpp, ple.hpp + ngram.hpp, native_moe.hpp, native_gdn.hpp, native_router.hpp, native_qsa.hpp,
native_qsa_indexer.hpp, native_mmvq.hpp.

Not moved, and why (the design's "..." scope, checked file by file):
- **iq_kernels.cu** (iq_host.cpp's source): SAGUARO_KGEO_TU - the whole file is compiled once per model shape into namespaces geo_flash /
  geo_qwen4, and its host entry points (is_iq, gu_qk, d_qk, iq_supported, embed_type_supported, iq_row_bytes, native_expert_supported,
  native_expert_layout, native_expert_scratch_bytes) are dispatched through STRATA_IQ_KERNELS_API / SAGUARO_KGEO_ENTRY_POINTS. Every host
  function there exists twice and is reached through the dispatch; moving one to a once-compiled .cpp means restructuring the KGEO mechanism
  (and gu_qk/d_qk read the file-internal `Fmt<T>::qk` tables and the STRATA_*_FMTS macros, which carry `__device__` members). Not a verbatim
  move; left to the cleanup decision (section 5) / the P6 kernel registry.
- **s2_expert_grouped.cu** (moe_hit_grouped_scratch_bytes in setup_host.cpp): SAGUARO_KGEO_TU as well - same reason.
- **qsa_decode_attn.cu** (qsa_decode_attn_scratch_floats in setup_host.cpp): reads the file-scope `constexpr int HD = 256, CHUNK = 64` that
  the retained kernels also use; moving the function would mean exposing those constants (the setup_host.cpp copy re-declares them locally -
  why it could). Cleanup candidate with a one-line header exposure.
- **fused_gr.cu** (fused_gr_check, q8_coal_init in setup_host.cpp): fused_gr_check runs the read-variants self-test (launches); q8_coal_init
  pushes a device symbol with cudaMemcpyToSymbol. CUDA-specific; the copy's `{}` stubs are Metal adaptations.
- **prefill/gemm.cu** (Gemm::~Gemm, prompt_f16 in setup_host.cpp): cublasDestroy/routed_cudaFree and `#if defined(__HIPCC__)` branches; the
  copy's trivial versions are Metal adaptations ("nothing created on Metal").
- **native_mmvq.cu beyond native_mmvq_supported**: validate_shape and the block tables are file-internal and shared with the ~30 launch
  wrappers that stay; native_mmvq_weight_bytes / native_q8_1_bytes call validate_shape; native_q8_1_il_bytes and the IL path carry
  `#if !defined(__HIPCC__)` CUDA/HIP variants a once-compiled .cpp cannot express (a .cpp compiled by the host compiler sees no __HIPCC__, so
  the HIP build would take the CUDA branch - a behaviour change); native_q6_k_unpack and the packed-planes registry functions touch CUDA
  memory and the file-internal registries.
- The launch wrappers themselves (rope_neox_apply, gr_read/gr_write and friends, native_rope_apply, ple_block, shared_expert(_multi),
  native_*_step/apply/top10, ...): they contain the `<<<>>>` launches - the plan's exclusion.

## 3. The one addition beyond the moves

`gr_fp32_activations_enabled()` - declared in include/strata/kernels/gr.hpp beside `gr_native_mmvf_enabled()`, defined in gr_host.cpp. gr.cu's
retained `gr_read` read the file-static `fp32_activations` directly; with the switch state moved to gr_host.cpp the read goes through the
accessor (same value, same order, one identifier per site). `gr_native_mmvf_enabled()` already existed and is reused. The alternative -
splitting the two gr switches across two translation units - was worse than the symmetric getter. Confirm-or-revert is open question 2.

The rewires, all of them "direct variable read -> existing declared accessor", behaviour-identical:
- gr.cu: `native_mmvf` -> `gr_native_mmvf_enabled()` at 4 sites (gr_read, gr_read_multi, gr_write, gr_write_multi); `fp32_activations` ->
  `gr_fp32_activations_enabled()` at 1 site (gr_read).
- shared_expert.cu: `native_bf16` -> `shared_expert_native_bf16_enabled()` at 4 sites.
- ple.cu: `native_postops` -> `ple_native_postops_enabled()` at 2 sites, `native_bf16` -> `ple_native_bf16_enabled()` at 1 site.
Everything else moved with zero readers left in its .cu (verified by grep per file: the five `enabled` atomics, the rope config, the mmvq type
gate - the .cu files still compile and link against the moved symbols through their headers).

## 4. Tests run, and their results (all CPU; no card, no engine run)

Builds (scratch/build-qfn-cuda: engines/qfn standalone, -DCMAKE_BUILD_TYPE=Release -DSAGUARO_ENABLE_CUDA=ON
-DCMAKE_CUDA_COMPILER=/usr/local/cuda-13.1/bin/nvcc -DCMAKE_CUDA_ARCHITECTURES=75; TMPDIR=scratch; nvcc 13.1.115):
1. BASELINE, pre-change: `strata_kernels` rc 0 (scratch/build-baseline-kernels.log).
2. Per move, 11x: `strata_kernels` rc 0 after each commit (scratch/build-step{1..11}.log) - the .cu edits and the new .cpp compiled as
   nvcc/CXX objects; no duplicate symbols, no missing declarations.
3. FINAL, full engine: `strata` target (OUTPUT_NAME saguaro-qfn) rc 0 - generate.cpp and every engine caller link against the moved symbols
   (scratch/build-final-engine.log; the two "error" grep hits are `cudaError_t` identifiers in warning context, rc 0).
4. FINAL, every engine test target: reconfigured -DSAGUARO_BUILD_TESTS=ON, full build rc 0 (scratch/build-tests.log) - gr_parity,
   shared_expert_parity, ple/mmvq/qsa/gdn/router/indexer parity programs and the rest compile against the moved symbols (they are not RUN:
   they need a card; section 6).
Top-level CPU build (scratch/build-cpu: -DCMAKE_BUILD_TYPE=Release -DMAYA_BUILD_TESTS=ON; MAYA_ENABLE_CUDA/HIP both OFF in the cache - no
GPU code exists in anything ctest ran):
5. Build rc 0 (scratch/build-cpu2.log); the 11 EXCLUDE_FROM_ALL targets by name (ds4_engram_reader_test ... granule_arena_test, the
   int-14d record's set) rc 0 (scratch/build-excl.log).
6. ctest: **112/112 passed, 0 failed** (scratch/ctest-cpu.log, 58 s). The count differs from int-14d's recorded 105/105: a configure
    difference is the likely explanation (test registration is option- and source-presence-dependent); what matters for this branch is 0
    failures. Disclosed as open question 3. None of the 112 compiles any
   engines/qfn source (the top-level tests cover src/, runtime/ and a handful of engine host units - grow_path/pause_path/expert_cache/
   vmm/evict_experts - none touched here).
Tools:
7. tools/check_hip_compat.py rc 0 (scratch/hip-compat.log) - the tree's HIP-compat scan (no ROCm needed): every CUDA name/header the HIP
   build compiles has a mapping, no inline PTX, no void* arithmetic, no CUDA-only declaration used by HIP-compiled code. Its scan roots are
   the top-level src/include/tests; it transcribes includes into engines/qfn/include (the gr.hpp addition included). The pre-existing
   SyntaxWarning in its output is the tool's own, not this branch's.
8. tools/hip_syntax_check.py: NOT APPLICABLE to this branch - it scans the top-level `src/` only (its sources() is REPO/src rglob), and its
   include set (-I include, -I include/maya/hip_compat, -I third_party/ggml) is the top-level project's; engines/qfn's sources are not in
   its scope, and no in-tree tool syntax-checks engines/qfn's HIP path. Recorded in section 6.
Verbatim proof (mechanical, not by eye): a script (this run, inline) checked that EVERY non-comment, non-include code line of all eleven new
.cpp files appears verbatim in the corresponding original .cu at saguaro/q1-int-14d (`git show`); the only lines not present are the new
files' `#include` scaffolding (the .cu got them transitively or through CUDA headers) and the one new getter (section 3). gr_workspace_init
additionally diffed byte-identical before its edit (scratch/gr-ws-*.txt).
Fast-math note: seven of the eleven source .cu files sit in strata_kernels' --use_fast_math list (set_source_files_properties, CUDA builds);
none of the moved host code does floating-point arithmetic (integer/logic/getenv/atomic only) and the new .cpp files are compiled by the host
compiler without that flag - no numerics surface changed on any path.
State-init note: the moved state initialises identically (the five atomics are constexpr-initialised `std::atomic<bool>{false}`; the rope
config default-constructs; the flags are false) and the writers are unchanged (engine startup); cross-TU init order cannot bite what was
already intra-TU order-independent.

## 5. The cleanup phase's mapping (MU-11's deletions), per symbol

The three copies (engines/qfn/metal/src/engine/{iq,mmvq,setup}_host.cpp, 329 lines) are compiled only into the Metal build
(SAGUARO_METAL_HOST_SOURCES / the src/engine glob); nothing here touches them. What each copy's definitions become once the cleanup runs:

**iq_host.cpp (99 lines) - nothing replaceable yet.** Every definition it carries has a .cu counterpart that is (a) inside iq_kernels.cu's
KGEO per-shape namespaces (not movable to a once-compiled .cpp verbatim) or (b) DRIFTED from the .cu: the copy's is_iq is a flat list without
144/145/146 (it splits TQ into is_tq) and without 19/40; the .cu's is_iq takes KG::kQwen4 and SAGUARO_Q6K_EXPERTS and includes the TQ and
NVFP4 types; the copy's gu_qk/d_qk are flat switches, the .cu's read Fmt<T>::qk + STRATA_*_FMTS; the copy's iq_row_bytes lacks cases 19 and
40; the copy's native_expert_supported accepts (is_iq || is_tq) where the .cu's requires is_iq + row-bytes > 0; the copy's native_expert_layout
lacks the NVFP4 tail. Replacing the copy with the .cu's versions would change Metal behaviour for TQ/NVFP4/Q6_K experts - a Mac-gated
decision, not a silent one. Cleanup options: align the copy to the .cu first (a behaviour change on the Mac, needs G1), or move the KGEO
dispatch structure out first (P6's registry), or leave the copy.

**mmvq_host.cpp (69 lines) - one of eleven replaceable.** native_mmvq_supported: moved (identical in copy and .cu - the one symbol the copy
and the .cu agree on). Not replaceable: native_mmvq_weight_bytes (the .cu's has case 30/BF16, the copy's does not - drift - and it calls the
file-internal validate_shape), native_q8_1_bytes (calls validate_shape), native_q8_1_il_bytes (CUDA/HIP #if variants; the copy carries the HIP
form - x2), validate_shape (file-internal, ~30 retained callers), and the seven Metal stubs (native_mmvq_il_supported -> false,
native_q8_0_packed_eligible/enabled -> false, native_q8_0_one_copy -> false, native_q8_0_planes_register -> {}, native_q8_0_planes_of -> false,
native_q6_k_packed_enabled -> false): their .cu counterparts are CUDA-specific (the packed registry, SAGUARO_Q8_* env rules, the sm60 pack with
its `#if defined(__HIPCC__)` early-return) - the stubs are Metal adaptations of CUDA-only functions, not duplicates of shared code; deleting
them would hand Metal the CUDA implementations (registry/env behaviour, possibly true answers where Metal has no kernel). They must stay
Metal-side under some name if the file is deleted.

**setup_host.cpp (161 lines) - 28 of 37 definitions replaceable by this run's moves.** Replaceable now (moved verbatim, shared): the gr
switches + gr_workspace_init; the shared_expert switch + scratch; the ple switches + scratch; the native_moe/gdn/router/qsa/qsa_indexer
enabled pairs; native_rope_set_enabled/enabled; rope_scaling_set/rope_scaling; build_rope_table x2 (the copy inlines an older shape of the
same loops - the shared rope_host.cpp versions are the .cu's canonical rope_rows/build_rope_table_range, same formulas, same p-range 0..max_pos:
verified line-for-line equal in behaviour). Two notes on symbols this run moved that the copy never defined: rope_table_enabled/rope_table_force
(native_rope.cu's) - rope_table_force has a hand stub at metal/src/engine/stubs_saguaro.cpp:63 and rope_table_enabled is never called on Metal
(layer.cpp's qsa_rope_table_skipped returns false under SAGUARO_GPU_METAL before the call); rope_content_set/rope_content (rope.cu's) -
dormant API, declared in rope.hpp with no caller in the tree, moved with its declaration intact. Not replaceable:
fused_gr_check, q8_coal_init (CUDA self-test / cudaMemcpyToSymbol - the copy's `{}` are adaptations); moe_hit_grouped_scratch_bytes (KGEO);
qsa_decode_attn_scratch_floats (file-internal HD/CHUNK); rope_table_set/rope_table_release (the .cu's read the device and keep per-device
tables; the copy's no-ops are adaptations - "the window keeps its own table"); native_q6_k_unpack (registry + routed_cudaFree); Gemm::~Gemm,
prompt_f16 (cublas/cudaFree + HIP #ifs; the copy's trivial versions are adaptations).

So the honest MU-11 deletion statement: iq_host.cpp and mmvq_host.cpp cannot be deleted without a Mac-gated behaviour decision (drift +
KGEO + Metal stubs); setup_host.cpp can be deleted only after its 9 adaptation/stub definitions move Metal-side (they belong with the
stubs*.cpp family or a small hand-kept file) AND its 28 replaced definitions are confirmed on a Mac build. That confirmation is the manager's
gate round; the mapping above is the work order.

## 6. GPU / other-host work owed to the manager (none run here)

1. The engine's HIP builds - SAGUARO_HIP_GFX906 (gfx906, the same .cu sources through hip_compat) and SAGUARO_ENABLE_HIP (wave32): the
   eleven edited .cu files and the eleven new .cpp files. The .cpp files are plain host C++20 (no backend branches) and the .cu edits are
   definition removals + accessor calls, so the HIP risk is structurally nil, but the builds are the gate. tools/hip_syntax_check.py does
   not cover engines/qfn (section 4 item 8); no in-tree tool does.
2. G0 on a CUDA card (MU-11's card check is "build only (G0 on CUDA)"): the sm_75 build is done here; the G0 run is owed.
3. The engine parity suite on a card: gr_parity, shared_expert_parity, the ple/mmvq/qsa/gdn/router/indexer parity programs - all COMPILED
   here (section 4 item 4), none run (they need a card; several skip-77 without one).
4. The Metal build + a Mac gate round if/when the cleanup (section 5) runs - the copies are untouched, so today's Metal build is byte-
   unchanged by this branch.
5. The top-level tools/hip_syntax_check.py run (top-level src/, untouched here) - optional, for the record.

## 7. Expected conflicts (the plan's ask)

- **int-14e** (and any int-14f built on it - int-14f does not exist as a branch yet; `git branch -a` shows int-14a..int-14e only): int-14e
  touches three of the eleven moved .cu files - native_moe.cu (hunks at ~68/95/242), native_router.cu (~22/175), native_mmvq.cu (~1297/1325/
  2113/2150/2352) - and engines/qfn/CMakeLists.txt (hunks at 394/1331/1348/1494/2227/2261/2459/2479). None of int-14e's hunks overlap this
  branch's edit sites (native_moe.cu: 34/172-173; native_router.cu: 35/326-327; native_mmvq.cu: 3332-3337; the CMake source-list region
  823-880), so the merges should be clean at hunk level; a re-verify of the moved regions after the merge is the cheap insurance (the
  deletions sit near int-14e's native_moe 68/95 and native_router 22 hunks - context shifts, not same-line conflicts). int-14e also touches
  qsa_decode_attn.cu (+12) - a file this branch does not edit.
- **The P4 split branches** (q1-p4-unit-1..7, q1-p4-split-map, q1-p4-split-map-2): none touches any of the eleven .cu files, gr.hpp, or the
  strata_kernels source list; their CMakeLists changes sit at the test region (~2146+, p4-unit-5/6/7/split-map-2) and in generate.cpp /
  program units - p4-unit-4 is already merged in the base. No conflicts expected.
- **The metal/ tree**: untouched by this branch; the cleanup (section 5) will touch engines/qfn/metal/CMakeLists.txt's source list and the
  three copies - whoever runs the cleanup should expect adjacency with any metal-side branch (the p6b precedent: metal/CMakeLists.txt
  conflicts were the predicted adjacency).

## 8. Open questions for the manager

1. The cleanup's shape (section 5): align iq_host.cpp to the .cu first (a Mac behaviour change for TQ/NVFP4/Q6_K - needs G1), or restructure
   the KGEO dispatch first (P6), or leave iq_host.cpp; and where the Metal adaptations go (setup_host.cpp's 9 + mmvq_host.cpp's 7 stubs) if
   their files are deleted. This run did the moves; the deletion decision is Ken's/Mac-gated.
2. gr_fp32_activations_enabled (section 3): the one public API addition beyond the moves - confirm, or prefer the fp32 switch left in gr.cu.
3. The ctest count: 112/112 here vs int-14d's recorded 105/105 - a configure difference (this run: -DMAYA_BUILD_TESTS=ON, no GPU options);
   confirm the manager's canonical CPU configure so the record reconciles.
4. Cleanup enablers worth doing with it: expose validate_shape (native_mmvq's size functions move with a one-line header declaration) and
   HD/CHUNK (qsa_decode_attn_scratch_floats moves with two constants) - both are wiring, not behaviour.
5. Whether the five moved `enabled` switches (and the gr/shared_expert/ple path switches) should keep their per-file .cpp homes or fold into
   one host-half file per family at the cleanup - this run kept one file per .cu (the plan's "one commit per file" mapping).

## 9. Files changed (this branch, 13 commits: 11 moves + the trailing-newline fix + this report)

engines/qfn/src/kernels/{rope,native_rope,gr,shared_expert,ple,native_moe,native_gdn,native_router,native_qsa,native_qsa_indexer,
native_mmvq}_host.cpp (new, 11); engines/qfn/src/kernels/cuda/{rope,native_rope,gr,shared_expert,ple,native_moe,native_gdn,native_router,
native_qsa,native_qsa_indexer,native_mmvq}.cu (edits, 11); engines/qfn/include/strata/kernels/gr.hpp (+2); engines/qfn/CMakeLists.txt (+11);
REPORT-mu-11-host-halves.md (this file). Nothing else: no serve/, no tools/, no metal/, no top-level src/.