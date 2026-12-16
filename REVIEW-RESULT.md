# REVIEW-RESULT-p1-kernel-variants

FIX-FIRST

Reviewed `git diff 03991d8aa7260178d0bd328d8dad13b285ba5427..HEAD` (4 commits: 1eba4127af, ac604d432b, a07676870c, a0dbc03ad1) against PLAN-p1-kernel-variants.md and REPORT-p1-kernel-variants.md. The mechanism is sound and the CUDA-side gate is real (verified in scratch/gate-evidence.txt: 284 common objects, 0 differing; each of the ten wrapper pairs' token diff is exactly the variant define + the source path + the object path; the w4a4 quantize variant carries the target's flags plus the seven renames - scratch/w4a4-quantize-cmd.txt). But the replacement has three correctness bugs, two of which break the gfx906 backend build outright and one of which breaks the DEFAULT configure of engines/qfn. The report's two load-bearing claims - "Every call site here is placed after the target's last flag block" (REPORT:63-65) and "that block runs only when the HIP branch created strata_mmq" (REPORT:83-85) - are both false. FIX-FIRST.

## Findings

### HIGH-1 - the default CPU-only configure of engines/qfn now fails (configure-time regression)

engines/qfn/CMakeLists.txt:2838 calls `saguaro_kernel_variants(TARGET strata_prefill ...)` under `if(SAGUARO_NATIVE_EXPERTS)` (:2220) only - and SAGUARO_NATIVE_EXPERTS is ON by default (:166). But `strata_prefill` is created at :1120 inside `if(SAGUARO_ENABLE_CUDA OR SAGUARO_ENABLE_HIP)` (:638, whose endif is at :1901 - checked by an indent-aware scan, not by eye), and both backends default OFF (:82, :95). The function's own target check then refuses: engines/qfn/cmake/saguaro_kernel_variants.cmake:123-124.

Proven, not argued - a default configure (no options, local ggml, CPU-only, nothing executed):

```
cmake -S engines/qfn -B scratch/review-cpunly -DSAGUARO_GGML_DIR=$(pwd)/scratch/llama.cpp
CMake Error at cmake/saguaro_kernel_variants.cmake:124 (message):
  saguaro_kernel_variants: strata_prefill is not a target
Call Stack (most recent call first):
  CMakeLists.txt:2838 (saguaro_kernel_variants)
-- Configuring incomplete, errors occurred!
```

The pre-change tree had no such call and configures fine here: the "Phase 1 targets keep working without a toolkit" mode (:636-637) is broken at configure time by this diff. The plan's own "Configure + build CPU-side where possible" is the configuration that fails; the coder's configures (REPORT:217) all ran with CUDA on, so this was missed. Fix: guard the :2838 call with `if(SAGUARO_ENABLE_CUDA OR SAGUARO_ENABLE_HIP)` (or move it inside that block), and re-run the default configure as part of the fix's verification.

### HIGH-2 - gfx906 loses the moe_f16_kq qwen4 variant entirely: link failure

The gfx906 block's wrapper entries were deleted (engines/qfn/CMakeLists.txt:3142-3145: `moe_f16_kq_qwen4.cu` left `target_sources(strata_mmq ...)`) on the report's stated ground that "that block runs only when the HIP branch created strata_mmq, and the HIP branch's call covers the variant" (REPORT:83-85). Both halves are false:

- SAGUARO_HIP_GFX906 FORCES `SAGUARO_ENABLE_CUDA ON` (:93) and REFUSES `SAGUARO_ENABLE_HIP` (:89-91) - so in a gfx906 build the HIP branch never runs and the HIP-branch variant call (:2798, the only place moe_f16_kq's qwen4 variant is made) never executes.
- The gfx906 block's `if(_strata_mmq)` (:3123) is true in a gfx906 build regardless: the CUDA MMQ branch sets `_strata_mmq` at :2439 (SAGUARO_NATIVE_EXPERTS ON by default, :166). The block runs - that is exactly what #3271's comment (:3133-3137) describes.

Result: in a gfx906 build nothing defines `strata::prefill::fused::f16kq::geo_qwen4::covers/covers_down/gate_up/down` any more. The flash copy of moe_f16_kq.cu declares them and defines the dispatching ones that reference them (engines/qfn/include/strata/core/kernel_geo.hpp:92-101; moe_f16_kq.cu:340-345), and moe_fused_iq.cu:1842/:1868 call `f16kq::covers`/`covers_down` unconditionally (the `f16` flag is runtime, :1836) - so moe_f16_kq.o is pulled in and its undefined geo_qwen4 references fail the link. This is precisely the undefined-symbol class 27e2a3f0a2 patched, reintroduced for gfx906. The old code provided those symbols via the wrapper entry the diff deleted. Fix: give the gfx906 configuration a moe_f16_kq qwen4 variant (e.g. a call under the gfx906 block, or fold moe_f16_kq.cu into a call that runs when SAGUARO_HIP_GFX906 is on).

### HIGH-3 - gfx906: GGML_USE_HIP is added after the variant calls read the flags: variant compiles fail

The gfx906 block adds `target_compile_definitions(strata_mmq PRIVATE GGML_USE_HIP)` (:3126) and the same on `strata_mmq_w4a4` (:3130) - AFTER the variant calls at :2623 (strata_mmq, CUDA branch - the branch gfx906 takes) and :2643 (strata_mmq_w4a4) have read the target's flags once. The variant OBJECT libraries (moe_fused_iq's qwen4 variant; w4a4's quantize variant) therefore compile WITHOUT GGML_USE_HIP while their bases compile with it. Before this diff the wrappers and the inline quantize.cu were target sources and took the definition wherever in the file it was added - the old gfx906 build was consistent.

Without GGML_USE_HIP, common.cuh takes the CUDA vendor path (scratch/llama.cpp/ggml/src/ggml-cuda/common.cuh:26-32: `#include "vendors/cuda.h"`), and vendors/cuda.h includes `<cuda.h>` and `<cuda_bf16.h>` (vendors/cuda.h:4-7) - which the hip_compat directory does not provide (engines/qfn/include/strata/platform/hip_compat/ holds cuda_runtime.h, cuda_fp16.h, cublas_v2.h, math_constants.h, strata_hip.h only). The report's own #3172 comment says it outright: "without GGML_USE_HIP its common.cuh took the CUDA vendor header (cuda.h, cuda_bf16.h: not found)" (:3127-3128). So the gfx906 variant compiles fail on the ROCm-only host. This also falsifies plan item 3 ("Each target's compile flags replicated exactly") for the gfx906 configuration and REPORT:63-65's "every call site ... after the target's last flag block". Fix: move the :2623/:2643 calls after the gfx906 block's definitions, or carry GGML_USE_HIP into the variant explicitly at the call.

### NIT-1 - the function file has no trailing newline

engines/qfn/cmake/saguaro_kernel_variants.cmake ends `endfunction()` without a final newline (xxd on the tail: no 0a). The house rule the report itself cites (434c4229d8, quoted in a0dbc03ad1's message: "the file ends with a newline") applies; the sibling engines/qfn/cmake/saguaro_old_names.cmake ends with `)\n`.

### INFO-1 - per-configuration flag copy covers only the four standard configurations

engines/qfn/cmake/saguaro_kernel_variants.cmake:168-177 loops Release/Debug/RelWithDebInfo/MinSizeRel; a custom CMAKE_BUILD_TYPE's COMPILE_DEFINITIONS_<CONFIG> would not reach the variant objects. No custom configuration is used in this tree today; worth a comment at worst.

### INFO-2 - the rows' "clang-cl block below" cross-reference is wrong, though the list itself is right

CMakeLists.txt:2430-2432 says the variant carries "the same /clang: feature flags the clang-cl block below adds to a file with the /arch:AVX512 property". The block below in the SAME file (:2888-2900) is the icx/SYCL block (MAYA_ENABLE_SYCL-gated) and adds only vnni+vbmi. The list at :2435-2437 in fact matches engines/qfn/CMakeLists.txt:3154-3176's clang-cl block (verified flag-for-flag, 10 flags) - a different configure unit. The duplication is real and the comment should name engines/qfn's block; as written a future editor will "fix" the list against the wrong block.

### INFO-3 - under clang-cl the rows' variant gets flags the old wrapper never had

Under clang-cl (non-icx), the deleted *_z.cpp wrappers took only `/arch:AVX512;/fp:strict` from their source property - no top-level clang-cl block ever touched them (the :2888 block needs MAYA_ENABLE_SYCL; engines/qfn's block globs only engines/qfn's own tree). The new variant adds the ten `/clang:-mavx512*` flags (CMakeLists.txt:2434-2437). Defensible (clang-cl checks intrinsics against enabled features, and the rows' PART-2 code names vnni/vbmi targets), and the plain-MSVC path (`/arch:AVX512;/fp:strict`, :2439) is exactly the old wrapper's - but it is a flag delta beyond "source path + variant define" on a path neither this box nor the plan's gate can capture. The report owns it (REPORT §6.2, §7.2); the manager's first Windows clang-cl build is the proof, as stated.

### INFO-4 - carried, documented, no action owed here

The duplicate archive member names (REPORT §7.1; GNU ar/ranlib verified, llvm-lib/lib.exe owed to Windows), the w4a4 plain-pinned-quantize choice preserved exactly (REPORT §7.3 - verified: the TU's include resolved to `${_strata_mmq}/quantize.cu` before, :2486's include list has no overlay dir, and the variant compiles the same path), and the docs still naming the deleted files (REPORT §7.4 - out of the plan's scope, noted). The COPY_SOURCES copy safety holds: both rows' quote-includes of their .inc files sit under `#if IQ?V_PART != 2` (src/kernels/cpu/iq2v_rows.cpp:144-154, iq3v_rows.cpp:171-182), so the PART-2 copy never needs the beside-it files, and the function's header says so.

## Plan conformance (binding items)

- **Item 1 - the CMake function**: DONE (1eba4127af, engines/qfn/cmake/saguaro_kernel_variants.cmake). The function works in every configuration captured; the defects below are call-site defects, not function defects.
- **Item 2 - replace the 11 wrappers + the rows' includes + mmq_nvfp4_w4a4.cu:18; delete the wrapper files**: DEFECTIVE (ac604d432b). 13 files deleted, the ten capturable wrapper sites and both rows replaced and verified - but the plan's :3085 site (the gfx906 block) has NO replacement variant (HIGH-2), and the replacement introduced at :2838 breaks the default CPU-only configure (HIGH-1). A required item missing in a supported configuration is missing, whatever the reason: FIX-FIRST.
- **Item 3 - flags replicated exactly; before/after `ninja -t commands` per object**: DEFECTIVE. The gate is real and verified for the captured sm_80 CUDA configuration (284 common objects byte-identical; the ten token diffs exactly define+paths; the w4a4 pair right). But "each target's compile flags replicated exactly" fails for the gfx906 configuration (HIGH-3), and REPORT:63-65's claim that every call sits after the target's last flag block is false there.
- **Item 4 - shrink the include lint's allowlist (if merged here; else note it)**: DONE - noted, as the plan allows. Verified: `git merge-base --is-ancestor b0c76ff764 HEAD` returns rc 1 (p1-include-lint is not merged here), and REPORT §1 item 4's shrink analysis (14 stale entries forced by the lint's own stale_entries) is coherent.
- The plan names no test modules; none were changed, none weakened (git diff touches no test file). The report's Runs section (§4) is consistent with what the tree shows.

Rules checked: BLD-4, S-18 (ref/SPEC-saguaro.md:273; D-039, ref/DECISIONS.md:53). BLD-4's mechanism holds on the code side (the last `#include` of a source is gone; mmq_nvfp4_w4a4.cu:20 now includes quantize.cuh), but "one source is compiled per variant" fails for moe_f16_kq.cu under gfx906 (HIGH-2), and the generic (feature-OFF) object path is byte-identical per the gate.

## Other brief checks

- Locks / threads / stdout interleaving: not touched - no runtime code changes (the .hpp/.cpp edits are comments only: kernel_geo.hpp:72-77, iq2v_rows.cpp:5-6/54-56/299, iq3v_rows.cpp:5-6/56-58/379).
- Generated file: serve/qfn_engine.py untouched (not in the diff); no generator run owed.
- Paths / secrets: no absolute path outside the repo in any committed file (grep over the diff clean); the scratch captures and build trees are gitignored and carry the worktree's own path; no secrets.
- Commits: one per numbered step plus the report (1eba4127af / ac604d432b / a07676870c comment-only hygiene / a0dbc03ad1); no Co-Authored-By / Claude-Session / Assisted-by trailers (grep over the four messages clean); `git show --check` clean; the working tree is clean.
- This review ran one CPU-only command beyond static checks: the default configure above (scratch/review-cpunly, failed at :2838 as shown). No GPU code executed, no engine, no nvidia-smi.

## GPU / other-host work owed to the manager (after the fix)

1. **The gfx906 build** (SAGUARO_HIP_GFX906=ON): HIGH-2 and HIGH-3 make it fail today - compile (missing GGML_USE_HIP on the variant objects) and link (missing geo_qwen4::f16kq symbols). It must configure, compile and link after the fix; this is not a gate that can wait, it is broken on the tree as it stands.
2. **The default CPU-only configure** of engines/qfn (no options): must succeed after the HIGH-1 fix (proven failing here).
3. The rows' Windows compiles (MSVC cl and clang-cl, CMakeLists.txt:2441-2448) - REPORT §6.2, with INFO-3's flag delta in mind.
4. The HIP wave32 builds (gfx1100) - REPORT §6.3; the static analysis above says the HIP branch's call (:2798) is correctly placed, but no ROCm here.
5. The G0 card gate for the variant step (T4/P40) - REPORT §6.1; the generic path is byte-identical by construction.
6. The sm_61-target compile on a CUDA 12.x host - REPORT §6.4 (carried from int-1310e).
7. The Windows link of the same-named base/variant archive members - REPORT §6.5.

REVIEW-RESULT.md the only file written and committed (the house pattern: the previous review's result was committed the same way); no code edited; no GPU, no engine, no nvidia-smi; no sub-agents; no questions asked; relative paths only; no git stash, no git add -A; scratch artifacts under scratch/ (gitignored).