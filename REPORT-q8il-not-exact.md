# REPORT-q8il-not-exact.md - the P40 card batch 12-13's one differing two-chat answer: where SAGUARO_SM61_Q8IL=1 is not token-identical to the default

The plan (PLAN-q8il-not-exact.md, untracked per the house way): with SAGUARO_SM61_Q8IL=1 the #15 garbage is gone
and every arm of card batch 12-13 is byte-equal to the default EXCEPT one two-chat greedy answer (256-token
budget: baseline chat 0 still thinking, IL chat 0 already answering), speed flat. The q8il-onecopy report's two
claims are both true - the IL arm is bitwise the per-row kernel, the decline is bitwise native_mmvq - yet something
still differs. This run answers the plan's four steps: the enumeration (step 1, ANALYSIS.md's table), the
reduction-order comparison (step 2), the document-the-switch decision (step 3), the CPU/numeric test (step 4),
and the manager's <= 5 min P40 check (below). No GPU was touched; no path outside the worktree was read.

## The finding

**The diverging matrix is the output head, at T 2..8, and the divergence is the Pascal packed kernel's reduction
order - not the IL kernel's arithmetic.**

On the P40 (sm_61, SAGUARO_Q8_SM60 on by default, one-copy on for Qwen4):

- The decline (native_mmvq.cu:3745-3758) drops only planes keys - one-copy matrices. The dense projections are
  one-copy, declined, and run the very same native_mmvq call in both arms: identical. The decline's own log line
  says their rows "run native_mmvq's packed kernel" (native_mmvq.cu:3726-3728).
- The head is NOT declined: NativeHead::load packs a SEPARATE copy for a Q8_0 output.weight (native_head.cpp:82-83,
  registry key = the GGUF pointer, the GGUF layout stays), so head_->weights() is a GGUF key native_q8_0_planes_of
  does not recognize, and the head's IL arm (verify.cpp:2900-2903) takes IlQ8_0 at T 2..8 (sm_61's tables give
  type-8 rows there - native_mmvq.cu:3447, :3508 - for every n_out >= 2048 class; the one-column table has no
  type-8 row, :3522-3526, so T=1 never takes it; T>8 chunks through mmvq_columns in both arms, :2904-2905).
- The default arm's native_mmvq on the head's GGUF key is a registry hit (the separate packed copy) and runs
  q8sm60::launch - the Pascal kernel - wherever that kernel takes the shape (native_mmvq.cu:2126-2136; acceptance
  q8_sm60.cuh:122: n_in >= 128, n_in % 32 == 0, ncols 1..8, smem fits - the head's n_in fits at every ncols).
- The Pascal kernel's per-32 products are added in another order than the exact kernels', "so outputs are not
  bitwise theirs" - the kernel's own header (q8_sm60.cuh:20-22). The IL kernel is bitwise the EXACT kernels' walk
  (q8il_rows_test pins it; mmvq_il_parity's Q8_0 cases pin the call on the card, head shape included,
  mmvq_il_parity.cpp:85). So at T 2..8 the two arms run different kernels on the head: exact-order IL vs the
  Pascal order. Last-bit head logits flip a greedy argmax only on a near-tie - rare, which is why exactly one
  two-chat answer differed and every other arm (solo T=1, T>8 windows, the declined dense rows) stayed
  byte-identical.

**Why the two true claims did not entail IL == default.** "Bitwise the per-row kernel" is about the per-row EXACT
kernel; "the decline is bitwise native_mmvq" is about the declined call. But the batch's DEFAULT arm for the head
is not the per-row kernel - the head is registered, so native_mmvq on it is the Pascal kernel, whose order is not
the exact kernels'. The per-row kernel runs only for keys the registry does not know. The gap is exactly the
registered-not-declined class: the head (row 5 of ANALYSIS.md's table) and the two-copy packed dense class (row 4 -
not this batch's config, one-copy being on, but the same shape of divergence).

**Why no existing test caught it.** mmvq_il_parity's run_case compares IL against native_mmvq on UNregistered
weights (the exact kernel) and passes; run_one_copy compares the declined IL against native_mmvq on the planes key
(the same call both arms) and passes; and its GGUF control (mmvq_il_parity.cpp:309-317) checks only that the kernel
RUNS on a two-copy registered key (the taken counter), never comparing its bits against the registered key's
native_mmvq answer - which on the P40 would differ (exact vs Pascal). No test in the tree compared the IL kernel's
bits against the Pascal kernel's bits on the same matrix. The card batch's greedy A/B is the first comparison that
does - and it found the divergence. (The q8il-onecopy audit's item 5 had already recorded the mechanism as "the
reporter's observed mix" - "IL-exact vs non-IL-Pascal-last-bits on the head ... pre-existing, out of scope"; in
scope now.)

The full enumeration - every Q8_0 matrix class that can reach native_mmvq_il after the decline (the four IL sites
are all in verify.cpp: :1768 mm, :1849 gate, :2097 QSA q, :2902 head; the MTP drafter's dense and draft head have
no IL call site at all - mtp.cpp calls native_mmvq directly, :1222-:2131 - and the PLE key, the hc_q8 rows and the
prompt path never reach the IL sites), and the default's kernel for each - is in
scratch/q8il-not-exact/ANALYSIS.md (committed this run, steps 1-2), with the code quotes step 2 asks for.

## Step 3 - the decision: document, not fix

Making IL's order match the default's is not free: matching the Pascal kernel would mean rewriting the IL kernel as
the Pascal kernel (TPR-threads-per-row, chunk-strided, shared-memory-staged activations), giving up the
interleaved kernel's whole point - one weight-block load dp4a'd against every interleaved column. So per the plan's
other branch, the switch is documented as NOT token-identical, in the two places the plan names:

- docs/SETTINGS.md's SAGUARO_SM61_Q8IL row: the "bitwise the per-row kernel" claim gains its missing qualifier (the
  default on a registered key is the Pascal kernel, not the per-row kernel), the head's T 2..8 take is spelled out,
  solo T=1 and T>8 stay byte-identical, and the row's "=1 only opts Q8_0 rows in where the weights are the two-copy
  GGUF layout" is corrected: =1 opts in every key the decline does not drop - the two-copy packed dense, the head's
  separate copy, and Qwen4's attn_qkv/attn_gate row views (their merged attn_qkv_gate parent is not packable,
  native_dense.cpp:378, so no packed copy exists and both arms run the exact kernels - identical).
- REPORT-int-138c.md's combined switch table (section 6), the Q8IL row's exact? cell: the same correction, marked
  "(amended by the q8il-not-exact run: ...)" so the amendment is visible against the original claim.

Recorded for the manager, NOT taken: a decline extension - native_mmvq_il could also decline registered non-planes
Q8_0 keys where the default would run the Pascal kernel, making =1 token-identical on the P40's default config at
the cost of the head losing IL entirely (the largest Q8_0 matrix, the switch's main potential taker; the batch
measured speed flat anyway). That is a policy change beyond the plan's two branches, so it stays a report item.
Also noted, not touched (the plan names SETTINGS.md + the switch table): the CHANGELOG's 1.3.8/1.3.9 bullets and
the native_mmvq.hpp:207-214 / native_mmvq.cu:3544-3546 comments carry the same "bitwise the per-row kernel"
phrasing - true of the per-row kernel; the manager may want the same qualifier there at release time.

## Step 4 - the CPU/numeric test

engines/qfn/src/kernels/q8sm60_order_test.cpp (new; CMake target beside q8il_rows_test): emulates both walks over
random Q8_0 data - the exact multi-column kernel's (q8il_rows_test.cpp's ref_row verbatim, the walk IlQ8_0 is
pinned bitwise to) and the Pascal kernel's (q8_sm60.cuh:54-83 at TPR = 32, the n_in >= 2048 case every P40
head/dense shape is) - and pins (1) the two orders produce different float bits on the same data, and (2) the
difference is wide enough to flip a greedy pick between two logits inside it (the nextafter construction). The
int8 dots are exact in both (the byte-wise signed dp4a form, q8il.hpp:47-53); the runs use -ffp-contract=off so no
FMA stands in for the card's contraction choice, which stays the card's gate (q8il.hpp:16-22). Header-only, no
CUDA.

Ran here, CPU only, one at a time:

- standalone g++ -std=c++17 -O2 -ffp-contract=off -Wall -Wextra -Werror: rc 0, zero warnings, OK - 283 of 384 rows
  differ bitwise between the two orders (n_in 2048/2560/3200 x two columns, 64 rows each, fixed seed 20261213),
  the flip construction ok.
- standalone g++ -std=c++20, same flags: rc 0, zero warnings, OK - identical counts (deterministic).
- the project's own cmake/ninja CPU build (scratch/build-q8sm60-order, -DSAGUARO_ENABLE_CUDA=OFF
  -DSAGUARO_BUILD_TESTS=ON) + ctest #68 q8sm60_order_test: Passed, 0.01 sec.

The sibling CPU pins were NOT re-run (the plan names this run's test only; the instruction is to run only the
named modules): q8il_rows_test (IL == exact) and q8il_one_copy_select_test (the decline rule) are the base's green
pins this analysis builds on - their contents were read, not re-executed.

## What changed, files

- scratch/q8il-not-exact/ANALYSIS.md - new, force-added past the gitignored scratch/ (.gitignore:22), the house
  way: steps 1-2 (the enumeration table; the reduction-order comparison with the code quotes).
- docs/SETTINGS.md - the SAGUARO_SM61_Q8IL row (step 3).
- REPORT-int-138c.md - section 6's Q8IL row, exact? cell, marked amendment (step 3).
- engines/qfn/src/kernels/q8sm60_order_test.cpp + engines/qfn/CMakeLists.txt - new test + target (step 4).
- REPORT-q8il-not-exact.md - this file, force-added past the shared info/exclude that names it, the house way.
- No engine or kernel code changed; serve/qfn_engine.py untouched (the generated-file rule moot - no serve/ or
  engine-source change at all).

Commits, one per numbered step: f702600336 (step 1), a267f8fab5 (step 2), 4cc31d976f (step 3), c8ed388bcf
(step 4), this report's commit (step 5).

## The P40 check (the manager's; <= 5 min)

The decisive check isolates the one variable - the default's kernel on the head - by taking packing off BOTH arms,
so the default runs the exact kernels and IL's contract (bitwise the per-row kernel) must make the arms identical:

1. Arm A: the batch's 2-chat greedy load, env SAGUARO_SM61_Q8IL=1 and SAGUARO_Q8_SM60=0 (nothing packed: the
   dense stay GGUF-only - packable needs packed_enabled, native_mmvq.cu:2305-2310 - the head stays unpacked,
   native_head.cpp:82-83's pack is a no-op without SM60, and with no one-copy there is nothing to decline).
2. Arm B: the same load, SAGUARO_SM61_Q8IL=0 and SAGUARO_Q8_SM60=0 (the all-exact baseline).
3. Same 2-chat prompt and 256-token budget as card batch 12-13's diverging pair.
4. PASS: A's answers byte-identical to B's. That confirms the IL kernel's arithmetic against the exact-kernel
   default at engine level (the q8il_rows_test contract, now end-to-end) and pins the batch's divergence to the
   Pascal default on the registered-not-declined keys - the head - exactly as analysed.
   FAIL (A != B): the diagnosis is wrong - the IL kernel itself differs from the exact kernel on the card
   (codegen/contraction, the p40-nonfinite-136 lineage). Do not flip =1's default; escalate with the log.
5. MTP note: the drafter has no IL call site, so the check holds with MTP on or off; with SM60=0 the drafter's own
   packing (SAGUARO_MTP_Q8_SM60, mtp.cpp:100-112) may still pack its matrices, but native_mmvq runs in both arms
   either way - identical.
6. Time: two loads + two 256-token runs. If the box's load time puts it over the window, the <= 1 min fallback is
   the log-line check on the batch's EXISTING IL-arm record (card-139): it must carry BOTH the decline line
   ("the interleaved Q8_0 kernel declines the one-copy matrices" - the dense are planes keys and declined) AND the
   "saguaro q8 rows sm61: on" line (some Q8_0 matrix took the kernel - on a one-copy Qwen4 load with the dense
   declined, the only registered-not-declined class the four sites reach is the head). Both lines present + the
   batch's one differing answer = the enumeration's chain; then the two-load A/B is the confirmation when the
   window allows.

## GPU tests left to the manager (none run here)

1. The two-load A/B above (the decisive check; ~2 loads).
2. The <= 1 min log-line check on the existing IL-arm record (the fallback, or the first thing to run).
3. Optional, the coverage gap's fix: extend mmvq_il_parity's run_one_copy GGUF control (mmvq_il_parity.cpp:309-317)
   to compare the IL kernel's bits against the registered key's native_mmvq answer (today it checks only the taken
   counter) - on the P40 that comparison differs (exact vs Pascal), which is the point of pinning it; the tool
   change plus its card run are the manager's.
4. No engine rebuild is owed for this run (no engine code changed); the new test target builds in any CPU build
   (verified here, cmake/ninja + ctest #68).

## Open questions

1. The card-batch pack's output.weight type. The model files live on the card box (the batch's records,
   /data/llm/bench/card-139/p40/, are outside the worktree and were not read), so "the head is Q8_0 on this pack"
   is an inference, not a read: the q8il-onecopy audit's item 5 and the merge review's MEDIUM (written against
   those records) describe the head's IL arm taking the kernel on a one-copy load, and the enumeration leaves the
   head as the only candidate class once the decline line and the observed divergence are both granted. The A/B
   above confirms the mechanism regardless of the pack.
2. SAGUARO_SM61_Q8IL's default. It ships off on sm_61 (the 1.3.6 decision, re-confirmed by this run: =1 is not
   token-identical to the default on the head, and the batch measured speed flat - decode -0.2 %, reads -0.5/-1.9 %
   - so the house rule "off unless proved exact AND faster" keeps it off). The manager's call; the plan's batch was
   an investigation, not a default decision.
3. The decline extension (above, under step 3) - recorded, not taken; the manager's policy call.
4. The CHANGELOG bullets and the native_mmvq.hpp/.cu comments' "bitwise the per-row kernel" phrasing - the plan
   names SETTINGS.md + the switch table, so they are untouched here; flagged for the release pass.
5. The in-place draft-head key is not in q8_planes_only (the one-copy audit's observation 6a, still true): a
   FUTURE native_mmvq_il caller over the MTP draft head would need the same decline (native_q8_0_planes_of does not
   recognize an in-place key). None exists today; recorded so the next IL extension sees it.

## Disclosures and constraints honoured

- The worktree branch stood at cde67168cb - a strict ancestor of the plan's named base saguaro/q1-int-138c - and
  was fast-forwarded to it (f929de19cf) before any analysis: the decline this plan analyses exists only there.
  The fast-forward moved the branch pointer to an existing commit; no commit was created for it, and the first
  step's commit message records it.
- The batch's records (/data/llm/bench/card-139/p40/) are outside the worktree and were not read; the analysis is
  the code plus git history. The q8il-onecopy branch's CAUSE/AUDIT/REPORT were recovered from git history
  (9c8d7641c6) into scratch/q8il-not-exact/ as reference (the int-138c merge dropped them from the tree per its
  no-report-files rule); they informed the enumeration and are cited as history, not re-verified as current.
- PLAN-q8il-not-exact.md stays untracked (the shared info/exclude names it, the house way); this report is
  force-added past the exclude that names it.
- No GPU of any kind: no CUDA/HIP build, no test binary that touches a card, no engine run, no nvidia-smi. The
  only builds/runs were the CPU test above (g++ standalone and cmake/ninja + ctest, one module, one at a time).
- No sub-agents; no questions asked; relative paths only; no cd, no git stash, no git add -A (named-path commits);
  scratch files and build output under scratch/; no attribution trailers.