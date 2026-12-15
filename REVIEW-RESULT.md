# REVIEW-RESULT.md - review of `git diff aaf9e58..HEAD` (port-spec-pipe, issue #17) against PLAN/REPORT

**Verdict: FIX-FIRST** - two items, each a one-line fix: (1) the card check - the plan's step-2 GPU deliverable -
crashes with an AttributeError on every run and can never PASS; (2) the feature-off path is not byte-identical
(the brief's explicit criterion) - two ungated diagnostic lines per batch-idle summary. Everything else reviewed
clean or at nit level; the C++ port itself is internally consistent as far as static reading can take it (no
compile was possible here - no nvcc - and none was attempted; no GPU touched).

Reviewed: the four commits 7429299ad6 (step 1, the port), 0315897e5d (step 2, the exactness checks),
a4f5765152 (step 3, the N-card design), 6c1f964937 (step 4 + REPORT). 13 files, +1619/-17. Plan
PLAN-port-spec-pipe.md, coder's report REPORT-port-spec-pipe.md, the author's patch ref/issue-17.patch.

## FIX-FIRST

### 1. The card check always fails: `cardrun.max_context_of` does not exist

tools/card_tests/spec_pipe_exact.py:144 calls `cardrun.max_context_of(tc.get("args") or [])`. cardrun.py
defines no such function (verified: `hasattr(cardrun, "max_context_of")` is False; its only context helper is
`context_guard` at cardrun.py:301). The tool's own copy - `max_context_of` at spec_pipe_exact.py:78 - is dead
code: the call site kept the `cardrun.` prefix from the copy-paste of dflash_vs_mtp.py (which defines
`max_context_of` at dflash_vs_mtp.py:82 and calls its OWN copy at :178, no prefix).

Effect: `run_arm` raises AttributeError on the first line after writing the config, for BOTH arms, on EVERY
config; main()'s catch (:200-201) turns it into `verdict(False, "AttributeError: module 'cardrun' has no
attribute 'max_context_of'")`. The plan's step 2 says "otherwise write the card check for the manager" - this
card check cannot run anywhere. The CPU test does not catch it: test_spec_pipe_rollback.py's CardCheckShape
(:435-472) only py_compiles the tool and exercises START_RE/SUMMARY_RE/arm_env - `run_arm` is never executed,
so the missing attribute is invisible off-card.

Fix: drop the `cardrun.` prefix at :144 (call the local `max_context_of` defined at :78). One word.

### 2. The feature-off path is not byte-identical: the stage-timing summary lines are ungated

generate.cpp:19699-19705 - the `for (int k = 0; k < 2; ++k)` loop writing "saguaro batch: stage %d by rows:..."
per batch-idle summary - is not gated on `spec_pipe`, and neither are its accumulators (generate.cpp:19331-19334,
the `if (k < 2)` block in the stage loop, and :19665, the `st_t0[k]` stamp at launch). With
SAGUARO_SPEC_PIPE off (the default) every batch-idle summary gains two stderr lines - and on a one-GPU config
the k=1 line is always empty. The brief's criterion is exact: "behaviour with the feature OFF must be unchanged
(byte-identical paths)". The report discloses this (deviation 4, REPORT §1 step 1, §7.3: "the feature-off path
is token- and behaviour-identical but adds two diagnostic log lines per batch-idle summary ... left to the
manager's call") and the plan says "port as-is" - but the brief's off-path criterion is the review gate, and
the port as it stands does not meet it. For a long-running serve these lines also land in every log parser's
face.

Fix: gate the two lines on `spec_pipe` (and, for tidiness, the accumulators and the `st_t0` stamp) - one line
each. Or the manager explicitly accepts deviation 4 as-is; either way the decision should be made, not inherited.

This is the ONLY off-path difference found: every other new branch was read gate by gate (see "Verified"
below) and reduces to the pre-port expression when the switch is off.

## Nits (low severity; none blocks on its own)

### 3. The prefetch's decoding counter can go negative when a guess window's launch fails

generate.cpp:18950-18953 - the verdict's else branch (the guess window N is not at stage 0) does
`N.inflight = false; ... decoding.fetch_sub(N.lay.active, ...)`. But the matching `fetch_add` (generate.cpp:19667)
runs only on a SUCCESSFUL stage-0 launch, and the vram_short failure path deliberately skips its own fetch_sub
at k==0 (:19658-19661, "stage 0 failing added nothing yet"). So when N's stage-0 launch fails vram_short
(:19640-19662) and W's verdict then runs (!sp_ok - the slot was stopped by end_slots_vram), the else branch
subtracts a count that was never added: the counter goes negative and the prefetch's solo gate (X2b) is skewed.
No token impact; needs VRAM pressure exactly at a guess window's launch; as-is from the patch. Cosmetic
neighbour: `++sp_launched` (:19539) counts a window that never launched, inflating the summary's denominator.

### 4. The spec state buffers are never freed; a half-allocated save poisons later rollbacks

verify.cpp:5113-5117 and :5147 cudaMalloc `spec_gdn_`/`spec_tail_`/`spec_hist_`, but ~Verifier (verify.cpp:738)
frees dsave_/arena_/the rest and never these three - a teardown-only leak, allocated only when the switch is on.
Second shape at :5113-5117: the guard is `spec_gdn_ == nullptr` - if the `spec_gdn_` malloc succeeds and the
`spec_tail_` malloc fails, the block is skipped forever after and `spec_tail_` stays null; a later spec_rollback
(:5195-5196) then copies from a null device pointer - a CUDA error that ends the engine with a misleading
message. Allocation failure is rare; noted for the follow-up.

### 5. Latent stale member slot on the guess group

generate.cpp:19526 - `if (N.drafting == 0 || N.slot[0] == b) N.slot[0] = b;` - if N ever has drafts in flight
while N.slot[0] != b, N.slot[0] stays stale while every N.lay.rows is b; end_slots_vram (:19270-19283) and the
draft-launch loop (:19020) read `G.slot[t]`, not `lay.rows`. The comment claims it cannot happen while one
conversation decodes (group ni holds no slots of its own); latent, as-is from the patch. If it ever does happen,
the failure would be a draft/window on the wrong slot - worth a DCHECK if the N-card work ever builds this.

### 6. The card tool can PASS without evidence a window ever ran

spec_pipe_exact.py:212-220 - when the on-run's log has no summary line, the `launched == 0` evidence check is
skipped entirely: the check can pass on the ACTIVE line plus byte-identical answers alone, without confirming
any window-ahead actually started (the very thing the check exists to prove). The tool prints a note for the
case; after fix 1, consider failing (or at least shouting) when the on-run logged ACTIVE, started no window and
logged no summary.

### 7. Dead counter

generate.cpp:18719 - `sp_no_draft` is declared, never incremented, never printed, never reset (the reset at
:19706 names the other four). As-is from the patch (ref/issue-17.patch:341 carries it too); a strict
-Wunused build would flag it. Drop it or wire it in the follow-up.

### 8. The lone-slot rollback rides the open mechanism note

generate.cpp:18948 passes `lone_slot = b` when W carries no drafts (the --suffix-draft copy path on a
one-row/skipped-launch window); verify.cpp:5166-5189 then restores ONLY the indexer tail (from tail_snap_b_,
written before the window's rows at verify.cpp:2047-2055 - verified) and the PLE history, on the author's
reasoning that a non-committed guess window wrote nothing else to the live state. The full path
(verify.cpp:5190-5206) is comprehensive under either answer to the mechanism question; the lone path is not.
This is disclosed (REPORT §7.2, DESIGN §3a: "the design is safe under either answer" - true for the full path;
the lone path is the exposure) and settled only by the card run: watch text exactness on the copy prompt,
the one kind that reaches this path. Not a defect found - an unverified assumption, named so the manager's
copy-prompt arm carries weight.

## Verified - no findings

- **Port fidelity (the plan's "apply by hand at the drifted sites"):** the patch's added lines were diffed
  verbatim against HEAD: verify.cpp 146/146, verify.hpp 21/21, mtp.hpp 6/6 present; generate.cpp 187/198 -
  the 11 absent are exactly the disclosed env-read deviation 1 (the `env_int`/`env_f` lambdas replaced by the
  house literal `std::getenv("SAGUARO_X")` reads at generate.cpp:7233-7247, semantics identical: null/empty ->
  default; the lambda shape hid the names from both scanners). The five `strata::kernels::QsaShapes`
  qualifications (verify.cpp:1410, 3205, 3341, 4458, 4796) are benign - each site's function carries
  `using namespace strata::kernels`.
- **Off-path gates (apart from finding 2), each read at its site:** verify.cpp:4954 (batch_launch_rows'
  spec_wait_commits), :5062-5069 (batch_launch_ready's spec branch), :5246 (commit_deferred) - all behind
  `spec_pipe_`; generate.cpp:7236 (the gate: grouped && batch_mtp && n_groups == 2 && stages.size() == 1,
  with n_pipe == stages.size() + 1 == 2 at :18559, so the hardcoded `stage == 1`/`ni = 1 - wi` are the last
  stage and the other lane), :7249-7265 (the startup line, behind the env read - the reason order matches the
  gate order), :7464/:7470 (the drafter load: `slot_drafter_rows(spec_pipe ? kVerifyMaxT : o.spec, ...)` and
  `set_max_drafts(std::max({mtp_alone, mtp_shared, spec_pipe ? spec_chain : 0}))` - equivalent when off since
  mtp_shared = pm_drafts >= 0), :16713 (n_sure), :18721 (the enable loop), :18927-18955 (the verdict's
  cancel/sp_ok block), :18971-18973 (the spec_acc update behind `spec_adapt > 0`, the spec_sure/spec_set
  resets write fields nothing reads when off), :19084-19094 (the draft launch's chain/gate and the dpend
  re-homing, DG = G when off), :19101/:19202 (the learn_round guards), :19184-19191 (the draft_poll split),
  :19219 (the regroup hold), :19471-19557 (the sp_pick/spec_set blocks, behind `spec_pipe &&
  active_total() == 1 && !conc_serving && !in_prompt_read`), :19558-19567 (sp_holds, false when off; the
  `!sp_pick` wrap at :19573/:19630 is braces only). `ver` is the stage-0 Verifier (generate.cpp:11936,
  :18555) - the spec_commit/spec_mark/spec_accept/spec_rollback calls all land on the one that saved.
- **The save/restore traced end to end, consistent:** spec_commit (verify.cpp:5105) saves the pre-W indexer
  tail (tail_snap_b_ - snapshotted before the window's rows, verify.cpp:2047-2055), ple_prev and the h_commitb_
  block-position region (spec_thw_, :5124-5125), copies the commit inputs to a dsave_ buffer, commits W whole,
  and waits the commit out (:5139); N's stage_batch overwrites the region; spec_rollback (:5163) restores the
  region (:5205) with the state copies stream-ordered on cs_ behind N's graph and W's whole commit, and the
  verdict's re-commit (generate.cpp:18956-18958, `sp_ok ? 1 : 0`) rewrites the count/position cells the region
  restore does not cover - the author's bug and its fix, modelled by the CPU test and pinned there. The
  dsave_ buffer lifecycle balances on both paths (accept: spec_accept frees it, verify.cpp:5158; rollback: the
  re-commit's tail frees it, verify.cpp:5335 - and N's launch does NOT steal the buffer, because spec_commit's
  commit_deferred cleared arena_holds_ at verify.cpp:5245 before the entry is re-created, so the launch's
  deferred_save_live is a no-op). The `dependent` parameter (verify.cpp:5165) erases N's dwin_ entry, so the
  next window at group ni's hbase never meets batch_launch_rows' "a window of this group still waits for its
  commit" (:4949). The spec branch of batch_launch_ready waits for EVERY live commit on the stage
  (verify.cpp:5062-5069) - correctly ordering N's stage-1 staging behind W's stage-1 commit, both of which
  write slot b's h_commitb_. N never self-commits (n >= 2 rows defeats batch_self_commits' one-row-per-slot,
  verify.cpp:299), and a doomed N ends at its stage before reaching stage 1 (generate.cpp:19335-19339 before
  :19340), so only card 0 ever runs a guess before the verdict - the two-card shape the design describes.
- **draft_cancel is safe:** the cancelled round's GPU work is waited out by `d.idle(err)` (generate.cpp:19047,
  cudaStreamSynchronize via mtp.hpp:213-216) before the slot's next round is staged; nothing reads the
  cancelled round's state in between (its dpend slot is cleared at generate.cpp:18933, draft_live() is false
  after the cancel, so the sp_pick/spec_set peeks skip it). The h_prob_/h_out_ peek pattern (mtp.hpp:131-134,
  generate.cpp:19186-19190) matches the tree's own poll order (mtp.cpp's draft_poll reads h_out_ then h_prob_)
  - a torn probability at worst costs a kept window, never a token (the verdict gates every row).
- **Locks/threads/stdout:** no new locks are acquired anywhere in the port; every piece of spec state
  (PGroup.ahead/doomed, BSlot.spec_set/spec_sure/spec_acc, the Verifier's spec members, MtpDrafter's
  live_/live_n_) is touched only from the pump thread; sp_pick requires !conc_serving and the doorbell thread
  does not draft. New diagnostics are stderr from the pump thread - the same pattern as the existing summary
  lines; the BT stdout lines are flushed after pm_verdict (generate.cpp:19344) - no new interleaving.
- **serve/qfn_engine.py:** untouched by the diff - and it is hand-written source, not a generated file (its
  docstring: "This file is the source: edit it directly"; its generator was deleted by ancestor 3b064de7d9).
  The brief's generated-file check is vacuous here; nothing else generated is touched.
- **Registration:** the nine switches (SAGUARO_SPEC_PIPE + _ADAPT/_ROWS/_GATE/_ROWS_LO/_GATE_LO/_COPY/
  _COPY_ROWS/_CHAIN) are in serve/env_switches.py (1904 names, alphabetical), classified inert in
  tools/test_repeatable_switches.py's REVIEW (--repeatable pins batch 0), a docs/SETTINGS.md row after
  SAGUARO_BATCH_MTP in the house style, SAGUARO_SPEC_PIPE in test_settings_doc.py's ENGINE_CHECKED, and a
  CHANGELOG.md entry crediting StrikeDeader (issue #17) - as does the step-1 commit message, per the plan.
  The clamps bound every tuning key (rows/gate/copy/chain within kVerifyMaxT = 8).
- **Tests run here (CPU only, one at a time, the plan's modules - all reproduce the report's results):**
  `python3 -m unittest tools.test_repeatable_switches` 5 OK; `python3 tools/gen_env_switch_table.py --check`
  rc 0; `python3 tools/test_settings_doc.py` 5 OK; `python3 tools/test_spec_pipe_rollback.py` 18 OK. What the
  CPU test IS: a Python model of stage 0's bookkeeping (the h_commitb_ record with verify.cpp's stage_batch /
  commit_deferred rewrites, the dwin_/dsave_used_/arena_holds_ lifecycle, spec_thw_/spec_ple_, ple_prev) with
  the pre-fix control diverging and the per-slot-positions-off axis empty, plus source-shape pins (assertIn on
  the exact shipped strings) and the card tool's two regexes pinned against generate.cpp's line shapes. It
  does not execute the C++ - the device state is a one-word stand-in - so the real exercise is the card check,
  which finding 1 breaks. The plan's split ("a CPU-side test ... if it can run without a card; otherwise the
  card check") is honoured; the author's state-fingerprint check has no engine hook (disclosed, REPORT §7.5).
- **Structural:** #if/#endif balance 0 in all four modified C++ files; the new verify.cpp functions sit outside
  any conditional-compilation block; no paths outside the repo and no secrets in the diff; scratch/ uncommitted
  (git ls-files: 0 entries); the design doc's file:line citations spot-checked (generate.cpp:7236, :18559,
  :18926, :19470, :19664; verify.cpp:5088, :5105, :5163; verify.hpp:592-601) - all accurate.
- **Plan coverage:** step 1 - port + registration + the ACTIVE/not-taken load line + the QFN reference check
  (REPORT §4: reuse of the verify window / deferred commit / MTP pipeline stated; SPLIT_OVERLAP/P2P_HANDOFF
  named as a different concern, untested together); step 2 - the CPU/card split above; step 3 -
  DESIGN-spec-pipe-ncards.md: 3a save/restore on every card but the last (per-stage snapshot at the launch
  site, generalized rollback, the cost, the mechanism note), 3b one saved state per window (the depth stack),
  3c cancelling in a chain, §4 the gating/lane changes and why it stays a design, §5 the 4x T4 gain estimated
  from the issue's acceptance table with the caveats named (keep-rate driven, the faster four-card baseline,
  the T4's smaller per-card compute, the hand-off measured neutral, solo only, UD-Q4_K_XL vs the issue's
  UD-Q6_K), §6 the qwen4-ep-build overlap (additive registration vs the unavoidable generate.cpp/verify.cpp
  surfaces); step 4 - REPORT §5's card plan (Paul: nothing on one card, stated per the plan's ask; mangonel:
  the two-card measurement arm - 1 chat the pipe's case, 4 chats the no-change control, the four prompt kinds,
  off/on - plus the four-card not-taken/no-regression arm; mortar: expect not taken, read the line).

## The GPU owed to the manager (none run here; no GPU, engine or nvidia-smi touched)

1. **The build** - the ported engine code (generate.cpp, verify.cpp, the headers) has never been compiled
   (no nvcc in this worktree). The static checks above are not a compile; finding 1's AttributeError is the
   Python side's equivalent lesson.
2. **The start line on each box** - ACTIVE on mangonel's two-card arm; "not taken" with the right reason on
   Paul (one card), mangonel's four-card config (more than two groups) and mortar (one card).
3. **`tools/card_tests/spec_pipe_exact.py`** on mangonel's two-card arm - AFTER fix 1 (it cannot pass before).
4. **The tok/s A/B** - mangonel's two-card arm, 1 chat, the four prompt kinds, off/on; the 4-chat and
   four-card no-regression arms.
5. **Watch items from this review:** the two ungated "stage %d by rows" lines will appear on the OFF arm
   unless finding 2 is gated (their presence on the off arm is the deviation made visible); finding 3's
   negative-counter path only shows under VRAM pressure - a BDONE vram line on a guess window is its tell;
   finding 8's lone path is carried by the copy prompt's arm.