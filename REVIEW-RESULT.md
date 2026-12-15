# REVIEW-RESULT - port-sm61-expert-grp-v2

VERDICT: MERGE-WITH-NITS

Reviewed `git diff 4ecdd93718d6f551c7647612e3fd86866eabee26..HEAD` (3 commits: 377e8d9077 the Q8_0 kernel + dispatch
heads + parity extension, 94169b3848 the docs, 4f3c23fb7d the REPORT) against PLAN-port-sm61-expert-grp-v2.md and
REPORT-port-sm61-expert-grp-v2.md. No code was edited; this file is the only write. No GPU of any kind was touched
(no CUDA/HIP test binary, no engine, no nvidia-smi; no nvcc or ROCm on this box); every check below is CPU-only, run
one at a time. The delivered diff is technically sound - the Q8_0 port is correct as far as source-level and
CPU-mirror verification can take it, the off path is byte-identical by the v1 construction, the docs' numbers all
trace to ref/issue-16-comment2.md, and every CPU claim in the REPORT reproduces. The one finding that needs the
manager's decision before merge is MEDIUM-1: the plan's two UPDATE items (dated Ken 12-14) are carried nowhere in
the diff and named nowhere in the REPORT - with timeline evidence that they arrived after the coder's run, this is
a scope question to dispose, not a defect in what was delivered.

## Findings

### MEDIUM-1 - the plan's UPDATE and UPDATE 2 (PLAN-port-sm61-expert-grp-v2.md:15-16) are unimplemented and unmentioned; the manager must dispose

The plan as it stands carries two items beyond steps 1-4, and the diff carries neither:

- **UPDATE (PLAN:15) - the sm_61 default, prepared.** "If the P40 card test shows it faster, SAGUARO_SM61_EXPERT_GRP
  becomes an sm_61 DEFAULT (all four types, Q8_0 included). Prepare that: write the sm_61 table row and its docs as a
  separate last commit, so the manager can keep or drop it after the card test." No such commit exists: the sm_61
  defaults table (engines/qfn/src/core/nv_defaults.cpp:69-87, the `mj == 6 && mn == 1` branch) still carries only
  SAGUARO_PATTN_SM60 (:78) and SAGUARO_DENSE_F32 (:85), and the docs keep the switch opt-in. Note the table's own
  entry rule (:71-75's comment: a switch joins "only when it is faster on a P40 AND its greedy tokens equal the
  default's (GDN_CHUNK changes bits, so never)") excludes this non-bitwise switch by its own terms - v1's REPORT open
  question 5 recorded exactly that ("the sm_61 defaults rule can never admit a non-bitwise switch"), and the UPDATE
  overrides it with Ken's rationale ("it rounds less than row_dot"). The prepared-commit shape is the right way to
  hold that decision open; it was not written.
- **UPDATE 2 (PLAN:16) - the sm_75 opt-in.** "Let SAGUARO_SM61_EXPERT_GRP=1 run on sm_75 (T4) as an OPT-IN only (no
  T4 table change): widen the gate to cc 6.1 and 7.5, same kernels (dp4a is native on both), tolerance test covers
  both." The gate still admits 6.1 only (engines/qfn/src/kernels/cuda/sm61_expert_grp.cuh:200,
  `maj == 6 && mnr == 1 ? 2 : 1`), the parity test still skips off 6.1
  (engines/qfn/src/kernels/sm61_expert_grp_parity.cpp:340-343, and its :13-14 header), and the docs still say
  sm_61-only (docs/SETTINGS.md's row, NOTICE.md's "sm_61-gated"). No widening, no T4 arm.

**Timeline evidence that these arrived after the coder's run** (stated because it decides the disposition): the
separate PLAN-UPDATE-port-sm61-expert-grp-v2.md (untracked) has mtime 22:46:41 - inside the coder's active window
(first scratch artifact 22:40:58, first commit 23:06:04); the PLAN file's own mtime, 23:16:53, coincides to the
second with REVIEW-BRIEF.md and opencode.json - the review setup; and the REPORT (committed 23:16:05) mentions
neither UPDATE, addresses nor disclaims them. The coder's v1 pattern was to act on UPDATEs it had (0298247c42,
de066da65e and 59cca1cf7b each carry "UPDATE 2's item ..." in their messages), so the REPORT's silence is most
consistent with the UPDATEs never having been re-issued to it. This review cannot prove which side of the coder's
run the append to PLAN happened on - hence a manager decision, not a fix demand:

- **(a)** confirm the UPDATEs postdate the run and re-issue them as a follow-up task. UPDATE 2 is small: widen
  `sm61_grp_cc_ok` (sm61_expert_grp.cuh:200) to (6,1) or (7,5), widen the parity test's skip and header
  (sm61_expert_grp_parity.cpp:13-14, :340-343) to run both cc's, update the docs rows; the manager's own item is the
  mangonel A/B against the T4 staged family (EXPERT_V2K/KQ_SPLIT). One card-side fact for it: CC 7.5 also carries
  64 KB shared per SM, so the Q8_0 gate/up instantiation's ~37 KB (INFO-2) gives one block per SM on T4 too.
- **(b)** treat them as in-scope for this branch and direct them here - the delivered code is the right base for
  both (the kernel is type-templated and the cc gate is one condition).

Either way the diff merges: no correctness defect, the off path unchanged, and UPDATE 1's card-test condition has
not been met anyway (no card time was taken this run - REPORT §5.5).

### NIT-1 - the T == 8 instantiation keeps an s_b it never uses (sm61_expert_grp.cuh:45, :69, :103-122)

The reporter's `if constexpr (T != 8)` guard on the staged activation sums (sm61_expert_grp.cuh:69) is taken as
written (REPORT §3), but the `__shared__ int s_b[NH]` declaration (:45) stays for every T: the Q8_0 branch
(:103-122) reads no s_b, so the instantiation carries 512 unused shared bytes (GU; inside the ~37 KB figure). No
occupancy change (37888 vs 37376 both land one block per CC 6.x SM's 64 KB), and the shape is the reporter's own -
harmless, noted for completeness, no action owed.

### INFO-1 - check_hip_compat.py's SyntaxWarning on this box is pre-existing, not this diff's

`tools/check_hip_compat.py` prints `<string>:1: SyntaxWarning: 'int' object is not callable` on this box's Python
3.13 while still exiting 0 with its pass line. Traced: the tool's `_eval_if` (tools/check_hip_compat.py:156) evals
`#if __has_include(...)` conditions as `0(...)` - triggered by include/maya/hip_compat/cublas_v2.h. The tool is
untouched by this diff, the diff adds no #if directive, and none of the four changed code files contains
__has_include. Recorded so a future run does not read it as a new regression.

### INFO-2 - the shared-memory arithmetic behind REPORT §3's occupancy flag, re-checked

Q8_0 gate/up static shared per block: 34816 (s_w, WQ*4 uint32 = 2176*16) + 2048 (s_q) + 512 (s_d) + 512 (s_b) =
37888 B, inside the 48 KB per-block static limit as the REPORT says; against CC 6.x's 64 KB shared per SM, two
blocks do not fit (75776 > 65536), so the Q8_0 instantiation runs one block per SM where the Q6_K (~29.3 KB) and
Q5_K (~25 KB) ones fit two - the occupancy effect the REPORT routes to the card test, confirmed arithmetically. The
down instantiation (~18 KB) is unaffected.

## What was verified (with the evidence)

**The Q8_0 branch is correct as far as this box can establish** (sm61_expert_grp.cuh:103-122), checked line by
line:

- Indexing: `bo = sub * ROW + kb * BB` is a 16-byte multiple for T == 8 (BB 272 = 16*17, ROW 2176 = 16*136 GU /
  544 = 16*34 down), so `o = bo + 34 * (k & 7)` has o mod 4 in {0, 2} and `odd = ((o + 2) & 2) << 3` is exactly 16
  for an even block index m = k & 7 and 0 for an odd one - the REPORT §3's claim, re-derived.
- Extraction: `lp = s_w + ((o + 2) >> 2)` plus the 64-bit shift chain equals `__funnelshift_r(l, l1, odd)` for
  odd in {0, 16} (the tree's own HIP rule's form, 5d990bee00); reproduced here: 200000 cases, both shifts, 0 fails.
  The extracted 32 bytes equal the block's qs at BOTH alignments, and the `j == 7 && !odd ? 0u : lp[j + 1]` guard
  bounds every read: for m odd at the row's last block the guarded word would cross the image end; for m even
  (m <= 6) lp[8]'s bytes o+32..o+36 sit in the next block, which exists, and stay inside WQ*16 (max word index
  8695 < 8704 GU, 4343 < 4352 down). The d read (`__half2float` at byte o, o always even) is a natural 16-bit
  load.
- Pairing and scales: s_q[2k]/s_q[2k+1] through the int4 view are activation block k's 32 q8_1 values in order
  (the staging at :63-69 puts block (tid >> 1)'s half (tid & 1) in slot tid); u[j] pairs with qs bytes [4j, 4j+4);
  `s_d[2 * k]` is block k's scale (threads 2k and 2k+1 stage the same xb's `ds[0]`) - term for term the fallback
  `vec_dot_q8_0_q8_1`'s `d8_0 * d8_1 * sumi` (iq_kernels.cu:595-604, `__low2float(bq8_1->ds)` included). The int32
  accumulator is bounded: |a| <= 32 * 128 * 128 = 524288.
- kSm61GrpBlk (:32): `T == 8 ? 8 * 34` first, the rest reordered from the reporter's - the same mapping for
  T in {8, 12, 13, 14} (8 -> 272, 12 -> 144, 13 -> 176, 14 -> 210), verified equivalent.

**Port fidelity (the plan's steps 1-2).** The reporter's v2 T == 8 branch (ref/issue-16-comment2.md:223-243) vs
this tree's: identical but for the one required transformation (the 64-bit shift for `__funnelshift_r`) and the
comments - their v2 verbatim would indeed reintroduce the 5d990bee00 HIP blocker, as REPORT §3 says. Their dispatch
heads (ref/issue-16-comment2.md:137, :147) match iq_kernels.cu:4654 and :4748 character for character. The v1 -> v2
diff was re-derived from the two extractions (scratch/v1.cuh.txt, scratch/v2.cuh.txt): the Q5_K and Q6_K branch
bodies are byte-identical, the v2 diff touches only the header comment, kSm61GrpBlk, the s_b guard and the two new
branches - step 1's confirmation holds at source level (SASS itself needs the card box's nvcc; REPORT §6.3 owns
that). The Q4_K verdict re-verified: scratch/q4k_theirs.txt vs scratch/q4k_ours.txt differ in exactly one line, the
static_assert, and ours is strictly stronger - it pins dm @ 0 / scales @ 4 / qs @ 16, the layout the branch's uint4
load at bb + 16 and `k_scale_min(b->scales, ...)` assume (block_q4_K confirmed at ggml-common.h:329-337). Keeping
ours meets the plan's rule (theirs not flawed, ours not worse, their line weaker - adopting it would be churn).

**The wiring around the branch.** STRATA_GU_FMTS / STRATA_D_FMTS carry X(8) (iq_kernels.cu:797-798), Fmt<8> and
vec_dot_q8_0_q8_1 exist (:782-783, :595), iq_row_bytes case 8 = (n/32) * 34 (:5112), is_iq(8) in both arms
(:3461/:3463), and the grouped switches take type 8 through the two lists (:6019, :6043) - the instantiation the
new heads call already existed, as REPORT §3 says. The alignment gate holds for every Q8_0 shape: down_off =
2 * n_ff * gu_row (iq_kernels.cu:5256) = 2 * 512 * 2176 = 2228224 = 16 * 139264 for gu type 8, and all four gu
rows (1152 / 1408 / 1680 / 2176) are 16-byte multiples, so no covered type combination is declined by
`L.down_off % 16` (sm61_expert_grp.cuh:209). The kernel-side base check + byte-copy fallback is type-agnostic
(:55-60) and fills the same shared memory the branch reads; ROW * RB is a 16-byte multiple for both halves, so
`r0 * ROW` keeps the fast path's alignment (REPORT §3's arithmetic re-checked).

**The parity test really exercises the change.** types = {8, 12, 13, 14} (sm61_expert_grp_parity.cpp:351-355,
14 under the default build's SAGUARO_Q6K_EXPERTS, CMakeLists.txt:105) give 16 gate/up x down pairs x 2 plans = 32
tolerance cases at the house 3e-2 bound, 14 of them exercising T == 8 in at least one half (the 7 pairs containing
8 x 2 plans) - counted, matching REPORT §3. The ref record count moves 20 -> 34 and the check arm's magic/count
validation refuses a stale file loudly (:295-299). random_rows handles type 8 correctly: block_values(8) = 32
(:83, pre-existing), a finite fp16 d written at every 34-byte block's offset 0 with qs left random (:93-102; the
34-byte stride lands on block boundaries because both row sizes are 34-byte multiples - 544 = 16*34, 2176 = 64*34),
and the comment now says so (:85-87). The bitwise arms (the 2560 declined shape, Q2_0 both halves - type 42 fails
the heads' if constexpr, so the fall-through is total) and the (13, 13) zero-blob fallback case are unchanged;
REPORT §3's reason a Q8_0 fallback case would add nothing is sound (the byte-copy path has no T-dependent code and
zero blobs zero every term regardless of branch). The ctest registration is the v1 one, comment updated
(CMakeLists.txt:1486-1499).

**Feature-OFF is byte-identical by the v1 construction.** The heads sit ahead of every existing gate and
`sm61_grp_launch` returns false on its first test with the switch off (sm61_expert_grp.cuh:208); the TG == 8 /
TD == 8 additions only add a false-returning call inside launch_gu<8> / launch_down<8>, whose fall-through is the
pre-existing code. No new lock, no new thread; the only stdout/stderr surface is the start-up line, which prints
only when the switch is read on, one line, through the same read-once magic static as v1 (sm61_expert_grp.cuh:180-186,
the string now names Q8_0) - no new interleaving surface.

**Generated files.** serve/qfn_engine.py and serve/env_switches.py are untouched (neither is in the diff's seven
files); no new SAGUARO_* switch is introduced (the kernel reads the existing one in the kernel TU), so no
regeneration is owed: tools/gen_env_switch_table.py --check rc 0 re-run.

**Docs vs the plan and the reference.** The SETTINGS.md row and NOTICE.md paragraph carry the plan's step-4 facts
(types Q4_K / Q5_K / Q6_K / Q8_0, not token-identical, sm_61 only, credit as in v1) and every quoted number traces
to ref/issue-16-comment2.md: the 2x P40 decode +15..+24 % (UD-Q4_K_XL, :15-21) and Q8_0 +22..+46 % (:15-21, third
column), the 8.7K / 35.5K reads flat (:22-23, :76-77), 1834 vs 1830 right of 1860 on the 620-question set (:94),
and the JSON +9 -> +18 % over the v1 patch (:28, quoted in REPORT §2). The coverage claims (UD-Q6_K's Q8_0 layer
joins, a Q8_0 quant's experts join) follow from the dispatch heads plus the pre-existing type-8 wiring above.

**Commit hygiene.** Three commits, each touching exactly its named files (377e8d9077: the .cuh, iq_kernels.cu, the
parity test, the CMakeLists comment; 94169b3848: NOTICE.md + docs/SETTINGS.md; 4f3c23fb7d: the REPORT alone,
force-added past the shared info/exclude's REPORT-*.md rule, the house way); no Co-Authored-By / Claude-Session /
Assisted-by trailers (grep over the three messages: none); the 257 added lines carry no out-of-repo path and no
secret (scan: 0 hits). Steps 1-2 carrying no commit of their own is disclosed and sound (a confirmation and a
keep-ours verdict change no file; their record is 377e8d9077's message and REPORT §1-§2).

**Tests run here, CPU-only, one at a time - every REPORT claim reproduces:**

1. scratch/q80_check.cpp rebuilt `-std=c++20 -O1 -fsanitize=address,undefined -Wall -Wextra` and run: 0 failures -
   the extraction equals qs at both alignments, the int32 accumulator equals the exact int64 sum, the float term
   sits within 1e-5 relative of the exact double reference, no read past the image (both shapes, 120 images,
   exactly-sized 16-byte-aligned allocations), plus the 200000-case shift-form check. (The harness mirrors the
   branch line for line; its reference is written from the block layout, not from the branch's own arithmetic.)
2. The parity test's host syntax with the stub header (scratch/stub/cuda_runtime.h): `g++ -std=c++20 -fsyntax-only
   -Wall -Wextra` clean with SAGUARO_Q6K_EXPERTS on and off (the v1 method; the real nvcc compile is owed).
3. tools/check_hip_compat.py rc 0 (with INFO-1's pre-existing warning); tools/check_pre75.py rc 0, 185 sources.
4. tools/test_settings_doc.py 5 OK; tools/test_tuning_doc.py 3 OK; tools/gen_env_switch_table.py --check rc 0.

## GPU / card tests owed to the manager (none run here)

REPORT §5's list is endorsed as written and complete for this diff: (1) the sm_61 CUDA compile (nvcc 12.x - CUDA 13
dropped Pascal): the T == 8 branch, its static_asserts and the dispatch edits are uncompiled anywhere; (2) the HIP
compile (or tools/hip_syntax_check.py with ROCm) - the shift-form transformation is the 5d990bee00 blocker's gate
and their v2 verbatim would fail it; (3) `ctest -R sm61_expert_grp` on a P40, both arms - the 32 tolerance cases
(the 14 Q8_0 ones gate the new branch's numerics; if one fails, REPORT §5.3's first suspects - the `(o + 2) >> 2` /
`odd` indexing and the `s_d[2 * k]` scale - are the right places to look), the bitwise arms, the fallback; (4) the
full engine build + the existing expert tests with the switch off; (5) the plan's P40 card load exactly as REPORT
§5.5 spells it out (UD-Q4_K_XL, UD-Q6_K, a Q8_0 quant if the box has one; off vs on with the same binary, 1-4
chats, 8K/32K reads with an EMPTY session folder per load - the reporter's session-folder trap noted; KL vs
default and the checkable-question sets as the accuracy gate; greedy equality not expected), the reporter's numbers
labelled theirs until re-measured. If MEDIUM-1's disposition (a) or (b) directs UPDATE 2, add: the sm_75 compile,
the parity test's widened arms on a T4, and the manager's mangonel A/B against the T4 staged family. UPDATE 1's
table row stays gated on item (5)'s outcome whichever way it is disposed.

## Process

REVIEW-RESULT.md is the only file written and committed (named-path force-add past the shared info/exclude that
names it, the house way); nothing else edited or committed; no GPU (no CUDA/HIP test binaries, no engine, no
nvidia-smi); no sub-agents; no questions asked; relative paths only; no cd / cd ..; no git stash; no git add -A;
scratch/ holds this review's artifacts (the rebuilt scratch/q80_check_review, scratch/review_added.txt,
scratch/chc_copy.py - gitignored, left in place as evidence, alongside the coder's own).