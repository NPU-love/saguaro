# q8il-onecopy step 1 - the cause at file:line (issue ksanislo/saguaro #15, verified in this tree)

The issue (AI-written, every claim checked here): `SAGUARO_SM61_Q8IL=1` gives non-finite logits because the IL
kernel reads one-copy packed planes as GGUF blocks. Verdict: CONFIRMED, with the reporter's cause right and the
reporter's "likely cause is this card's execution" (the 1.3.6 SETTINGS.md attribution) wrong - the kernel's
arithmetic is bitwise the per-row kernel's (q8il_rows_test, the reporter's own mmvq_il_parity pass); the failure
is the pointer it is handed.

## The chain, in this tree

1. **native_dense.cpp:383-404** (`engines/qfn/src/core/native_dense.cpp`): for an eligible Q8_0 matrix
   (`packable` at :377-380: type 8, not the PLE key, not an attn_qkv_gate view, `native_q8_0_packed_enabled()`
   and `native_q8_0_packed_eligible`), `one_copy` (:383-384: `native_q8_0_one_copy()` - Qwen4 default on a Pascal
   card, q8_one_copy_rule.hpp - and not a merged parent) packs the matrix on the host (:386-390,
   `native_q8_0_pack_host`) and uploads ONLY the planes (:395: `one_copy ? planes.data() : gguf...`), then
   `pending.push_back(Pending{&ref, type, bytes, std::move(data), DevicePtr(), true})` (:404). No GGUF copy.

2. **native_dense.cpp:529-538**: at publish, `item.ref->native_data = item.data.get()` (:530) - the planes pointer
   IS the matrix's native_data - and `native_q8_0_planes_register(item.data.get(), ne0, ne1)` (:534).

3. **native_mmvq.cu:2417-2420** (`native_q8_0_planes_register`): the key goes into BOTH `q8_packed_registry()`
   (via `native_q8_0_packed_register(planes, planes, ...)`, :2390-2397) and `q8_planes_only()` (:2419).
   `native_q8_0_planes_of` (:2422-2429) answers for `q8_planes_only()` keys only - the one-copy keys.

4. **native_mmvq copes**: `native_q8_0_mmvq` (:3263-3270) calls `q8_packed_mmvq` (:2123) first, which finds the
   key in the registry and runs the packed kernel (the sm60 Pascal kernel where it takes the shape, :2126-2141;
   else the exact packed kernel, :2143-2166 - a one-copy key never falls back to the GGUF-layout kernels:
   :2139 and :2145 both consult `q8_planes_only()`). A declined one-copy key throws (:3266-3267).
   `native_q8_0_f32` throws too (:3286-3287). `native_mmvq_pair` declines any registry key (:3243-3244).

5. **native_mmvq_il does NOT cope** - the bug: `native_mmvq_il` (native_mmvq.cu:3729-3752) has no registry /
   planes lookup at all. For type 8 it launches `IlQ8_0` (:3749, `launch_il_rows<IlQ8_0>` ->
   `native_mmvq_il_kernel`, :1706/:1762-1776), whose `F::load(w + row * bpr + kbx, kqs)` walks the pointer as
   34-byte GGUF `Q80Block`s. Over the planes (qs plane: n_in int8 per row, then the d plane of fp16) it reads
   int8 weight bytes as fp16 block scales and vice versa - a garbage scale can be Inf/NaN, and the reporter's
   log shows exactly that: non-finite logits at position 0, every request. The 1.3.6 "card execution"
   attribution (native_mmvq.cu:3548-3558, docs/SETTINGS.md:2493) is thereby explained without any card defect.

6. **The callers that hand it the planes pointer** (verify.cpp, `engines/qfn/src/core/verify.cpp`):
   - :1756 - the `mm` lambda's IL arm (`g_mmvq_il() && native_mmvq_il_supported(...)`, :1751), every GDN/QSA
     projection whose native_data is a one-copy key;
   - :1837 - the gate projection's IL arm (`g_il`, :1830-1838, SAGUARO_DF_BRANCH side projection);
   - :2085 - the QSA query projection's IL arm (`q_il`, :2081-2086, side_proj branch);
   - :2879 - the head: `head_->weights()`, NOT affected (see below).
   All three pass `w->native_data` straight through; `native_mmvq_il_supported` (:3722-3727) is a shape/table
   query and cannot see the pointer.

## Not affected (checked, listed for the audit step)

- **The main head** (verify.cpp:2879): `NativeHead::load` uploads the GGUF blocks and packs a SEPARATE copy
  (`native_q8_0_sm60_pack`, native_head.cpp:82-83; registry key = the GGUF pointer), so `head_->weights()` is
  GGUF-layout and the IL kernel walks it correctly.
- **The MTP draft head** (mtp.cpp:1047-1050): packed IN PLACE (`native_q8_0_sm60_pack_in_place`,
  native_mmvq.cu:2431-2463 - planes replace the GGUF blocks in the same allocation; registered in
  `q8_packed_registry()` only, NOT in `q8_planes_only()`). Its only compute reader is `native_mmvq`
  (mtp.cpp:1518, `record_rest`), which copes via the registry; the raw `cudaMemcpy` readers (mtp.cpp:288/295)
  move bytes, not blocks. No `native_mmvq_il` caller reaches it (the only call sites are verify.cpp's four).
  Noted as an observation: a future IL caller over `dhead_` would need the same decline, and
  `native_q8_0_planes_of` would not recognize the in-place key.
- **The prompt path**: `Gemm::native` (prefill/gemm.cu:1710-1774) dequantizes via `dequant_f16` /
  `dequant_f16_ld` (gemm.cu:1724/1739/1767/1772), which route to dequant_bf16.cu's `launch()` - planes-aware
  at :384-396 (`native_q8_0_planes_of` -> `dequant_q8_0_planes_kernel`). This is the reader the header contract
  (native_mmvq.hpp:125-130) already lists.
- **The decode GEMVs outside the verify window**: `gemv_quantized` (layer.cpp:192-214) and the shared expert
  (shared_expert.cu:254-269/391-482, fed from layer.cpp:550-552 and verify.cpp:2497-2499) all go through
  `native_mmvq` / `native_mmvq_pair` - registry-aware.
- **The PLE**: its key is excluded from packing (native_dense.cpp:369/377) and `value_native_data` is the hc_q8
  GGUF rows (generate.cpp:5380-5381), never a planes pointer.
- **HIP**: `native_q8_0_one_copy()` returns false (native_mmvq.cu:2405-2406), so no one-copy upload happens
  there; `native_mmvq_il` is a stub that always falls back to `native_mmvq` (:3767-3775). The gfx12 defaults
  carry `SAGUARO_Q8_PACKED=1` (arch_defaults.cpp:41) - the two-copy layout, GGUF pointer as the key, IL unaffected.
  A future gfx12 one-copy would meet the same reader list; the IL stub makes the #15 bug unreachable there today.

## The reporter's measurements, consistent

- `mmvq_il_parity` bitwise OK: it tests GGUF-layout weights only (dw[] uploaded from raw GGUF bytes,
  mmvq_il_parity.cpp:99-117) - no planes key ever reaches the kernel there.
- engine `Q8IL=1` fails at position 0: the first window's projections read the planes as blocks.
- `Q8IL=1` + `SAGUARO_Q8_ONE_COPY=0` works: both copies kept, native_data is GGUF again, the kernel walks
  blocks correctly (at the cost of the VRAM one copy freed).