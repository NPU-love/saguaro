# REVIEW-RESULT - p7-glm-kernels-merge-1 (the GLM kernels merge, part 1 of 2, off-card)

MERGE-WITH-NITS

Read-only review of `git diff dc22ce06f7..HEAD` (3 files: `CMakeLists.txt`, new
`cmake/glm_kernel_merge.cmake`, `REPORT-p7-glm-kernels-merge-1.md`; 2 commits `5520f9a521` +
`3302c07143`) against PLAN-p7-glm-kernels-merge-1.md and REPORT-p7-glm-kernels-merge-1.md. Every
load-bearing claim re-verified independently (symbol greps, `ar`/`nm` on the built archives, and the
plan-named builds + ctest re-run - commands and results below), not taken on the report's word. No GPU,
no engine, no nvidia-smi; builds only, GPU tests left to the manager (the report's "GPU work owed"
section, REPORT:141-153, is the list). No FIX-FIRST finding; 5 nits, the first three worth the
manager's eye.

## What the diff is

One compile-time list - `cmake/glm_kernel_merge.cmake` (15 kernel sources + their 8 parity harnesses) -
filters the `maya_kernels` source list (CMakeLists.txt:875-917) and gates the eight harnesses that
exist only for the excluded kernels (CMakeLists.txt:2147, 2157, 2175, 2278, 2290, 2307, 2319, 2326).
No C++, runtime, test or generated source is touched; no new env knob; the 15 files stay on disk; the
list is the G3's per-file fallback seam (R5: a regressing file comes back by deleting one entry).
Scope verified: the include (CMakeLists.txt:875) and all eight gates sit inside the one
`if(MAYA_ENABLE_CUDA OR MAYA_ENABLE_HIP)` block (CMakeLists.txt:855), so the lists are defined before
every use; a CPU-only build skips the block entirely, and an empty list makes the `foreach`
(CMakeLists.txt:914-916) a no-op that reproduces the base source list byte-for-byte - the feature-OFF
path is unchanged. The filter regex is anchored (`src/kernels/cuda/<name>\.cu$`, CMakeLists.txt:915):
no cross-match (`rope` cannot take `native_rope.cu`, `s2_gemv` cannot take `s2_gemv_fast.cu`).

## Findings, by severity

No correctness bugs. The 15 no-caller verdicts hold under independent greps (below), the reduced
library links across the whole tree (re-run), and ctest passes. Nits:

1. **The report overstates the link closure** (REPORT:95-100). It says "16 GPU test targets that link
   maya_kernels ... the link closure of every live consumer is proven without a card", but the
   enumeration lists 17 names, two of which (glm_lat8_test, dp4a_sm60_test) do not link maya_kernels
   at all (self-contained .cu TUs; their link lines carry only cudart + rt,
   scratch/build-cuda-tests/build.ninja:3831 and the dp4a_sm60_test edge), and only 15 of the 47
   maya_kernels-linking targets in the GPU-test configure were actually built + linked there
   (scratch/review-maya_kernels-consumers.txt, review-generated). The 32 unbuilt consumers
   (glm_model_test, glm_pack_test, glm_dflash_test, glm_mv_bench, glm_mv_nt_test, iq1_s_parity,
   glm_layer_parity, native_expert_parity, dequant_bf16_test, pf_wmma_parity, glm_mmq_glu_test, the
   tests/core eleven, ...) were not link-checked. The risk is refuted - a repo-wide symbol grep shows
   none of the 32 references any excluded kernel, and my full `all` rebuild of scratch/build-cuda
   (227 steps, rc 0) linked every engine executable - but the claim as written is not accurate, and
   the count is off by one in both directions. No code action; the card batch's parity runs cover
   the rest on card.

2. **"The four inert CLI flags" undercounts** (REPORT:44, REPORT:161-162, and the shipped comment at
   cmake/glm_kernel_merge.cmake:6). The tree carries SIX inert `--native-*` flags across five files:
   `--native-bf16`, `--native-bf16-extra`, `--native-moe-combine`, `--native-flash-attn-short`,
   `--native-rope`, `--native-router` (declared generate.cpp:114-124, parsed :6037-6047, read
   nowhere - verified). The report's own verdict table (REPORT:26-42) lists all six correctly; the
   design undercounts (DESIGN §3.4 marks native_rope.cu / native_router.cu as surviving on "nothing",
   DESIGN §5 names four flags). The cmake file ships with the "four" comment, so the physical-deletion
   follow-up should count six (or drop the number) when it removes the flags.

3. **A latent dangling reference the physical-deletion pass must resolve** (the one substantive trap
   this change leaves). `src/prefill/kernels.cu:738` (in `maya_prefill`, CMakeLists.txt:1160) calls
   `maya::kernels::mrope_table()`, which after native_rope.cu's exclusion has NO definition anywhere
   in the tree (the declaration remains at include/maya/kernels/mrope.hpp:22-23;
   `nm scratch/build-cuda/libmaya_prefill.a` shows kernels.cu.o with
   `U _ZN4maya7kernels11mrope_tableEv`). Today it is unreachable and harmless: kernels.cu is the only
   file that includes maya/prefill/kernels.hpp, nothing calls any kernels.cu function
   (rope/moe_combine/swiglu_*/copy_i32/gather_rows16/rms_rows/split_q/gate_attn/gr_*/gdn_* - grep
   clean), the saguaro-glm binary contains none of those symbols, and the HIP prefill consumers
   reference only `maya::prefill::{mmq,rdna4,Gemm,hipblaslt}` (defined in moe_mmq.cu /
   moe_fused_rdna4.cu / gemm.cu). But if any future consumer ever pulls kernels.cu.o into a link,
   every CUDA and HIP link breaks on the undefined mrope_table. The deletion follow-up (REPORT open
   question 3, REPORT:163-165) must delete or inline the dead kernels.cu functions and the mrope.hpp
   declarations in the same pass, or the trap stays armed. (With an empty exclusion list the symbol
   resolves again - the feature-OFF path is clean.)

4. **Leftover config naming excluded sources** - CMakeLists.txt:988-994 still passes
   `--use_fast_math` to the excluded native_bf16 / native_moe / native_router / native_rope /
   native_flash_attn (harmless no-op: properties on unbuilt sources are ignored), and the dead oracle
   parity loop at CMakeLists.txt:1008-1028 (the report cites ":999"; the `foreach` is at :1009) still
   names `native_*_parity` against bench/micro/*_parity.cpp files that do not exist - pre-existing,
   gated behind the two oracle cache paths, correctly left untouched and documented (REPORT:166-168).
   Both belong to the physical-deletion cleanup pass.

5. **Cosmetic** - cmake/glm_kernel_merge.cmake has no trailing newline; CMakeLists.txt:876-877 carries
   stray indentation on the first source line; minor line drift in the report's citations (use_legacy
   is exl3.cu:2989-3010, not 2985-3010; the oracle `foreach` is :1009, not :999).

## Re-verifications (independent of the report)

- **The 15 no-caller verdicts.** Repo-wide greps of every public symbol (src/ tests/ tools/ serve/
  wire/ bench/ engines/): the only hits are the eight gated harnesses, the inert flags above,
  comments, and engines/qfn - which is a separate engine with its OWN kernel tree
  (engines/qfn/src/kernels/cuda/ carries its own bf16_gemv.cu, native_bf16.cu, dequant_s2.cu,
  verify_kernels.cu; untouched by this diff). Spot-checks: live `s2_expert_grouped.cu` does not call
  dequant_s2 (comment-only mention, s2_expert_grouped.cu:310); the cross-engine `moe_combine` hits are
  each engine's own function with a different signature (hy4_kernels.cu:4212, mm3_kernels.cu:2889,
  ds4_kernels.cu:4191, prefill/kernels.cu:726) and the only caller of `maya::kernels::moe_combine` is
  the gated shared_expert_parity.cpp:449; verify_kernels.cu's public gdn_*/fetch_blobs/... have no
  callers, and tools/qfn_fit.py:149's "verify_kernels.cu:990" resolves to
  engines/qfn/src/kernels/cuda/verify_kernels.cu (it consumes SAGUARO_ARGMAX_ROWS_SM70 at :1051).
- **exl3_legacy kept - the design's one wrong verdict, corrected here, and the correction is
  verified.** exl3.cu:43-52 declares `maya::kernels::exl3::legacy::*`; the `EXL3_LEGACY` macro
  (exl3.cu:53-59) is called at exl3.cu:3110-3120 (prepare/several_ok/mv/...); `use_legacy()`
  (exl3.cu:2989-3010) selects them on every NVIDIA GPU below sm_80 (T4/sm_75 - a G3 gate host) or via
  `SAGUARO_GLM_EXL3_DECODE=legacy`; the legacy symbols are present in the built saguaro-glm (`nm`).
  Excluding exl3_legacy.cu would therefore break the CUDA link of every binary that pulls exl3.cu.o -
  the design's §3.4 "nothing" verdict missed the macro-based calls (its grep looked for direct
  callers). Keeping it is link-mandatory, not merely "may be faster"; the run records the correction
  in the shipped file (cmake/glm_kernel_merge.cmake:15-21) and the report (REPORT:49-56), and routes
  any removal to its own G3 arm (REPORT:157-160). This is the plan's keep-rule applied correctly.
- **The eight gated harnesses test only excluded-kernel functions** (includes/calls checked:
  bf16_gemv_parity, dequant_s2_parity, rope_parity, s2_gemv_parity, s2_gemv_q8_parity, s_gemv_parity,
  s_gemv_q8k_parity, shared_expert_parity). The only retained kernel any of them touches is
  quantize_act's `quantize_q8_K`, used solely as an input generator (s2_gemv_q8_parity.cpp) and still
  covered by the ungated quantize_act_parity. No test source was edited, no assertion weakened, no
  test flipped from answered to refused.
- **Builds + tests re-run** (CPU-only, CUDA_VISIBLE_DEVICES empty, TMPDIR=scratch, relative paths,
  one at a time):
  1. `ninja -C scratch/build-cpu`: no work to do at HEAD (rc 0); `ctest --test-dir
     scratch/build-cpu`: **112/112 passed** (76.5 s) - matches the report.
  2. `ninja -C scratch/build-cuda` (the `all` target): **227 steps, rc 0** - every engine executable
     (saguaro-glm, saguaro-ds4, saguaro-mm3, saguaro-hy4, saguaro-ik2, saguaro-ling, strata-device)
     links against the reduced library, a broader proof than the report ran. CMakeCache:
     CMAKE_CUDA_COMPILER=/usr/local/cuda-13.1/bin/nvcc (the plan-named nvcc),
     CMAKE_CUDA_ARCHITECTURES=75; build.ninja carries
     `--generate-code=arch=compute_75,code=[compute_75,sm_75]` (118 occurrences).
     `ar t scratch/build-cuda/libmaya_kernels.a`: exactly the 22 retained .cu.o + direct_file.cpp.o
     (37 - 15); `nm` on saguaro-glm: zero excluded-kernel symbols, exl3_legacy + glm/exl3 present.
  3. GPU-test configure (scratch/build-cuda-tests, configure + link only, nothing run): **194
     tests**, the eight gated harnesses absent from CTestTestfile.cmake, 17 test binaries built
     (15 link maya_kernels directly).
  4. The eleven EXCLUDE_FROM_ALL targets (CMakeLists.txt:755-836) are all built by name in
     scratch/build-cpu; none of the eleven links maya_kernels (absent from the 47-consumer list) -
     the report's "Not Run ... unrelated to this change" claim holds.
- **HIP**: the tree has no syntax-check seat (nothing in cmake/ or tools/hip/ checks without a
  toolchain) - the plan's "if the tree has one" is satisfied vacuously, and the HIP build + syntax
  check is correctly listed for the manager (REPORT:143-144).
- **Git hygiene**: two commits, named-path adds; no Co-Authored-By / Claude-Session / Assisted-by
  trailers (grep rc 1); no remote branch contains HEAD (not pushed); working tree clean. The
  force-add mechanism is verified: the main repo's gitdir info/exclude carries `REPORT-*.md` (a
  dummy `git check-ignore` matches it at line 28), consistent with the mechanism documented in
  ref/REPORT-p7-prep-glm-kernels.md:5-10.
- **Brief checklist**: no locks/threads/stdout changes (the diff has no C++); serve/qfn_engine.py and
  every generated file untouched (kernel_registry_generated.hpp, kernel_targets_generated.cmake not
  in the diff); no secrets and no out-of-repo paths in the committed content beyond the plan-named
  nvcc; feature-OFF reproduces the base build byte-for-byte.

## Plan conformance

The PLAN is prose (no numbered items); every requirement it states is listed below. All done. The two
design follow-ups the report names (physical deletion + flags; the registry data + unit 2) sit
outside this plan's own scope sentence and are recorded as follow-ups, not gaps.

| # | Plan requirement | Status | Where |
|---|------------------|--------|-------|
| 1 | Read ref/REPORT-p7-prep-glm-kernels*.md and the design it delivered (PLAN:3-4) | done | ref/REPORT-p7-prep-glm-kernels.md in tree; DESIGN copied to scratch/DESIGN-p7-glm-kernels.md and studied - its §3.4 list is the basis of the 15 |
| 2 | First half of the prep's list: each GLM kernel file that duplicates a shared kernel points at the shared one (PLAN:5-6) | done - `5520f9a521` | the 15 dead-closure files leave maya_kernels via cmake/glm_kernel_merge.cmake:26-44; every no-caller verdict re-verified independently (above) |
| 3 | Keep the GLM copy where the prep says it may be faster (PLAN:6) | done | glm_* family (DESIGN §3.1), the 2 prompt-registry variants (§3.2), glmd_* (§3.5) stay; exl3_legacy stays by this run's verified correction - the design's dead verdict is wrong and exclusion would break the CUDA link (exl3.cu:3110-3120) |
| 4 | No new env knob; one compile-time list the G3 can flip (PLAN:6-7) | done - `5520f9a521` | cmake/glm_kernel_merge.cmake is the one list; the diff adds no env knob; the per-file fallback is deleting one entry (R5) |
| 5 | CPU host build + ctest (PLAN:7) | done, re-run by reviewer | ninja no-op at HEAD; ctest 112/112 (76.5 s) |
| 6 | CUDA sm_75 build of saguaro-glm with the plan-named nvcc (PLAN:7-8) | done, re-run by reviewer | scratch/build-cuda: full `all` rebuild rc 0; sm_75 gencode verified; every engine exe links |
| 7 | HIP syntax check if the tree has one (PLAN:8) | done (vacuous) | no syntax-check seat exists (cmake/, tools/hip/); the HIP build + check is listed for the manager (REPORT:143-144) |
| 8 | No card runs (PLAN:8) | done | no GPU test binary run (report and this review); the GPU-owed list is REPORT:141-153 |
| 9 | REPORT: what switched, what stayed and why, the preregistered G3 (arms, prompt lengths, pass bar) (PLAN:9-10) | done - `3302c07143` | REPORT:12-69 (switched/stayed + why), REPORT:105-139 (G3: arms, prompt lengths, 0.95 bar both hosts, per-file fallback, graph-seam parity gate); matches DESIGN §4 (:219-258); every named test path exists |
| 10 | Named paths, plain commit messages, no attribution lines, no push (PLAN:10) | done | two named-path commits; no trailers; HEAD is on no remote branch |
| 11 | Follow-ups outside this plan's scope sentence: physical deletion of the 15 files + the inert flags, the registry data and unit 2 (DESIGN §5) | out of this plan's scope | the plan's list-seam mechanism and its "stays in models/glm until the card G3 decides" rule place these after the card batch; recorded in REPORT open questions 2-3 (REPORT:161-165) and GPU-owed (REPORT:150-153) - the deletion pass must also resolve nit 3 (prefill/kernels.cu + mrope.hpp) |

GPU tests owed to the manager (none run here, per the brief): the HIP build + syntax check of the
reduced maya_kernels; the clean stamped baseline capture on mangonel + mortar (the RDNA4 GLM baseline
is wholly new); the preregistered G3 arms on both hosts with the per-file fallback rule; the
graph-seam parity (glm_pack_graph_test, glm_layer_graph_test) and the retained parity harnesses on
card - this run proved compile + link only. Full list: REPORT:141-153.

Rules checked: none touched (the diff touches no SPEC or plan file; plans/arch-next/SPEC-saguaro.md
is not in this tree).