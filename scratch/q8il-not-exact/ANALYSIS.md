# q8il-not-exact - the analysis (steps 1-2), against the tree at f929de19cf (the plan's base, saguaro/q1-int-138c)

The card batch 12-13's question: with SAGUARO_SM61_Q8IL=1 the #15 garbage is gone and every arm is byte-identical
to the default EXCEPT one two-chat greedy answer. The q8il-onecopy report's two claims are both true - the IL arm
is bitwise the per-row kernel, the decline is bitwise native_mmvq - yet something still differs. This file maps
every Q8_0 matrix that can still reach native_mmvq_il once the one-copy decline fires (step 1) and compares the
reduction orders (step 2). All line numbers are the current tree's.

The setup the two arms share on the P40 (sm_61, SAGUARO_Q8_SM60 on by default, one-copy on for Qwen4):

- The IL gate chain: verify.cpp's four sites call native_mmvq_il only when g_mmvq_il() (verify.cpp:184, on unless
  SAGUARO_MMVQ_IL=0) and native_mmvq_il_supported(type, ncols, n_out) (native_mmvq.cu:3732-3737). For type 8 the
  rows come only from sm_61's tables under SAGUARO_SM61_Q8IL=1 (native_mmvq.cu:3615/:3633), or a test's forced rows.
- The decline (native_mmvq.cu:3745-3758): type 8 only, and only a key native_q8_0_planes_of() recognizes - a
  one-copy matrix's packed planes alone (the pure rule native_mmvq_il_declines_planes, native_mmvq.hpp:198). A
  declined call runs native_mmvq on the same key - the very call the default arm makes. The code comment says the
  quiet part: "A two-copy GGUF key (SAGUARO_Q8_PACKED, or SAGUARO_Q8_ONE_COPY=0) is not in that registry and keeps
  the kernel."
- The default's type-8 dispatch (native_q8_0_mmvq, native_mmvq.cu:3263-3270): q8_packed_mmvq first - a registry hit
  runs q8sm60::launch, the Pascal packed kernel, wherever that kernel takes the shape (native_mmvq.cu:2126-2136;
  acceptance: n_in % 32 == 0, n_in >= 128, ncols 1..8, smem fits - q8_sm60.cuh:122), else the exact packed kernel
  where it was measured or the key is planes-only (:2137-2139, bitwise the GGUF-layout kernels, native_mmvq.hpp:106);
  a planes key with no kernel throws (:3266-3267); then the Turing Q8G path (off on a P40); then
  small_mmvq<Q80Block, 8> - the exact GGUF-layout kernels (:3269).
- The four IL sites, all in verify.cpp (grep over engines/qfn: no other caller; the Metal tree has a stub that
  refuses): the mm lambda for every dense projection (:1761-1773, call at :1768), the gate projection's side
  branch (:1842-1851), the QSA q projection's side branch (:2093-2099), and the head (:2900-2907). The MTP
  drafter, DMTP and the prompt/prefill paths never call native_mmvq_il (mtp.cpp calls native_mmvq directly at
  :1222/:1231/:1252/:1253/:1337/:1362/:1534/:1946/:1969/:2131; dmtp.cpp:687 likewise; the prompt path reads
  through Gemm::native / dequant_bf16 / MMQ).

## Step 1 - every Q8_0 matrix that can still reach native_mmvq_il, and the default's kernel for each

Which keys exist on a Qwen4 UD-Q4_K_XL P40 load (one-copy on) comes from the dense loader (native_dense.cpp):
packable = type 8, not the PLE key, not .attn_qkv_gate.weight, packed_enabled (true on a P40: SM60 on,
native_mmvq.cu:2305-2310) and packed_eligible (SM60: n_in >= 128, n_in % 32 == 0, n_out > 0, :2313-2316);
one_copy = packable and one-copy on and not a merged parent and the model rule ok (:383-384, Qwen4 by default,
q8_one_copy_rule.hpp:12-15). Merged parents (weights.cpp:519-522: attn_qkv_gate, ssm_beta_alpha,
hc_attn_down_inject, hc_ffn_down_inject) keep both copies' layout for their views; attn_qkv_gate is excluded from
packing outright (:378, "read through row views"). The views' native_data is the parent's GGUF rows plus a row
offset (native_dense.cpp:555-564), and a view pointer is not the registry key (the registry is keyed by the parent's
base pointer, native_dense.cpp:540), so a view misses the registry.

| # | matrix / key class | reaches native_mmvq_il after the decline? | the default arm's kernel | the IL arm's kernel | bitwise identical? |
|---|---|---|---|---|---|
| 1 | one-copy dense projections (the eligible Q8_0 matrices - the Qwen4 default's ~190; native_data = the planes) | NO - declined (native_mmvq.cu:3754) | q8_packed_mmvq: planes -> q8sm60::launch Pascal where the shape is taken, else the exact packed kernel | n/a - the declined call IS native_mmvq on the same key (:3756), the default's own call | YES - the same kernel runs in both arms |
| 2 | attn_qkv / attn_gate on Qwen4 (row views of the merged attn_qkv_gate parent; the parent is not packable, native_dense.cpp:378, so no packed copy exists for it or its views) | YES at T 2..8 (a GGUF key, not planes; the rows exist) | registry miss on the view pointer -> small_mmvq<Q80Block, 8>, the exact kernels | IlQ8_0 - bitwise the exact kernels' walk (q8il_rows_test; step 2) | YES - both arms run exact-order arithmetic |
| 3 | a Q8_0 dense matrix packed_eligible=false (n_in < 128 or n_in % 32 != 0; none on Qwen4's shapes in practice) - GGUF only, no packed copy (packable false at native_dense.cpp:410) | YES at T 2..8 | registry miss -> small_mmvq exact | IlQ8_0 (exact order) | YES |
| 4 | two-copy packed dense (SAGUARO_Q8_ONE_COPY=0, a non-Qwen4 model without SAGUARO_Q8_ONE_COPY=1, or SAGUARO_B6_MMVQ_ROWS>0 - native_mmvq.cu:2404-2412): GGUF native_data + a packed registry copy | YES at T 2..8 (the GGUF key is not planes) | registry hit -> q8sm60::launch Pascal where the shape is taken (:2132) | IlQ8_0 (exact order) | **NO** - the Pascal kernel's per-32 order differs from the exact kernels' (q8_sm60.cuh:20-22; step 2). Not the card batch's config (one-copy is on), but the class exists and the head is its member |
| 5 | the output head, output.weight when the pack's head is Q8_0 (NativeHead::load packs a SEPARATE copy, native_head.cpp:82-83; the registry key is the GGUF pointer, the GGUF layout stays - so it is not a planes key and is not declined) | T=1: NO - sm_61's one-column table kIl1Rows_61 (native_mmvq.cu:3522-3526) holds types 23/13/11, no type 8, so native_mmvq_il_supported(8, 1, n_out) is false and the head site falls to native_mmvq (:2907) like the default. T 2..8: YES (kIlRows_61's type-8 row, :3447, and kIlRows58_61's, :3508, give rows 2 for every n_out >= 2048 class; the head's n_out is the vocab). T>8: NO - rows_for returns 0 past 8 columns (:3609) and both arms take mmvq_columns in column groups of 8 (:2904-2905) | T=1 and T>8: registry hit -> q8sm60 Pascal (the head's n_in is >= 128 and % 32 == 0 and the smem fits at every ncols 1..8 - q8_sm60.cuh:122, MAX_SMEM 48 KiB at :25). T 2..8: the same native_mmvq call (:2907) -> the same Pascal kernel | T 2..8 only: IlQ8_0 on the GGUF weights (:2902-2903) - exact order | **NO at T 2..8** - the only class where the two arms run different kernels on the card batch's config. This is the observed divergence |
| 6 | the MTP drafter's dense projections (its own packed copies via native_q8_0_sm60_pack_quiet when not shared, mtp.cpp:500-515; or the shared one-copy planes) | NO - the drafter has no native_mmvq_il call site at all (mtp.cpp calls native_mmvq directly, quoted above); Q8IL gates only native_mmvq_il | native_mmvq -> registry-aware (its own packed copies: q8sm60 Pascal; shared planes: the same packed path as row 1) | n/a | YES - the same call in both arms whatever the switch says |
| 7 | the MTP draft head (in-place packed, native_q8_0_sm60_pack_in_place, mtp.cpp:1054-1060 - planes replace the GGUF blocks in the same allocation, registered in q8_packed_registry only, NOT in q8_planes_only) | NO - its readers are native_mmvq (record_rest, mtp.cpp:1534/:2131; DmtpDrafter::bind's compute reader dmtp.cpp:687); no IL caller reaches it (the one-copy audit's item 6, still true) | native_mmvq -> registry hit -> q8sm60 Pascal | n/a | YES. (The audit's observation 6a stands: planes_of does not recognize an in-place key, so a FUTURE IL caller over dhead_ would need the same decline - recorded, none exists) |
| 8 | the PLE key (blk.1.ple_key.weight - excluded from packing, native_dense.cpp:377) | NO - the PLE's readers are native_mmvq / mmvq_columns (the one-copy audit's item 8), not the four IL sites | registry miss (not packable) -> small_mmvq exact | n/a | YES |
| 9 | the hc_q8 rows (ssm_beta_alpha, ple_value, the hc_*_up Q4_K/Q6_K rows - SAGUARO_HC_Q8's separate GGUF-layout uploads, native_dense.cpp:426-455) | NO - read by gdn_ab_splitk_q8 / gdn_ab_multi_q8 / fused_gr_dequant_q8_0, not by any mmvq entry point | the gdn_ab / fused_gr kernels | n/a | YES - Q8IL never touches them |
| 10 | the prompt/prefill path (the GEMMs: Gemm::native's dequant through dequant_bf16.cu's planes-aware launch, the MTP draft_kv's MMQ reads, prefill's PLE) | NO - the prompt path never calls native_mmvq_il | the GEMM/dequant path | n/a | YES - Q8IL is a decode-window switch |

Batched vs solo T, the shape of the answer:

- T=1 (a solo chat's decode window, MTP off): NO Q8_0 matrix takes the IL kernel on sm_61 - the one-column table
  has no type-8 row - so every row above collapses to "the same kernel in both arms" and the solo arm is byte-
  identical by construction. (With MTP on, a solo window's T is 1 + the draft rows; then row 5's T 2..8 applies.)
- T 2..8 (the 2-chat decode windows; MTP draft rows count): the head is the only class that can differ - row 5.
  Rows 1-3 are identical in both arms, rows 6-10 never take IL.
- T>8: both arms chunk into column groups of 8 through mmvq_columns - identical.

The chain to the observation: the decline line logged ("the interleaved Q8_0 kernel declines the one-copy
matrices", native_mmvq.cu:3724-3729) proves the dense matrices are planes keys and declined; the "saguaro q8 rows
sm61: on" line (q8il_note, :3703-3719) proves some Q8_0 matrix took the kernel - on a one-copy Qwen4 load, with
the dense declined, the only registered-not-declined Q8_0 class the four sites reach is the head (row 2's views
have no packed copy and are exact-vs-exact, rows 6-7 have no IL caller). A last-bit difference in the head's logits
at T 2..8 flips a greedy argmax only on a near-tie - rare, which is why exactly one two-chat answer differed and
every other arm (solo T=1, T>8 windows, the declined dense rows) stayed byte-identical. The q8il-onecopy audit's
item 5 already recorded the mechanism as "the reporter's observed mix" ("IL-exact vs non-IL-Pascal-last-bits on the
head is the reporter's observed mix, pre-existing, out of scope") - in scope now.

One model-dependent fact the worktree cannot settle: the card-batch pack's output.weight type. The model files live
on the card box (the batch's records, /data/llm/bench/card-139/p40/, are outside the worktree and were not read).
The evidence it is Q8_0: the one-copy audit's item 5 and the merge review's MEDIUM (the head's IL arm "takes the
kernel even on a one-copy load - the head is GGUF (separate packed copy)"), both written against those records; and
the inference above (decline logged + a divergence observed + the enumeration leaves the head as the only candidate
class). The REPORT's P40 check confirms the mechanism without depending on the pack.