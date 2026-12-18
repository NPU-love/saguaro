# REVIEW-RESULT.md - p7-prep-glm-kernels (GLM kernels merge design), local agent review (second pass, post-fixes)

VERDICT: MERGE-WITH-NITS

Scope reviewed: `git diff 0befbe9e0d7daaf3f13a1dc551460d29534b091e..HEAD` on branch
saguaro/q1-p7-prep-glm-kernels - nine commits, four markdown files and nothing else:
DESIGN-p7-glm-kernels.md (128fcf88f5, 359 lines then 371 after the fixes),
REPORT-p7-prep-glm-kernels.md (b610987449 + f0b9848584, force-added), the first review
(ea983865b4, FIX-FIRST with F1-F5), the five fix commits (9a28a78d23 / 39668adde8 / 4a147757c9 /
5e52e759b9 / f0b9848584, one per finding) and FIX-REPORT.md (c96863ba46). Design-only task: no
code, CMake, generated file, test or serve/qfn_engine.py change anywhere in the diff; feature-OFF
byte-identity holds trivially (no code paths); no new locks, threads or stdout. The plan names no
test module; I ran no tests and no GPU work either. This pass re-verifies every fix and re-runs
the load-bearing checks of the first review independently.

## The five first-pass findings: all fixed, all re-verified in this tree

### F1 (blocking) - `exl3_legacy.cu` misclassified dead - FIXED (9a28a78d23), verified

- The live evidence chain checks out exactly: `src/kernels/cuda/exl3.cu:44-52` declares the
  headerless `maya::kernels::exl3::legacy` API inside the .cu (include/maya/kernels/exl3.hpp has no
  `legacy` mention - the headerless claim holds); `:53-58` defines `EXL3_LEGACY` /
  `EXL3_LEGACY_MOE`; the six dispatch sites are exactly `:3110` (prepare), `:3115` (several_ok),
  `:3120` (mv), `:3311` (moe_gate_up), `:3340` (moe_down), `:3352` (win_experts);
  `use_legacy()` (`exl3.cu:2989-3009`) picks v1.1.8's kernels on every NVIDIA GPU with
  `cudaDevAttrComputeCapabilityMajor < 8` (sm_75 T4 = mangonel, the G3 gate host) and on any GPU
  under `SAGUARO_GLM_EXL3_DECODE=legacy` (`c = v=="legacy" ? 1 : ... : major < 8 ? 1 : 2`).
- The fix's DESIGN changes are in place: §3.3's exl3 row now merges `exl3_legacy.cu` (1092) **as a
  pair** with `exl3.cu` and records the declaration/macro/dispatch cites and the link-break
  consequence; §3.4 drops the row and carries a correction note; the dead closure is **15 files /
  2998 lines** in both §3.4's total and unit 1's delete list, and unit 1 states explicitly that
  `exl3_legacy.cu` is NOT deleted. Arithmetic re-verified: all 15 dead-file line counts match
  `wc -l` exactly and sum to 2998; 2998 + 1092 = 4090; `exl3_legacy.cu` is 1092 lines and is in
  `maya_kernels` (CMakeLists.txt:739), so deleting it would indeed break the library's CUDA link.
- The requested re-run of the macro-name / headerless-API grep over the other 15 files: I re-ran it
  myself (every exported symbol of each dead file grepped across src/). Result matches
  FIX-REPORT:11-36 - no live production reference to any of the 15. The only hits are the parity
  harnesses the table lists, the inert CLI flags' parse sites, and engine-local same-name functions
  that are not callers: DS4's `moe_combine` (src/ds4/ds4_kernels.cu:4548) has signature
  `(float* acc, const float* y, const int* pos, const float* w, int T, int k, int r0, int r1, int
  dim, cudaStream_t s)` vs shared_expert.hpp:98's `(const float* parts, const float* weights, ...)`
  - a different function; hy4's `attend` (src/hy4/hy4_model.cu:6900) and glm's `gf::mla_attend`
  (src/core/glm_window.cu:548) are likewise not native_flash_attn.cu's `attend`. No further
  misclassification found. The pair's BLD-4 claim also holds: exl3.cu/exl3_legacy.cu carry only
  platform/target defines (`MAYA_USE_HIP`, `__CUDA_ARCH__ >= 800` -> EXL3_TC, `__GFX11__/__GFX12__`
  -> EXL3_DOT2), no per-model defines.
- One residual inaccuracy, recorded as N1 below (non-blocking, safe direction).

### F2 (minor) - MoeWin "used only by DS4" - FIXED (39668adde8), verified

- GLM's own calls verified at the exact cites: `gf::moe_win_group` at src/core/glm_window.cu:800
  and src/core/glm_rows.cu:854; `gf::moe_win_experts` at glm_window.cu:858 and glm_rows.cu:890.
  DS4's six cites verified too (src/ds4/ds4_model.cu:18116, 18124, 18657, 18665, 28402, 28412 -
  all `gf::MoeWin`/`gf::moe_win_group`). DESIGN:107 now calls it "a GLM decode mechanism both
  engines call", which strengthens the stays-whole verdict. No fate change. Correct fix.

### F3 (nit) - inert-flag enumeration - FIXED (4a147757c9), verified

- All six flags verified inert in the same pattern - each appears in src/program/generate.cpp
  exactly twice (field declaration + parse assignment) and nowhere else in src/:
  `--native-bf16` (:114/:6037), `--native-bf16-extra` (:115/:6038), `--native-moe-combine`
  (:117/:6040), `--native-flash-attn-short` (:119/:6042), `--native-rope` (:122/:6045, help :396),
  `--native-router` (:124/:6047). A repo-wide grep for any other read of the six `o.*` fields finds
  none. DESIGN §3.4 and unit 1 now list six with the parse range 6037-6047. The coder's extra find
  (`--native-router`, which the first review had missed) is real and correctly added.
  FIX-REPORT:54-57's note that the other write-only `o.native_*` fields (ple_key, gdn, qsa_*,
  preset, head_gguf) were deliberately left out of the deletion list is the right call - they are
  not tied to the §3.4 dead files, and widening the list is the manager's decision.

### F4 (nit) - §1.1 glmd_* implication - FIXED (5e52e759b9), verified

- The `maya_kernels` list (CMakeLists.txt:705-741) carries exactly 7 `glm_*` files (glm_hc,
  glm_kda, glm_ffn, glm_dsa, glm_fast, glm_batch, glm_kv_stream) and zero `glmd_*`;
  `glmd_dec.cu`/`glmd_batch.cu` are saguaro-ling sources at CMakeLists.txt:1758, linked at :1773.
  DESIGN:33-36 now says the files live in the directory but are **not** in `maya_kernels`, with the
  cross-reference to §3.5. Correct.

### F5 (nit) - REPORT's info/exclude line cites - FIXED (f0b9848584), verified

- REPORT:5-10 no longer cites info/exclude line numbers; the mechanism claim is kept and now states
  why the numbers are not citable from a linked worktree and what corroborates it (this file's
  force-add plus precedents b70a4af776 / 3bcd9c2af7 / b07ca3e4cc / 012ed94f2c). No content or fate
  change. Acceptable as fixed.

## New findings (this pass)

### N1 - nit: DESIGN:150 says exl3_legacy.cu "implements the six symbols" - it implements seven

- `exl3_legacy.cu` defines seven symbols of the legacy namespace: `launch_errors` (:892),
  `prepare` (:894), `several_ok` (:900), `mv` (:902), `moe_gate_up` (:1013), `moe_down` (:1038),
  `win_experts` (:1049). The six DESIGN cites are the macro-dispatched ones; the seventh,
  `launch_errors`, is called directly at exl3.cu:3103 (`return g_launch_errors.load(...) +
  legacy::launch_errors();`, inside `#if !defined(MAYA_USE_HIP)`), not through a macro.
- Impact: none on any verdict - the error is in the safe direction (deleting exl3_legacy.cu would
  leave SEVEN unresolved references in the CUDA build of `maya_kernels`, not six; the file is more
  live than stated, not less). The first review's own text carried the same count (its cite list
  skipped :892), and the fix faithfully copied it; the operative instructions (unit 1 does not
  delete the file; the pair merges; re-run the usage grep before deleting) are unaffected. A
  one-word doc correction ("seven symbols, six dispatched via the macros and `launch_errors` at
  exl3.cu:3103 directly") in any future commit on this branch is sufficient; not a merge blocker.

## Observations (not findings)

- O1: DESIGN:359-361 / REPORT's open question 5 give "iq_kernels 7173 vs 1361, native_mmvq 3575
  vs 1493, sampler 1394 vs 746" - the numbers are exact (maya side: iq_kernels 1361, native_mmvq
  1493, sampler 746; QFN side: 7173 / 3575 / 1394) but the parenthetical lists the QFN number
  first while the sentence opens "src/kernels/cuda/ and engines/qfn/src/kernels/cuda/", which
  reads maya-first. Purely a reading-order ambiguity; "the QFN side has evolved further" is
  consistent with the actual sizes. The 27 same-named-file count itself verified independently
  (27 files in common between the two directories).
- O2: the fix commits are each docs-only, one finding per commit, matching their messages;
  `git diff --check` is clean; no attribution lines in any of the nine commits; no secrets and no
  absolute out-of-repo paths in any of the four files (the only out-of-tree references are to
  files the design says it did NOT read - ref/live-stack-notes.md, confirmed absent from the
  worktree, and plans/arch-next/, confirmed absent).

## What was re-verified this pass (beyond the fixes)

- Fate-table arithmetic beyond F1: §3.1's seven glm files (7645/3211/215/214/209/33/183), the six
  headers (949/778/441/169/127/92), §3.2's moe_mmq.cu (338) and moe_fused_rdna4.cu (833), §3.5's
  five glmd files (1984/687/96/80/32), §3.6's gemm.cu (444) / kernels.cu (750) /
  ggml_cuda_host.cu (232), router_sigmoid.cu (95) - all exact against `wc -l`. The 8 exclusive
  parity harnesses named in §3.4/unit 1 all exist under src/kernels/.
- §1.1 build claims: maya_kernels linked by maya_engine (CMakeLists.txt:868), maya-ds4 (:1042),
  saguaro-ling (:1773); NOT by maya-mm3 (:1253), maya-hy4 (:1278), saguaro-ik2 (:1550) - those
  three link only maya_kernels_cpu. MAYA_PREFILL_MMQ option + HIP requirement at :84-92.
  "THE QWEN DRIVER IS GONE." at src/program/generate.cpp:6239; the glm-pack path at :6191-6192.
  s2_expert_grouped.cu contains no `dequant_s2` reference at all (the §3.4 orphan warning's premise
  holds).
- §1.2 selection claims: MlaAttnPath f16q/wmma2/f32 + the three switches and the arch defaults
  (gfx12/gfx1151 -> wmma2, other gfx11 -> f16q, mfma opt-in for gfx942/gfx950) at
  src/core/glm_prefill.cu:176-182, :236-240; `mla_decode_v70` declared include/maya/kernels/
  glm_batch.hpp:122, used glm_fast.cu:6676; MoeWin struct include/maya/kernels/glm_fast.hpp:413+,
  `moe_win_group` kernels at glm_fast.cu:7257/7294.
- §1.3 registry claims: branch saguaro/q1-p6-kernel-registry exists; its
  tools/gen_kernel_registry.py is 601 lines and QFN-pinned (`TS.load("qfn")` at :166);
  include/saguaro/config/kernel_registry_generated.hpp absent here; tools/tuning_schema.py in-tree;
  tuning/glm.toml has zero `[[row]]` entries (:606 says "No [[row]] entries: nothing to move yet").
- §4 G3 preregistration: g3.py `--g3-rounds` default 2 and `--g3-tolerance` default 0.05
  (tools/gate/g3.py:22-23, 67-68), round-robin alternation, and the COVERAGE map (g3.py:48-60)
  matches §4.1's measured (decode 1/2/4, 8K read) / not-yet (32K read, TTFT under load,
  decode-during-65K-read, lone chat, resume, edits) split exactly. All 12 bench/test files named
  in §4.3 exist, including tests/glm_mv_nt_test.cu's `--bench` and SAGUARO_GLM_MV_GENERIC
  (:5-6, :224, :288). docs/SPEEDS.md:8 carries the 4x T4 17.3/364 Maya-L cell; the :11 RX 9070 XT
  row's GLM column is empty - "the RDNA4 baseline is wholly new" holds.
- KDA_GRAPH answer: DIVERGENCE.md item 15 (:117-120, the `SAGUARO_GLM_KDA_GRAPH=0` pin, flat
  14.8-16.5 tok/s on T4); `kda_graph_wanted()` at src/core/glm_fast_path.cu:8642-8655 (on in CUDA
  unless DEFER_CPU, off in HIP unless =1); `kda_graph_on` at src/core/glm_fast_state.hpp:1109; the
  weak `glmf_launch_hook` at glm_fast.cu:7453 (with :7457/:7466 uses; :12 is its cstring-include
  note); bench/results/2026-11-02-4gpu-4x128k/README.md:21 ran with `MAYA_GLM_KDA_GRAPH=1`;
  docs/SETTINGS.md:85 carries the #795 "+8-9% on 3x V100 + RTX 3060" figure. The answer (graph
  path and live pin untouched; merged kernels stay capture-compatible, gated by the two graph
  parity tests; G3 runs under the pin; graph-on optional, never in the bar) is sound.
- glmd_* scope: referenced only from src/ling (ling_model.cu, ling_kernels.cu); ling_model.cu:17
  includes glm_batch.hpp; `gb::` is `maya/platform/give_back` (ling_model.cu:2771) - the
  namespace-collision note holds.
- ref anchors quoted accurately: ref/ARCH-saguaro.md:1098 (the GLM "kernels merge first (A9 2.1,
  speed risk)" row), :398-400 (CFG-4/CFG-5), :997-1000 (BLD-4); ref/PLAN-migration.md:276 (P7
  row), :284-289 (per-engine exit incl. "per-model kernel copies on saguaro_kernel_variants or
  templates"), :359 (R5).
- Diff hygiene: `git diff --check` clean; the worktree is clean (scratch/gen_kernel_registry_p6.py
  exists and is ignored by .gitignore:22, matching REPORT:76); no secrets, no out-of-repo paths,
  no attribution lines; no code/CMake/generated-file/test change anywhere in the range.

## Plan conformance

The plan names no PLAN-UPDATE or RCA as binding. Its required items:

| # | PLAN item | Status |
|---|---|---|
| 1 | Each GLM kernel file -> shared-kernel merge, registry variant, or stays in models/glm, with why | done (128fcf88f5, DESIGN §3; the F1 misclassification corrected in 9a28a78d23 - exl3_legacy.cu now merged as a pair with exl3.cu, dead closure 15/2998, re-grepped) |
| 2 | Preregistered G3 per merged kernel: which bench, which shapes, the pass bar (no slower than today on T4 sm_75 and RDNA4), runnable as written by a later card batch | done (128fcf88f5, DESIGN §4 - verified against g3.py's rounds/tolerance/COVERAGE, SPEEDS.md and every named bench/test file) |
| 3 | The units in order (2 L), what each deletes, the KDA_GRAPH question (live GLM config pins SAGUARO_GLM_KDA_GRAPH=0) | done (128fcf88f5, DESIGN §5; unit 1's delete list corrected by 9a28a78d23; the KDA_GRAPH answer verified against DIVERGENCE.md item 15 and the code) |
| 4 | Write DESIGN-p7-glm-kernels.md (committed) | done (128fcf88f5, named-path add; fixes 9a28a78d23/39668adde8/4a147757c9/5e52e759b9) |
| 5 | REPORT-p7-prep-glm-kernels.md: what was read, open questions (plan says "untracked") | done (b610987449 + f0b9848584) - committed rather than left untracked because the task brief required committing, disclosed in the report itself with house precedent (b70a4af776/3bcd9c2af7/b07ca3e4cc/012ed94f2c); both required sections present |
| 6 | "No code changes" (plan line 11) | done - the whole range is four markdown files; no code, CMake, generated file, test or serve/qfn_engine.py touched |

Every item done, none skipped or handed back; no test was changed from answered to refused or any
assertion weakened (the branch changes no test at all). The verdict is MERGE-WITH-NITS on the
single residual doc nit N1 - a symbol-count approximation in a design paragraph whose verdict is
unaffected and in the safe direction - not on any conformance gap.

## GPU work owed to the manager

Unchanged from REPORT's list, restated per the brief (this review and the fixes ran no GPU, no
engine, no nvidia-smi; the F1 fix only shrinks the deletion scope and owes no additional card
work):

1. Clean stamped baseline capture (PERF-8) on mangonel (4x T4 sm_75, locked) and mortar (RX 9070
   XT gfx1201, clocks recorded; attempt the amdgpu power lock) under the live GLM config including
   the `SAGUARO_GLM_KDA_GRAPH=0` pin - the RDNA4 GLM baseline does not exist today and is the hard
   prerequisite for the RDNA4 arm of the bar.
2. CUDA + HIP builds of the reduced `maya_kernels` after the corrected unit 1 (15-file dead
   closure; `exl3.cu` + `exl3_legacy.cu` kept as a pair) - the link check F1 is about.
3. Graph-seam parity on card under the live pin: tests/glm_pack_graph_test.cpp (192 logit rows
   bit-identical on/off) and tests/glm_layer_graph_test.cu.
4. The §4.3 preregistered G3 arms on both hosts (glm_attn_bench + glm_prefill_attention +
   glm_prefill_probe; prefill_fused_bench + prefill_mmq_parity + prefill_fused_parity +
   glm_mmq_glu_test; glm_mv_bench/glm_mv_nt --bench; engine decode 1/2/4 + 8K read arms), with the
   0.95 bar and the per-file R5 fallback rule applied; not-yet COVERAGE arms reported as gaps.

Rules checked: none touched (the diff changes no SPEC file - four markdown docs only); the rules
the design's content implements/conforms to are BLD-4 and CFG-5 (ref/ARCH-saguaro.md:398-423,
:997-1009), the P7 exit criteria and R5 per-file fallback (ref/PLAN-migration.md:276, :284-289,
:359), PERF-8 stamped baselines and the G3 gate mechanics (tools/gate/g3.py); the brief's
plans/arch-next/SPEC-saguaro.md path is absent from this worktree (no plans/ directory here -
disclosed in DESIGN §0/§6.1 and correctly handled); review_lint OK.

Review hygiene: REVIEW-RESULT.md is the only file written and committed (named-path add); no code
edited; no test modules run (the plan names none); no GPU, no engine, no nvidia-smi; no path
outside the worktree; no sub-agents; no questions asked; relative paths only; no cd .., no git
stash, no git add -A; no attribution lines.