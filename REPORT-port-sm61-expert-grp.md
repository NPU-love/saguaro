# REPORT-port-sm61-expert-grp (issue #16, 1.3.10)

Base: saguaro/q1-int-1310b at 482bf006e0. Role: coder, unattended. Plan: PLAN-port-sm61-expert-grp.md
(+ the UPDATE paragraph and PLAN-UPDATE-port-sm61-expert-grp.md, + issue-16-comment1.md).

**Outcome.** The plan's steps 1-3 port the reporter's patch, and that patch is not in this worktree:
issue-16.md was never copied in, and it is nowhere in the worktree's git object store (§1, with every
search run). I did not fabricate a port - writing my own kernel and committing it as "the reporter's
patch", with their credit and their measured numbers, would be false attribution, and this box has no
nvcc and no GPU, so it would ship unverifiable CUDA into the release tree. What I did carry out is the
plan's step 4 in full (code reading, "no build needed" - the part the UPDATE calls "the main follow-up"):
the Q4_K and sm_75 verdicts with instruction counts (§4-5), the map of what the tree already runs and
already has for these experts (§2-3, including a stale comment the P40 sweep carries), and a complete
integration design for steps 1-3 so the port is mechanical the moment issue-16.md is provided (§6).
The card test owed is transcribed in §7. No code was changed; this report is the run's only commit.

## 1. The missing input: issue-16.md is not in the worktree

The plan (line 2): "Their full text and patch: issue-16.md in this folder (copy it into your worktree)."
The worktree root carries issue-16-comment1.md (the reporter's second comment - the UPDATE's source;
untracked, placed when the worktree was set up) but not issue-16.md. Searches, all inside the worktree
and its git object store (the gitdir itself was never read):

1. **Filesystem.** `find . -name "*issue*"` (minus .git) -> issue-16-comment1.md only. The worktree
   root, ref/, docs/triage/ and scratch/ listings: nothing else.
2. **Git history.** `git log --all -- "*issue-16*"`, `git log --all --format=%H -- issue-16.md
   "*/issue-16.md"`: no commit on any of the 1261 branches / 25076 commits ever touched a file by that
   name; `git ls-files` carries no PLAN/REPORT working files (the PLAN files are not even listed as
   untracked - the shared info/exclude the house commits record as naming REPORT-*.md covers them; the
   gitdir itself was not read).
3. **The whole object store.** 91234 blobs via `git cat-file --batch-all-objects --batch-check`, the
   2927 unreachable (dangling) ones included. First pass was invalid - `git cat-file --batch <sha...>`
   with the shas as ARGUMENTS prints nothing (it reads them from stdin); caught by a control
   (`echo <iq_kernels.cu sha> | git cat-file --batch | grep -c row_dot` -> 105) and redone correctly
   with the shas on stdin. Counts over every blob:
   - "SM61_EXPERT_GRP": 0.  "932 checkable": 0.  "issue-16": 0.
   - "checkable" alone: 160 lines - the tree's own uses (engines/qfn/src/kernels/ngram.cpp,
     tools/gguf_reader.py, turbo_skip.hpp, ...) plus the PLAN/comment1 phrasing.
   - "same SASS": 11 blobs - all older versions of the Older-GPUs doc (the ref/polystrata lineage; its
     "same SASS" is about the sm_60 build of iq_kernels.cu, "446 kernels compared"), none the issue.
   - "summing order": 744 - a stock phrase of this codebase's own kernel comments (src/ds4/ds4_kernels.cuh,
     ds4_model.cu, ...), not the issue's text.
   - Dangling-blob sweep for issue-shaped content (P40 / Q6_K / dp4a / sm_61 / expert in the first 4 KB,
     2-200 KB): the hits are older tree files (merge-conflict leftovers, README versions, test files);
     none is the issue or a patch for it.

Conclusion: the reporter's full text and patch are not reachable from this worktree; the manager's copy
step did not include them.

**Decision** (unattended, no questions - recorded for ratification): do not fabricate a port.
- Step 1 says "Port the patch" and "credit the reporter (NOTICE.md / commit message)"; both presume the
  patch is here. A kernel I wrote is not theirs: crediting them for it is false, and the plan's measured
  claims (+14..+27 % decode, reads +2..+5 %, the 932-question tie, "cleaned patch compiled (same SASS)")
  describe their patch and would not describe a reconstruction.
- No nvcc on this box (`which nvcc` -> nothing) and no GPU. A from-scratch CUDA expert kernel written
  blind into iq_kernels.cu's 6700 lines of template machinery would ship unverified; the house pattern is
  that a port's code was compiled by someone (the reporter compiled theirs) with the compile owed listed
  for the manager.
- The tree already carries bitwise-identical grouped / staged / decode-once expert kernels covering most
  of this design space (§3), off by default on sm_61 - a from-scratch non-bitwise kernel would need its
  own A/B against those regardless.
- The plan's step 4 explicitly allows the design-only outcome ("either implement it behind the same
  switch (off by default) or write the design in the REPORT"), and the house has a report-only stop
  precedent when a plan premise fails (444615462d94, audit-loop-adapter: "per the plan: said so and
  stopped - nothing ported").

So: step 4's study + the §6 integration design are this run's deliverable; steps 1-3 wait on
issue-16.md. Nothing was ported, no switch exists yet, no test or doc line was added for one.

## 2. What runs on the P40 today (the study's baseline)

Qwen4-35B-A3B (n_embd 2048, n_ff 512, top-k 8 - engines/qfn/include/strata/core/kernel_geo.hpp:17,23,24)
with the UD quants' K-quant experts (UD-Q6_K: gate/up 24 Q6_K + 16 Q5_K + 1 Q8_0, down 40 Q6_K + 1 Q8_0;
UD-Q4_K_XL: gate/up 24 Q4_K + 17 Q5_K, down 24 Q6_K + 17 Q5_K - issue-16-comment1.md's table) runs its
decode experts through `native_expert_grouped` (engines/qfn/src/kernels/cuda/iq_kernels.cu:5972). The
types are supported there: `is_iq` carries Q4_K (12) / Q5_K (13) always and Q6_K (14) under
SAGUARO_Q6K_EXPERTS, which is ON by default (iq_kernels.cu:3455-3464; engines/qfn/CMakeLists.txt:105),
and the Qwen4 geo's format lists carry 13/14 on both halves (iq_kernels.cu:794-798).

On sm_61 those layers run the PER-ENTRY kernels today:

- The sm_61 defaults table (engines/qfn/src/core/nv_defaults.cpp:69-87, SAGUARO_SM61_DEFAULTS) holds
  only SAGUARO_PATTN_SM60 and SAGUARO_DENSE_F32 - no KQ_SPLIT, no EXPERT_V2K, no GU_NT512. The setup's
  Pascal env writes only SAGUARO_Q8_SM60 + SAGUARO_MTP_Q8_SM60 (tools/qfn_fit.py:157, +DENSE_F32 for
  iq3_s at :158). `gu_nt512()` is on only for cc 12.0 / 8.9, "unset leaves them off" for T4 / P40
  (iq_kernels.cu:3976-3997).
- So a layer's gate/up and down take the default dispatch: `launch_gu` / `launch_down`
  (iq_kernels.cu:6172-6178, :6245-6251) -> `native_gu_kernel<TG>` / `native_down_kernel<TD>`
  (:2025, :2295) with `split_off<TY>()` true (SAGUARO_KQ_SPLIT unset, :872-875): one warp per row, one
  entry at a time, `row_dot<TG>` (:832) calling `Fmt<TY>::dot` - `vec_dot_q4_K_q8_1` (:403),
  `vec_dot_q5_K_q8_1` (:427), `vec_dot_q6_K_q8_1` (:577), the llama.cpp dp4a chains
  (:352-390, :563-576) - over the same weight row once PER ENTRY (:2051-2054), with the entry's q8_1
  activation blocks re-read from global memory per (row, entry).
- `__dp4a` is native on sm_61 (the vmad fallback is sm_60-only -
  engines/qfn/include/strata/kernels/dp4a.hpp:1-19,25-40), so the current kernels are already dp4a;
  what they do not do is stage or group.

## 3. What the tree already has (the design space the reporter's kernel sits in)

All of the following are BITWISE-identical to the per-entry kernels by construction, and all are OFF by
default on sm_61:

1. **SplitK / SAGUARO_KQ_SPLIT** - the decode-once multi kernels: `S27<TY>::load` / `::apply` split each
   dot at its activation reads (iq_kernels.cu:1284-1431; S27<12> Q4_K :1285, S27<13> Q5_K :1315,
   S27<14> Q6_K :1403 - whose comment ties it to "Qwen4-35B-A3B UD-Q4_K_XL downs 16-39"), exposed as
   `Split` traits for 12/13/8 always and 14 on the Qwen4 build (`kSplit<14> = KG::kQwen4`, :1436-1450);
   with SAGUARO_KQ_SPLIT=1 the generic multi kernels (`native_gu_multi_kernel` /
   `native_down_multi_kernel`, :2063, :2330) decode each weight part once per call for all entries
   (:865-875). The T4 defaults table turns it on: "Q4_K / Q5_K / Q8_0 experts decoded once per window,
   not once per entry" (nv_defaults.cpp:49).
2. **s27 / SAGUARO_EXPERT_V2K** - the STAGED kernels (iq_kernels.cu:3998-4223): "s26_gu_l_kernel /
   s26_down_l_kernel's structure (4 interleaved rows per warp, the chunk's q8_1 activation rows in LDS,
   SwiGLU + q8_1 fused...)" - `s27_gu_kernel<TG, LX, RPW, TS, NT>` (:4007) stages the chunk's entries'
   activations into shared memory once (:4040-4049, GRP_NC = 4 entries a pass, :2061), each warp takes
   RPW = 4 rows, and `S::load` runs once per (row, chunk) applied to all n entries (:4060-4070) - "the
   same integer and float operations in the same order... every output is bitwise the old one's"
   (:4002-4004). Gate: `(gu 12 || 13) && ((dn 7 || 8) at the geo shape || q36geo)`, q36geo =
   `n_embd == 2048 && n_ff == 512 && d_type == 13` (:6059-6061). The T4 table turns it on
   (nv_defaults.cpp:50). NOTE: Q6_K (14) is in NEITHER half of this gate - no staged kernel exists for a
   Q6_K gate/up or a Q6_K down today, on any card.
3. **SAGUARO_GU_NT512** - the same rows over 16 warps (512 threads), bit-identical, for the K-quant /
   Q8_0 types at n_embd 2048 (:3969-3997, :2024-2031, :4186-4201); on by default only for cc 12.0/8.9.
4. **EXPDEC (SAGUARO_EXPDEC)** - activation staging + rows-per-lane for the IQ formats at the
   Flash-Next shape (n_embd 2560 / n_ff 640; engines/qfn/include/strata/kernels/iq_kernels.hpp:100-112)
   - a different shape and type set; not a Qwen4 K-quant path.
5. **s2_expert_grouped** (src/kernels/cuda/s2_expert_grouped.cu) - "R4's grouped GPU expert", dp4a with
   the group's activations staged, but for the MTP drafter's Q2_0 blobs, not the main model's experts;
   its header carries the same-contract note the plan's issue uses: "THE SUMMATION ORDER IS NOT THE
   CPU's AND CANNOT BE" (:12-15).

**Finding (stale comment, changed nothing):** tools/card_tests/p40_sweep.sh:120-124 keeps
SAGUARO_KQ_SPLIT / SAGUARO_EXPERT_V2K / SAGUARO_SM75_Q8ROWS1 out of BOTH sweep lists as
"Flash-Next-ONLY... for Flash-Next's UD-Q4_K_XL / Q8_0 packs". That is not accurate for Qwen4: the
q36geo gate is shape-based (2048/512/dn 13) and Qwen4-35B-A3B's shape is exactly that
(kernel_geo.hpp:17,24), `kSplit<14> = KG::kQwen4` (iq_kernels.cu:1449), and S27<14>'s own comment names
"Qwen4-35B-A3B UD-Q4_K_XL downs 16-39" (:1403) - so both switches act on Qwen4's expert path (the 17
Q5_K-down layers take s27 via q36geo; every K-quant layer takes the SplitK decode-once kernels), and
neither has ever been swept on a P40 for Qwen4. Whether the exclusion was intended (the members were
measured for Flash-Next's packs) or is stale, I did not change the script; it is open question 2/3.

**Why the reporter's kernel cannot be one of these:** every kernel above is bitwise by construction.
The issue's kernel is explicitly NOT token-identical ("different summing order", plan line 2) - so it
reorders the reduction (sub-warp rows, several rows per lane, a different chunk-to-lane mapping, or a
fused scale/min accumulation), which is exactly the class of change that buys speed over identity. It
also covers Q6_K gate/up and Q6_K down - the two halves no staged kernel covers today (§3.2). And the
sm_61 defaults table's rule ("a switch joins only when it is faster on a P40 AND its greedy tokens equal
the default's", nv_defaults.cpp:70-73; the sweep's identity gate, p40_sweep.sh:127+) can never admit a
non-bitwise switch - so the reporter's kernel is opt-in by construction, matching the plan's default-off
switch. (Open question 5.)

## 4. The Q4_K verdict (step 4; the UPDATE's "main follow-up")

**Applicability: yes - the staging design is type-generic, and the tree already carries the Q4_K half
of it.** `S27<12>` (Q4_K load/apply) exists (iq_kernels.cu:1285-1314) and `s27_gu_kernel` is templated
and instantiated for TG = 12 today (the V2K path); extending a grouped-dp4a staging kernel to Q4_K
gate/up is a template instantiation plus a gate entry - no new arithmetic. The down side needs nothing:
UD-Q4_K_XL's downs are Q6_K + Q5_K (comment1), which the posted patch already covers (UPDATE).

**Instruction counts** (derived from the code at the cited lines; estimates, labelled as such - the
card test is the measure). Per 256-value block, per row, one entry:

| format | dot calls/block | dp4a/block | int unpack/call | float/call | loads/call | source |
|---|---|---|---|---|---|---|
| Q4_K (12) | 16 (ipb = QI4_K/VDR = 32/2) | 128 (64 code + 64 min-ones) | ~20 | ~16 | ~12 (no qh) | :352-368, :403-426, :768-769 |
| Q5_K (13) | 16 | 128 (64 + 64) | ~27 (fifth-bit merge) | ~16 | ~14 | :369-390, :427-454, :770-771 |
| Q6_K (14) | 32 (ipb = QI6_K/VDR = 32/1) | 64 (no min term) | ~20 | ~10 | ~8 | :563-594, :772-773 |

(dp4a counts check against the value count: 256 values need 64 four-way products for the codes; the
K-quant min term adds 64 ones-products; Q6_K's signed per-16 scales fold the offset into the codes, so
no min term.) Per 2048-value row the per-entry kernel pays these 8x over, times E entries per group:
the weight row's loads AND unpack are redone per entry (:2051-2054), and the activation blocks are
re-read from global per (row, entry).

**What staging amortises** (the s27 structure, :4040-4070): the chunk's entries' activations go to LDS
once (GRP_NC = 4 a pass), `S::load` runs once per (row, chunk) and applies to all n entries - so the
weight-side loads + unpack amortise ~E x, the activation global loads become LDS reads, and RPW = 4 rows
a warp put 4x the load chains in flight per warp (the latency-hiding share of the gain at E = 1, i.e.
single-chat decode; the verify window and batched chats add the E > 1 amortisation on top). The dp4a +
float work is the product itself and does not shrink. The reporter's +14..+27 % (1-4 chats, their
numbers) is consistent with that split; Q4_K's amortisable weight-side work is marginally SMALLER than
Q5_K's (no fifth-bit merge, no qh loads), so its staging gain should land in the same class but not
above Q5_K's - an estimate until the P40 measures it.

**Coverage - which layers each version covers** (the UPDATE requires this in the REPORT; from
comment1's GGUF-header table, 41 layers the draft layer included):

| quant | gate/up | down | posted patch (Q5_K/Q6_K kernels) | + the Q4_K extension |
|---|---|---|---|---|
| UD-Q4_K_XL | 24 Q4_K + 17 Q5_K | 24 Q6_K + 17 Q5_K | 41/41 down, 17/41 gate/up | 41/41 gate/up |
| UD-Q6_K | 24 Q6_K + 16 Q5_K + 1 Q8_0 | 40 Q6_K + 1 Q8_0 | 40/41 down, 40/41 gate/up | unchanged (no Q8_0 kernel) |
| Q8_0 | - | - | not covered (comment1: "Q8_0 should not gain anything... as it stands") | not covered |

The reporter "will try to add" Q4_K and Q8_0 kernels themselves (comment1) - §6's design keeps the kernel
family template-per-type (TG/TD) so their contribution drops in beside ours and can be compared run by
run, which is what the UPDATE asks for.

**Verdict:** implementable behind the same switch; with the patch missing I write the design (§6) - the
implementation follows the port.

## 5. The sm_75 (T4) verdict (step 4)

**The design ports to sm_75 as-is** - dp4a is native there (the vmad fallback is sm_60-only,
dp4a.hpp:25-40) and nothing in the staging structure is Pascal-specific; the tuning (rows per warp, LDS
budgets, register ceilings) is what a P40 sweep would grade.

**But T4 already runs the bitwise-identical staged / decode-once kernels by default.** The sm_75 table
(SAGUARO_SM75_STACK, nv_defaults.cpp:36-55) carries SAGUARO_KQ_SPLIT=1 (:49) and SAGUARO_EXPERT_V2K=1
(:50), plus SAGUARO_SM75_Q8ROWS1 and SAGUARO_MMQ_DIRECT. On T4's Qwen4 UD-Q4_K_XL: the 17 Q5_K-down
layers take s27 (q36geo matches the 2048/512 shape), the rest take the SplitK decode-once multi kernels;
the Turing-specific down layout (SAGUARO_SM75_EXP, `sm75_down_em`, iq_kernels.cu:5900-5922) and the
sm_75 prompt-side paths (the MMQ dp4a tiles, dp4a_mmq.cu; the interleaved IL kernels, native_mmvq.cu)
are orthogonal - they are the prompt/verify paths, not the decode expert path the reporter's kernel
touches.

**So the marginal question on T4 is different from the P40's:** on the P40 the reporter's kernel would
replace the per-entry kernels with something staged (nothing staged runs there today, §2); on T4 it
would compete with kernels that are already staged and bitwise. Its extra - the reduction reorder - is
unmeasured on T4, and T4's expert decode is bound differently (the 4x T4 split; one chat 92 tok/s with
drafting, CHANGELOG.md:700-702). **Verdict: keep the switch sm_61-gated (the plan's scope - "a second
sm_61 expert kernel"); a T4 A/B is a follow-up the manager can run with the same arms** (the T4 table's
own A/B mechanism, SAGUARO_SM75_STACK=0, nv_defaults.cpp:40-41). Implementing a Q4_K instance behind the
same switch is §4's verdict; gating it to sm_61 keeps the T4 question clean.

## 6. The integration design for steps 1-3 (mechanical once issue-16.md is provided)

Written so the port is assembly, not invention; every anchor verified in this tree.

**Step 1 - the port.**
- Kernel: a new family beside s27 in engines/qfn/src/kernels/cuda/iq_kernels.cu (e.g.
  `sm61_grp_gu_kernel` / `sm61_grp_down_kernel`), templated on TG/TD + the reporter's tiling, compiled
  for the Qwen4 geo (SAGUARO_KGEO_QWEN4; the Fmt lists at :794-798 already carry 13/14, 12 joins with
  the Q4_K extension). Where the reporter's apply keeps the tree's operation order, reuse
  `S27<TY>::load/apply` (:1284-1431); their reorder IS the point, so their apply's order goes in
  verbatim - the parity test (§6.4) bounds it.
- Dispatch: a branch in `native_expert_grouped` (:5972) ahead of the V2K gate (:6044) - the switch is
  the explicit sm_61 opt-in; V2K/KQ_SPLIT keep their gates for the fall-through. Gates, in order:
  1. `SAGUARO_SM61_EXPERT_GRP=1`, read once (static, the `kq_split_on` pattern, :874);
  2. cc 6.1 - `major == 6 && minor == 1` (the tree's sm_61 gates, e.g. :5897, :3701);
  3. the shape guard the plan says to keep: `L.n_embd == 2048 && L.n_ff == 512` (KG::kN / KG::kFF -
     the reporter's "Qwen4 shapes only");
  4. the covered types (gu/dn in the instantiated set; Q4_K only with the extension);
  5. the alignment check the plan adds (the reporter assumed 16-byte alignment of the expert base and
     `down_off` unchecked - iq_kernels.hpp:44-55): every group's base pointer 16-byte aligned AND
     `L.down_off % 16 == 0`, else fall through to the current kernel. The host owns both figures where
     the call is built - the cache slot addresses (remote_experts.cpp:296 `cache_.device_slot(slot)`)
     and the plan buffers (verify.cpp's `plan_` construction, :2576-2597) - so the check belongs there
     (or at dispatch wherever the host-readable pointer is); confirm at port time which side each caller
     passes (`grp_ptr` is host in verify.cpp's plan, a device copy in remote_experts).
- Credit: the NOTICE.md paragraph in the house form (the GLM PASCAL_MMQ credit, NOTICE.md:198-203, is
  the template - what was ported, from where, the switch, the default, the measured-vs-ours labels) +
  the commit message. **The reporter's handle is needed from issue-16.md - missing (§1); the credit
  cannot be written without it.**
- Switch registration (the house pattern for a new knob): serve/env_switches.py regenerated with
  tools/gen_env_switch_table.py (`--check` rc 0); the switch classified in
  tools/test_repeatable_switches.py's REVIEW list - it changes numerics, so NOT NEUTRAL (:3-6,
  :782-788 fail on an unclassified switch); docs/SETTINGS.md row (§6.5); the sm_61 defaults table
  untouched (default off - and §3's identity-gate rule excludes it from the table by construction).
- serve/qfn_engine.py is generated from engines/qfn/serve/server.py - no server change is expected for
  this port; if one lands, regenerate with tools/saguaro/extract_qfn_engine.py, never hand-edit.

**Step 2 - the tolerance/parity test** (the plan: iq_parity / mmvq_il_parity style). New
engines/qfn/src/kernels/sm61_expert_grp_parity.cpp, registered in engines/qfn/CMakeLists.txt beside
iq_parity (:1316-1359) / mmvq_il_parity (:1376-1379):
- Synthetic random Q5_K / Q6_K blocks, no model (the native_grouped_parity pattern, :1-15: random bytes
  are valid codes for every format; the fp16 block scales kept small enough that the SwiGLU outputs keep
  a finite fp16 q8_1 scale); Qwen4's shape (2048/512), a group of 1..4 entries.
- Comparisons, with the tolerances STATED in the test's own output (the plan's requirement):
  (a) vs the reference `row_dot` on the same bytes (`Fmt<TY>::dot`, :832) - the two sums are the same
  integers in a different float order, so the bound is the reorder class: relative L2 of a few e-6
  (state the measured figure; the GLM tiled-attention precedent set "rel L2 7e-7 median",
  CHANGELOG.md:334);
  (b) vs a CPU-side reference where possible - ggml's `to_float` dequant plus a float dot, the
  native_expert_parity pattern (native_expert_parity.cpp:1-16): relative L1 < 3e-2, the bound every
  expert type's CPU and GPU paths carry there;
  (c) the fall-throughs: a misaligned expert base or down_off -> the current kernel's BITS; a non-2048
  shape, an uncovered type, the switch off -> the current kernel's bits.
- Skip handling per the house pattern (iq_parity's rc-3 skip, :119-121; the CMake SKIP_RETURN_CODE,
  :1354-1356) - and note it needs a GPU to run at all (native_grouped_parity's "needs the GPU", :4).
- **Cannot be built or run here: no nvcc, no GPU (§1's decision rationale). Owed to the manager with
  the build (§8).**

**Step 3 - the docs.** docs/SETTINGS.md row (the settings_doc test guards the table): the switch,
default off; "not token-identical - the sums' float order differs, so greedy answers can differ from the
switch off"; the effect labelled as the REPORTER'S numbers until we re-measure (+14..+27 % decode, reads
+2..+5 %, accuracy a tie on 932 checkable questions - plan line 2); Qwen4 shapes only (n_embd 2048);
the 16-byte alignment assumption and the fall-through; the coverage table (§4). The CHANGELOG bullet is
not in the plan's scope (it names NOTICE.md + SETTINGS.md) - the 1.3.10 integration adds it (noted so
the port does not forget; the 1.3.10 section's one-measured-claims bullet pattern, f858e3cb94).

## 7. The card test owed (transcribed from the plan + UPDATE; no card time taken here)

Per the UPDATE (line 10), **UD-Q4_K_XL first** - Paul's existing
/opt/llm/Saguaro-data/models/Qwen4-35B-A3B/UD-Q4_K_XL; UD-Q6_K is also available on Paul's second SSD
at /mnt/storage/saguaro-models/Qwen4-35B-A3B/UD-Q6_K (plan line 8). P40 = Paul GPU 1. Once the port
lands (§6):

1. Switch OFF vs ON, on UD-Q4_K_XL: decode with 1 / 2 / 4 chats, 8K and 32K reads, greedy outputs, plus
   the KL check vs off (tools/qfn/kl.py - present in this tree). The UPDATE's expectation: a smaller gain
   than UD-Q6_K's (the patch covers 41/41 downs + 17/41 gate/up there), "not measured yet".
2. The plan's original arm on UD-Q6_K (the reporter's own quant): the same off/on matrix - their
   +14..+27 % / +2..+5 % / 932-question tie are the numbers to reproduce or correct, labelled theirs
   until then.
3. On UD-Q4_K_XL again if the Q4_K extension is implemented (plan line 8): the 24 Q4_K gate/up layers
   join, 41/41 coverage - the arm that grades §4's estimate.
4. Greedy equality is NOT expected (different summing order) - the KL check and the checkable-question
   set are the accuracy gate, per the plan's "accuracy a tie" framing.
5. No card time and no full suite were taken in this run (plan line 8); the sweep arms above are for
   the manager's P40 window.

My addition, flagged (not in the plan): the P40 sweep could also A/B the EXISTING bitwise-identical
expert switches on Qwen4 - SAGUARO_KQ_SPLIT, SAGUARO_EXPERT_V2K, SAGUARO_GU_NT512 (§2-3: none has ever
run swept on a P40 for Qwen4, and all are eligible for the sm_61 defaults table under its identity
gate). If one of them carries most of the reporter's gain bitwise, the non-bitwise switch's value
changes; that is a card question, listed here so it is not lost.

## 8. GPU tests owed (this box has no nvcc and no GPU - `which nvcc` empty, no device)

1. The sm_61 build of the ported kernel: nvcc 12.x (CUDA 13 dropped Pascal - CHANGELOG.md:334's note
   on the sm_61 builds), the new family compiled for the Qwen4 geo; warning-clean.
2. sm61_expert_grp_parity (§6.2) on a card: the (a)/(b) tolerances and the three fall-throughs.
3. The full engine build + the existing expert tests still passing with the switch off (the off path is
  byte-identical by construction: the new branch is ahead of every existing gate and falls through).
4. The card matrix of §7.

## 9. Open questions for the manager

1. **Provide issue-16.md** (the reporter's full text + patch). Steps 1-3 then proceed on this branch
   per §6; the NOTICE credit needs the reporter's handle from it, and the plan's measured claims need
   re-labelling against our re-measurement (§7).
2. **p40_sweep.sh:120-124's "Flash-Next-ONLY" claim** for SAGUARO_KQ_SPLIT / SAGUARO_EXPERT_V2K /
   SAGUARO_SM75_Q8ROWS1 vs the q36geo gate matching Qwen4's shape (§3's finding): intended or stale?
   I changed nothing; if stale, the Qwen4 list should carry them (or the comment should say why not).
3. **Whether to A/B the existing bitwise-identical expert switches on the P40** alongside the
   reporter's kernel (§7's addition) - they are table-eligible and unswept for Qwen4 on a P40.
4. **The reporter's follow-up protocol**: they will post Q4_K and Q8_0 kernels and "say clearly which
   version each number comes from" (comment1); §6's template-per-type family is designed so their
   contribution compares run-by-run with ours - confirm the protocol they proposed on the issue.
5. **The sm_61 defaults rule** ("faster AND greedy tokens equal", nv_defaults.cpp:70-73) can never admit
   a non-bitwise switch - the reporter's kernel stays opt-in forever under the current rule. The plan
   says default off, so this is presumably intended; recorded so the eventual decision is visible.

## 10. Constraints observed

No GPU touched (no CUDA/HIP test binaries, no engine, no nvidia-smi); no nvcc on this box, so no build
was attempted - every GPU compile and run is listed owed (§8). No sub-agents. No questions asked.
Relative paths only; no cd, no git stash, no git add -A; scratch/ used for the search artifacts and
cleaned (the searches are reproducible from §1's listings). The PLAN files stay uncommitted (the shared
info/exclude names them); issue-16-comment1.md stays untracked as placed. serve/qfn_engine.py untouched
(no server change). No code changed - nothing to port without the patch (§1's decision) - so this
report is the run's only commit, force-added past the shared info/exclude that names REPORT-*.md, the
house way.