# REVIEW-RESULT: PR #20 — Pascal (sm_60/sm_61) decode attention kernels

**Verdict: MERGE-WITH-NITS**

Merge (plan item 1) and the analysis report (fd1ce85688) are committed on top of
v1.3.10-rc4; the merge commit 20059cb1d0 is clean (no conflicts — the combined
diff against both parents shows only the PR's own additions plus rc4's three
shared-file edits). Every required plan item is done; no test was weakened; no
item is missing or deferred. The card check (plan item 6) remains the plan's own
precondition before the merge lands, and this review found no reason to doubt it
will pass: this review verified the scores_p40 "same bits" claim **from source**
(see below), which the report could not.

## Findings

### M1 (was: "scores FMA chain unverifiable") — RESOLVED, not a defect

The report (REPORT-pr20-review.md:49,52) marked scores_p40's bit-identity "Plausible
but not verified", worrying that the pinned chain
`__fmaf_rn(x.w,qx.w, __fmaf_rn(x.z,qx.z, __fmaf_rn(x.x,qx.x, __fmul_rn(x.y,qx.y))))`
(engines/qfn/src/kernels/cuda/scores_p40.cuh:67-68) might not match the plain
expression `k4.x*q4.x + k4.y*q4.y + k4.z*q4.z + k4.w*q4.w`
(engines/qfn/src/kernels/cuda/qsa_select.cu:1429, inside `block_scores_multi_body`,
the body of `block_scores_multi_kernel` at :1443) whose FMA contraction is
compiler-determined. This review settled it:

- **Per-lane dot contraction:** compiled both forms with
  `/usr/local/cuda-13.1/bin/nvcc -arch=sm_75 -ptx` (scratch/review-fma-check.cu).
  The plain expression contracts as: plain `mul` on the **second** term
  (`%f2*%f10` = k4.y·q4.y), then `fma` folding in first, third, fourth terms.
  The pinned chain has exactly that structure (seed `__fmul_rn(x.y,qx.y)`, then
  fma on x.x, x.z, x.w). Identical association and identical rounding points.
  (Contraction is a frontend/NVVM decision, so the sm_75 PTX is representative of
  the author's CUDA 12.8 sm_61 build; the card check is the final arbiter.)
- **128-term reduction order:** the new kernel pairs float4 i with i+16
  (`d[i] = dot(i)+dot(i+16)`, scores_p40.cuh:65-69 — the butterfly's o=16 step)
  then tree-reduces with o=8,4,2,1 (:72-74). Symbolic tree comparison
  (scratch/review-reduction-check4.py) shows the resulting association tree is
  **exactly** the original's 32-lane `__shfl_xor_sync` butterfly (16,8,4,2,1,
  qsa_select.cu:1431) for the value lane 0 writes.
- **Head accumulation:** original `score += max(d,0)` over h=0..3 gives
  `((m0+m1)+m2)+m3`; new kernel `__fadd_rn(__fadd_rn(__fadd_rn(m,m1),m2),m3)`
  with m1..m3 = `__shfl_down_sync` 1,2,3 over the 4 heads in consecutive lanes
  (IDX_HEADS=4, qsa_select.cu:33) gives the same left-to-right order
  (scores_p40.cuh:76-78). Same `+1e9f` tail-block treatment (:79 vs
  qsa_select.cu:1435).

So scores_p40 is bit-identical to block_scores_multi_kernel **from source**. The
report's caution was reasonable but is no longer needed for this kernel.

### M2 — report omits the attn_merge_v2 default flip on Pascal (report gap, not a code defect)

qsa_decode_attn.cu:1012-1014: with SAGUARO_ATTN_P40 on (the default) and
`STRATA_ATTN_PRE75_BUILT`, `attn_merge_v2()` returns 1 when the env is unset, so
**every** Pascal attention path switches its merge kernel from `attn_merge_kernel`
to `attn_merge_v2_kernel` (launch_merge, :1019-1026). The comment at :1018 claims
v2 is "bitwise the same output" (existing parity harness), but the report's
summary/file list never mentions this behavioral default change. It is covered by
the plan's card check (greedy bitwise off-vs-on), so it is not blocking — but the
report should have listed it. With the switch off, the prior default is restored
(`attn_p40_on()` false → `daily_attn()` path), so the OFF arm is unchanged.

### N1 — attn_chunk_p40 coverage boundary (not noted in report)

attn_chunk_p40 is wired only into the batch chunk pass
(qsa_decode_attn.cu:1106-1110, `launch_chunks_batch`); the single-query
`qsa_decode_attn` path (:1298-1316) keeps `attn_chunk_kernel_pre75` on Pascal.
Correct bits, just no speedup there. Worth one sentence in the report.

### N2 — masked-cell loads in attn_chunk_p40

attn_p40.cuh:83,88 load row `max(rr[j],0)`'s K/V codes unconditionally, including
for masked/out-of-range cells; the original never touches memory for masked cells
(qsa_decode_attn.cu:666,692-694). Out-of-bounds reads would need a zero-row K/V
pool with every cell of the block masked — practically unreachable for a resident
window — but it is a real (if harmless-in-practice) widening of the load set.

### N2 — gate breadth

The runtime gate is `maj == 6` (scores_p40.cuh:95, topk_p40.cuh:294,
attn_p40.cuh:188), i.e. any CC 6.x, not strictly sm_60/sm_61 as the PR text says.
Desktop Pascal is 6.0/6.1 only, so this is cosmetic; a future 6.2 card would take
the kernels too.

### N2 — minor report inaccuracies

Line references drift by one in places (e.g. the scores_p40 launch guard is
qsa_select.cu:2210 with the launch at :2211; the topk_p40 launch is at :3240 with
the `#if` at :3239). The report's §2.1 says the reduction uses "80 shuffles" for
the original vs the new kernel's serial form — accurate, but the report does not
note that the new kernel's serial order was itself the thing needing proof (now
proved, see M1).

## Verified sound (no findings)

- **topk_p40** (topk_p40.cuh): the sampling bound is sound — the accept check
  `(n-1)*R >= width` (:218) guarantees the candidate set holds every block at or
  above the true width-th key, and the radix digit rule (`tp_digit`, :132-153)
  picks the same digit and `above` as the original's serial scan
  (qsa_select.cu:1305-1313): the crossing condition is identical and at most one
  bin satisfies it. The fallback `tk_wide_body` (:17-128) is equivalent to
  `block_topk_wide_kernel<false>` (qsa_select.cu:1266-1376): the warp-scan prefix
  replaces the serial per-warp loop (topk_p40.cuh:82-99 vs qsa_select.cu:1337-1347)
  with identical results, and the emit phase (:102-127) is textually the original's
  (:1350-1375). The report's open question 2 is answered: the refactor is
  equivalent.
- **attn_chunk_p40** (attn_p40.cuh) vs `attn_chunk_kernel_pre75<1>`: the dot
  expression is textually identical (attn_p40.cuh:107-108 vs
  qsa_decode_attn.cu:679-680), same `reduce12`/`warp_max_x`/`warp_sum_x`, same
  int8 product `(float)code * sc` with the same isfinite handling, same ascending
  fold with `fmaf` (:144-151,156-173 vs qsa_decode_attn.cu:744-770), same
  `part_acc/part_m/part_l` layout.
- **Gating** (plan item 3): compile-time `#if !defined(__HIPCC__)` wraps all three
  includes/launches (qsa_decode_attn.cu:774-776; qsa_select.cu:2210-2216,
  2945-3155, 3239-3243); runtime `maj == 6` plus attn's `G != 8` and scores'
  `nq>=1 && nq<=8 && max_blocks < (1<<24)` (scores_p40.cuh:102). With a switch off,
  the control flow falls through to the unchanged existing kernels
  (qsa_select.cu:2238-2243 multi; :3243 wide<false>; qsa_decode_attn.cu:1112-1127
  STRATA_ATTN_CHUNK_SEL). Nothing changes on sm_75+ or HIP.
- **Merge faithfulness:** the five kernel files are byte-identical between the PR
  head 502b9a22f1 and HEAD; `ref/pr-20.diff` matches the PR commit's diff (only
  hunk-header labels differ); the merge preserved both sides (rc4 + exactly the
  PR's three shared-file additions).
- **Tests not weakened:** the PR's only test change adds three NEUTRAL switch
  classifications to tools/test_repeatable_switches.py (the required
  classification, not an assertion change); stale/overlap checks still pass.
- **No locks/threads/stdout issues** in the new code; gate functions use
  function-local static init (thread-safe) with a per-device cache, the same
  pattern as the existing gates. **No secrets or out-of-tree paths** in the diff.
- **CPU tests** (plan item 5), re-run by this review (logs scratch/review-*.log):
  test_repeatable_switches 5 OK, test_settings_doc 5 OK, test_engine_env_names
  8 OK, check_hip_compat exit 0, check_pre75 exit 0 (188 sources),
  gen_env_switch_table --check exit 0. Compile-only: qsa_select.cu and
  qsa_decode_attn.cu build clean for sm_75 (qsa_select with the same two warnings
  the report cites). sm_61 is unsupported by CUDA 13.1 (`nvcc fatal: Unsupported
  gpu architecture 'sm_61'`); the author's CUDA 12.8 build is the only sm_61
  evidence, as the report states.

## Plan conformance

1. Merge onto v1.3.10-rc4 — **done** (20059cb1d0; clean, no conflicts, both sides'
   intent preserved).
2. Read every changed kernel against the one it replaces — **done** (REPORT §2;
   this review re-read all three pairs and proved the scores_p40 bit-identity from
   source; topk and attn equivalences confirmed).
3. Gating (sm_60/sm_61 only, never HIP; nothing changes on sm_75+/HIP) — **done**
   (REPORT §3; re-verified).
4. Fallback paths are the existing kernels unchanged — **done** (REPORT §4; the
   topk fallback's `tk_wide_body` refactor confirmed equivalent here).
5. CPU tests + compile-only — **done** (REPORT §5-6; all six re-run and pass;
   sm_75 compiles; sm_61 not buildable with the available toolkit, stated).
6. Card check for the manager (Paul's P40, GPU 1; off-vs-on, UD-Q4_K_XL +
   UD-Q6_K, greedy bitwise, decode tok/s at 4K/60K) — **specified** (REPORT §7);
   execution is the manager's, on hardware this review cannot touch.

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md and
tools/review_lint.py do not exist in this branch; the PR touches no documented
SPEC rule).