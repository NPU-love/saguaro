# REPORT-port-sm61-expert-grp-v2 (issue #16's reporter's second patch version, 1.3.10)

Base: saguaro/q1-port-sm61-expert-grp-v2 at 4ecdd93718 (the v1 port branch after its FIX-REPORT disposition:
0298247c42 port, de066da65e test, bd19550f7b docs, 59cca1cf7b sweep, fc3c4bc730 report rewrite, 5d990bee00 the
HIP blocker fix, f239ada673 the NIT, 4ecdd93718 the FIX-REPORT). Role: coder, unattended. Plan:
PLAN-port-sm61-expert-grp-v2.md; inputs ref/issue-16-comment2.md (the v2 patch + the overnight results),
ref/issue-16.md (v1), ref/issue-16-comment1.md. The v1 REPORT (REPORT-port-sm61-expert-grp.md) carries the
baseline study (§2-§5) and the port's construction details (§6); this report does not repeat them.

**Outcome.** The plan's steps 1-4 are carried out. Two content commits plus this report:

- `377e8d9077` - the Q8_0 kernel (T == 8) behind SAGUARO_SM61_EXPERT_GRP: engines/qfn/src/kernels/cuda/
  sm61_expert_grp.cuh (the T == 8 branch, kSm61GrpBlk<8>, the `T != 8` guard on the staged activation sums, the
  header), the type-8 addition to the two dispatch heads in iq_kernels.cu, the parity test's Q8_0 extension
  (sm61_expert_grp_parity.cpp) and its CMakeLists comment. Its message also records the step 1-2 verdicts.
- `94169b3848` - the docs: the SETTINGS.md row (types Q4_K / Q5_K / Q6_K / Q8_0, not token-identical, sm_61
  only) and the NOTICE credit as in v1, updated.
- this commit - the REPORT.

**Steps 1 and 2 changed no file** - step 1 is a confirmation (the diff), step 2 a keep-ours verdict - so they
carry no commit of their own; their findings are in 377e8d9077's message and §1-§2 below.

**What was kept from whom** (the plan's question):

| piece | from | as ported |
|---|---|---|
| kernel skeleton, tiling, Q5_K + Q6_K branches, Q4_K branch | the reporter (v1; the Q4_K independently re-derived by them in v2) | in the tree since v1, with the port's additions: the Q6_K branch's 64-bit shifts instead of `__funnelshift_r` (5d990bee00, the HIP rule), the alignment check + byte-copy fallback, the cc 6.1 gate, the start-up line, the T == 13 static_assert |
| the Q4_K branch (T == 12) | BOTH - identical instruction for instruction (§2) | this tree's kept: same machine code, its static_assert strictly stronger (exact dm @ 0 / scales @ 4 / qs @ 16 vs their qs % 16) |
| the Q8_0 branch (T == 8), kSm61GrpBlk<8> = 8 * 34, the `if constexpr (T != 8)` s_b guard, type 8 in the two dispatch heads | the reporter (v2) | verbatim except the one required transformation: `__funnelshift_r(l, l1, odd)` -> the 64-bit shift `(uint32_t) (((u64) l1 << 32 \| l) >> odd)` (§3) |
| every speed / accuracy number | the reporter (v1 and v2) | labelled theirs in the docs until our P40 re-measurement (§5) |

## 1. Step 1 - the diff, and the unchanged-kernel confirmation

Both patches' .cuh were extracted from the two reference files (scratch/v1.cuh.txt, scratch/v2.cuh.txt; the
extraction and diffs are scratch/ artifacts) and diffed mechanically:

- **Their v1 -> v2**: the Q6_K and Q5_K branch bodies are BYTE-IDENTICAL - the v2 diff touches only the header
  comment, kSm61GrpBlk (adds 8 * 34 and 144), the `if constexpr (T != 8)` guard on the staged activation sums,
  the two new branches (T == 8, T == 12) and the dispatch heads (types 8 and 12 added). Their "the Q5_K and
  Q6_K kernels did not change: their SASS is the same as in the first version" therefore holds at source level;
  the SASS itself is unverifiable on this box (no nvcc - §5.1).
- **Their v2 vs our branch**: everything else differs only by the v1 port's additions, all kept (they are the
  plan's requirements for this branch): the alignment check (down_off declines at launch; each group's base
  checked in the kernel with the byte-at-a-time copy), the cc 6.1 gate (`sm61_grp_cc_ok`, off on HIP), the
  start-up log line, the T == 13 static_assert in the Q5_K else branch, the Q6_K branch's 64-bit shifts (the
  HIP fix), and the stronger Q4_K static_assert. Their v2 carries none of these - it is written against vanilla
  1.3.9. Semantically our Q5_K / Q6_K are theirs: the one source difference (the shift form) is exact for the
  only shift amounts the kernel takes (odd in {0, 16} < 32; verified CPU-only in v1 on 800000 cases and again
  here in §4.1 for the Q8_0 pattern).

## 2. Step 2 - the Q4_K verdict

Their v2's T == 12 branch and this tree's are IDENTICAL IN EVERY INSTRUCTION (scratch/q4k_theirs.txt vs
scratch/q4k_ours.txt, one differing line): same `qs` uint4 indexing (`[2 * p + q]`), same h0 / h1 activation
slots, same `0x0F0F0F0F` low / high nibble dp4a pair, same `k_scale_min(b->scales, 2 * p, aux)`, same dm / s_d /
s_b accumulation. Both are "the Q5_K kernel without the fifth bit" - ours was written by substitution in v1
(v1 REPORT §4), theirs confirms the derivation. The one differing line is the static_assert: theirs
`sizeof(block_q4_K) == 144 && offsetof(block_q4_K, qs) % 16 == 0`, ours also pins `dm == 0` and `scales == 4` -
the exact layout the branch's byte arithmetic (BB = 144 stride, the uint4 load at bb + 16) assumes.

**Kept ours.** The plan's rule ("theirs if equal or better, ours if theirs has a flaw") meets a case it does
not name: theirs is not flawed, but it is not better either - identical machine code, and adopting their line
would only WEAKEN the compile-time gate. Swapping would be churn with nothing to gain, so this tree keeps its
branch and the credit situation is unchanged: NOTICE already carries the issue #16 reporter for the kernel
family, and their v2's measurements (2x P40 UD-Q4_K_XL: +15..+24 % decode, the JSON test +9 -> +18 % over v1's
Q5_K/Q6_K-only patch) now back the instance with on-card numbers - the v1 REPORT §4's "written by substitution,
uncompiled and unrun" flag is answered on the measurement side (the compile and card run are still owed, §5).

## 3. Step 3 - the Q8_0 port

Their T == 8 branch, ported with ONE transformation the tree's own HIP rule requires (5d990bee00, REVIEW-RESULT's
HIGH: the HIP build compiles this source and has no `__funnelshift_r`): their v2 APPLIED VERBATIM TO OUR BRANCH
WOULD REINTRODUCE THAT BLOCKER - their new Q8_0 branch calls the CUDA-only intrinsic. The port replaces
`__funnelshift_r(l, l1, odd)` with the 64-bit shift form the Q6_K branch already uses - exact here because
`odd = ((o + 2) & 2) << 3` is 0 or 16, < 32 (o = bo + 34m with bo a 16-byte multiple, so odd is 16 exactly for
the even block index m, 0 for the odd ones; the last block of a row, m = 7, is always odd -> always the guarded
case). Everything else is verbatim: the 34-byte block reads (`o`, `lp = s_w + ((o + 2) >> 2)`), the
`j == 7 && !odd ? 0u : lp[j + 1]` last-word guard (which also bounds the read: for even m the lp[8] word's
upper half is the next block's d, inside the image; the guarded case never reads lp[8]), the two s_q slots per
32-weight block (u[8] = the activation block's 32 values in order), the dp4a chain into one int32, and the
one-scale-per-32 term `__half2float(d) * s_d[2 * k] * (float) a`. No activation sums - Q8_0 needs neither the
-32 offset nor mins, hence their `if constexpr (T != 8)` guard on the staged s_b, taken as written.

Around the branch:

- `kSm61GrpBlk<8> = 8 * 34 = 272` bytes per 256 weights (their entry; ours keeps this tree's ordering and
  fall-through style).
- Dispatch: `TG == 8` / `TD == 8` added to the two `if constexpr` heads (iq_kernels.cu:4654, :4748). The
  instantiation already exists: STRATA_GU_FMTS / STRATA_D_FMTS carry type 8 for Qwen4 (:797-798), `Fmt<8>` /
  `vec_dot_q8_0_q8_1` (:782, :595), `iq_row_bytes(8)` = n/32 * 34 (:5112), `is_iq(8)` (:3459/3461), and the
  grouped switch takes it (:6017-6022, :6039-6044 - the head at :6049's own comment names "Q8_0 down").
- **Alignment check + fallback apply unchanged** (the plan's "same alignment check + fallback"): both are
  type-agnostic. The host's `down_off % 16` test holds for Q8_0 (gu_row = 2048/32 * 34 = 2176 = 16 * 136, so
  down_off = 2 * n_ff * gu_row stays a 16-byte multiple), and the kernel's base test + byte-copy fills the same
  shared memory the branch reads; ROW = NB * 272 is a 16-byte multiple for both halves (GU 8 * 272 = 2176, down
  2 * 272 = 544), so `r0 * ROW` keeps the fast path's alignment.
- Shared memory: the Q8_0 gate/up stages 34816 (s_w) + 2048 (s_q) + 1024 (s_d/s_b) = ~37 KB of static shared
  per block, against the Q6_K's ~29 KB - inside the 48 KB static limit, but the occupancy effect is the card
  test's to measure (their +22..+46 % Q8_0 numbers already include this tiling).
- **The parity test extends to Q8_0**: type 8 joins the tolerance cross product - the default build (Q6K experts
  on, CMakeLists.txt:105) now runs 4 types -> 16 gate/up x down pairs x 2 plans = 32 tolerance cases at the
  house 3e-2 bound, 14 of them exercising the T == 8 branch in at least one half; the declined shape (2560) and
  the uncovered type (Q2_0 both halves) stay bitwise; the unaligned-base fallback stays (13, 13): the copy path
  it tests is the same type-agnostic byte-copy code for every T, and with zero blobs no branch's compute can
  produce a nonzero term regardless, so a Q8_0 fallback case would add nothing to (13, 13) - the Q8_0 compute
  is gated by the 14 tolerance cases. `random_rows` already handled type 8 (block_values 32; d @ 0
  written finite, qs @ 2 left random - the comment now says so). The CMakeLists comment follows. The ref file's
  record count changes (20 -> 34); the check arm's magic/count validation refuses a stale file loudly.
- The engine log line and the .cuh header now name Q8_0 (the reporter's v2 header wording for the type list,
  plus the port's note on the shift transformation and the Q4_K identity).

## 4. What runs on this box, and what was verified (CPU-only)

No GPU, no nvcc, no ROCm here (as in v1): nothing was compiled for a device and no card was touched. What was
run, all CPU-only:

1. **scratch/q80_check.cpp** - a host mirror of the T == 8 branch, line for line (extraction, dp4a chain,
   activation staging, both shapes: NB 8 / RB 16 gate-up and NB 2 / RB 32 down), over 120 random images x every
   k of every row, in exactly-sized 16-byte-aligned allocations under ASAN+UBSAN: the extracted 32 bytes equal
   the block's qs exactly at BOTH alignments (odd 0 and 16); the int32 accumulator equals an exact int64
   reference sum; the float term sits within 1e-5 relative of an exact double reference (a wrong scale index -
   s_d[k] for s_d[2 * k] - or a wrong block would not survive); no read past the last block (the j == 7
   guard's bound). Plus 200000 cases confirming the 64-bit shift form equals `__funnelshift_r`'s semantics for
   the shifts it takes (0 and 16). **0 failures**, -Wall -Wextra clean, g++ 14.2.
2. **The parity test's host syntax** - a stub cuda_runtime.h (scratch/stub/, the v1 method) with
   `g++ -std=c++20 -fsyntax-only -Wall -Wextra`: clean with SAGUARO_Q6K_EXPERTS on and off. The real nvcc
   compile is owed (§5.2).
3. **tools/check_hip_compat.py** rc 0; **tools/check_pre75.py** rc 0 (185 sources; the new branch adds no
   sm_70+ intrinsic and no raw `__dp4a` - STRATA_DP4A as always).
4. **tools/test_settings_doc.py** 5 OK; **tools/test_tuning_doc.py** 3 OK (the SETTINGS row).
5. **tools/gen_env_switch_table.py --check** rc 0 - no new switch (SAGUARO_SM61_EXPERT_GRP was registered in
   v1; serve/env_switches.py unchanged, so no regeneration and no test_repeatable_switches re-run needed).

The block layouts the branch static_asserts were verified by reading against engines/qfn/third_party/ggml/
ggml-common.h: block_q8_0 = { ggml_half d; int8_t qs[32]; }, 34 bytes, qs @ 2 (:253-256, whose own static_assert
pins the size); block_q4_K's dm @ 0 / scales @ 4 / qs @ 16 (:329-337) re-confirmed for the §2 verdict.

## 5. GPU / card tests owed to the manager (none run here)

1. **The sm_61 CUDA compile** (nvcc 12.x - CUDA 13 dropped Pascal; the Qwen4 geo copy, iq_kernels_qwen4.cu,
   pulls the .cuh): the T == 8 branch, its static_asserts and the dispatch edits are uncompiled anywhere.
2. **The HIP compile** (or tools/hip_syntax_check.py with a ROCm install): the shift-form transformation is the
   blocker's gate - check_hip_compat's rc 0 is a name scan, not a compile. Their v2 verbatim would fail here;
   the ported form is the 5d990bee00 pattern.
3. **`ctest -R sm61_expert_grp` on a P40** (both arms): the 32 tolerance cases - the 14 Q8_0 ones gate the new
   branch's numerics (an extraction or indexing error would show as an O(1) relative L1, not a subtle one; if
   one fails, the `(o + 2) >> 2` / `odd` indexing and the s_d[2 * k] scale are the first suspects), the
   declined shape and uncovered type stay bitwise, the fallback case exercises the byte-copy path.
4. **The full engine build + the existing expert tests with the switch off**: the off path is byte-identical by
   construction (the heads sit ahead of every existing gate and return false with the switch off).
5. **The plan's P40 card load** (the REPORT's card-load item; no card time was taken in this run): UD-Q4_K_XL,
   UD-Q6_K, and a Q8_0 quant if the box has one - switch off vs on (the same binary both arms), 1-4 chats,
   8K and 32K reads **with an empty session folder before each load** (the reporter's first 2-card read arm
   gave 20,000-40,000 tok/s because the engine took both prompts back from the previous run's session folder -
   those figures were left out of their table; the same trap applies here), plus the KL check vs default
   (tools/qfn/kl.py) and the checkable-question sets. Greedy equality is NOT expected (the summation reorder);
   the KL / question sets are the accuracy gate. The reporter's numbers to reproduce or correct, labelled
   theirs until then: UD-Q4_K_XL 2-card decode +15..+24 % (1-card +12..+19 %), Q8_0 2-card +22..+46 %, reads
   flat (+-1 %), 1834 on vs 1830 off of 1860 (the 620-question set, 3 arms; v1's 932-question UD-Q6_K tie
   908/909 stands as the earlier arm). Coverage to witness: UD-Q4_K_XL 41/41 gate/up + 41/41 down, UD-Q6_K
   41/41 both halves (its Q8_0 layer joins), Q8_0 41/41 both halves. The engine's start-up line
   (`saguaro sm61-expert-grp:` ... Q8_0) witnesses the on-arm.
6. Carried from v1 (unchanged): the p40_sweep.sh Qwen4 list now also sweeps SAGUARO_KQ_SPLIT /
   SAGUARO_EXPERT_V2K (bitwise - the identity gate applies); a P40 sweep of a Qwen4 config measures them for
   the first time.

## 6. Open questions for the manager

1. **The reporter's handle and license - still absent.** issue-16-comment2.md carries the same LLM note
   (Claude Opus 5.5) and no handle, no license statement; the credit names "the issue #16 reporter" (v1's open
   question 1 stands, now across both patch versions).
2. **The Q4_K and Q8_0 branches are uncompiled and unrun here** (v1's open question 2, extended): the parity
   test is their gate; §3 names the first suspects per branch.
3. **The "same SASS" claim**: confirmed at source level (§1), not at SASS level (no nvcc here). If the manager
   wants the SASS identity itself, the sm_61 compile of both branches and a cuobjdump diff would settle it.
4. **The Q8_0 gate/up's ~37 KB static shared per block** (§3): inside the limit; the occupancy effect is for
   the card test, and their measured gains already include this tiling.
5. **v1's open questions 3-6 stand**: the KQ_SPLIT / V2K naming-line gap; the sm_61 defaults rule can never
   admit a non-bitwise switch (SAGUARO_SM61_EXPERT_GRP stays opt-in by construction); a Qwen4-shape CPU-
   reference arm for the expert kernels.
6. **The reporter's offer** (comment2's last line): they will rerun the tests on 1.3.10 with our port when it
   is out - an independent pair of eyes on the merged tree, if the manager wants it.
7. **Steps 1-2 carry no commits of their own** (a confirmation and a keep-ours verdict changed no file); their
   record is 377e8d9077's message and §1-§2.

## 7. Constraints observed

No GPU touched (no CUDA/HIP test binaries, no engine, no nvidia-smi); no nvcc or ROCm on this box, so every
device compile and run is listed owed (§5). No sub-agents; no questions asked. Relative paths only; no cd, no
git stash, no pkill -f / pgrep -f, no git add -A (named-path adds; this REPORT is named in the shared
info/exclude - force-added, the house way as v1's REPORT and FIX-REPORT were). The PLAN file and ref/ inputs
stay untracked/ignored as placed. serve/qfn_engine.py untouched (no server change; the engine reads the switch
in the kernel TU). The off path is byte-identical by construction. scratch/ holds this run's verification
artifacts (the q80_check source and binary, the stub header, the patch extractions and diffs) - gitignored,
left in place as evidence.