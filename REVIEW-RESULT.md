# REVIEW-RESULT-p1-kernel-variants

MERGE

Second pass over `git diff 03991d8aa7260178d0bd328d8dad13b285ba5427..HEAD` (HEAD 3d37f8aea5: the four coder commits + the first review 48420d0074 + the six fix commits + FIX-REPORT) against PLAN-p1-kernel-variants.md, REPORT-p1-kernel-variants.md and FIX-REPORT.md. The first review's FIX-FIRST verdict (HIGH-1/2/3) is answered: all three fixes are correct as far as this box can establish, the two cheap INFOs are fixed as asked, NIT-1 is fixed, and the two no-action INFOs' dispositions stand. No new correctness bug, no feature-OFF regression, no weakened test, no nit that blocks. MERGE, with the host-side proofs owed to the manager listed at the end.

## The fix pass, verified finding by finding

### HIGH-1 (the default CPU-only configure failed) - FIXED, bb2471a8b6 - verified

- The old call site (engines/qfn/CMakeLists.txt:2874-2883) now carries `if(SAGUARO_ENABLE_CUDA OR SAGUARO_ENABLE_HIP)` - the condition `strata_prefill`'s own creation needs (the block at :638) - so the CPU-only default skips it instead of failing the function's target check (engines/qfn/cmake/saguaro_kernel_variants.cmake:124).
- A second, mutually exclusive call site at :1151-1159 (`if(NOT SAGUARO_NATIVE_EXPERTS)`, inside the backend block) covers the configuration the guard alone would have left without the qwen4 objects the deleted wrappers were. Site 1 runs only with NATIVE_EXPERTS on, site 2 only with it off - the object-library names cannot collide within one configuration.
- The "flags are final at :1156" claim holds: grep over every `target_compile_definitions/options/include_directories/sources(strata_prefill ...)` in the file shows the only later ones at :2681-2682 and :2836-2837, both inside the NATIVE_EXPERTS-gated MMQ section that does not run in the no-experts configuration.
- Proven independently here (CPU-only, nothing executed): the review's own proof command `cmake -S engines/qfn -B scratch/review2-cpunly -DSAGUARO_GGML_DIR=scratch/llama.cpp` - rc 0, and the generated tree carries no `strata_prefill` target and no qwen4 object (grep over Makefile/compile_commands.json: 0 hits), as a CPU-only build must. The no-experts configure (`-DSAGUARO_ENABLE_CUDA=ON -DSAGUARO_NATIVE_EXPERTS=OFF`, scratch/review2-noexp) - rc 0 with all nine variant object libraries generated (`strata_prefill_qwen4_{kernels,gdn_chunk}`, the seven `strata_kernels_qwen4_*`), and the variant's `CUDA_DEFINES` differ from the base's by exactly `-DSAGUARO_KGEO_QWEN4=1` (flags.make diff) - exact replication in this configuration too.

### HIGH-2 (gfx906 lost the moe_f16_kq qwen4 variant) - FIXED, 3904d73af5 - verified statically

- The call is restored inside the gfx906 block's `if(_strata_mmq)` (engines/qfn/CMakeLists.txt:3197-3199), after `target_sources(strata_mmq PRIVATE .../moe_f16_kq.cu)` (:3186) and after the block's `target_compile_definitions(strata_mmq PRIVATE GGML_USE_HIP)` (:3167) - so it reads GGML_USE_HIP exactly as the deleted wrapper (a target source) took it wherever the definition stood. The comment's claims check out: the wave32 HIP branch's call (:2833-2835, covering moe_fused_iq + moe_f16_kq) never runs under gfx906 (:89-93 refuse SAGUARO_ENABLE_HIP and force CUDA on - re-read here), and the CUDA branch's call (:2651-2653) covers moe_fused_iq alone.
- The file- and directory-scoped properties reach the variant object by the function's own contract: moe_f16_kq.cu is in the block's `${_strata_cu}` glob (so `LANGUAGE HIP` at :3202 applies to the source path the variant compiles), and the hip_compat include is a directory property. The gfx906 configure/compile/link proof needs ROCm - owed to the manager (list item 1), and now expected to pass on the strength of the above.

### HIGH-3 (gfx906: GGML_USE_HIP landed after the calls read the flags) - FIXED, b7cdec09bd - verified statically

- The two CUDA-branch calls carry the define explicitly under `if(SAGUARO_HIP_GFX906)`: `_strata_mmq_qwen4_defines` (:2647-2653, moe_fused_iq) and `_strata_w4a4_variant_defines` (:2674-2680, the w4a4 quantize variant) each gain `GGML_USE_HIP` - the review's second option, chosen correctly over moving the calls (which would leave the CUDA branch and change which builds run them). The bases still take it from the gfx906 block's target-level definitions (:3167, :3171), which apply regardless of position - variant and base now compile with it identically, and plain-CUDA/wave32 are untouched (the guard is off there; the fix pass re-verified the captured sm_80 configuration byte-identical, below).
- Checked for any OTHER target-level flag the gfx906 block adds after the calls that the variants would miss: the block's only target-level additions are the two GGML_USE_HIP definitions - both now carried. Nothing else.

### NIT-1 (trailing newline) - FIXED, 79545c5a5b - verified: the file now ends `endfunction()\n` (xxd tail).

### INFO-1 (per-config loop) - FIXED as asked (comment), 9e65b284d7: the three lines above the foreach (engines/qfn/cmake/saguaro_kernel_variants.cmake:178-180) name the four-standard-configurations limitation.

### INFO-2 (wrong cross-reference) - FIXED as asked (comment), 57aa4f8904: CMakeLists.txt:2429-2434 now names engines/qfn's clang-cl block, says the local block below is the icx/SYCL one, and states the ten-flag duplication is deliberate with edits owed in both. The list itself is unchanged, as the review directed.

### INFO-3 / INFO-4 - not changed, by the first review's own calls ("defensible, owed to the Windows proof"; "carried, documented, no action owed here"). The dispositions in FIX-REPORT §INFO-3/§INFO-4 match.

### The self-found NATIVE_EXPERTS=OFF + CUDA=ON link failure - correctly scoped out

Verified pre-existing: `git diff --stat 03991d8aa7..HEAD` over prefill.cpp, moe_mmq.cu, expert_layout.cpp, q2_avx1.cpp, kq_avx1.cpp, iq_avx1.cpp is EMPTY - both causes byte-identical to the base, none in a file this branch touches. The variant-related half of that configuration (the geo_qwen4 objects) is fixed and proven here (above; the fix pass's nm/ar evidence is consistent with the tree). Routing the eight symbols to the manager as a separate job is the right line - fixing them would mean writing engine semantics into prefill.cpp's stub, beyond any review item.

## Plan conformance (binding items)

- **Item 1 - the CMake function `saguaro_kernel_variants()`**: DONE (1eba4127af; the file's two nits fixed by 79545c5a5b + 9e65b284d7). No call-site regression survived into the fix pass.
- **Item 2 - replace the 11 wrappers + the rows' includes + mmq_nvfp4_w4a4.cu:18; delete the wrapper files**: DONE (ac604d432b, defects fixed by bb2471a8b6 + 3904d73af5). Every site of the plan's line list now has a replacement: the seven strata_kernels wrappers (:897's call), strata_prefill's two (:1156 and :2878, mutually exclusive, both reading final flags), strata_mmq's moe_fused_iq in both branches (:2651, :2833), the gfx906 block's :3085-old site (:3197), both rows (pool CMakeLists.txt's COPY_SOURCES calls), and mmq_nvfp4_w4a4.cu:18's quantize variant (:2674-2680). The 13 wrapper files are deleted; the dead OBJECT_DEPENDS glob went with them. Nothing required by the item is missing or deferred.
- **Item 3 - flags replicated exactly; before/after `ninja -t commands` per object**: DONE for everything capturable here. The gate's captures (284 common objects byte-identical, ten token diffs exactly define+paths, the w4a4 pair) were verified in the first pass and re-verified after the fixes: `cmp` of scratch/commands-fixafter-*.txt against scratch/commands-after-*.txt - all four byte-identical, 321 commands - so the fix pass changes no compile command in the captured sm_80 configuration. The gfx906 configuration's exact replication is restored by carrying GGML_USE_HIP (HIGH-3); the compile/link proof needs ROCm and is owed to the manager. The rows (MSVC) and HIP need Windows/ROCm - owed likewise. The plan's own scope - "Configure + build CPU-side where possible; no GPU runs" - is met.
- **Item 4 - shrink the include lint's allowlist (if merged here; else note it)**: DONE - noted, as the plan allows. Re-verified: `git merge-base --is-ancestor b0c76ff764 HEAD` rc 1 (p1-include-lint not merged here); REPORT §1 item 4's shrink analysis stands.
- **ref/PLAN-migration.md P1 item 10's "Gate G0 after replicating each target's flags exactly (M)"**: G0 is a card gate - GPU work, outside this run's no-GPU scope and the local plan's "no GPU runs"; owed to the manager (list item 5), as both prior passes recorded.
- The plan names no test modules; none were run, none changed, none weakened (`git diff --stat 03991d8aa7..HEAD` touches no test file; tools/win_syntax_check.py's two removed entries were verified membership-only-dead in the first pass).

Rules checked: BLD-4, S-18 (ref/SPEC-saguaro.md:273; D-039, ref/DECISIONS.md:53). BLD-4 holds end to end now: no `.cu`/`.cpp` is `#include`d anywhere the diff touches (mmq_nvfp4_w4a4.cu includes quantize.cuh; the rows' quote-includes are gone with the wrappers), one source is compiled per variant on every call site including the restored gfx906 one, and the feature-OFF/generic object path is byte-identical per the gate.

## Other brief checks

- Locks / threads / stdout interleaving: not touched - the fix pass changes only CMake text and comments (git diff 48420d0074..HEAD: CMakeLists.txt, engines/qfn/CMakeLists.txt, the function file, FIX-REPORT.md); no runtime code.
- Generated file: serve/qfn_engine.py untouched (not in the diff); no generator run owed.
- Paths / secrets: no absolute path outside the repo in any committed change of the fix pass; the scratch logs' cmake-printed build paths are gitignored artifacts; no secrets.
- Commits: one per finding plus the report (bb2471a8b6 / 3904d73af5 / b7cdec09bd / 79545c5a5b / 9e65b284d7 / 57aa4f8904 / 3d37f8aea5); each names its paths (no `git add -A`); no Co-Authored-By / Assisted-by / Claude-Session trailers (checked over all 12 commit messages); `git show --check` clean on the six fix commits; working tree clean.
- This review ran three CPU-only commands beyond static checks: the default configure (scratch/review2-cpunly, rc 0), the no-experts configure (scratch/review2-noexp, rc 0), and the capture `cmp`s. No GPU code executed, no engine, no nvidia-smi.

## GPU / other-host work owed to the manager (unchanged from the fix pass, minus what this review proved)

1. The gfx906 build (SAGUARO_HIP_GFX906=ON): must configure, compile and link - HIGH-2/HIGH-3 are fixed in code and statically verified, but no ROCm here to prove it.
2. The rows' Windows compiles (MSVC cl and clang-cl) - REPORT §6.2, with INFO-3's flag delta in mind.
3. The HIP wave32 builds (gfx1100) - REPORT §6.3; the wave32 path is untouched by the fix pass.
4. The sm_61-target compile on a CUDA 12.x host - REPORT §6.4 (carried from int-1310e).
5. The G0 card gate for the variant step (T4/P40) - ref/PLAN-migration.md item 10's gate; the generic path is byte-identical by construction and re-verified.
6. The Windows link of the same-named base/variant archive members (llvm-lib/lib.exe) - REPORT §6.5.
7. NEW (self-found by the fix pass, verified pre-existing here): the NATIVE_EXPERTS=OFF + CUDA=ON link failure's eight symbols (prefill.cpp's stub + the NATIVE_EXPERTS-gated AVX1 sources) - a separate job, not this branch's.

REVIEW-RESULT.md the only file written and committed (the house pattern; prior content preserved in history at 48420d0074); no code edited; no GPU, no engine, no nvidia-smi; no sub-agents; no questions asked; relative paths only; no git stash, no git add -A; scratch artifacts under scratch/ (gitignored).
