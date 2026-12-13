# REVIEW-RESULT - gfx12-q8-onecopy (the Q8 one copy made safe on RDNA4: opt-in, per-matrix, default off)

**Verdict: MERGE-WITH-NITS.**

Scope: `git diff cde67168cba1de508992100b75664a22f5af2f84..HEAD` (4 commits: `ef91731d47` the selection rules +
their test, `45e2c7a629` the wiring, `fac327253e` the SETTINGS.md row, `1aad3c0c33` the REPORT; 7 files, +400/-21),
read-only against PLAN-gfx12-q8-onecopy.md and REPORT-gfx12-q8-onecopy.md. **No correctness bug.** The change does
what the plan asks: the coverage inventory (DO 1) is real and I re-verified every row against the code; the
per-matrix one-copy decision is now safe on gfx12 by construction (DO 2) - every reader of the 50 dense Q8_0
matrices on HIP has a planes/packed path, and the one reader that does not (the opt-in prompt MMQ,
SAGUARO_DENSE_MMQ) keeps every matrix two-copy while it is on; and the gfx12 default stays OFF (DO 3), which the
plan allows because step 1 does not show unconditional full coverage. The feature-OFF path is byte-identical on
both backends (section 4, modulo NIT-2's log-ordering nuance). The plan's named off-card tests re-ran green here
(section 6). Two nit-level findings (section 7); nothing blocking.

## 1. The change, verified hunk by hunk

- **The decision, in one place** (`engines/qfn/include/strata/kernels/q8_one_copy_rule.hpp`): `q8_one_copy_model_ok`
  (:18-21) is unchanged; `q8_one_copy_prompt_safe` (:28-31) is inert on CUDA (`!hip` -> true) and false on HIP only
  while `dense_mmq[0] == '1'`; `q8_one_copy_matrix_ok` (:39-43) is `packable && one_copy_mode &&
  not_merged_parent && model gate && prompt guard` - with `hip` false exactly the condition native_dense.cpp used
  before. The guard's prefix-'1' parse matches the reader it guards (gemm.cu:1621-1622, `e && e[0] == '1'`) and the
  one-copy env convention elsewhere in the tree; it is conservative in the safe direction (it also fires on a HIP
  build without SAGUARO_PREFILL_MMQ, which never compiles the path - gemm.cu:1615 - forgoing the one copy, never
  risking it).
- **The HIP one-copy branch** (`engines/qfn/src/kernels/cuda/native_mmvq.cu:2404-2425`): was `return false`, now
  opt-in only - `SAGUARO_Q8_ONE_COPY` prefix-'1' AND `native_q8_0_packed_enabled()` (:2305-2311, the packed kernel
  must be the decode reader; on gfx12 that is the arch default, arch_defaults.cpp:41). The CUDA branch (:2417-2424)
  is untouched. Function-local static, thread-safe init (C++11), load is single-threaded.
- **The wiring** (`engines/qfn/src/core/native_dense.cpp`): `kHipBuild` from `SAGUARO_USE_HIP` (:43-51, the same
  define hc_q8_env() reads); the per-matrix decision at :395-397; a one-copy matrix's planes replace its GGUF
  upload 1:1 (:398-412, same `bytes`), its Pending carries no packed allocation (:416-419), so the second
  allocation (:420-437) runs only for two-copy packables; registration splits correctly - one-copy keys the planes
  pointer through `native_q8_0_planes_register` (:546-551, native_mmvq.cu:2427-2430, which registers the packed
  registry AND planes_only under the planes pointer), two-copy keys the GGUF pointer (:552-560). `packed_copies_`
  counts only the second allocations (:558), so `tensor_count()` stays right. The destructor unregisters every
  key, one-copy included (:268; native_mmvq.cu:2399-2402 erases both registries). The load log: HIP line
  (:584-588), CUDA line (:589-593), and HIP-only "asked for but no matrix took it" (:595-604) - all stderr, all
  single-threaded load.
- **The `M` in "N of M"** (:583, `packable_count = one_copy_count + packed_count`) is correct: every tensor that
  reaches the `packable` computation (:386-389; ineligible/out-of-range tensors never get there, :355-357) is
  either one-copy (continue at :418) or, if packable, gets a packed copy (:423-436, error on failure) - so
  M = the packable count, exactly as the comment says.
- **Docs** (`engines/qfn/include/strata/kernels/native_mmvq.hpp:125-134`, `docs/SETTINGS.md:2487`): both describe
  the HIP opt-in, the guard and the log line accurately; the old "false ... (HIP, ...)" sentence is gone, as the
  report says.

## 2. The coverage table and the bitwise proof (report §2, §5) - re-verified against the code

Every row of the report's §2 table checks out at the cited lines:

- **Row 1-2, decode** - layer.cpp:206-207 (`native_mmvq`, ncols 1) and verify.cpp:1320 (`mmvq_columns`) +
  :1745/:1747, :1758/:1760 (the nm/mm lambdas) -> native_mmvq case 8 (native_mmvq.cu:3352) ->
  `native_q8_0_mmvq` (:3273) -> `q8_packed_mmvq` (:2123) -> `native_q8_0_packed_kernel` (:2037-2093, HIP's
  streaming load at :2027-2031). The registry holds the matrix either way (two-copy: GGUF pointer -> packed copy;
  one-copy: planes pointer -> planes), so one copy changes nothing here - and the kernel is the very one 1.3.7's
  gfx12 default already ships (the bitwise-equal-by-construction property at :2016-2026; CHANGELOG.md:42-43
  "measured these token-for-token identical"). `ncols > 8` throws on both layouts (packed :2163, `small_mmvq`
  entry :1837); `g_multi_exact` defaults true (:1160) and its only setter is the parity test
  (mmvq_multi_parity.cpp:178/:295).
- **Row 3, prompt default** - prefill.cpp:3130-3140 (`native_proj` -> `Gemm::native`, gemm.cu:1710-1774) ->
  dequant launch (dequant_bf16.cu:369-403): the planes branch (:384-396) takes any planes-only key at any row
  slice, refusing a shape it cannot serve (:385-389, exit); otherwise the GGUF kernel (:304-323). The two kernels
  are bitwise equal: same int8 bytes (pack_host memcpy's them, native_mmvq.cu:2379-2388 - no requantization), the
  same fp16 scale widened to float, one multiply per output (`(float)(int8_t)(w & 0xFF) * d` vs `(float) q[k] * d`,
  dequant_bf16.cu:317-318 vs :341), and both fill v[0..7] in value order. dequant_bf16.cu is shared by both
  backends (strata_kernels, CMakeLists.txt:708).
- **Row 4, the gap** - gemm.cu:1615-1679: `native_mmq` is compiled only under `SAGUARO_PREFILL_MMQ &&
  __HIPCC__`, switched by SAGUARO_DENSE_MMQ (:1620-1623), and multiplies on `p.w = W` as GGUF blocks (:1662-1676)
  with no planes reader - confirmed, and it is the only getenv reader of the switch outside the new guard/log
  (grep). The guard keeps every matrix two-copy while it is on: the safe direction. Nothing in the tree, the setup
  or the configs sets it (serve/env_switches.py:96 only forwards; tools/test_repeatable_switches.py:101/:172
  already classify both switches).
- **Row 5, shared expert** - shared_expert.cu:252-257: the pair path declines a registered key
  (native_mmvq.cu:3254; type-8-only at :3250) and falls back to two `native_mmvq` calls (:255-256) -> the packed
  kernel. Confirmed.
- **Rows 6-9, drafter / vision / PLE / head** - none reads the 50: `eligible()` drops layers >= n_layers
  (native_dense.cpp:163; Qwen4 kLayers 40, compiled_geo.hpp:54, so the MTP blk.40 never uploads); the drafter's own
  Q8_0 packing is Pascal-only (mtp.cpp:100-103, native_mmvq.cu:2336-2338 - both false on HIP); dflash2.cpp:612-615
  and dmtp.cpp:687 read their own head blobs; vision is the mrope table + PLE only (generate.cpp:1001,
  :5132-5155); the PLE key is excluded from packing (native_dense.cpp:386) and its value is the separate `hc_q8`
  upload (:439-468; generate.cpp:5369-5383, ple.cu:312/:328); the head is NativeHead's own upload
  (native_head.cpp:80-83/:101, a Q8_0 head's pack a no-op on HIP).
- **Row 10, merged views** - excluded by design twice over: the parent is not packable (native_dense.cpp:386-387)
  and `q8_one_copy_matrix_ok`'s `not_merged_parent` refuses it; the views' row-offset arithmetic
  (native_dense.cpp:568-578) is valid only for the GGUF layout.
- **Row 11, interleaved rows** - CUDA-only; on HIP `native_mmvq_il_supported` returns false and `native_mmvq_il`
  forwards to `native_mmvq` (native_mmvq.cu:3769-3785).

The bitwise proof (report §5) holds from the code: point 1 (same bytes) verified at native_mmvq.cu:2379-2388 and
checked on CUDA by q8_one_copy_parity.cpp:102-117; point 2 (same kernel, same bits) is the 1.3.7-shipped property
above; point 3 (dequant bitwise) verified kernel-to-kernel above, with q8_one_copy_parity.cpp:147-201 checking
dequant_f16/bf16/f32 whole, row-sliced and padded-stride bitwise plus an FP32-vs-CPU reference - CUDA-only
(CMakeLists.txt:1364/:1378-1382) and 5 of its 14 shapes eligible on gfx12 (shape list :73-74 against
`q8_packed_shape` :2118-2121 with WARPS/WARP 4/32 at :63-64: 1024 <= n_in <= 4096, n_out >= 2048) - matching the
report's open question 4 exactly. Point 4 (no silent misread): a one-copy key reaching a kernel with no packed
path throws (native_mmvq.cu:3276-3277 decode; :3296-3297 f32 - which has no callers at all, grep: declaration +
definition only). What the change alters is only WHICH copy is uploaded; the math, kernels and order are the
two-copy gfx12 ones throughout.

## 3. The default decision (report §4)

OFF on gfx12, and the plan allows it ("make it the gfx12 default only if 1) shows full coverage, else leave default
off and say what is missing"): row 4 is a real call site with no planes reader, so step 1 does not show
unconditional coverage; the report says what is missing (the card test, a planes reader for `Gemm::native_mmq`, a
CHANGELOG line) and why a default flip is premature. arch_defaults.cpp is untouched in the diff (the default stays
off; arch_defaults_test.cpp needs no change until a flip - the report's open question 1). Consistent.

## 4. Behaviour with the feature OFF

- **CUDA, any env**: unchanged. `native_q8_0_one_copy()`'s CUDA branch untouched; with `hip` false the prompt guard
  is always true, so `q8_one_copy_matrix_ok` reduces to the old condition (same operands, same order); with the
  feature off (`one_copy_count == 0`) no log line prints. The only CUDA-visible change is the feature-ON log line
  gaining "N of M" (:590-592) - disclosed in the report's behaviour matrix.
- **HIP, 1.3.7 defaults (no SAGUARO_Q8_ONE_COPY)**: `native_q8_0_one_copy()` returns false (env unset) exactly as
  the old `return false`; the decision stays false; the "asked for but none" note stays silent (:596). Byte-identical
  paths.
- **HIP + SAGUARO_Q8_ONE_COPY=1 + SAGUARO_DENSE_MMQ=1**: every matrix stays two-copy (the guard) plus one
  explanatory line - the safe direction, verified.
- One nuance, NIT-2 below: `native_q8_0_one_copy()` is now evaluated eagerly for every uploaded tensor, which can
  move a pre-existing one-shot log line of a DIFFERENT switch earlier within the same load loop on CUDA/Pascal.
  No decision, no kernel, no byte of model data changes.

## 5. Locks, threads, stdout

No new lock, no new thread, no nested acquire anywhere in the diff. The new statics (`native_q8_0_one_copy()`'s
HIP branch, native_mmvq.cu:2412-2415) are function-local - C++11 thread-safe init - and are first touched in the
single-threaded `NativeDense::load`; the registries they consult are read-only after load (the only post-load
writers, `native_q8_0_sm60_pack_impl`, are Pascal-CUDA load-time code). All new output goes to stderr like every
other load-time line (native_dense.cpp:580, :585, :590, :600); no stdout writes, no interleaving change.

## 6. The generated-file rule

`serve/qfn_engine.py` is not in the diff (7-file stat confirms) - moot, as the report says; and the generator pair
no longer exists in this tree (docs/DIVERGENCE.md:715-716: "serve/qfn_engine.py is now the source"). No server
change was needed (no switch added; SAGUARO_Q8_ONE_COPY / SAGUARO_DENSE_MMQ both pre-exist and are already
classified in tools/test_repeatable_switches.py:101/:172).

## 7. Findings

**NIT-1 - trailing newlines dropped.** `engines/qfn/include/strata/kernels/q8_one_copy_rule.hpp:45` and
`engines/qfn/src/core/q8_one_copy_rule_test.cpp` (end of file) now end without a newline; both base versions ended
with one (verified with `xxd` on `git show cde67168...:...`; `git diff` marks `\ No newline at end of file` on the
new side only). Cosmetic, but POSIX text hygiene and some tools concatenate without it - restore the newlines.

**NIT-2 - the one-copy decision is now evaluated eagerly for every uploaded tensor.**
`engines/qfn/src/core/native_dense.cpp:395-397` passes `native_q8_0_one_copy()` as an argument, so C++ evaluates
it for EVERY tensor that reaches the decision - including non-type-8 tensors (a Q4_K/Q6_K `attn_qkv`, an
ineligible-shape Q8_0) - where the old code short-circuited it behind `packable`
(`packable && native_q8_0_one_copy() && ...`). The decision result is identical (the function is a cached static,
pure w.r.t. env; `q8_one_copy_matrix_ok`'s internal `&&` no longer guards anything), but the first call now
initialises `native_q8_0_one_copy()`'s static earlier: on CUDA that evaluates `q8_sm60_on()`
(native_mmvq.cu:1973-2009), which queries the device per device and emits the one-shot "saguaro q8 sm60: ... on by
default on this Pascal card" line (:1999-2004) - so on a Pascal box with SAGUARO_Q8_SM60 unset, when an eligible
non-type-8 tensor precedes the first type-8 tensor in file order (pack-dependent), that pre-existing line can now
print at an earlier tensor within the same load loop. Log ordering only; this feature's own output is unchanged
(feature off: nothing prints). If byte-stream purity on the OFF path is wanted, keep the decision in the header
but let the caller short-circuit: `const bool one_copy = packable && strata::kernels::q8_one_copy_matrix_ok(...)`
(the first operand is already `packable`, so the call stays lazy) - or reorder the parameters. Not blocking.

**INFO-1** - the CUDA feature-ON log line's wording changed ("N of M", :590-592): the only user-visible CUDA
change, disclosed in the report's behaviour matrix; feature-off is silent as before. No action.

**INFO-2** - report §3 calls the implemented log line "the plan's line"; the plan's literal wording was "Q8
one-copy: N of 50 matrices, +X MiB experts". The implemented line (:585-588) carries the same information (N of M,
X MiB of VRAM freed for the expert cache, plus the =0 hint). Wording deviation only.

**INFO-3** - off-card coverage boundary: the unit test pins the decision functions (29 checks); the wiring in
native_dense.cpp and the HIP branch of native_mmvq.cu have no committed automated off-card test (the coder's
scratch parse check is scratch-only by design). Disclosed in the report (§7, §9) and consistent with the plan's
off-card scope - this box has no ROCm (verified: no `hipcc`, no `/opt/rocm`; tools/hip_syntax_check.py needs
ROCm's clang, tools/check_hip_compat.py scans the top tree's MAYA_USE_HIP names, not engines/qfn). The HIP compile
is card-list item 1 below.

**INFO-4** - a third "asked for but none took it" case stays silent: HIP, SAGUARO_Q8_ONE_COPY=1, but the packed
kernel is off (SAGUARO_Q8_PACKED=0 or SAGUARO_GFX12_DEFAULTS=0) -> `native_q8_0_one_copy()` false (:596) -> no
note, no one-copy line. An operator-contradictory configuration (one copy needs the packed kernel as its decode
reader), so acceptable; recorded because the note's stated purpose (:597-598) is exactly to prevent a silent
no-op.

## 8. Tests - re-run here, one at a time, CPU only (the plan's named modules)

- **`q8_one_copy_rule_test`** (the plan's "unit tests for the selection logic"): rebuilt from the committed source
  (`g++ -std=c++20 -Wall -Wextra -Iengines/qfn/include engines/qfn/src/core/q8_one_copy_rule_test.cpp`, binary in
  scratch/review-q8oc/), run: `q8_one_copy_rule_test: ok`, rc 0, zero warnings. The 29 checks count out in the
  diff: 7 model-gate (unchanged) + 8 prompt-guard + 14 combined-decision, including the two invariants that matter
  (CUDA == HIP whenever the MMQ path is off; the guard fires only on HIP with SAGUARO_DENSE_MMQ=1). The target is
  registered in the build (CMakeLists.txt:1863-1865).
- **`tools/check_non_linux.py`**: "30 of 31 source(s) checked ..., 1 skipped", rc 0 - the report's numbers
  reproduce. The skip is mtp.cpp, pre-existing (no third_party/llama.cpp checkout on this box; the tool names it).
  native_dense.cpp is among the 30 (engines/qfn/metal/CMakeLists.txt:97), so the committed file compiles in both
  worlds and its strata:: symbols match.
- **The plan's HIP syntax check**: NOT available here - `hipcc -fsyntax-only` impossible (no hipcc, no /opt/rocm;
  verified), and the repo's engine-internal HIP compile check is tools/qfn/build_hip.sh (docs/DIVERGENCE.md:736-738,
  the qfn-hip-compile CI job's own check), which needs ROCm. Left to the manager, card-list item 1. The report's
  account of why (mangonel is the 4x T4 CUDA host) is accurate.
- Not run: `tools/test_settings_doc.py` (the plan names no doc test; the SETTINGS.md row was verified by eye -
  well-formed, accurate, matches the implemented log line). No GPU test binary, no engine, no nvidia-smi: nothing
  that touches a card was run (section 9 lists what is owed on a card).

## 9. The manager's card list (GPU tests left to the manager - none run here)

1. **HIP compile of this branch**: `tools/qfn/build_hip.sh scratch/qfn-hip-gfx12` (or the qfn-hip-compile CI job);
   must print `QFN HIP BUILD OK`. The first compile of native_mmvq.cu's HIP branch (:2404-2425) and native_dense.cpp's
   HIP log branch (:584-588, :595-604) off a CUDA box.
2. **Mortar A/B on the RX 9070 XT** (report §8 steps 2-4): arm A (1.3.7 defaults, two-copy) vs arm B
   (`SAGUARO_Q8_ONE_COPY=1`, SAGUARO_DENSE_MMQ unset), same greedy prompt. Expect in B:
   `saguaro: Q8 one-copy: 50 of 50 dense Q8_0 matrices kept as packed planes only ... 510.0 MiB of VRAM freed for
   the expert cache` and the expert-cache line (generate.cpp:8465-8467) back at ~3922 slots (from ~3658); no
   `native MMVQ: a one-copy Q8_0 matrix ... has no kernel` / `native_q8_0_f32: ... has no GGUF blocks` throw;
   coherent answer. Wording may differ from A where an expert flips VRAM<->CPU (report §6) - expected, not a fail.
3. **Negative check** (report §8 step 5): `SAGUARO_Q8_ONE_COPY=1 SAGUARO_DENSE_MMQ=1` -> the "asked for but no
   matrix took it (SAGUARO_DENSE_MMQ=1: ...)" line and the cache unchanged - the guard holds.
4. **Optional**: q8_one_copy_parity adapted for HIP (report open question 4 - build under HIP, set both switches,
   skip the 9 shapes `native_q8_0_packed_eligible` declines; the 5 remaining are the Qwen4-relevant ones) for a
   synthetic bitwise A/B on gfx12.
5. **(Unchanged from 1.3.7)** the 9070 XT stack A/B the gfx12 defaults owe (arch_defaults.cpp:38-40): one copy does
   not touch it, but a run with SAGUARO_Q8_ONE_COPY=1 would re-measure it with the expert cache at ~3922 slots.

## 10. Paths, secrets, commit hygiene

No paths outside the repo and no secret-shaped strings in the diff (scanned `/data|/tmp|/home|/opt|password|secret|
api[_-]?key|PRIVATE KEY` - the only hits are the prose word "token(s)" in the REPORT and SETTINGS.md context).
Per-part commits touch exactly their named files (`git show --stat`: `ef91731d47` -> the rule header + its test,
`45e2c7a629` -> native_mmvq.cu + native_dense.cpp + native_mmvq.hpp, `fac327253e` -> docs/SETTINGS.md,
`1aad3c0c33` -> the REPORT only, force-added past the shared info/exclude that names it, the house way); no
Co-Authored-By / Claude-Session / Assisted-by / Signed-off trailer in any of the four; PLAN-gfx12-q8-onecopy.md
left untracked (excluded past info/exclude:1148) as the plan says. `git diff --check` clean.

---

This review's runs, off-card CPU only, one at a time: `q8_one_copy_rule_test` 29 checks rc 0 (fresh build from the
committed source), `tools/check_non_linux.py` 30 of 31 rc 0. The C++ engine change was read, not compiled (no
ROCm here; the report's parse-check claim stands as disclosed, the card box must compile - item 1 above). No GPU
touched (no CUDA/HIP binary, no engine, no nvidia-smi); no sub-agents; no questions asked; relative paths only, no
`cd`, no `git stash`, no `git add -A`. REVIEW-RESULT.md is the only file written and committed (force-added past
the shared info/exclude that names it at line 42, the house way); nothing else edited or committed; scratch files
under `scratch/review-q8oc/`.