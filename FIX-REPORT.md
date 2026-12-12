# FIX-REPORT — batch-mtp-passes: the REVIEW-RESULT findings, fixed

Responds to `REVIEW-RESULT.md` (verdict FIX-FIRST on `5e3df4a14f..HEAD`). Eight fixes, one commit per finding,
all inside the branch's new dead code (`MtpPassRunner`, the `MtpDrafter` pass methods, the pass-only branch of
`record_pass_rest`) — the per-slot path and the feature-off path are untouched, and `generate.cpp`'s wiring
(REPORT §5) remains the next step. Files touched, cumulatively: `engines/qfn/include/strata/core/mtp.hpp`,
`engines/qfn/src/core/mtp.cpp`, `engines/qfn/src/core/mtp_pass.cpp`, `REPORT-batch-mtp-passes.md`. No GPU
touched; the gates run here are the build and the plan's named CPU test (below).

## HIGH-1 — the pass drafter's head was never bound — FIXED (`b4f878d9ff`)

`MtpPassRunner::setup` now does what the per-slot template does (`generate.cpp:7249-7251`'s `load(…, &mtp)` +
`:12282-12283`'s `bind(…, &mtp)`): after `load` shares the draft layer's weights, it binds the head side —
`drafter_.bind(*wt, head, nullptr, err, &rope_from)` — so `wt_`, `head_`, `n_vocab_`, the `head_logits_` carve,
the shared subset head (`dhead_`/`dvocab_`/`n_dvocab_`) and the 2-bit copy (`head2_`/`head2_rows_` plus this
drafter's own `head2_scratch_`/`head2_guess_`) are all set exactly as the slot drafters get them, and the first
`capture_pass` no longer dereferences a null `head_` / writes a null `head_logits_` / reads a null `wt_`.

- New `MtpDrafter::bound_wt()` / `bound_head()` (the head inputs `bind` was given, null before it) carry the
  head inputs from `rope_from` — the review's "accessor on `rope_from`" option; `setup`'s signature is unchanged,
  so the REPORT §5.2 wiring spec's call (`setup(…, mtp /* the solo drafter: weights, head and rope table */,
  err)`) now holds as written, and `bind(shared)`'s `shared->head_ == head` check cannot fail by construction.
- `setup` refuses an unbound `rope_from` ("the shared drafter is not bound") — the wiring sets the runner up
  after the slot drafters bind against the solo drafter (REPORT §5.2 step 2), so it is always bound by then.
- `window_R` is passed null: the pass drafter's own round/front graphs never capture (the fronts run on the
  participants — `prepare`/`draft_front` are the participants' calls), so the bound `window_R_` is never read.
- The `setup` doc comment in `mtp.hpp` no longer claims `load` shares the head.

## MEDIUM-2 — combine/gr_write misordering under `SAGUARO_NO_MULTI_GR=1` + native — FIXED (`a7160b7043`)

`record_pass_rest` hoists `native_moe_combine_multi` above the per-row loop (the review's first fix option), so
`y_` is combined before any `gr_write` reads it. The loop's per-row combine keeps its own guard
(`!(T > 1 && native_moe_combine_enabled())`) and runs only when the multi combine did not, so every switch
combination keeps one ordering: T > 1 + native on → multi combine first, loop skips; T = 1 or native off →
per-row combine inside the loop, as before. The broken combination (T ≥ 2, native combine on, `NO_MULTI_GR=1`,
`FUSE_HEAD_GR` off) now writes the combined `y_` into `R_`. `record_rest` is untouched (its `T = 1` is
hard-wired; the review verified its order correct there).

## MEDIUM-3 — the unbounded pass-graph cache — FIXED (`2ad80f93bf`)

`graph_for` now bounds the cache at `kMaxCached` (8) compositions and evicts the least recently used one when
full: `Entry::used` stamped from a runner-wide `use_clock_` on every use, the victim's two `cudaGraphExec_t`s
destroyed after a `cudaStreamSynchronize` of the pass stream — the verifier's eviction shape
(`verify.cpp evict_batch_graph`, #997) — and its graphs captured again on its next round (the one-time cost a
first capture pays anyway, already disclosed in REPORT §7). The sync is gate-free (`graph_for` runs before the
gated launch and inside the recapture, which `host_gated_launch` runs outside the gates). A long `--batch-mtp`
run under dynamic membership and `SAGUARO_REGROUP` no longer accumulates graph execs forever on the drafter
card; the cache's VRAM footprint is bounded.

Chosen over the review's alternative (evict-on-`cudaErrorMemoryAllocation`): `capture_pass`'s bool/err
interface cannot diagnose an OOM instantiate from the rest of its failures without string-matching error text,
and the bound removes the finding's growth failure mode outright; a capture that still cannot instantiate under
VRAM pressure exhausted by *other* allocations is the engine-level condition `vram_relief` exists for (the
manager's watch item 7 below covers it).

## LOW-4 — the runner's own `window_`/`cap_` unchecked — FIXED (`83746a2e40`)

`round_drafts` now compares the pass drafter's own attention window and cap against every participant's
(mismatch → slot by slot, `why` naming it), via new `MtpDrafter::attention_window()` / `attention_cap()`
accessors. `record_pass_rest` runs `window_ids` and `qsa_decode_attn_batch_rows` with the runner's drafter's
`window_`/`cap_` and its `cap_`-sized scratch, so a setup session whose `window` argument or `max_cells`
differed from a participant's would have computed the attention over the wrong cell range. The REPORT §5.2
claim ("round_drafts refuses any mismatch anyway") now holds for the runner's own drafter too, not only
participant-vs-participant.

## LOW-5 — `kRefused` degraded harder than the per-slot path — FIXED (`930e059fad`)

The design call the review left to the wiring ("end the round with the passes landed so far instead of
erroring") is decided and implemented in the runner, mirroring `draft_launch`'s refusal:

- `launch_pass_at`'s `kRefused` sets a new `refused_` flag instead of writing an error;
- at the first pass: `round_begin` returns **true** with the round ended, no drafts, every participant's
  `sure_` 0 — as `draft_launch`'s `kRefused` ends the per-slot round with no drafts (`live_ended_ = true`,
  `return true`);
- mid-round: `round_poll` returns **1** with the passes landed so far, every participant's `sure_` the landed
  count, `drafts_n()` (now the landed count, `landed_n_`) the copy length — as a host-copy bump ends the
  per-slot chain early with the drafts landed so far (`sure_ = live_n_`);
- new `refused()` accessor (shaped like `chain_refused`) lets the caller log it once; the `-1` engine-end
  stays for real failures only (`kFailed`, event/staging errors).

The wiring (REPORT §5.4) should copy `drafts_n()` drafts (not the round's full count) and treat `refused()` as
a logged degradation, not an error.

## NIT-6 — dead public API; the tested rule inlined — FIXED (`d0709ebcd0`)

- Removed, zero callers repo-wide (re-verified): `MtpDrafter::launch_pass` (decl + def — the runner launches
  via `cudaGraphLaunch` directly), `pass_backed` (the private `host_graphs_current` stays — `stage_round` and
  `chain_launch` call it), `route_resident_set()`, `forcing()` (the mode refusals read the state through
  `pass_compatible_with`). The pass-rules comment block updated to match.
- `round_drafts` and `round_begin` now gate the counts through `mtp_pass_no` (the rule `mtp_pass_rows_test`
  pins) instead of inlined copies, so the tested rule and the runner cannot drift (`round_drafts` passes a
  nominal drafts count — its drafts check rides in `mtp_pass_drafts`, commented at the call).

## NIT-7 — dead workspace copies; the shared dummy — FIXED (`e0cf21cd45`)

- `pass_seed` copies the three live buffers only (`R_`, `xq_`, `inj_`); the `lo_`/`rs_` copies are gone — they
  are the gr kernels' workspace (`fused_gr.hpp`: "workspace"), written by the rest's own gr read before
  anything reads them, and the per-slot path seeds neither (`copy_row_to_first` takes `R_`/`inj_`/`mixed_` and
  re-quantizes). The "five buffers" comments (`mtp.cpp`, `mtp.hpp`, REPORT §2's seed bullet) now say three.
- `record_pass_rest`'s `fuse_head_gr` branch points `inject_out` at null, not the shared `dummy_inj_`: the gr
  read writes `inject_out` only when `w_inject` is set — verified in every multi-row form (`gr_down_multi_kernel`'s
  `active` guard, `gr_down_finish_kernel`'s early return, the persist kernel's `nrows = inj ? NR : LR`, and
  `fused_gr_read_multi`'s validation requiring `inject_out` only when `w_inject` is set) — and the branch sets
  `w_inject = nullptr`, so the S rows share no HC-float buffer at all (the sibling `head_mix_multi` branch
  already passes the default null). `record_rest`'s own `dummy_inj_` use is untouched.

## NIT-8 — report citation drift — FIXED (`bce7804ab0`)

- REPORT §1 now cites `set_rope_slot(b)` and the bind at `generate.cpp:12281-12288` and `prepare_rounds` at
  `generate.cpp:12308-12313` (verified: the bind loop opens at 12281, `prepare_rounds`' loop at 12308).
- Not changed, with reason: §4's "the GPU machinery is built and committed" needed no edit — it was an
  overstatement only per HIGH-1, and the bind fix made it true (the machinery is built and its head binds; the
  binary still carries no `MtpPassRunner` symbol until the wiring, as before). The three new files' missing
  trailing newlines are the review's own informational note (consistent with `mtp_reserve_test.cpp`, the repo's
  convention mixed) — left as they are.

## Run here (CPU-only)

- `saguaro-qfn` (sm_75) rebuilt green, no warnings: `mtp.cpp.o`, `mtp_pass.cpp.o`, `generate.cpp.o` (against
  the changed `mtp.hpp`) and the relink; the binary carries zero `MtpPassRunner` symbols (111,433,376 bytes) —
  still dead code until the wiring, as HIGH-1 noted the build validates compilation, not linkage.
- `mtp_pass_rows_test` — the plan's named CPU test, run alone: green via the CMake target, and via direct
  `g++ -Wall -Wextra` under C++17 and C++20 (no warnings), the review's own gate.
- `tools/check_hip_compat.py` NOT re-run (not a plan-named test module; the fixes add no new kernel or API
  surface — the eviction reuses `cudaStreamSynchronize`/`cudaGraphExecDestroy` already in `mtp_pass.cpp`).
  Listed for the manager with the AMD A/B below.

## Left to the manager (GPU — none run here)

1. **The §6 A/B parity gate** (after the REPORT §5 wiring — the runner is dead code until it lands): decode
   2/4/8 chats, `--batch-mtp` greedy, `SAGUARO_MTP_DRAFT_PASSES=0` vs `=1` — accepted tokens identical arm for
   arm.
2. **Draft/probability parity**: the per-slot drafts+probs vs the runner's `drafts(z)`/`probs(z)` —
   bit-identical.
3. **The fallback**: differing chain bounds / coupled / chain-rule / forcing / route-resident slots →
   `round_drafts` -1 → slot by slot, identical decode with the switch on; plus the LOW-5 shape — a mid-round
   refusal ends the round with the landed passes (`refused()` true, `drafts_n()` the copy length), a first-pass
   refusal with none.
4. **Throughput**: draft-phase time and aggregate tok/s at 2/4/8 slots, off vs on (the §3 saving; Basalt
   #2022's +1.32/+3.23/+6.66 % neighbourhood).
5. **The switch-combination arms** (MEDIUM-2 fixed): `SAGUARO_NO_MULTI_GR=1` + `--native` + passes on (the
   combine order — now expected identical, not wrong), `SAGUARO_FUSE_HEAD_GR=1` (the `inject_out` null change),
   `SAGUARO_QSA_SPLIT_ATTN=1` (the disclosed non-reproduction, REPORT §7), `SAGUARO_MTP_HEAD2=1`.
6. **HIP**: `tools/check_hip_compat.py` + the AMD-box card A/B (the multi-row forms keep their HIP opt-in
   shapes in `record_pass_rest`; the fixes touch no kernel call's shape).
7. **VRAM under dynamic membership** (MEDIUM-3 fixed — now a watch item): a long run with conversations
   arriving/ending and regrouping — the drafter card's VRAM should stay flat at the cache bound; watch the
   eviction's re-capture cost under heavy churn, and any capture that still fails under pressure exhausted by
   other allocations.

## Disclosures

- Relative paths only; nothing outside the worktree read, listed or written; no `cd`, no `git stash`, no
  `pkill -f`/`pgrep -f`; no sub-agents; the plan's named test module run alone; `serve/qfn_engine.py` untouched
  (no switch reads `SAGUARO_MTP_DRAFT_PASSES` yet — nothing to regenerate until the wiring).
- Temp artifacts under `scratch/` (`fix_mtp_pass_rows_c17`, `fix_mtp_pass_rows_c20`, the `build-t4` build
  tree); named-path commits (`git add` of the changed files only, never `-A`), no attribution lines;
  `FIX-REPORT.md` force-added past the shared `info/exclude` that names it, the house way (cf. the
  REVIEW-RESULT and REPORT commits). The PLAN stays uncommitted.