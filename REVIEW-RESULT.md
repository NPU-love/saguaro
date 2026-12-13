# REVIEW-RESULT - port-iq1s-shiftmask (the Basalt ed2dc00b shift-and-mask port, 1.3.8 shortlist-138 item 4)

**Verdict: MERGE-WITH-NITS.**

Scope note: REVIEW-BRIEF.md:2 names the range `git diff cde67168cba1de508992100b75664a22f5af2f84..HEAD` - 2 commits
(`f482858be9` step 1, the port; `cf313cff8e` the REPORT), 6 files, +184/-78: NOTICE.md, the new
engines/qfn/include/strata/kernels/packed_byte.hpp, engines/qfn/src/kernels/cuda/iq_kernels.cu,
engines/qfn/src/kernels/cuda/s2_expert_grouped.cu, engines/qfn/src/prefill/moe_mmq.cu and REPORT-port-iq1s-shiftmask.md.
Read-only against PLAN-port-iq1s-shiftmask.md and REPORT-port-iq1s-shiftmask.md. **No correctness bug.** All 30
replacement sites (the 28 iq_kernels.cu casts + moe_mmq.cu's strata_q2_kernel + s2_expert_grouped.cu's chunk_dot) read
the same bits by shift that the pointer casts read on little-endian hardware; the helper header is upstream's as-is
minus pack_scale_min (diffed against the saved upstream copy); no arithmetic moved; the report's every cited file:line
checks out at this tree, including all 28 base line numbers (the base file extracted from git and each line printed).
One nit (a missing trailing newline in the new header) and four INFO observations (section 5), none blocking. The
three named test modules are GPU tests - built, not run here (the run ban), and they remain the manager's card list;
this review re-verified the off-card claims it could: check_non_linux 31/31 rc 0 (reproduced) and an independent
recompile of the three touched TUs (rc 0). The manager's card list (REPORT section 4) stands as written; section 5's
INFO-1 offers one optional addition.

## 1. The port, verified site by site

- **packed_byte.hpp (new, 32 lines)** - diffed against the report's saved upstream copy
  (scratch/upstream-packed_byte.hpp): the helper bodies (packed_byte/packed_s8/packed_u16 + the int2/uint2 overloads)
  are byte-identical to Basalt ed2dc00b's; only the comment block is rewritten (provenance, the 13.2 cicc why, the
  include-order note) and `pack_scale_min` is dropped, exactly as the report says. The extraction semantics are right:
  little-endian byte 0 is the least significant byte, which is what `(const uint8_t*) &word` read on every card this
  engine runs on (CUDA and HIP are both little-endian); the int2/uint2 overloads walk x-then-y at the offsets the cast
  walked (index<4 -> .x else .y, then index&3; packed_u16's index<2 -> .x else .y, index&1). `packed_s8` has no caller
  in the tree (part of the as-is header; the header comment documents the port) - dead but harmless.
- **The 28 iq_kernels.cu sites** - the report's list of base line numbers (:116, :142, :173/:176, :206, :232/:235,
  :260, :283, :891, :959, :985/:988, :1014, :1064/:1067, :1116, :1150, :3668/:3671, :3709/:3712, :5479/:5482, :5514,
  :5546/:5549, :5581) was checked mechanically: the base file extracted from git (cde67168cb) and each of the 28 lines
  printed - every one is exactly a cast-on-register line (`(const uint8_t*) &q2/qs/q3/signs_packed_32/qs_packed` or
  `(const uint16_t*) &q2_packed`), and every one is replaced at HEAD. The two IQ1_S paths are among them (base :260 ->
  current :262 in `vec_dot_iq1_s_q8_1`; base :1116 -> current :1115 in `Split<19>::load`), and both IQ2_XS paths
  (base :142/:959 -> `packed_u16`). Type safety at the call sites: `get_int_b2`/`get_int_b4`/`ldb2` all return `int`
  (:50/:56/:3640), the implicit int->uint32_t conversion is bit-preserving (two's complement), and the old casts read
  the bytes of the same register - identical values, including for negative intermediates. Index ranges are in bounds
  at every site (0..3 for the uint32_t overloads, 0..7 for the int2/uint2 ones; `packed_u16` gets 0..3). The sign
  plumbing is value-identical: `nib_mask` takes `uint32_t` (:5459), so `sp`'s uint32_t matches the old uint8_t->int
  promotion; `unpack_ksigns(const uint8_t)` (:57) receives `q2l >> 9` <= 0x7F (q2l <= 0xFFFF), as before; the
  `sp`/`q2l` locals are pure substitutions - no arithmetic moved anywhere.
- **The exclusion holds** - the `(const uint8_t*)` casts that remain in iq_kernels.cu (e.g. :3046's
  `(const uint8_t*) q2` where `q2 = x[ibs].qs + 4*ib`, a block-field memory pointer, and the :3059-:3082 dequant
  writers) cast MEMORY pointers, not register values - the survey's exclusion the report claims, verified. A grep for
  `(const uint8_t*) &` / `(const uint16_t*) &` / `(const int8_t*) &` across the three touched files finds zero
  remaining.
- **moe_mmq.cu's strata_q2_kernel** (base :135's `qh` cast -> current :136-143's eight explicit stores) - upstream's
  exact form; the stores equal the little-endian `qh[0..7]` read the cast made (out[1]=q.x&0xffff ... out[8]=q.w>>16),
  and out[0..8] matches the 9-halfwords-per-block stride (`out = gu + i*9` at :125, `dn + j*9` at :130). The
  `*(const uint4*) codes` load is unchanged from the base (its alignment requirement is pre-existing).
- **s2_expert_grouped.cu's chunk_dot** (base :842's `cbytes` cast -> current :848's `packed_byte(cb, j)`, j 0..7 over
  the uint2 parameter) - the same 8 bytes in the same order. Its callers are `gu_grouped_kernel` (:908) and
  `down_grouped_kernel` (:963), both launched from `moe_grouped_s2` (:1176, launches at :1193/:1234) - see section 4
  for the test that reaches them.
- **Includes** - packed_byte.hpp sits after `<cuda_runtime.h>` in iq_kernels.cu (:21) and s2_expert_grouped.cu (:30),
  as its own comment and the report say; moe_mmq.cu needs no include (explicit stores). The qwen4 shapes inherit it
  (`iq_kernels_qwen4.cu:3` / `s2_expert_grouped_qwen4.cu:3` #include the base .cu). HIP: both layers provide int2/uint2
  before the header is parsed - the gfx906 compat shim (engines/qfn/include/strata/platform/hip_compat/cuda_runtime.h
  -> strata_hip.h -> hip/hip_runtime.h) and wave32's force-included shared shim (include/maya/hip_compat/cuda_runtime.h
  -> hip/hip_runtime.h, wired at cmake/hip_backend.cmake:104-124). No hipcc here to prove it; the card box's HIP build
  is the check, as the report says.

## 2. The report's claims, checked at this tree

- The plan's cited lines: moe_mmq.cu:135 (the `qh` cast) and s2_expert_grouped.cu:842 (the `cbytes` cast) - both
  confirmed in the base via the diff hunks; `mmq_load_tiles.cuh` has no twin anywhere outside third_party/scratch
  (find); prefill.cpp:4884 is `(*(const uint32_t*) &hw[i])` on a host `std::vector<float>` - host-side, untouched;
  the IQ1_S comment was at base iq_kernels.cu:255 (extracted and printed; now :253).
- The test-side claims: mmq_qwen4_parity.cpp:111 is the IQ1_S/IQ1_M/IQ2_XS/IQ3_XXS product loop, the 1e-6 bound is at
  :8; moe_mmq.cu:661 is `mul_mat_q_case<GGML_TYPE_IQ1_S>` (llama.cpp's kernel - the port does not touch it, so the
  report's "the prompt number cannot move here" is right); iq_multi_parity.cpp:444's list {16,17,18,20,21,22,23,29,42,
  12,13,7,8} and :448's gu list carry no 19 (IQ1_S=19, third_party/llama.cpp/ggml/include/ggml.h:409), and neither do
  the :324/:348 bench lists; iq_parity.cpp:30's name list is the 10 formats, no IQ1_S. The report's "26 of the 28
  sites' formats" arithmetic holds (28 sites - the 2 IQ1_S sites).
- The build claims: the three binaries exist under scratch/build-iq1s-shiftmask/qfn/ at the report's sizes (iq_parity
  26.8 MB, iq_multi_parity 26.9 MB, mmq_qwen4_parity 66.2 MB); `ninja -n strata_kernels strata_mmq` says "no work to
  do" - the built objects are from exactly these sources. tools/iq_fixture.py exists (engines/qfn/tools/) and the
  ctest fixture wiring is as described (CMakeLists.txt:1340-1346). VERSION stays 1.3.7-rc1; CHANGELOG untouched
  (neither in the diff).
- check_non_linux.py: re-ran here - **31 of 31, rc 0**, reproducing the report's count.
- An independent recompile: touched the three sources (mtime only - `git status` stayed clean, contents untouched) and
  rebuilt `strata_kernels strata_mmq` with the build tree's exact flags: **rc 0**, 7 steps (iq_kernels.cu + its qwen4
  shape, s2_expert_grouped.cu + its qwen4 shape, moe_mmq.cu, two library links). The warnings are the pre-existing
  class the report documents (e.g. #20058-D in the native_gu_amd_kernel region, iq_kernels.cu:5293); none is new or
  in edited code. Compile only - nothing was run.

## 3. The brief's checklist

- **Feature OFF unchanged**: there is no feature flag - the port is an unconditional source-level replacement, and it
  is bit-exact by construction (section 1: same bits, same arithmetic, same indices). There is no OFF path whose
  behaviour could drift; this matches the plan's own posture ("bit-exact by construction", REPORT section 4 item 5).
- **Locks / threads / stdout**: the diff adds no lock, no thread and no output line anywhere - it touches device kernel
  sources, one header, NOTICE.md and the REPORT. Nothing to check; no interleaving surface.
- **Generated file**: serve/qfn_engine.py is untouched (absent from the diff stat); serve/server.py untouched; and
  tools/saguaro/extract_qfn_engine.py does not exist in this tree (the report's note is correct) - the generated-file
  rule is moot, as the report says.
- **Tests that really exercise the change**: see section 4 - the two parity tests reach 26 of the 28 sites' formats and
  chunk_dot on-card; mmq_qwen4_parity is the only IQ1_S signal (prompt path); the strata_q2_kernel hunk's only suite
  coverage is prefill_fused_moe_test (INFO-1).
- **Paths outside the repo / secrets**: the diff touches six repo files, all relative. The one external write the
  report discloses (the pinned llama.cpp zip via setup.get_llama_cpp into third_party/llama.cpp) is gitignored
  (check-ignore rc 0) and absent from the diff; the gh reads are disclosed (REPORT section 6). A scan of the diff for
  key/token/password/private-key patterns is clean; the only URL is the public upstream repo's credit line.

## 4. What this review ran, and what the card must

Ran here (off-card, CPU-only): tools/check_non_linux.py (31/31 rc 0) and the touched-TU recompile of section 2. The
three named test modules were **not** run - all three are GPU tests (cudaMalloc / kernel launches throughout:
iq_parity.cpp:31-32, iq_multi_parity.cpp:49-50, mmq_qwen4_parity.cpp:68-89), so the run ban applies; they are the
manager's list (REPORT section 4 items 1-5), which stands as written. On-card, the coverage maps as: iq_parity ->
`native_mmvq` + `iq_dequant_f32` over its 10 formats (26 of the 28 sites' formats, minus IQ1_S); iq_multi_parity ->
`iq_mmvq` old-vs-new bitwise (its type list) plus `check_grouped` -> `native_expert_grouped` -> `moe_grouped_s2` ->
gu/down_grouped_kernel -> **chunk_dot** (so the s2 hunk is covered there); mmq_qwen4_parity -> the prompt MMQ path
(llama.cpp's mul_mat_q, untouched - a regression gate on the rebuilt strata_mmq and the suite's only IQ1_S parity
signal). The IQ1_S decode sites (current :262, :1115) carry the iq_mmvq<19> decode path and have no synthetic parity
test (INFO-2); the timing note (REPORT section 4 item 4) is the right instrument for them.

## 5. Findings

**NIT-1** - engines/qfn/include/strata/kernels/packed_byte.hpp:32: the file has no trailing newline (the diff shows
"\ No newline at end of file"). Upstream's include/basalt/kernels/packed_byte.hpp ends with one, and every sibling
header checked (lane_xor.hpp, dp4a.hpp, cvec.hpp) ends with one too. Cosmetic; no compile effect (the rc 0 builds
cover it). One character whenever convenient.

**INFO-1** - the strata_q2_kernel hunk (moe_mmq.cu:136-143) is exercised by none of the plan's three named tests:
mmq_qwen4_parity runs the prompt product (moe_mmq.cu:661's mul_mat_q path), not the blob gather. The suite's coverage
exists - engines/qfn/tests/cuda/prefill_fused_moe_test.cpp:158 calls `mmq::gather_strata_q2` (moe_mmq.cu:850-854) -
and it is a registered CTest (CMakeLists.txt:2518-2521, SKIP_RETURN_CODE 77 without a GPU), but it is neither on the
plan's named list nor on the report's card list. The report does not overclaim (it scopes mmq_qwen4_parity to gating
"the rebuilt strata_mmq ... links and runs"), and the hunk is bit-identical by construction; the manager may want to
add prefill_fused_moe_test to the card list for direct coverage of this one hunk.

**INFO-2** - the two IQ1_S decode sites have no synthetic parity test, confirmed: type 19 (IQ1_S, ggml.h:409) is in
none of iq_parity.cpp:30's names or iq_multi_parity.cpp's lists (:324/:348/:444/:448). The report discloses exactly
this (REPORT section 5 open question 3) and leaves the fix (adding type 19 to iq_multi_parity's lists) to the
manager; the live UD-IQ1_S run (REPORT section 4 item 4) is the only end-to-end gate for those two sites until then.
Accurate as written - recorded so the gap is not lost.

**INFO-3** - PLAN-port-iq1s-shiftmask.md:1 labels the base "saguaro/q1-rel-137 (v1.3.7-rc7)"; the tree's VERSION is
1.3.7-rc1 and branch saguaro/q1-rel-137 points at cde67168cb (verified) - the report's base description ("1.3.7-rc1 +
the slot-picture-saves fix") is the accurate one and the brief's range is authoritative. A labelling drift in the plan,
not in the port; no action.

## 6. Review compliance

Read-only on the code: the only file written is this REVIEW-RESULT.md, and the only commit is its own. The one tree
mutation was `touch`ing the three touched sources to force the independent recompile of section 2 - mtime only,
contents untouched (git status clean before and after); ninja wrote only under scratch/build-iq1s-shiftmask. No GPU
touched: no test binary run (the three are GPU tests and stay the manager's), no engine, no nvidia-smi; every run here
was a compile or a repo tool. No sub-agents; relative paths only; no cd, no git stash, no git add -A; the one scratch
file this review added is scratch/iq1s-review-base.cu (the base extract for the 28-line check). No attribution
trailers. The manager's card list stands as the report wrote it (REPORT section 4), plus optionally prefill_fused_moe_test
per INFO-1.