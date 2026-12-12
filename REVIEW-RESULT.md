# REVIEW-RESULT — batch-mtp-passes (SAGUARO_MTP_DRAFT_PASSES prototype)

**Verdict: FIX-FIRST** — one HIGH (the runner never binds the pass drafter's head: the first `capture_pass`
dereferences a null `head_` and writes a null `head_logits_`; the REPORT §5.2 wiring spec inherits the gap, so
the wired feature would segfault on its first pass round), two MEDIUM (a combine/gr_write misordering reachable
under `--native` + `SAGUARO_NO_MULTI_GR=1`; an unbounded pass-graph cache with no eviction), two LOW, three NIT.
Every finding is inside the new dead code — the feature-off path is verified unchanged (below) — so the fixes are
confined to `mtp_pass.cpp`, the new block of `mtp.cpp` and `mtp.hpp`, with no risk to the shipping engine. But
until HIGH-1 lands, the branch's own acceptance gate (the REPORT §6 card A/B) cannot run as specified, and §4's
"the GPU machinery is built and committed" / §5's "fully specified" overstate the tree.

Reviewed: `git diff 5e3df4a14f8b8631b72e6be5b3d7d430d3127e5f..HEAD` (f75ff46f9a, 7b53bb3197, 2835bf87ce,
8dfb4eaedc) against PLAN-batch-mtp-passes.md and REPORT-batch-mtp-passes.md. Read-only review; this file is the
only artifact. No GPU touched.

## Findings by severity

### HIGH-1 — the pass drafter's head is never bound; the first pass capture dereferences null

`MtpPassRunner::setup` (`engines/qfn/src/core/mtp_pass.cpp:46-69`) calls only `drafter_.load(rt_dir, g, ss,
max_rows, err, window, &rope_from)`. `load`'s shared path (`engines/qfn/src/core/mtp.cpp:365-377`) shares
`dense_`/`experts_`/`tensors_`/`hnorm_stream_`/`gguf_src_` — the draft layer's weights only. The head side is set
exclusively by `MtpDrafter::bind`: `wt_`, `head_`, `window_R_`, `n_vocab_` (`mtp.cpp:893-898`), the `head_logits_`
carve sized `max_t_ * n_vocab_` (`mtp.cpp:900-904`), and with `shared` the subset head `dhead_`/`dhead_type_`/
`dvocab_`/`n_dvocab_` and the 2-bit copy `head2_`/`head2_rows_` plus this drafter's own `head2_scratch_`/
`head2_guess_` (`mtp.cpp:905-919`, `986-996`). `setup` never calls `bind`, and its parameters carry no
`WeightTable`/`NativeHead`, so the wiring cannot bind from outside either (the `drafter()` accessor exists,
`mtp.hpp:551`, but the REPORT §5.2 spec — "setup(o.mtp, draft_geometry, …, mtp /* the solo drafter: weights, head
and rope table */, err), then prepare(...)" — has no bind step; its comment assumes `load(&rope_from)` shares the
head, which it does not).

Consequence at the first `capture_pass` (the seed graph of the first pass round): `record_pass_rest`'s head2
branch dereferences `head_->weights()` (`mtp.cpp:2119`) and its product path takes `sub = dhead_ != nullptr` =
false (no bind) → `native_mmvq(head_->type(), head_->weights(), xq_, head_logits_, …, (int) nv, …)` with
`head_ == nullptr`, `head_logits_ == nullptr` and `nv = n_vocab_ == 0` (`mtp.cpp:2127-2130`) — a null dereference
and a null output pointer. The chain front would also read `wt_->find("token_embd.weight")` (`mtp.cpp:1205-1206`)
wherever `native_embed()` is null.

The per-slot path does this correctly and is the template: each slot drafter is `load`ed with `&mtp` shared
(`generate.cpp:7249-7251`) and then `bind(last_st->wt, …, &mtp)` (`generate.cpp:12282-12283`) — `bind(shared)` is
exactly the head-sharing step the runner omits.

Why the green build did not catch it: `strata_engine` is a STATIC library and nothing references
`MtpPassRunner`, so `mtp_pass.cpp.o` is never pulled into the link — verified: the 111,433,648-byte `saguaro-qfn`
carries zero `MtpPassRunner` symbols while `mtp_pass.cpp.o` exists and compiles. The build validates compilation,
not linkage, and nothing executes the runner.

Fix direction: give `setup` the head inputs (or accessors on `rope_from`) and call
`drafter_.bind(wt, head, window_R, err, &rope_from)` inside it — `window_R_` is unused by the pass drafter's
graphs (its own `capture_round_front` never runs; `draft_front` runs on the participants), so a null there is
fine. `bind(shared)` then shares `dhead_`/`head2_` and allocates `head_logits_` exactly as the slot drafters get.

### MEDIUM-2 — `record_pass_rest`'s combine/gr_write order is wrong under `SAGUARO_NO_MULTI_GR=1` + native combine

In the new `record_pass_rest` (`mtp.cpp:2065-2082`), copied from `record_rest` (`mtp.cpp:1459-1478`): the per-row
loop runs `gr_write` — which reads `y_` — under `!fuse_head_gr && no_multi_gr` (`mtp.cpp:2076-2077`), while
`native_moe_combine_multi`, which writes `y_`, runs only after the loop under `T > 1 &&
native_moe_combine_enabled()` (`mtp.cpp:2079-2080`). With `T = S >= 2` (the passes always have at least two
participants), native combine on, `SAGUARO_NO_MULTI_GR=1` and `SAGUARO_FUSE_HEAD_GR` off, every row's `gr_write`
consumes the UNcombined `y_` — wrong `R_`, wrong `sample_`, wrong drafts.

Unreachable in `record_rest` (its `T = 1` is hard-wired, `mtp.cpp:1321`, so the loop's per-row combine runs first
and the order is correct there); the pass is the first caller to run the body at `T > 1`, exposing the latent
misorder in the copy. Reachable combination on a supported engine: `--native` sets `native_moe_combine = true`
(`generate.cpp:4360`; also `--native-moe-combine`, `generate.cpp:3486`) and `SAGUARO_NO_MULTI_GR=1` is the
documented #783 PR-g A/B switch (`mtp.cpp:2065-2069`). The per-slot path stays correct under that combination, so
the passes would silently violate the exactness claim ("the same drafts") for it. (With `SAGUARO_FUSE_HEAD_GR=1`
the loop's `gr_write` is skipped and the fused head read takes `y_` after `combine_multi` — correct; with native
combine off the loop combines per row — correct.)

Fix: hoist `native_moe_combine_multi` above the `gr_write` loop, or guard the loop's `gr_write` with
`!(T > 1 && native_moe_combine_enabled())` mirroring the combine's own guard.

### MEDIUM-3 — the pass-graph cache is unbounded: no eviction, no OOM degradation

`MtpPassRunner::graph_for` (`mtp_pass.cpp:250-269`) pushes one `Entry` (two `cudaGraphExec_t`) per distinct
participant order and never removes one; `drop_graphs` runs only from `~MtpPassRunner` (`mtp_pass.cpp:39-44`,
`271-279`). The REPORT (§2, §4) says the cache is keyed "the way the verifier's batch windows are keyed by their
rows (verify.cpp capture_batch)" — but the verifier's cache carries exactly the machinery this lacks:
`instantiate_evicting` frees least-recently-used layouts until an instantiate fits
(`engines/qfn/src/core/verify.cpp:4654-4705`, #997: "every layout of active slots keeps its own graph pair (20-30
MiB each on an L40S) … free the least recently used layouts until it fits (they are captured again when needed)",
with `evict_batch_graph`, `verify.cpp:4598-4625`).

The key space varies at least as much as the verifier's: the drafting-member subset and order change with the
request lifecycle and with SAGUARO_REGROUP, which trades slots between groups (`generate.cpp:18595-18604`). A
long `--batch-mtp` run therefore accumulates graph execs forever — unbounded VRAM growth on the drafter card —
and under pressure a capture that cannot instantiate fails the round hard (`finish_capture`, `mtp.cpp:1569-1587`)
instead of evicting and retrying. The per-slot path's graphs are bounded by construction (the `[9]` arrays,
`mtp.hpp:342-347`); the runner's are not.

Fix: bound the cache — evict the oldest composition when full, or evict-on-`cudaErrorMemoryAllocation` the way
`verify.cpp` does.

### LOW-4 — `round_drafts` never checks the pass drafter's own `window_`/`cap_` against the participants'

`round_drafts` (`mtp_pass.cpp:71-88`) compares participants against each other (`pass_compatible_with`,
`mtp.cpp:1732-1748`: cards, K/V formats, windows, caps, modes) — but `record_pass_rest` runs `window_ids` and
`qsa_decode_attn_batch_rows` with the PASS drafter's `window_`/`cap_` and a scratch sized by its `cap_`
(`pass_setup`, `mtp.cpp:1717-1727`; `cap_ = ((window_ > 0 ? window_ : max_cells) + 63) / 64 * 64`,
`mtp.cpp:569-570`, from the setup session's `max_cells`). If the setup session's `max_cells` (or the `window`
argument) ever differed from a participant's, attention would silently compute over the wrong cell range — the
cap feeds the grid size and the page-table indexing. The REPORT §5.2 claims "round_drafts refuses any mismatch
anyway" — true only participant-vs-participant, not for the runner's own drafter. The planned wiring (same
`o.mtp_window`, a participant's session) makes them match in practice; the gate lacks the defense-in-depth its
documentation claims. Fix: compare `drafter_`'s `window_`/`cap_` against the participants' in `round_drafts`.

### LOW-5 — `kRefused` degrades harder than the per-slot path (engine-ending vs a graceful round)

Per-slot: `draft_launch`'s `host_launch` returning `kRefused` ends the round gracefully with no drafts
(`mtp.cpp:2531-2534`), and a host-copy bump mid-chain ends the chain early with the drafts landed so far
(`mtp.cpp:2553-2554`, `sure_ = live_n_` at `2574`). Pass: `launch_pass_at`'s `kRefused` (three consecutive
re-capture losses — a give-back landing in each capture→gate gap) fails `round_begin`/`round_poll`
(`mtp_pass.cpp:207-248`, `90-141`, `143-205`), and the REPORT §5.4 wiring spec ends the engine on `-1`. Both
fail safe, but the same rare race degrades differently between the paths. The wiring could end the round with the
passes landed so far (`sure_ = pass_j`) instead of erroring — a design call for the wiring step, worth deciding
before it is written.

### NIT-6 — dead public API

`MtpDrafter::launch_pass` (`mtp.hpp:246`, `mtp.cpp:1820-1827` — the runner launches via `cudaGraphLaunch`
directly), `pass_backed` (`mtp.hpp:267`), `route_resident_set()`/`forcing()` (`mtp.hpp:262-263` —
`round_drafts` checks the modes through `pass_compatible_with`): zero callers anywhere (repo-wide grep).
`mtp_pass_no` (`mtp_pass.hpp:75`) is test-only — `round_drafts` inlines the same `n < 2` / `n > max_rows` /
`d < 1` checks instead of calling it, so the tested rule and the runner's copy can drift.

### NIT-7 — the seed copies two dead workspace buffers; the fused head read shares one dummy

`pass_seed` copies `lo_`/`rs_` (`mtp.cpp:1751-1764`) — they are the gr kernels' workspace (`fused_gr.hpp:35-36`:
"workspace"), written by the rest's gr read (rs from R, lo from xn) before anything reads them; the per-slot path
does not copy them (`copy_row_to_first` takes R_/inj_/mixed_ only, `mtp.cpp:1646-1647`, then re-quantizes). The
copies are harmless dead data, but the "five buffers the rest reads" comment overstates (three are live: `R_`,
`xq_`, `inj_`). Also: `record_pass_rest`'s `fuse_head_gr` branch points every row's `inject_out` at the same
`dummy_inj_` (`mtp.cpp:2095`) — concurrent writes to one HC-float buffer; benign (the value is discarded,
`w_inject = nullptr`) but the per-slot `T = 1` never shared it.

### NIT-8 — report citation drift

§1 places `set_rope_slot(b)` at "generate.cpp:12308-12313"; it is at `generate.cpp:12281` (the bind loop) —
`prepare_rounds` is indeed at 12308-12313. §4's "the GPU machinery is built and committed" overstates per
HIGH-1. (Informational: the three new files lack a trailing newline — consistent with the existing
`mtp_reserve_test.cpp`; the repo's convention is mixed.)

## Verified clean (the brief's checklist)

- **Feature OFF unchanged.** `record_front`'s new `append` parameter defaults `true` — every existing call site
  is unchanged and the `if (!append)` block (`mtp.cpp:1280-1283`) is skipped; `load`'s `if (!no_kv_)` wrap
  (`mtp.cpp:522-566`) — `no_kv_` is false for every existing drafter (`set_no_kv`'s only caller is the runner's
  `setup`); the destructor/`drop_host_graphs` additions are no-ops on null (`mtp.cpp:185-187`, `2399-2403`); no
  switch reads `SAGUARO_MTP_DRAFT_PASSES` (repo-wide grep; `serve/env_switches.py` correctly does not list it —
  the engine reads no such switch yet, so the generated table needs no regeneration until the wiring); zero
  references to `MtpPassRunner` or any new method outside the new/changed files; the linked binary carries no
  `MtpPassRunner` symbol. **`serve/qfn_engine.py` untouched** (and nothing to regenerate yet).
- **Locks/threads/stdout.** The host gate is re-entrant per thread on the reader side (`host_gate.hpp:153-186`,
  `detail::ReaderHolds`) — `launch_pass_at`'s S participant guards (`mtp_pass.cpp:207-248`) nest safely even if
  two participants shared a gate; recapture runs OUTSIDE the gates (`host_gated_launch`, `host_gate.hpp:251-264`
  — `hold()` returns before `recapture()`), so the synchronising re-capture never spans a guard; no `g_host_mu`
  call sits inside a guard (`stage_records`/`prefetch_ple` are host-only; `graph_epoch`/`host_epoch_now` is a
  pure atomic load, `layer.hpp:524-527`); the `qsa_host_grow` calls (`draft_front` → `stage_round` →
  `host_graphs_current`, `mtp.cpp:2459`, `2408-2411`) run with no gate held. The runner is single-threaded (the
  pump thread) per the wiring spec; the pass stream is ordered behind the fronts via events (`round_begin`), the
  appends live inside the pass graph (event-complete = landed), and the runner's `idle()` covers the pass stream
  while the wiring adds it beside the slot drafters' idle sites (REPORT §5.5). No new stdout on any runtime path
  (the `load` "shared draft weights" line is stderr, once, at wiring setup).
- **Tests exercise the change.** `mtp_pass_rows_test` — the plan's named test — built and run green here under
  C++17 and C++20 (direct `g++ -Wall -Wextra`, no warnings, and via the new CMake target). It pins the host rules
  against the formulas they mirror: `mtp_pass_cell == coupled_draft_cell` (`coupled_draft.hpp:86`), the step
  record == `stage_round`'s `put()` (`mtp.cpp:2472-2476`), the pos row == `put()` (`mtp.cpp:2479`), the chain
  bound == `stage_round`'s `max_steps` (`mtp.cpp:2466`), the round gates. The GPU half is untestable off-card (the
  plan's scope) — the manager's card A/B is the real gate (listed below). The build compiles the GPU half but
  never links it (dead static-library object — see HIGH-1).
- **Build.** `saguaro-qfn` green/up-to-date for sm_75: `ninja -n saguaro-qfn` says "no work to do",
  `mtp.cpp.o`/`mtp_pass.cpp.o` postdate the sources, the ELF is 111,433,648 bytes (the report's 111 MB).
- **Exactness arithmetic (static review).** The pass's staged records/cells/positions equal `stage_round`'s
  `put()` per participant (`mtp_pass_cell = p+a+j = coupled_draft_cell`; the step record identical; pos = the
  participant's resolved cell + the participant's own `rope_off` — `stage_records` uses `dr[z]->pass_resolve`/
  `graph_rope_off`, `mtp_pass.cpp`); the seed's live buffers (R_, xq_, inj_) cover the per-slot
  `copy_row_to_first` set plus the deterministic re-quantize (`xq_` = quantize(mixed_ row a) either way); the
  chain appends land at the per-slot step graphs' cells (`p+a+j`, the front's K/V rotated on the first
  participant's format before `pass_append`); `sure_ = D` matches the per-slot path because the batch path always
  passes `min_p = 0.0f` when `live > 1` (`generate.cpp:18561-18563` — and the passes require ≥ 2 participants,
  `mtp_pass.hpp:44-52`), no chain rule and no coupled sampler (both refused, `mtp.cpp:1732-1748`); the multi-row
  kernels' per-row-bitwise contracts hold for the pass's uses (`qsa_decode_attn.hpp:78-81` "the same per-query
  arithmetic (bit-identical outputs)", with a per-row fallback at `qsa_decode_attn.cu:1236-1242` using the same
  per-row scratch stride; `s2_expert_grouped.hpp:93-107` "every entry is bitwise the per-entry kernel";
  `fused_gr.hpp:66-67`; `verify_kernels.hpp:198-203`); every arena buffer `record_pass_rest` indexes is sized for
  `T = max_t` rows (the carve, `mtp.cpp:584-618`; `xq_` = 8 rows of NH·HD ≥ S rows of max(N, NH·HD);
  `head_logits_` = max_t_·n_vocab_; `pass_attn_scratch_` = max_t_·`qsa_decode_attn_scratch_floats(cap_, s)`
  matching `batch_rows`' per-row stride, `qsa_decode_attn.cu:1219-1222`); `row_[0] == 0` is guaranteed (the arena
  memset, `mtp.cpp:622`; the pass drafter never stages `m_row_`) so `mtp_select`'s device row read is 0 and
  `out_p[j] = probs[row]` lands `m_prob_[z]` (`verify_kernels.cu:742-751`); `MropeScope(nullptr)` is correct for
  the pre-resolved staged positions (`mrope.hpp:31-34`); the borrowed rope table is the session's table via
  `share_rope` (`layer.cpp:3452-3456`), content-deterministic per geometry and sized `max_cells` (equal across one
  engine's sessions); the head2/route-resident/forcing/coupled/split-attention omissions in `record_pass_rest`
  are gated by `pass_compatible_with`'s refusals — except `SAGUARO_QSA_SPLIT_ATTN`, disclosed (REPORT §7).
- **Audit citations.** `generate.cpp:18536-18570` (the draft loop), `18561` (`draft_launch`), `18547` (the
  residual-rows copy), `18574-18594` (`pm_collect`), `7244-7267` (the slot drafters), `12281-12288` (`set_rope_slot`
  + bind), `12308-12313` (`prepare_rounds`), `17913`/`19094`/`21502` (the idle sites); `mtp.cpp:1185` (the
  one-row guard), `1321` (`T = 1`), `1610-1659` (`capture_round`), `1663-1692` (`capture_step`) — all verified,
  except the `set_rope_slot` citation drift (NIT-8). The audit's answer (yes, the batch MTP drafts one slot at a
  time, the draft layer's weights re-read per slot per draft) is correct on the cited code.
- **REPORT §3 arithmetic.** The formula and all three table rows check: (S-1)·D·164.94 + (S-1)·(D-1)·20.3 MB →
  1050.5 (S=4,D=2) / 2451.3 (S=8,D=2) / 5044.6 (S=8,D=4); the component sums are self-consistent (rest: q_proj
  18.87 + o_proj 9.44 + 3×8.48 mixers + router 1.05 + head 110.2 ≈ 164.94; front: 4.72 + 4.72 + 2.36 + 8.48 ≈
  20.3). The Basalt #2022 figures are cited as its PR body's, not reproduced — disclosed.
- **No paths outside the repo, no secrets** in the diff (grep clean; the REPORT references in-repo git refs only;
  the PLAN stays uncommitted as the plan asked; the source report copy sits in `scratch/`, uncommitted).

## Run here (CPU-only, the plan's named tests)

- `mtp_pass_rows_test`: green under C++17 and C++20 (direct `g++`, and via the new CMake target).
- `saguaro-qfn` build state verified up-to-date/green for sm_75 (ninja; no rebuild needed — the tree is clean and
  the objects postdate the sources).
- `tools/check_hip_compat.py`: NOT re-run here (not a plan-named test module; the REPORT ran it, green).

## Left to the manager (GPU — none run here)

1. **The §6 A/B parity gate** (after HIGH-1 and the wiring): decode 2/4/8 chats, `--batch-mtp` greedy,
   `SAGUARO_MTP_DRAFT_PASSES=0` vs `=1` — accepted tokens identical arm for arm.
2. **Draft/probability parity**: the per-slot drafts+probs vs the runner's `drafts(z)`/`probs(z)` — bit-identical.
3. **The fallback**: differing chain bounds / coupled / chain-rule / forcing / route-resident slots →
   `round_drafts` -1 → slot by slot, identical decode with the switch on.
4. **Throughput**: draft-phase time and aggregate tok/s at 2/4/8 slots, off vs on (the §3 saving; Basalt #2022's
   +1.32/+3.23/+6.66 % neighbourhood).
5. **The switch-combination arms** (after MEDIUM-2's fix): `SAGUARO_NO_MULTI_GR=1` + `--native` + passes on (the
   combine order), `SAGUARO_FUSE_HEAD_GR=1`, `SAGUARO_QSA_SPLIT_ATTN=1` (the disclosed non-reproduction),
   `SAGUARO_MTP_HEAD2=1`.
6. **HIP**: `tools/check_hip_compat.py` + the AMD-box card A/B (the multi-row forms keep their HIP opt-in shapes
   in `record_pass_rest`).
7. **VRAM under dynamic membership** (after MEDIUM-3's fix, or as a watch item without it): a long run with
   conversations arriving/ending and regrouping — the drafter card's VRAM and pass-graph capture failures.