# FIX-REPORT.md - REVIEW-RESULT.md (FIX-FIRST) findings: what was changed

Branch saguaro/q1-p7-prep-glm-kernels, after ea983865b4 (the review). One commit per finding, then
this report. All fixes are documentation-only (the branch's deliverable is a design; no code, CMake,
generated file or serve/qfn_engine.py was touched). No GPU, no engine, no nvidia-smi; every fact
below was re-verified in this worktree with read-only greps/reads. No test modules were run - the
plan names none and the changes are docs.

## F1 - major (blocking): `exl3_legacy.cu` misclassified dead - FIXED (9a28a78d23)

Re-verified before fixing: src/kernels/cuda/exl3.cu:44-52 declares the headerless
`maya::kernels::exl3::legacy` API inside the .cu itself; :53-58 defines `EXL3_LEGACY` /
`EXL3_LEGACY_MOE`; six dispatch sites at exl3.cu:3110/3115/3120/3311/3340/3352; `use_legacy()`
(exl3.cu:2989-3009) returns true on every NVIDIA GPU with compute-capability major < 8 (so on
mangonel's sm_75 T4, the G3 gate host) and on any GPU under `SAGUARO_GLM_EXL3_DECODE=legacy`. The
review's diagnosis is exactly right: an include-grep cannot see a headerless API, and the macro call
sites were not grepped.

Changed in DESIGN-p7-glm-kernels.md:

- §3.3: `exl3_legacy.cu` (1092) now merges **as a pair with `exl3.cu`** (the review's first option;
  the legacy kernels are exl3's own decode fallback, dispatched from inside exl3.cu, so splitting
  them across fates would break the pair's BLD-4 story). The row records the declaration, macro and
  dispatch line cites, the `use_legacy()` selection rule, and that deleting it breaks the CUDA link
  of `maya_kernels`. §3.3's intro notes the pair is the one exception to "all single sources".
- §3.4: the `exl3_legacy.cu` row is removed; a correction note records the misclassification, the
  macro-name grep that found it, and that the same grep was re-run over the other 15 files.
- Totals: dead closure is now **15 files / 2998 lines** (4090 - 1092) in both §3.4 and unit 1's
  delete list; unit 1 states explicitly that `exl3_legacy.cu` is not deleted. The 8 exclusive parity
  harnesses are unchanged (exl3_legacy had none listed).

Re-ran the macro-name / headerless-API grep over the other 15 dead-closure files (the review's
requested re-check): no live production reference to any of them - the only hits are from the dead
files themselves, comments, DS4's own local `moe_combine`-style names, and the inert CLI flags. No
further misclassification found. (Also noticed src/mm3/mm3_exl3.cu carries its own exl3 copy with
the macros stubbed to `(void) 0` - consistent, MM3 does not link `maya_kernels`.)

## F2 - minor: MoeWin "used only by DS4" false - FIXED (39668adde8)

Re-verified: GLM itself calls `gf::moe_win_group` at src/core/glm_window.cu:800 and
src/core/glm_rows.cu:854, and `gf::moe_win_experts` at glm_window.cu:858 and glm_rows.cu:890. DS4
uses it too (gf::MoeWin/gf::moe_win_group at src/ds4/ds4_model.cu:18116,18124,18657,18665,28402,
28412); the old cite ds4_model.cu:65 was a header include, not a use. Reworded §3.1's glm_fast.cu
row: the touchpoint is a GLM decode mechanism both engines call, which strengthens the stays-whole
verdict. No fate change (glm_fast.cu stays whole either way).

## F3 - nit: inert-flag enumeration incomplete - FIXED (4a147757c9)

Added `--native-rope` as the review found (field src/program/generate.cpp:122, parsed at :6045,
never read; help line :396). While re-verifying the class I found a second omission the review did
not list: `--native-router` (field :124, parsed at :6047, never read) maps to dead
`native_router.cu` - same pattern, so it is recorded too. The dead-table rows for native_rope.cu /
native_router.cu no longer say "survives only on: nothing", and §3.4 + unit 1 now say **six** inert
flags with the parse-site range. Verified while doing this: every other `o.native_*` field in
generate.cpp (ple_key, gdn, qsa_indexer, qsa, ple_postops, preset, head_gguf, dense_gguf) is also
write-only, but those flags are not tied to the §3.4 dead files by the review's mapping and are
left out of the deletion list - widening it is the manager's call, not this fix's.

## F4 - nit: §1.1 implies glmd_* is in maya_kernels - FIXED (5e52e759b9)

Re-verified: the `maya_kernels` list (CMakeLists.txt:705-741) contains 7 `glm_*` files and zero
`glmd_*`; glmd_dec.cu/glmd_batch.cu are sources of the saguaro-ling executable
(CMakeLists.txt:1758, link line :1773), matching §3.5. The §1.1 bullet now says the files live in
`src/kernels/cuda/` but are not in `maya_kernels`, cross-referencing §3.5.

## F5 - nit (observation): REPORT's info/exclude line numbers unverifiable - FIXED (f0b9848584)

The line-number cites (info/exclude:28 + :1765) are dropped from REPORT-p7-prep-glm-kernels.md's
force-add note - the exclude lives in the main repo's gitdir, outside this linked worktree, and the
review's rules forbid leaving the worktree to check. The mechanism claim is kept, now stating why
the numbers are not citable and what corroborates the mechanism (this file's force-add plus the
precedent force-added REPORT commits b70a4af776 / 3bcd9c2af7 / b07ca3e4cc / 012ed94f2c). No content
or fate change.

## Not fixed / not applicable

None. Every finding is addressed; F5's underlying observation (the mechanism itself) needed no
change because the review corroborated it.

## Tests and GPU work

- Tests run: none. The plan names no test module; all changes are markdown. No CUDA/HIP build was
  run (nothing code-side changed), and no engine or nvidia-smi was touched.
- GPU work owed to the manager (unchanged from REPORT-p7-prep-glm-kernels.md, restated here per the
  brief; the F1 fix only shrinks the deletion scope and owes no additional card work):
  1. Clean stamped baseline capture on **mangonel** (4x T4 sm_75) and **mortar** (RX 9070 XT
     gfx1201) under the live GLM config, including the `SAGUARO_GLM_KDA_GRAPH=0` pin - the RDNA4 GLM
     baseline is wholly new and a hard prerequisite for the G3 bar (§4.2).
  2. CUDA + HIP builds of the reduced `maya_kernels` after the corrected unit 1 (15-file dead
     closure; `exl3.cu` + `exl3_legacy.cu` kept as a pair) - the link check the review's F1 is about.
  3. Graph-seam parity tests under the KDA_GRAPH pin: tests/glm_pack_graph_test.cpp (192 logit rows
     bit-identical on/off) and tests/glm_layer_graph_test.cu.
  4. The §4.3 G3 arms on both hosts (glm_attn/prefill_attention, prefill_fused/mmq parity+bench,
     glm_mv benches, engine decode 1/2/4 + 8K read arms) with the 0.95 bar and the per-file R5
     fallback rule.