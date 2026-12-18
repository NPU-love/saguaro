# REVIEW-RESULT.md - p7-prep-glm-kernels (GLM kernels merge design), local agent review

VERDICT: FIX-FIRST

Scope reviewed: `git diff 0befbe9e0d7daaf3f13a1dc551460d29534b091e..HEAD` on branch
saguaro/q1-p7-prep-glm-kernels - two commits, two new files, +485/-0, nothing else:
DESIGN-p7-glm-kernels.md (128fcf88f5, 359 lines) and REPORT-p7-prep-glm-kernels.md (b610987449,
126 lines, force-added). Design-only task: no code, CMake, generated file, test or
serve/qfn_engine.py change; feature-OFF byte-identity holds trivially (no code paths); no new
locks, threads or stdout. The plan names no test module and REPORT says "Tests run: None" -
consistent; I ran no tests and no GPU work either.

Why FIX-FIRST: the deliverable's fate table classifies a live production kernel as dead and
unit 1 schedules it for deletion (F1). That file is the v1.1.8 decode path on the T4 gate host
(mangonel, sm_75) and on any `SAGUARO_GLM_EXL3_DECODE=legacy` GPU; executing unit 1 as written
breaks the CUDA link of `maya_kernels` and removes a live path the design's own G3 bar runs
on. The rest of the design is well-grounded - every line count, the G3 preregistration, the
KDA_GRAPH answer, the registry claims and the dead-closure greps re-verified (below) - but a
unit plan that deletes live code cannot be carried into implementation.

## Findings

### F1 - major (blocking): `exl3_legacy.cu` is live; DESIGN §3.4 lists it dead and unit 1 deletes it

- DESIGN-p7-glm-kernels.md:171 (§3.4 table): "`exl3_legacy.cu` (1092) | nothing (uses exl3
  internally; no caller)". DESIGN-p7-glm-kernels.md:270-271 (unit 1): "Deletes: the §3.4
  dead closure - 16 files / 4090 lines...".
- Reality: `src/kernels/cuda/exl3.cu:44-50` declares the headerless `maya::kernels::exl3::legacy`
  API, `exl3.cu:53-58` defines the `EXL3_LEGACY` / `EXL3_LEGACY_MOE` dispatch macros, and six
  production call sites dispatch through them: `exl3.cu:3110` (prepare), `:3115` (several_ok),
  `:3120` (mv), `:3311` (moe_gate_up), `:3340` (moe_down), `:3352` (win_experts).
  `use_legacy()` (`exl3.cu:2989-3009`) returns true on every NVIDIA GPU with compute capability
  major < 8 - sm_75 T4 is mangonel, the G3 gate host - and on any GPU when
  `SAGUARO_GLM_EXL3_DECODE=legacy`. `src/kernels/cuda/exl3_legacy.cu:34,894,900,902,1013,1038,1049`
  implements the six symbols.
- Consequence if unit 1 runs as written: the CUDA build of `maya_kernels` fails to link (six
  unresolved `legacy::` references from exl3.cu), the live v1.1.8 decode path on the gate host
  (and on DS4's pre-sm_80 cards - exl3.cu is shared with ds4/mm3 per DESIGN:147) is removed, and
  the documented A/B switch breaks. This is exactly the regression class R5 and the per-file
  fallback rule exist to prevent.
- Why it was missed: DESIGN:41-44 says verification was "header-include grep ... plus a
  function-name grep for the headerless `.cu`-only files" - exl3_legacy.cu is headerless and its
  API is declared inside exl3.cu behind macros, so an include-grep finds nothing and the macro
  call sites were not grepped. DESIGN:192-194 already tells the implementer to re-run the usage
  grep before deleting, but the committed verdict is wrong and is what the implementation unit
  will follow.
- Fix: reclassify `exl3_legacy.cu` - merge it as a pair with `exl3.cu` (§3.3's exl3 "merges
  as-is" at DESIGN:147 must keep the legacy dispatch intact) or let it stay in models/glm; the
  dead closure shrinks to 15 files / 2998 lines; update §3.4's total and unit 1's delete list.
  I re-ran the include and function-name greps over the other 15 files and found no live
  production reference for any of them (references are only from the dead files themselves and
  the parity harnesses, plus the four inert flags), so exl3_legacy.cu appears to be the single
  misclassification - but the same macro-name grep should be re-run as part of the fix.

### F2 - minor: the MoeWin "used only by DS4" claim is false - GLM itself calls it

- DESIGN:105 (§3.1, glm_fast.cu row): "Its one cross-engine touchpoint is
  `MoeWin`/`moe_win_group`/`moe_win_experts` ... used only by DS4 (src/ds4/ds4_model.cu:65,...)".
- GLM calls the mechanism itself: `gf::moe_win_group` at src/core/glm_window.cu:800 and
  src/core/glm_rows.cu:854; `gf::moe_win_experts` at glm_window.cu:858 and glm_rows.cu:890.
  DS4 does use it too (src/ds4/ds4_model.cu:18116,18124,18657,18665,28402,28412; note :65 is a
  header include, not a use). The verdict is unaffected - glm_fast.cu stays whole either way,
  and GLM's own use strengthens that - but the rationale mischaracterizes a GLM decode
  mechanism as a DS4-only add-on. Reword; no fate change.

### F3 - nit: the inert-flag enumeration misses `--native-rope`

- DESIGN:180 (§3.4): `native_rope.cu` "Survives only on: nothing". DESIGN:271-273 (unit 1)
  deletes "the four inert CLI flags".
- `--native-rope` exists and is inert in the same pattern: field src/program/generate.cpp:122,
  parsed at :6045, `o.native_rope` never read anywhere. It maps to the dead native_rope.cu, so
  unit 1 should delete or record it with the other four (or say why it stays). Behaviorally
  neutral either way; the enumeration is just incomplete.

### F4 - nit: §1.1's bullet implies the `glmd_*` files are in `maya_kernels`

- DESIGN:33-34: "src/kernels/cuda/ - the `maya_kernels` static lib: 7 `glm_*` files, 5 `glmd_*`
  files (Ling's), ...". The `glmd_*` files live in that directory but are NOT in the
  `maya_kernels` list (CMakeLists.txt:705-741); they compile into the saguaro-ling target
  (CMakeLists.txt:1758 sources, :1773 link line). §3.5 states this correctly ("compiled into
  ling's exe"); the §1.1 bullet should say the same so unit 2's CMake work is not confused.

### F5 - nit (observation): the REPORT's info/exclude line numbers are not verifiable from inside this worktree

- REPORT:5-6 cites "info/exclude:28 + the name entry at :1765". `.git` here is a file (linked
  worktree) and the exclude lives in the main repo's gitdir outside the worktree, so the line
  numbers cannot be checked without leaving the worktree (which this review forbids). The
  mechanism itself is corroborated: this REPORT was force-added, and the cited precedents
  3bcd9c2af7 / b07ca3e4cc / 012ed94f2c (plus b70a4af776) are all committed force-added
  REPORT-*.md. Non-blocking.

## What was verified and found correct

- Diff scope: exactly the two named-path doc adds; `git diff --check` clean; no secrets; no
  out-of-repo paths in the diff; no attribution lines in either commit; the worktree is clean
  (scratch/gen_kernel_registry_p6.py exists but is ignored, matching REPORT:74).
- Fate-table arithmetic: all 30 file line counts match `wc -l` exactly; the 16-file dead total
  is exactly 4090 lines (2998 after the F1 fix).
- The other 15 dead-closure files: header-include and function-name greps find references only
  from the dead files themselves and the parity harnesses; the four listed flags
  (generate.cpp:114-119, 6037-6042) are parsed but their `o.*` fields are never read;
  verify_kernels' `gdn_*` exports (include/maya/kernels/verify_kernels.hpp:25-40) have no
  callers in src/core, src/program or src/prefill; DS4's `moe_combine`
  (src/ds4/ds4_kernels.cuh:508) has a different signature from shared_expert.hpp:98 (the
  design's "local function" claim holds); s2_expert_grouped.cu does not call dequant_s2
  (comments only, as DESIGN:193-194 says).
- §1.1/§1.2 build and selection claims: maya_kernels list CMakeLists.txt:705-741; linked by
  maya_engine (:868), maya-ds4 (:1042), saguaro-ling (:1773); NOT by maya-mm3 (:1253), maya-hy4
  (:1278), saguaro-ik2 (:1550) - all three link only maya_kernels_cpu; MAYA_PREFILL_MMQ
  :84-92; "THE QWEN DRIVER IS GONE." at src/program/generate.cpp:6239; the glm-pack path at
  :6191-6194; MlaAttnPath + the three switches and arch defaults at src/core/glm_prefill.cu:176-182
  and :236-240; `mla_decode_v70` declared include/maya/kernels/glm_batch.hpp:122, used
  glm_fast.cu:6676; MoeWin struct include/maya/kernels/glm_fast.hpp:413-439, kernels
  glm_fast.cu:7257/7294.
- §1.3 registry claims: include/saguaro/config/ carries only tuning_table_generated.hpp
  (kernel_registry_generated.hpp absent, as claimed); branch saguaro/q1-p6-kernel-registry exists
  (local + remote); its tools/gen_kernel_registry.py is 601 lines and QFN-pinned (TS.load("qfn")
  at :166, tuning/qfn.toml at :283), consistent with unit 1's "extend with a family parameter";
  tools/tuning_schema.py is in-tree.
- §4 G3 preregistration: g3.py `--g3-rounds` default 2 and `--g3-tolerance` default 0.05
  (tools/gate/g3.py:22-23,67-68), round-robin alternation, and the COVERAGE map
  (g3.py:48-60) matches §4.1's measured/not-yet lists exactly; every bench/test named in §4.3
  exists - tests/hip/glm_attn_bench.cu, tests/hip/glm_prefill_attention.cpp,
  tests/hip/prefill_fused_bench.cpp, tests/hip/prefill_mmq_parity.cpp,
  tests/hip/prefill_fused_parity.cpp, tests/hip/glm_mv_bench.cu, tests/glm_prefill_probe.cpp,
  tests/glm_mmq_glu_test.cu, tests/glm_mv_bench.cu, tests/glm_mv_nt_test.cu (`--bench` and
  SAGUARO_GLM_MV_GENERIC verified at tests/glm_mv_nt_test.cu:5-6,224,288),
  tests/glm_pack_graph_test.cpp, tests/glm_layer_graph_test.cu; docs/SPEEDS.md:8 carries the
  17.3/364 T4 Maya-L cell and the :11 RX 9070 XT row has no GLM cell (the "baseline wholly new"
  claim holds).
- KDA_GRAPH answer: docs/DIVERGENCE.md:117-121 (item 15, the `SAGUARO_GLM_KDA_GRAPH=0` pin,
  flat 14.8-16.5 tok/s on T4); `kda_graph_wanted()` at src/core/glm_fast_path.cu:8642-8655
  (on in CUDA unless DEFER_CPU, off in HIP unless =1); `kda_graph_on` at
  src/core/glm_fast_state.hpp:1109; the weak `glmf_launch_hook` at src/kernels/cuda/glm_fast.cu
  :7453-7456 (line 12 is its cstring-include note); src/core/glm_layer_graphs.hpp present;
  bench/results/2026-11-02-4gpu-4x128k/README.md:21 ran with MAYA_GLM_KDA_GRAPH=1; the #795
  +8-9% figure is documented at docs/SETTINGS.md:85-86.
- tuning/glm.toml: zero `[[row]]` entries (the two grep hits are comments; :606 says "No [[row]]
  entries"); the class tree is identical to qfn.toml modulo the family name and QFN's rows -
  "reads as-is" holds.
- glmd_* scope: referenced only from src/ling (ling_model.cu, ling_kernels.cu);
  ling_model.cu:17 includes glm_batch.hpp; `gb::` is an alias of maya::platform::give_back
  (ling_model.cu:2771) - the namespace-collision claim holds.
- ref anchors quoted accurately: ref/ARCH-saguaro.md:1098, :398-400, :997-1000;
  ref/PLAN-migration.md:276, :284-289, :359.
- A9 absence disclosed correctly: `plans/` does not exist in this worktree (confirmed); the
  reconstruction-from-anchors posture and §6.1's caveat are the right handling.

## Plan conformance

The plan names no PLAN-UPDATE or RCA as binding. Its required items:

| # | PLAN item | Status |
|---|---|---|
| 1 | Each GLM kernel file -> shared-kernel merge, registry variant, or stays in models/glm, with why | done (128fcf88f5, DESIGN §3) - but the `exl3_legacy.cu` entry is factually wrong (F1): a live gate-host decode path classified dead |
| 2 | Preregistered G3 per merged kernel: which bench, which shapes, the pass bar (no slower than today on T4 sm_75 and RDNA4), runnable as written by a later card batch | done (128fcf88f5, DESIGN §4) - verified against g3.py, SPEEDS.md and every named bench/test file |
| 3 | The units in order (2 L), what each deletes, the KDA_GRAPH question (live GLM config pins SAGUARO_GLM_KDA_GRAPH=0) | done (128fcf88f5, DESIGN §5) - the KDA_GRAPH answer verified against DIVERGENCE.md item 15 and the code; unit 1's delete list inherits F1 |
| 4 | Write DESIGN-p7-glm-kernels.md (committed) | done (128fcf88f5, named-path add) |
| 5 | REPORT-p7-prep-glm-kernels.md: what was read, open questions (plan says "untracked") | done (b610987449) - committed rather than untracked, disclosed in the report itself (the task brief required committing; house precedent b70a4af776/3bcd9c2af7/b07ca3e4cc/012ed94f2c verified as force-added REPORT commits); both required sections present |

No item was skipped or handed back by the coder; the verdict is FIX-FIRST on F1's correctness
defect, not on a conformance gap.

## GPU work owed to the manager

Unchanged from REPORT's list (clean stamped baseline capture on mangonel + mortar under the live
config - the RDNA4 GLM baseline is the hard prerequisite; CUDA + HIP builds of the reduced
maya_kernels after the corrected unit 1; graph-seam parity tests under the KDA_GRAPH pin; the
§4.3 G3 arms on both hosts with the per-file fallback rule). This review ran no GPU, no engine,
no nvidia-smi. After the F1 fix the corrected unit 1 owes no additional card work - the
deletion scope only shrinks.

Rules checked: none touched (the diff adds DESIGN + REPORT only; no SPEC file changed); the rules
the design's content implements/conforms to are BLD-4 and CFG-5 (ref/ARCH-saguaro.md:398-423,
:997-1009), the P7 exit criteria and R5 per-file fallback (ref/PLAN-migration.md:276, :284-289,
:359), PERF-8 stamped baselines and the G3 gate mechanics (tools/gate/g3.py); the brief's
plans/arch-next/SPEC-saguaro.md path is absent from this worktree (no plans/ directory here);
review_lint OK.

Review hygiene: REVIEW-RESULT.md is the only file written and committed (named-path add); no code
edited; no test modules run (the plan names none); no GPU, no engine, no nvidia-smi; no path
outside the worktree; no sub-agents; no questions asked; relative paths only; no cd .., no git
stash, no git add -A; no attribution lines.