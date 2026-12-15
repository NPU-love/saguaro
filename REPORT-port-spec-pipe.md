# REPORT-port-spec-pipe.md - issue #17 (StrikeDeader): SAGUARO_SPEC_PIPE, the two-card window-ahead pipelined into the batch pump

PLAN-port-spec-pipe.md, base int-1310d (aaf9e5805a). The patch (ref/issue-17.patch, issue text ref/issue-17.md)
is LLM-written (Claude Opus 5.5 per the issue's warning) and was tested on 2x P40 only; the reporter could not
confirm what it says about the code, so it was read as a lead and ported, not trusted. StrikeDeader (issue #17)
is credited in the step-1 commit and in CHANGELOG.md, per the plan. No GPU here, no engine run, no nvidia-smi;
no CUDA compile (this worktree has no nvcc - the plan's "no CUDA compile" held), so the engine code is verified
statically and the build and every card check are owed to the manager (listed at §6). Four commits, one per
step plus this report; relative paths only, no cd, no git stash, no git add -A, no sub-agents, scratch/ kept out.

## 1. What changed, per step

### Step 1 - the port (commit 7429299ad6)

Issue #17's `SAGUARO_SPEC_PIPE` (off by default) ported onto int-1310d. The idea: while one conversation's
window runs on the second card of a two-card layer split, the first card starts the NEXT window made of guesses
(the MTP drafts that cleared the gate, or the text after a long earlier match), supposing every row right; the
verdict gates every row and the bonus token - all kept and matching keeps the window ahead, else the state rolls
back and the real prefix commits. The author's own rollback bug (h_commitb_ block positions not saved/restored,
so a rolled-back commit rotated the completed block at the dropped window's position and the first card's pooled
indexer key came out wrong above 2,048 tokens) is fixed in the port (the spec_thw_ save/restore).

- **engines/qfn/include/strata/core/verify.hpp, engines/qfn/src/core/verify.cpp** - the patch's hunks applied
  clean: `Verifier::spec_commit / spec_live / spec_mark / spec_accept / spec_rollback / set_spec_pipe` over the
  tree's own deferred-commit machinery (dwin_, dsave_, arena_holds_, commit_deferred, deferred_copy), the state
  aside (spec_gdn_ / spec_tail_ / spec_hist_ / spec_ple_ / spec_thw_), and the h_commitb_ block-position
  save/restore that is the rollback bug fixed. The four `QsaShapes` qualifications the patch carries were checked
  benign (each site's function has `using namespace strata::kernels`).
- **engines/qfn/include/strata/core/mtp.hpp** - `MtpDrafter::draft_live / draft_have / draft_prob / draft_cancel`
  (peek a running round; idle() still waits for its last writes).
- **engines/qfn/src/program/generate.cpp** - the patch's generate.cpp hunks hand-ported at their drifted sites
  (the file moved between v1.3.9 and int-1310d; the patch does not apply here): the env block before
  plan_limits, the drafter load's kVerifyMaxT rows + set_max_drafts with spec_chain, BSlot's
  spec_set/spec_sure/spec_acc, the window_plan m.n_sure under the tree's SFX_SKIP-reordered make_plan, PGroup's
  ahead/doomed, the sp_ counters + set_spec_pipe on every stage, the verdict's draft-cancel-of-a-running-round +
  sp_ok accept/rollback + the commit loop's `sp_ok ? 1 : 0`, the picks' spec_acc update, the draft_launch's
  chain/gate + the dpend re-homing under the slot's own group, draft_poll's spec_sure/spec_set split, the regroup
  hold, the stage loop's doomed end + the st_ms/st_n stage timing, the sp_pick window-ahead launch block +
  sp_holds + the `!sp_pick` wrap of the normal pick path, the st_t0, and the batch summary's SPEC_PIPE line.
  Plus a startup load line (the route window's shape): ACTIVE, or "on but not taken" naming the refusing gate.
- **Registration** - the nine switches (SAGUARO_SPEC_PIPE + _ADAPT/_ROWS/_GATE/_ROWS_LO/_GATE_LO/_COPY/
  _COPY_ROWS/_CHAIN) regenerated into serve/env_switches.py (tools/gen_env_switch_table.py, --check rc 0, 1904
  names) and classified inert in tools/test_repeatable_switches.py's REVIEW (--repeatable pins batch 0, so the
  pipe's gate never holds); docs/SETTINGS.md's row after SAGUARO_BATCH_MTP (the tuning keys inline, the house
  style) + SAGUARO_SPEC_PIPE into tools/test_settings_doc.py's ENGINE_CHECKED; CHANGELOG.md's entry.

**Deviations from as-is, all disclosed:**

1. The env reads take the house literal `std::getenv("SAGUARO_X")` shape instead of the patch's
   `env_int(name, default)` lambda. The lambda hid the names from BOTH scanners (gen_env_switch_table.py sees
   literal getenv only; test_repeatable_switches.py's env-helper regex needs an 'e' after a prefix character,
   which "env_int" lacks), so the lambdas take the value read at the call site. Semantics identical
   (null/empty -> default). Without this the switches could not be registered, which the plan requires.
2. The tree's new `sfx_skipped` learn_round call site (Basalt #2403's port, post-1.3.9) is guarded with the
   patch's landing guard (`!spec_pipe`), so the draft policy learns from no window while the pipe runs - the
   patch's intent at its one call site, extended to the twin the patch never saw.
3. The patch's MTP-passes (SAGUARO_MTP_DRAFT_PASSES) draft_poll branch is left untouched, as the patch left it:
   spec_pipe (one conversation alone, two groups) and a pass round (two participants) do not co-occur.
4. The patch's stage-timing counters (st_ms/st_n accumulation and the "stage %d by rows" summary lines) are NOT
   gated on spec_pipe - the author left them ungated, and "port as-is" kept them so. Consequence, stated plain:
   the feature-off path is token- and behaviour-identical but adds two diagnostic log lines per batch-idle
   summary. Gating them would be a one-line change but a deviation from as-is; left to the manager's call.

**Feature-off verification (static, since no compile was possible here):** every new branch is gated on
`spec_pipe`, `G.ahead >= 0` or `G.doomed`, all false when the switch is off; the draft_launch row/min_p, the
dpend re-homing (DG = G), m.n_sure (sure_drafts()), the learn_round guards, the regroup guard, the verdict's
sp_ok block and the `sp_ok ? 1 : 0` commit gate all reduce to the pre-port expressions when off. The only
off-path difference is deviation 4's log lines.

### Step 2 - the exactness checks (commit 0315897e5d)

The plan's split: a CPU-side test where it can run without a card, a card check where it cannot.

- **tools/test_spec_pipe_rollback.py** (new, 18 tests OK, python3, no card, no engine) - the rollback state
  (positions, counts) modelled off-card: stage 0's Verifier's bookkeeping over one conversation (the h_commitb_
  record with verify.cpp's stage_batch and commit_deferred rewrites, cb_ = 2 + max_t * (slot_rope ? 4 : 1),
  dwin_/dsave_used_/arena_holds_, spec_thw_/spec_ple_, ple_prev, and a recurrent-state stand-in). It runs the
  issue's flow and asserts: after a rejected guess the block-position region is exactly the real window's
  (t, h, w) rows; the kept counts and position cells are the real prefix's; ple_prev matches; the commit order is
  whole-then-real; the save buffer is freed exactly once and reusable; arena_holds_ clears; the accepted-guess
  path ends where the never-speculative two-window reference ends. The control (spec_prob_test.cpp's wrong-rule
  shape): the pre-fix behaviour (no save, no restore) DOES diverge - the test can tell the bug from the fix -
  and with per-slot positions off the region is empty and the bug is invisible (the issue's "short prompts never
  showed it" axis). The second half pins the shipped source's shape so the model cannot drift: the save/restore
  address expressions match, spec_commit's whole-window commit, spec_rollback's spec_accept(dependent) first,
  cb_'s formula, stage_batch's region memcpy, commit_deferred's rewrite that leaves the region alone (the bug's
  mechanism, pinned as a fact), generate.cpp's sp_ok ? 1 : 0 gate + sp_ok condition + the spec_commit/spec_mark
  call + the startup and summary lines, and the spec_*/draft_* declarations.
- **tools/card_tests/spec_pipe_exact.py** (new, the GPU half, for the manager; the dflash_vs_mtp.py's shape on
  cardrun) - the state-fingerprint check the author used cannot run without a card AND has no engine hook (the
  engine exposes none of the fingerprints he compared - recurrent state, indexer tail, pooled keys, K/V cells,
  n-gram history), so this is the card check: the same qfn config run twice (off = SAGUARO_SPEC_PIPE=0, on =
  =1 + _ADAPT=0.8, the issue's setting; --env tuning rides along), asked the same prompts greedily one at a time
  (the pipe acts only while one conversation decodes alone), the built-in four kinds the issue's table has
  (code/prose/JSON/copy) or --prompts FILE. PASS rests on the engine's own facts: the on-run's start line says
  ACTIVE (a "not taken" line FAILS with the engine's reason), both arms answer every prompt, every answer is
  byte-identical between the arms. The batch summary's windows-ahead/kept line and the rows/s delta ride as
  evidence. The tool's two regexes are pinned off-card in the test module against the line shapes generate.cpp
  writes (a reword fails here, not as a silent no-match on the card). Byte-identical greedy answers across long
  runs are the observable proxy for the author's fingerprint check available without instrumentation; an
  internal fingerprint hook is the follow-up if a divergence ever shows (§7).

### Step 3 - the N-card design (commit a4f5765152)

**DESIGN-spec-pipe-ncards.md** (new) - the issue's step 1 "one window ahead on N cards" designed, not coded
(the plan's bar: nothing here is small enough to ship untested on N cards). Our box is a 4x T4 layer split,
each card busy ~1/4 of a token (ref/card-t4-profile-1215.md) - more idle to use than the issue's two cards. The
design reads the issue's three gaps against the tree: (3a) save and restore on every card but the last - what is
already there (every stage Verifier carries the spec members; the port's enable loop already turns the pipe on
for all of them) and what is missing (the CALLS past stage 0: a per-stage snapshot before the guess window's
compute on each stage, spec_spans already computing the per-slot spans; spec_rollback generalized to run on each
stage that ran the guess), the cost (one gdn+tail copy per card per guess window), and the mechanism note (the
one thing the card run must settle - the design is safe under either answer); (3b) one saved state per window
ahead - enough for step 1, step 2's depth needs a per-stage stack; (3c) cancelling in a chain - the port's
doomed/spec_accept(dependent) seed carries one link, depth needs the chain walk. Plus the gating/lane changes
the code would make, the 4x T4 gain estimate (§5), the qwen4-ep-build overlap (§6), and the scope it does not
cover.

### Step 4 - the card plan for the manager (§5 below)

No code; the plan is the deliverable, carried in this report.

## 2. Files

| file | step | what |
|---|---|---|
| engines/qfn/include/strata/core/verify.hpp | 1 | the Verifier's spec declarations + members |
| engines/qfn/include/strata/core/mtp.hpp | 1 | MtpDrafter's draft_live/have/prob/cancel |
| engines/qfn/src/core/verify.cpp | 1 | spec_commit/live/mark/accept/rollback + the block-position fix |
| engines/qfn/src/program/generate.cpp | 1 | the batch pump's window-ahead + the startup load line |
| serve/env_switches.py | 1 | the nine switches (regenerated) |
| tools/test_repeatable_switches.py | 1 | the nine switches classified inert |
| tools/test_settings_doc.py | 1 | SAGUARO_SPEC_PIPE into ENGINE_CHECKED |
| docs/SETTINGS.md | 1 | the SAGUARO_SPEC_PIPE row |
| CHANGELOG.md | 1 | the entry, StrikeDeader (issue #17) credited |
| tools/test_spec_pipe_rollback.py | 2 | the rollback-state CPU test (18) |
| tools/card_tests/spec_pipe_exact.py | 2 | the exactness card check (the manager's) |
| DESIGN-spec-pipe-ncards.md | 3 | the N-card design |
| REPORT-port-spec-pipe.md | 4 | this report |

## 3. Tests run and their results (CPU only, one at a time, the plan's modules)

| module | result |
|---|---|
| python3 -m unittest tools.test_repeatable_switches | 5 OK (the nine new switches classified; no stale entry) |
| python3 tools/gen_env_switch_table.py --check | rc 0 (env_switches.py is what the scan gives; 1904 names) |
| python3 tools/test_settings_doc.py | 5 OK (the SETTINGS.md row + ENGINE_CHECKED) |
| python3 tools/test_spec_pipe_rollback.py | 18 OK (the rollback state + the source-shape pins + the card-tool regexes) |

Static verification (no nvcc in this worktree, so no compile was possible): every added name checked against
the tree (cs_, slots_, is_qsa_layer, QsaState.idx_tail, PleRun.ready(), ple_hist/ple_prev, gdn_state/gdn_ord0,
tail_snap_b_, h_commitb_/cb_, dcommit_live_/dcommit_ev_, deferred_copy, ple_stage, session_host_backed_cells,
propose_after/last_match, kVerifyMaxT = 8 so the patch's st_ms[2][9] is in range); the ported generate.cpp lines
diffed line-exact against the v1.3.9-patched reference (scratch/v139, the patch applied clean there) and the
`!sp_pick` wrap region identical (87 lines); brace/paren/#if-#endif invariants of generate.cpp and verify.cpp
unchanged by the port; the new verify.cpp functions confirmed outside any conditional-compilation block. The
feature-off path verified by reading every new branch's gate (§1 step 1). No GPU test was run or could be.

## 4. The QFN reference check (the plan's step-1 ask)

How the tree already works, and where the patch reuses or duplicates it:

- **The verify window** (Verifier::batch_launch_rows / prestage / stage_batch): the window's rows are staged in
  the arena at an hbase; a pending commit reads the arena, so a new window over it saves the inputs first
  (deferred_save_live -> dsave_). The patch REUSES this whole path - the guess window is staged and launched
  through it, and spec_commit copies the commit inputs into a dsave_ buffer exactly as deferred_save_live does.
- **The deferred commit** (commit_deferred + dwin_ + dsave_ + arena_holds_): the patch builds directly on it -
  spec_commit commits the window whole through commit_deferred and keeps a save buffer; the verdict path
  re-commits the real prefix through the same commit_deferred (the `sp_ok ? 1 : 0` gate). What the patch ADDS
  that we did not have: the state aside/restore (the recurrence + indexer tail device-to-device, the PLE history
  for a one-row mark, the h_commitb_ block positions) and the guess window's launch/verdict. No duplication of
  an existing save/restore - the tree's only state save is the conversation checkpoint (host-side, ~118 MB, a
  different granularity and purpose).
- **The MTP pipeline** (SAGUARO_PIPED_MTP; pm_collect/poll, the draft machinery, learn_round, regroup): the
  patch REUSES it - the window ahead is a PGroup window through the normal stage path, its drafts land through
  pm_collect's poll, and the regroup/learn_round machinery is guarded, not replaced. The patch adds the draft
  peek (MtpDrafter::draft_live/have/prob/cancel) and the spec_sure/spec_set split (the window takes the drafts
  likely enough all together; the next one the rest).
- **SPLIT_OVERLAP / P2P_HANDOFF**: a DIFFERENT concern - the hand-off BETWEEN stages of one window (the ready
  flag per hand-off / the peer-to-peer buffers), not two windows across two cards. Complementary, not
  duplicated. The two are untested together: the issue ran without them, and the port's gate does not check
  them. On the 4x T4 box both measured neutral (ref/card-t4-profile-1215.md), so the overlap the pipe creates
  competes with no hand-off saving already booked. Flagged as an open question (§7): whether the pipe and
  SPLIT_OVERLAP/P2P_HANDOFF interact on a card has not been measured.

## 5. The card plan for the manager (step 4)

Three boxes. The pipe needs a TWO-CARD layer split (--batch 2 or more in two groups, one stage pair); the
start log says ACTIVE or names the gate that refuses it, so every box below begins by reading that line.

### Paul - P40, GPU 1, one card

**Nothing can be done here for this feature.** One card is no layer split: the gate refuses (not grouped), the
start line says "not taken - the batch is not grouped over cards", and there is no second card to overlap. The
only thing Paul's P40 contributes is if a SECOND P40 can be added - then Paul becomes the reference-hardware
arm (2x P40, the issue's own setup, the only box that can reproduce the issue's figures and re-run the author's
14-of-14 check on hardware the numbers came from). Until then: read the start line, confirm "not taken", move on.

### mangonel - 4x T4 (the box that can exercise the pipe)

The ported gate handles exactly two cards, so mangonel's four-card config REFUSES the pipe (the start line says
"not taken - the split has more than two groups"). The pipe is exercised on a TWO-CARD arm; the four-card
config is the not-taken / no-regression arm.

- **Two-card arm (the measurement):** restrict mangonel to two GPUs (the T4 profile's two-card control shape:
  CUDA0+1, layer_split 20), `--batch 2 --batch-mtp` (two groups, one stage pair), one conversation decoding
  alone. Run `tools/card_tests/spec_pipe_exact.py` (off/on, the four prompt kinds, greedy, byte-compare) and a
  manual tok/s A/B. **1 chat** is the pipe's case (it acts only while one conversation decodes alone); the
  four prompt kinds (prose/code/JSON/copy) are the issue's table's - expect copy to gain the most, prose the
  least (DESIGN-spec-pipe-ncards.md §5: ~+89-104 % copy, ~+10-20 % JSON, ~+7-8 % code, ~+1-2 % prose, all
  estimates; the keep rate is the driver, and SAGUARO_SPEC_PIPE_ADAPT=0.8's short mode is what keeps prose
  from regressing). **4 chats** is the no-change control: the pipe refuses to act with multiple conversations
  (active_total() != 1), so the totals should not move (the issue: 2/3/4-chat totals barely changed) - a move
  here is a regression, not a gain.
- **Four-card arm (the no-regression check):** the stock four-card config with the switch off and on. Off is
  the baseline (the port's off-path is token-identical, §1). On: the start line says "not taken - more than two
  groups" and NOTHING changes (the feature never activates) - run 1 and 4 chats to confirm no regression from
  the port itself (the build, the added fields, the ungated stage-timing lines of deviation 4). This arm proves
  the port is safe on the box's real config while the pipe waits for the N-card design (step 3) to lift the
  two-card gate.

### mortar - one card

**Expect not taken, and that is the whole check.** One card: the gate refuses (not grouped), the start line
says "not taken". Read the line, confirm no behaviour change, done. No measurement owed.

## 6. The GPU owed to the manager (none run here)

1. **The build** - this worktree has no nvcc, so the ported engine code (generate.cpp, verify.cpp, the headers)
   was never compiled. Build saguaro-qfn on a card box (the sm_75/T4 line, or any CUDA box) and confirm it
   compiles and links. The static checks (§3) are not a compile.
2. **The start line on each box** - ACTIVE on mangonel's two-card arm; "not taken" with the right reason on
   Paul (one card), mangonel's four-card config (more than two groups) and mortar (one card).
3. **The exactness card check** - `tools/card_tests/spec_pipe_exact.py` on mangonel's two-card arm (the
   byte-identical-answers PASS, the kept-rate evidence). Ideally the issue's own 14 long requests if the
   manager has them (the author's 14-of-14 was on 2x P40; reproducing it on the T4 two-card arm is the real
   test of the claim on our hardware).
4. **The tok/s A/B** - mangonel's two-card arm, 1 chat, the four prompt kinds, off/on (the design's §5
   estimates against the real figures); the 4-chat and four-card no-regression arms (§5).
5. **The N-card follow-up (optional, future)** - only if the two-card port is confirmed on mangonel: the
   DESIGN-spec-pipe-ncards.md §4 gating/lane changes, then the same A/B on the four-card split. The design's
   mechanism note (§3a) is settled by watching the kept-rate and text exactness on N cards.

## 7. Open questions

1. **The build is unverified.** No nvcc here; the ported code was checked statically only (§3). The manager's
   build is the first real test.
2. **The mechanism note (DESIGN §3a).** Whether the guess window's compute writes the live state on the cards
   it runs on, or only stages through the arena/handoff until its own commit, is not settled by reading the
   tree - the issue's author reasoned his way to "save and restore on every card but the last" without an
   N-card test. The two-card port does not depend on the answer (only card 0 runs a guess before the verdict);
   the N-card design is safe under either. A card run settles it.
3. **The ungated stage-timing counters (deviation 4).** The feature-off path adds two diagnostic log lines per
   batch-idle summary. Kept as-is per "port as-is"; gating them is a one-line deviation the manager can ask for.
4. **SPLIT_OVERLAP / P2P_HANDOFF interaction (§4).** The pipe and the hand-off overlap switches are untested
   together; on the 4x T4 both measured neutral, so the risk is low, but a two-card arm with SPLIT_OVERLAP=1
   has not been run.
5. **The state-fingerprint hook (§2 step 2).** The author's exactness check compared internal state fingerprints
   the engine does not expose; the card check uses byte-identical greedy answers as the proxy. If a divergence
   ever shows that the text check cannot localise, an internal fingerprint hook (the author's list: recurrent
   state, indexer tail, pooled keys, the last 24 K/V cells in VRAM and RAM, n-gram history) is the follow-up.
6. **The qwen4-ep-build overlap (DESIGN §6).** That worktree cannot be read from here. The registration is
   additive and unlikely to conflict; the unavoidable overlap is generate.cpp's batch pump and
   verify.cpp/verify.hpp/mtp.hpp (the same layer-split and batch code an EP build works). The port's changes are
   confined to the batch pump's one-conversation path (the active_total() == 1 gate), which an EP build's paths
   are least likely to touch - but the merge is where it gets settled.
7. **The 4x T4 gain is an estimate (§5, DESIGN §5).** Scaling the issue's two-card gains by the (N-1)/N
   reasoning, with the keep rates and caveats named. The realized figures on our hardware (UD-Q4_K_XL, not the
   issue's UD-Q6_K) are what mangonel's two-card arm measures.
8. **Paul's single card cannot run the pipe (§5).** Stated per the plan's "say if it can do anything there": it
   cannot, unless a second P40 is added.