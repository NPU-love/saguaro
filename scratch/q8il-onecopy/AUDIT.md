# q8il-onecopy step 3 - the audit: every reader of a Q8_0 `native_data` (and of the packed-registry keys) that could assume GGUF blocks

Method: every `native_data` read in engines/qfn/src (grep, 66 matches, each traced to its kernel), plus the two
packed-registry weight pointers that are not `native_data` (the heads), plus the HIP/Metal/Maya trees. Verdict per
reader: PLANES-aware (reads `native_q8_0_planes_of` / the planes itself), REGISTRY-aware (looks the pointer up in
`q8_packed_registry` via `q8_packed_mmvq`), or GGUF-assuming (breaks on a one-copy key). The #15 bug was the only
GGUF-assuming reader that could actually receive a one-copy key; step 2 fixed it.

## CUDA (the tree where one-copy exists: native_q8_0_one_copy, native_mmvq.cu:2404-2415)

GGUF-assuming readers of a pointer that can be a one-copy key - the bug class:

1. **native_mmvq_il** (native_mmvq.cu:3729, the `IlQ8_0` launch at :3759 after the fix) - THE BUG. Receives
   one-copy keys from verify.cpp:1756 (`mm` lambda), :1837 (gate projection, `g_il`), :2085 (QSA q projection,
   `q_il`). FIXED in step 2: declines `native_q8_0_planes_of` keys (pure rule: native_mmvq_il_declines_planes,
   native_mmvq.hpp), runs native_mmvq, logs once (q8il_decline_note).

REGISTRY-aware (safe on a one-copy key - q8_packed_mmvq, native_mmvq.cu:2123, finds it and runs the Pascal or the
exact packed kernel; a declined one-copy key throws, :3266-3267):

2. **native_q8_0_mmvq** (:3263-3270, the type-8 dispatch arm :3342) - every native_mmvq caller:
   - verify.cpp:1747/1760 (nm/mm lambdas), :1745/1758 (mmvq_columns, :1320-1329 - column groups of 8, each a
     native_mmvq), :1596/1600 (PLE, see 8),
   - layer.cpp:206 (gemv_quantized's native arm, :192-214),
   - shared_expert.cu:255-256/269 (multi) and :391-482 (single) - the gate/up/down descriptors fed from
     native_data at verify.cpp:2497-2499 and layer.cpp:550-552,
   - native_head.cpp:101 (NativeHead::run), mtp.cpp:1518 (record_rest's draft head), dmtp.cpp:687 (the DMTP
     head), dflash2.cpp:612/615 (DFlash2's head), ple.cu:312/328 (PLE key/value).
3. **native_mmvq_pair** (:3236-3261) - declines ANY registry key up front (:3243-3244), so a one-copy key never
   reaches its GGUF-block walk; the caller (shared_expert.cu:254) falls back to the native_mmvq calls above.
   The pre-existing precedent for the step-2 decline.

GGUF-assuming but unable to receive a one-copy key (verified, no change owed):

4. **native_q8_0_f32** (:3284-3289) - throws on a one-copy key (:3286-3287, pre-existing guard). No caller in
   engines/qfn (the header declaration only). Loud, not silent.
5. **verify.cpp:2879** (the head's IL arm) - passes `head_->weights()`: NativeHead::load (native_head.cpp:82-83)
   packs a SEPARATE copy (native_q8_0_sm60_pack; registry key = the GGUF pointer), so weights() is GGUF-layout
   and the IL kernel walks it correctly. (IL-exact vs non-IL-Pascal-last-bits on the head is the reporter's
   observed mix, pre-existing, out of scope.)
6. **The MTP draft head's in-place pack** (mtp.cpp:1047-1050, native_q8_0_sm60_pack_in_place
   native_mmvq.cu:2431-2463): planes replace the GGUF blocks in the same allocation; registered in
   q8_packed_registry() only (:2459), NOT in q8_planes_only(). Its readers: native_mmvq (mtp.cpp:1518,
   registry-aware), raw cudaMemcpy (mtp.cpp:288/295, byte motion), native_q8_0_sm60_release (mtp.cpp:210), and
   draft_head_weights() -> DmtpDrafter::bind (generate.cpp:12316/29463) whose only compute reader is
   native_mmvq (dmtp.cpp:687). No native_mmvq_il caller reaches it (verify.cpp's four sites are the only IL
   callers). OBSERVATIONS for the record: (a) native_q8_0_planes_of does NOT recognize an in-place key, so a
   future IL caller over dhead_ would need the same decline (or pack_in_place should join planes_only);
   (b) with g_multi_exact=false (non-default; native_mmvq_set_multi_exact, set only by mmvq_multi_parity)
   q8_packed_mmvq declines a non-planes_only registry key at ncols > 1 (:2145) and the :3266 throw does not fire
   -> small_mmvq would walk the planes as GGUF blocks. Pre-existing latent hazard, test-only setting today.
7. **The merged views** (native_dense.cpp:556-565): a view's native_data = the parent's + a row offset, and a
   one-copy parent is excluded (:383 `!merged_parents.count(tensor.name)`), so a view never points into planes.
   A two-copy packed parent's view pointer misses the registry (keyed by the parent's base) -> the GGUF-layout
   kernel on the GGUF rows, which stay valid. Correct.
8. **The PLE** (verify.cpp:1563-1600, ple.cu:230-328, prefill.cpp:4297, generate.cpp:5370-5381): the key is
   excluded from packing (native_dense.cpp:369/377) and value_native_data is the hc_q8 GGUF rows
   (generate.cpp:5380-5381, uploaded native_dense.cpp:426-455) - never a planes pointer. Its readers are
   registry-aware (native_mmvq / mmvq_columns) regardless.
9. **The hc_q8 readers** (verify.cpp:1785/1797 gdn_ab_splitk_q8/gdn_ab_multi_q8, native_dense.cpp:457-463 the
   merged hc views, native_dense.cpp:619-635 hc_bf16_view -> fused_gr_dequant_q8_0): hc_q8 is a separate
   GGUF-layout upload, never planes.

PLANE-aware (the readers the header contract, native_mmvq.hpp:125-131, already listed):

10. **dequant_bf16.cu's launch()** (:384-396, native_q8_0_planes_of -> dequant_q8_0_planes_kernel) behind
    dequant_f16 / dequant_f16_ld / dequant_f32 / dequant_bf16 (:465-496) - the prompt path: prefill.cpp:3137
    native_proj -> Gemm::native (gemm.cu:1710-1774) dequantizes through it (:1724/1739/1767/1772). q8_one_copy_parity
    pins these bitwise (its dequant_f16/slice/f16_ld/f32 cases).
11. **The packed kernels themselves**: native_q8_0_packed_kernel (:2037) and q8sm60::launch (q8_sm60.cuh) read the
    planes by construction; reached only through q8_packed_mmvq's registry lookup.

## HIP (the gfx12 tree: SAGUARO_Q8_PACKED=1 default, arch_defaults.cpp:41 - two-copy, GGUF pointer as the key)

- **native_q8_0_one_copy() returns false under __HIPCC__** (native_mmvq.cu:2405-2406): no one-copy upload exists
  on HIP, so no HIP reader can meet a planes pointer today. The #15 bug is unreachable there.
- **native_mmvq_il is a stub** that always falls back to native_mmvq (:3777-3785 after the fix; supported() false,
  tune a no-op): even a future one-copy HIP would get the safe path from the IL side.
- The registry machinery (q8_packed_registry / q8_planes_only / native_q8_0_packed_register / planes_of) compiles
  for HIP (outside the __HIPCC__ guards) - the gfx12 two-copy default and any gfx12-q8-onecopy work use the same
  registry, as the plan says.
- **The one GGUF-assuming HIP reader to carry to the gfx12-q8-onecopy work: Gemm::native_mmq** (gemm.cu:1616-1679,
  reached under SAGUARO_PREFILL_MMQ && __HIPCC__ at :1757-1758, opt-in SAGUARO_DENSE_MMQ=1): passes W straight to
  llama.cpp's MMQ (mmq::Context::run), which reads GGUF blocks; Q8_0 is in its supported() (moe_mmq.cu:422).
  Safe today only because HIP never one-copies. Everything else in the CUDA list above is registry- or
  planes-aware and carries over (the same .cu files compile for both).
- dequant_bf16.cu's launch() (planes-aware, item 10) is shared code - HIP included.

## Metal and the top-level Maya tree

- **Metal**: stubs (metal/src/engine/mmvq_host.cpp:60-67): one_copy false, planes_of false, planes_register a
  no-op, packed_eligible/enabled false. No one-copy, no exposure.
- **Maya (src/, include/maya/)**: no one-copy / packed-planes mechanism at all (grep for one_copy / planes_register
  / planes_of / Q8_ONE_COPY over src/ and include/ is clean); its native_mmvq has no registry. No exposure. (The
  issue and the fix are qfn-engine-only.)

## Summary for the report

One GGUF-assuming reader could receive a one-copy key: native_mmvq_il (from verify.cpp:1756/1837/2085) - fixed.
Every other reader is registry-aware, planes-aware, throws loudly, or cannot meet a planes key (verified per item).
Two observations recorded (item 6a/6b: the in-place draft-head key is not in planes_only and the g_multi_exact=false
decline path predates this fix); one carry-forward for the gfx12-q8-onecopy work (Gemm::native_mmq).