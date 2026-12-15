# DESIGN-spec-pipe-ncards - one window ahead on N cards (issue #17's step 1, generalized past two)

PLAN-port-spec-pipe.md step 3: the design, not the code (nothing here is small enough to ship untested on N
cards). The two-card port landed in step 1 behind `SAGUARO_SPEC_PIPE` (off by default;
engines/qfn/src/program/generate.cpp:7236's gate - `--batch-mtp`, two groups, one stage pair - and the
verdict/rollback in the batch pump at :18926 and :19470, the state aside/restore in
engines/qfn/src/core/verify.cpp:5088-5210). Issue #17 (StrikeDeader; the patch LLM-written, tested on 2x
P40 only) asks for the generalization in its "More than two cards" section; this design is that ask, read
against the tree as it is now, with the 4x T4 gain estimated from the issue's acceptance table and the
qwen4-ep-build overlap noted at the end.

## 1. What the two-card port does today

One conversation decodes alone on a two-card layer split (`n_pipe == 2`: stage 0 = `ver` on card 0, stage 1
= `stages[0]->ver` on card 1; the verdict runs at the last stage, generate.cpp:18559). While the window W
runs on card 1 (`pg[wi].stage == 1`, the last stage), card 0 is idle. The pump's `sp_pick` block
(generate.cpp:19470) then:

1. `ver.spec_commit(W.hbase)` (verify.cpp:5105) on stage 0 - the window's block-position region aside
   (`spec_thw_`), its `ple_prev` aside, its commit inputs into a `dsave_` buffer, and its whole prefix
   committed on card 0 now, so card 0's state holds W's rows;
2. the guess window N - the MTP drafts that cleared the gate, or the text after a long earlier match
   (`SAGUARO_SPEC_PIPE_COPY`) - is staged on stage 0 over W's slot and launched on the other lane
   (`ni = 1 - wi`, its own `hbase = piped_mtp_hbase(ni, pm_group_rows)`);
3. W's verdict (generate.cpp:18926): `sp_ok` - every row kept, no non-finite, no stop, and the bonus token
   equals N's first token - keeps N (`ver.spec_accept`), else `ver.spec_rollback(W.hbase, N.hbase, ...)`
   (verify.cpp:5163) restores card 0's state (recurrence, indexer tail, `ple_prev`, the block positions -
   the author's rollback bug, fixed) and the verdict path re-commits W's real prefix (the `sp_ok ? 1 : 0`
   commit gate).

N never reaches card 1 before the verdict (card 1 is the last stage and W holds the pipeline until then),
so only card 0 ever runs a guess window, and only card 0 needs the save/restore. That is exactly the
two-card shape the patch handles.

## 2. The N-card goal

Our box is a 4x T4 layer split (`ref/card-t4-profile-1215.md`): `n_pipe == 4` (three `GpuStage`s plus
`ver`), each card busy about 1/4 of a token - more idle to use than the issue's two cards (about 1/2 busy).
The goal, the issue's step 1: while W finishes on the LAST card (stage `n_pipe - 1`), the guess window N
starts on card 0 and works through cards `0 .. n_pipe - 2` - up to N-1 cards of overlap per round instead
of one. When N is right it should save about (N-1)/N of a round (3/4 on four cards against 1/2 on two);
when it is wrong, the state is taken back.

## 3. The three gaps, and what each costs in this tree

The issue's own list ("What the patch lacks for that"), mapped onto the code:

### 3a. Save and restore on every card but the last

A wrong guess window may already have run on several cards: on N cards, N reaches stages `0 .. n_pipe - 2`
before W's verdict lands at stage `n_pipe - 1`. Each of those stages' `Verifier` must be able to take back
what running N did to its state, and the last stage never runs N before the verdict, so it needs nothing.

What is already there: every stage's `Verifier` carries the spec members (`spec_gdn_`, `spec_tail_`,
`spec_hist_`, `spec_ple_`, `spec_thw_`, `dwin_`, `dsave_used_` - verify.hpp:592-601), and the port's
enable loop already turns the pipe on for all of them (`for (int k = 0; k < n_pipe; ++k)
stage_verifier(k).set_spec_pipe(true)`, generate.cpp:18722). What is missing is the CALLS on the stages
past 0:

- **the save point.** Today `spec_commit` (which both commits W whole AND saves the state) runs on stage 0
  only. On N cards, each stage `k < n_pipe - 1` needs its state saved BEFORE N's compute runs there. The
  clean shape: a per-stage snapshot taken when N is staged on that stage - the stage loop's launch on
  stage `k` (`stage_group[k] = pick`, generate.cpp:19664's site) calls a new
  `stage_verifier(k).spec_save(slot, err)` before `batch_launch_rows` stages N - which copies the
  `spec_spans` (verify.cpp:5088 already computes the per-slot gdn/tail spans) device-to-device into
  per-stage buffers, exactly the copies `spec_commit` makes today on card 0. Stage 0 keeps `spec_commit`
  (it must also commit W whole so N's compute on card 0 starts from W's full state); stages `1 .. n_pipe -
  2` get the snapshot only (N is not committed there before its own verdict - see the mechanism note).
- **the restore.** On a rejected verdict, every stage `k < n_pipe - 1` that ran N restores from its
  snapshot - `spec_rollback` generalized to run on each stage's `Verifier` (the body at verify.cpp:5163 is
  already per-`Verifier`; the call site in the verdict block loops the stages instead of naming `ver`).
  Reverse launch order (the last card that ran N first) so the chain-cancel order of 3c holds for free.
- **the cost.** One gdn+tail device-to-device copy per card per guess window - the copy the two-card port
  already pays on card 0, multiplied by `n_pipe - 1`. The issue's fix note ("the fix only adds a copy of a
  few integers on the host") is about the `spec_thw_` block positions; the gdn/tail copies are the
  per-window state cost, and at the T4's PCIe the copy of one card's state span is the same order as the
  handoff the split already moves per window.

**The mechanism note (the one thing the card run must settle).** Whether N's compute WRITES the live state
on the cards it runs on (the restore is load-bearing there) or only stages through the arena/handoff until
N's own commit (the restore is then a harmless no-op) is not settled by reading the tree - the commit
graph's writes (capture_commit_batch) and the window's own state writes interleave, and the issue's author
reasoned his way to "save and restore on every card but the last" without an N-card test ("This is
reasoning, not a test: I only have two cards"). The design is safe under either answer: snapshotting
before N's compute on every card but the last costs one copy and is correct whether the restore undoes a
write or confirms nothing changed. The card run (step 4's plan) should watch the kept-rate and the text
exactness on N cards - a restore that fires when it should not shows up as a kept-rate drop, a missing
restore as divergent text.

### 3b. One saved state per window ahead

Today each `Verifier` carries ONE saved state (`spec_gdn_`, `spec_tail_`, `spec_thw_`). For step 1 - one
window ahead - that is enough: at any moment one guess window is in flight, and with 3a's per-stage
snapshots each stage has its own single save. The issue's gap ("One saved state per window ahead, for step
2") bites only at depth: step 2 (more windows ahead, for copied text where the guesses are nearly always
right) needs the per-stage save to become a small stack - one entry per window ahead, indexed by the
window's place in the chain - so a cancel can walk it. Not built here; the per-stage buffers of 3a are the
stack's first element.

### 3c. Cancelling in a chain

When a window is wrong, every window after it is wrong too (each supposes the ones before it right). The
two-card port has the seed: `PGroup.doomed` (a wrong window ends with its stage, generate.cpp's stage loop)
and `spec_accept(dependent)` first in `spec_rollback` (the dropped window's entry goes). For step 1 the
chain is W -> N: a rejected verdict discards N (doomed; its `dwin_` entry erased by `spec_accept(N)`) and
the 3a restores take back its runs. For step 2 (depth), a reject of window i cancels i+1, i+2, ... in
order: each cancel restores that window's per-stage snapshots (3a) and erases its `dwin_` entry; the
`sp_ok` gate (every row kept AND the bonus equals the next window's first token) already fails the whole
chain at its first wrong window, so the cancel is one walk down the chain, not a re-verification. The
`ahead`/`doomed` bookkeeping on `PGroup` (port's, generate.cpp:18710-18711's site) carries one link; depth needs
it to carry the chain.

## 4. The gating and lane changes (what the code would do)

- The gate (generate.cpp:7236): `n_groups == 2 && stages.size() == 1` becomes `n_groups == n_pipe &&
  stages.size() == n_pipe - 1` - the split's own cards, all of them (the issue: "filling N cards takes up
  to N-1 windows ahead"; one window ahead uses N lanes the way two cards use two).
- The last-stage test in `sp_pick` (`pg[wi].stage == 1`, generate.cpp:19474) becomes
  `pg[wi].stage == n_pipe - 1` - W is on the LAST card, the verdict about to land.
- The guess lane `ni = 1 - wi` becomes `ni = (wi + 1) % n_groups` - the next lane; with `n_out == 1`
  (exactly one group in flight, the pipe's one-conversation rule, unchanged) every other lane is free, and
  the rotation keeps the lanes' `hbase` regions (piped_mtp_hbase = group * group_rows) used in order.
- The verdict block's `ver.spec_accept` / `ver.spec_rollback` (stage 0 only) become loops over the stages
  that ran N (3a), and the commit gate `sp_ok ? 1 : 0` stays (stage 0's whole commit stands on accept;
  on reject the stages re-commit the real prefix in order).
- `SAGUARO_SPEC_PIPE`'s start line (step 1's) stops saying "the patch handles two cards today" and names
  the split's card count; the batch summary's windows-ahead/kept line is unchanged.

Nothing here is small: the per-stage snapshots, the generalized rollback and the lane rotation touch the
batch pump's launch and verdict paths on every stage. It stays a design until an N-card box measures it
(the plan's own bar: "design (not code unless small)").

## 5. The 4x T4 gain, estimated from the issue's acceptance table

The issue's keep rates (share of windows ahead kept, one ahead, UD-Q6_K, fixed settings, short prompts)
and its two-card measured gains (the pipe alone, "two cards only" against the column before it):

| kind | kept (one ahead) | two-card gain (measured) | naive 4-card scaling |
|---|---|---|---|
| file copy | 94 % | +59 % (UD-Q6_K) / +69 % (no P40 kernel) | ~+89-104 % |
| JSON | 63 % | +7 % / +13 % | ~+10-20 % |
| Python code | 58 % | +5 % | ~+7-8 % |
| French prose | 35 % | +1 % / +2 % | ~+1-2 % |

The scaling is the issue's own reasoning - one window ahead saves (N-1)/N of a round when right, 3/4 on
four cards against 1/2 on two, so 1.5x the per-correct-window saving - applied to the two-card gains with
the keep rates held. Read it as an order of magnitude, not a promise:

- **The keep rate is the driver, and it is prompt-shaped.** Copy text guesses almost always right (94 %):
  the biggest gain on four cards too. Prose guesses wrong most often (35 %): the gain stays small unless
  `SAGUARO_SPEC_PIPE_ADAPT`'s short mode (2 rows at gate 0.2 below an acceptance mean of, say, 0.8) keeps
  the launches cheap - the issue's ADAPT took prose 68.0 -> 70.8 tok/s on two cards.
- **The four-card baseline is already faster.** The T4 profile's solo figures: 78.9 tok/s on four cards
  against 58.0 on the two-card control - the same absolute saving is a smaller percentage here than on the
  issue's two-P40 box.
- **The T4's per-card compute is smaller**, so the fixed per-round costs (the verdict, the rollback's
  copies, the handoffs) are a larger fraction of a window - the realized gain should land BELOW the naive
  1.5x scaling, most on the fast kinds (JSON, code) and least on prose.
- **The hand-off is not the bottleneck on this box**: the T4 profile measured SPLIT_OVERLAP and
  P2P_HANDOFF neutral (78.8/132.5/174.3 and 79.2/131.1/173.3 against the 78.9/135.2/177.3 base), so the
  overlap the pipe creates is not competing with a hand-off saving already booked.
- **Solo only.** The pipe acts while one conversation decodes alone; the issue's 2/3/4-chat totals barely
  moved (130.3/120.9/150.8 without, 130.4/117.6/151.9 with). The T4 profile's solo arm is the case to
  measure; the multi-chat arms are the no-change control.
- **Our box runs UD-Q4_K_XL** (the T4 profile's base), not the issue's UD-Q6_K - the acceptance rates
  above are the issue's model's; the T4 box's may differ, which is what the measurement is for.

Bottom line to carry into the card plan: expect the copy prompt to gain the most (the two-card +59-69 %
was the issue's headline; four cards should not shrink it), JSON and code in between (+7-20 %), prose
about flat without ADAPT and a little up with it. Every figure here is an estimate; step 4's plan measures
on/off on the real boxes.

## 6. The qwen4-ep-build overlap

qwen4-ep-build is running in another worktree on the same layer-split code; this worktree cannot read it
(and must not). What can be said from here:

- **Where this port stays off:** the registration is additive - serve/env_switches.py (nine new names,
  regenerated), tools/test_repeatable_switches.py (nine REVIEW entries), docs/SETTINGS.md (one row),
  CHANGELOG.md (one entry), tools/test_spec_pipe_rollback.py and tools/card_tests/spec_pipe_exact.py (new
  files), and this design (new file). An EP build is unlikely to touch those exact lines.
- **Where overlap is unavoidable:** engines/qfn/src/program/generate.cpp - the batch pump's decode region
  (the env block near :7236, the BSlot/PGroup fields, the verdict and sp_pick blocks near :18926-19560)
  is the spec pipe's home, and an EP (expert-parallel) build of the same engine works the same layer-split
  and batch code. engines/qfn/src/core/verify.cpp + verify.hpp + mtp.hpp (the Verifier's spec members and
  the MtpDrafter's draft peek) are the second shared surface. If qwen4-ep-build edits those regions, the
  merge will conflict there and nowhere else; the port's changes are confined to the batch pump's
  one-conversation path (the `active_total() == 1` gate), which an EP build's own paths are least likely
  to touch - but that is a guess from this side, and the merge is where it gets settled.
- **The N-card design's files** (if/when it is built) are the same two surfaces again: generate.cpp's
  pump and verify.cpp's Verifier. No new file of its own beyond this design and its tests.

## 7. Scope this design does NOT cover

- Depth (the issue's step 2): more windows ahead, for copied text only - 3b's stack and 3c's chain walk
  are the shape, the measurement (the issue's "three in a row" column: copy 83 %, JSON 25 %, code 20 %,
  prose 4 % if independent) is the argument for why copy-only.
- The N-card code itself (section 4's changes) - until an N-card box measures the two-card port first
  (step 4's plan: mangonel's two-card arm, Paul's P40 if it can take a second card).
- The engine-side state-fingerprint hook the issue's author used (no hook exists; step 2's card check uses
  byte-identical greedy answers as the proxy) - a follow-up if a divergence ever shows on N cards.