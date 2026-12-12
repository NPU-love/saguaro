# batch-mtp-passes — Basalt #2022's idea for our batch MTP: draft all slots in passes, not slot by slot

Plan: `PLAN-batch-mtp-passes.md` (uncommitted, per the plan). Base: `saguaro/q1-rel-136` (`5e3df4a14f`, Saguaro 1.3.6).
Branch: `saguaro/q1-batch-mtp-passes`. Source report copied in, not committed: `scratch/REPORT-up-basalt-1212.md`
(`git show saguaro/q1-up-basalt-1212:REPORT-up-basalt-1212.md`). Off-card only: no GPU touched, no `nvidia-smi`;
the engine built for sm_75 (`tools/build.py scratch/build-t4`, green) and the one named CPU test run.

## 0. The answer

**Yes — our QFN/Qwen4 batch MTP drafts one slot at a time.** Every drafting slot in a batch round gets its own
`MtpDrafter`, its own round graph and one step graph per further draft, each a **full-layer forward over that one
slot's row**: the draft layer's weights are re-read once per slot per draft step. This is exactly the shape Basalt's
#2022 describes ("a 16-slot round spent most of its draft phase re-reading the same weights 16 times"), and the
prototype below drafts every drafting slot's rows in one pass per draft step instead, behind
`SAGUARO_MTP_DRAFT_PASSES` (default off), exact (the same drafts, the same accepted tokens).

The GPU machinery is built and committed (§4); the `generate.cpp` wiring that puts the switch on the batch path is
the remaining step (§5), fully specified. The manager's card A/B (§6) decides whether to ship it.

## 1. The audit — file:line

The batch draft path is `pm_verdict` in `engines/qfn/src/program/generate.cpp`. For a window's drafting members it
loops the rows and drafts each slot on **its own** drafter:

- `generate.cpp:18536-18570` — `pm_verdict`'s draft loop: `for t in [0, kVerifyMaxT)`, `b = G.slot[t]`,
  `MtpDrafter& d = *slot_mtp[b]` (the slot's own drafter), and at **`generate.cpp:18561`**
  `d.draft_launch(L.n[t], outb + L.first[t], L.pos[L.first[t]], keep[b] - 1, …)` — one call per slot, on that
  slot's drafter and stream. The residual rows are copied per slot too (`generate.cpp:18547`,
  `slot_mtp_rows[b] ← vk.final_R_all()`).
- `generate.cpp:7244-7267` — each batch slot owns an `MtpDrafter` (`slot_mtp[b]`), loaded with the solo drafter
  `&mtp` shared (weights/head) but **its own** `QsaState`, arena and mapped staging; `set_rope_slot(b)` and the
  bind against the solo drafter at `generate.cpp:12281-12288`, `prepare_rounds(o.spec)` per slot at
  `generate.cpp:12308-12313`.
- `engines/qfn/src/core/mtp.cpp` — the per-slot forward is one row at a time:
  - `record_forward` `mtp.cpp:1185`: *"the full layer runs one row at a time (its attention scratch is sized for
    one)"* — `if (full && T != 1) { err = …; return false; }`.
  - `record_rest` `mtp.cpp:1321`: `const int T = 1;` — the rest (the MLP, the head, the draft) is hard-wired to a
    single row; the `T > 1` branches inside it are dead on this path.
  - `capture_round` `mtp.cpp:1610-1659`: the slot's round graph = `record_front(T)` (the window's K/V catch-up)
    + `copy_row_to_first` + `record_rest(ra)` (draft 0, one row) + `mtp_select`.
  - `capture_step` `mtp.cpp:1663-1692`: one step graph per further draft, `record_forward(1, row)` =
    `record_front(1)` + `record_rest` — again one row.
  - `draft_launch` (per slot) queues that slot's round graph then its step graphs on the slot's stream;
    `draft_poll` reads that slot's mapped drafts.

So a round of `S` drafting slots and `D` drafts reads the draft layer's shared weights (the projections, the three
hyper-connection mixers, the router, the head) `S × D` times — once per slot per draft — while the per-row work
(the routed experts, the shared expert) is genuinely per row. That is the waste #2022 removes.

## 2. The design — passes over the drafting slots

Keep every slot's **window catch-up** (its front's K/V appends, which must land in that slot's own ring) on the
slot's own drafter, and run the layer's **rest** for all the slots' rows in one graph per draft step:

- **Per-slot front** (`MtpDrafter::draft_front`, `mtp.cpp`): the round's front — the window's `T` rows through the
  embedding, the `fc` projections, the attention hyper-connection read and the K/V appends into the slot's own ring
  — on the slot's own graphs and host gates. The slot's chain is **not** started.
- **Pass 0 — the seed pass** (`capture_pass(…, seed=true)`): `pass_seed` copies each accepted row's three
  intermediates (`R_`, `xq_`, `inj_` — the buffers the rest reads that the front wrote; `mixed_` is
  overwritten by the rest's gr read before anything reads it, and `lo_`/`rs_` are the gr kernels' workspace the
  rest's own gr read writes before anything reads them) from the slot's arena row `a` into the pass drafter's
  arena row `z`, then `record_pass_rest(S)` runs the rest for all `S` rows at once and each row's `mtp_select`
  lands its draft and probability in the pass drafter's mapped words.
- **Passes 1..D-1 — the chain passes** (`capture_pass(…, seed=false)`): `record_front(S, append=false)` over the
  rows the previous pass picked (the pass drafter's own arena), the K/V rotation on the first participant's format,
  `pass_append` (each slot's own ring, at the rules' cells), then `record_pass_rest(S)` and the selects. One graph
  serves every chain pass: the step/pos records (the draft cells `p+a+j`) are staged from the mapped buffer between
  launches, so the host differentiates the passes and the graph is captured once per composition.
- **The rest at S rows** (`record_pass_rest`, `mtp.cpp`): a deliberate copy of `record_rest`'s body with `T = S`
  and the multi-row forms live — `bf16_gemv_fp32_mmvf_multi` + `native_router_geo_multi`, `moe_group_resident` /
  `moe_grouped_s2` at `S*K`, `native_moe_combine_multi`, `gr_write_multi`, `fused_gr_read_multi`, the head `mmvq`
  at `S` rows — and the attention over **the participants' own pools** in one `qsa_decode_attn_batch_rows` launch
  (query `z` reads `rows.p[z]`, "the same per-query arithmetic, bit-identical outputs"). The per-slot path stays
  untouched: its `T = 1` is the exactness the passes reproduce, not a limit to lift there.
- **The pass drafter** (`MtpDrafter` with `set_no_kv`): the solo drafter's weights and head shared (as every slot
  drafter's are), **no K/V state of its own** (the participants' rings carry the drafts' K/V), a borrowed rotary
  table for its front's non-native rope, and an `S`-row attention scratch (`pass_setup`; `load` sizes the one-row
  scratch).
- **The runner** (`MtpPassRunner`, `mtp_pass.cpp`): owns a round. `round_begin` launches the fronts + the PLE
  read-ahead, then queues behind the fronts' events on the pass stream the seed copies and the first pass.
  `round_poll` (the pump's) lands each pass, reads its drafts/probabilities out of the mapped words, reads the
  landed drafts' PLE rows ahead, stages the next pass's records and launches it, and ends the round with the last
  pass's landings. The pass graphs are cached by the participants' order (a seed graph and a chain graph each) and
  replayed under **every** participant's host gate, re-capturing outside the gates when any host copy moved
  (`host_gated_launch`, as the per-slot drafter's own replay).
- **The feasibility gate** (`round_drafts` + the pure rules in `mtp_pass.hpp`): at least two participants, at most
  `kAttnRowsMax` rows, none in a mode the passes do not carry (coupled sampling, a chain rule, the forcing graphs,
  the route-resident bias, mixed K/V formats, cards or attention windows), and the participants' own chain bounds
  the same under the launch's cap. Otherwise the window goes slot by slot — its drafts stay the per-slot path's
  exactly.

### Exactness

Each pass row is bitwise what the one-row call gives it: `qsa_decode_attn_batch_rows`' contract is "the same
per-query arithmetic (bit-identical outputs)", and the mmvq / router-multi / grouped-expert / combine-multi /
gr-read-multi / head multi-row forms each carry the same per-row contract the window's `T` rows already rely on
(`#783` PR-c/d/f/g). The records the pass stages are `stage_round`'s `put()`'s (the same step record and the same
slot-rope resolution, `mtp_pass_step_record` / `mtp_pass_pos_row` / `pass_resolve`), and the K/V cells written are
the per-slot steps' cells (`mtp_pass_cell` = `coupled_draft_cell`'s `p+a+j`). So the drafts, the probabilities and
the accepted tokens are `MtpDrafter::draft_launch`'s.

## 3. The weight bytes saved per round

Qwen4-35B-A3B geometry (`N=2048`, `HC=4`, `hc_lr=256`, `NH=16`, `NKV=2`, `HD=256`, 256 experts, `K=8`, `n_ff=512`;
Q8_0 = 1.125 B/w, Q6_K = 0.8203 B/w, the Q2_0 expert blob = 884,736 B/expert). The shared weights a forward reads
once regardless of rows:

- **rest** (the part the passes batch): `q_proj` 18.87 MB + `o_proj` 9.44 MB + the three hyper-connection mixers
  3 × 8.48 MB + the router 1.05 MB + the head 110.2 MB (the GGUF default `nv=65536` Q6_K subset) ≈ **164.94 MB**.
- **front**: `fc_embedding` 4.72 + `fc_hidden` 4.72 + `k_proj`/`v_proj` 2.36 + the attention mixer 8.48 ≈
  **20.3 MB**.
- **per row, not saved**: the routed experts `K × 884,736 B` ≈ 7.08 MB and the shared expert ≈ 3.54 MB — each row
  reads its own, in both paths.

A per-slot round of `S` slots and `D` drafts reads the shared weights `S × D` times (rest) and `S × D` times
(front: the round front plus `D-1` step fronts, per slot). A pass round reads the rest `D` times (once per pass over
all `S` rows) and the front `S + (D-1)` times (the `S` per-slot catch-ups plus the `D-1` chain fronts). So per
window:

```
saved = (S-1)·D·REST + (S-1)·(D-1)·FRONT      (REST ≈ 164.94 MB, FRONT ≈ 20.3 MB)
```

| window | drafts | saved per round |
|---|---|---|
| S=4 | D=2 | (3)(2)(164.94) + (3)(1)(20.3) ≈ **1050.5 MB** |
| S=8 | D=2 | (7)(2)(164.94) + (7)(1)(20.3) ≈ **2451.3 MB** |
| S=8 | D=4 | (7)(4)(164.94) + (7)(3)(20.3) ≈ **5044.6 MB** |

A pass carries at most `kAttnRowsMax = 8` rows, so **S ≤ 8 per pass**; a 16-slot batch is two groups of eight and
runs two pass rounds (≈ 2 × the S=8 figure). The head variant moves the rest figure: the `data/draft_vocab_qwen4.bin`
subset (`nv=106299`) puts the head at ≈ 178.7 MB (rest ≈ 233.4 MB) and the whole vocabulary (`nv=248320`) at
≈ 417.4 MB (rest ≈ 472.1 MB), scaling the saved bytes with it. Basalt #2022's own measurement on the same idea:
the draft phase 4 slots 3.89→2.72 ms, 8 slots 5.87→3.33 ms, 16 slots 6.47→3.92 ms, aggregate +1.32 / +3.23 /
+6.66 / +6.35 % at 2 / 4 / 8 / 16 slots.

## 4. What is committed (and builds)

Three named-path commits off `5e3df4a14f`, each building green for sm_75:

1. **`f75ff46f9a` — step 1, the row-packing rules** (`engines/qfn/include/strata/core/mtp_pass.hpp`,
   `engines/qfn/tests/core/mtp_pass_rows_test.cpp`, the CMake test target). The host arithmetic kept apart so it
   tests without a GPU: `mtp_pass_slot_steps` (a slot's own chain bound), `mtp_pass_drafts` (the round's uniform
   count, or -1), `mtp_pass_cell` (`p+a+j`), `mtp_pass_step_record` / `mtp_pass_pos_row` (`stage_round`'s `put()`),
   `mtp_pass_no`. The unit test (`mtp_pass_rows_test`, the one named CPU test) is green under C++17 and C++20.
2. **`7b53bb3197` — step 2, the MtpDrafter half** (`mtp.hpp`, `mtp.cpp`): the no-KV pass drafter
   (`set_no_kv`/`pass_borrow_rope`/`pass_setup`), the per-slot window catch-up (`draft_front`,
   `capture_round_front`, `prepare_fronts`), the seed (`pass_seed`), the S-row rest over the participants' pools
   (`record_pass_rest`), the per-participant append (`pass_append`) and the seed/chain pass-graph capture
   (`capture_pass`), with the front graphs dropped beside the round graphs on a pool bump.
3. **`2835bf87ce` — step 3, `MtpPassRunner`** (`mtp_pass.cpp`, the CMake source list, the cache/`n_head` members):
   the round orchestration (`setup`/`prepare`/`round_drafts`/`round_begin`/`round_poll`/`idle`), the
   composition-keyed graph cache with the cross-participant epoch stamps and the gated re-capture
   (`graph_for`/`launch_pass_at`/`drop_graphs`), the record staging (`stage_records`) and the PLE read-ahead
   (`prefetch_ple`).

The engine builds green with all three (`tools/build.py scratch/build-t4` → `saguaro-qfn`, an 111 MB ELF). The
machinery is **dead code today** — nothing constructs an `MtpPassRunner` and no switch reads
`SAGUARO_MTP_DRAFT_PASSES` yet — so the default path is byte-for-byte the per-slot one.

## 5. The remaining step — the generate.cpp wiring

The switch and the route onto the batch path, all behind `SAGUARO_MTP_DRAFT_PASSES` (default off, so the default
is unchanged):

1. **The switch** — a `static const bool` read once (`std::getenv("SAGUARO_MTP_DRAFT_PASSES") != nullptr && != '0'`),
   as the other batch switches are; add it to `serve/env_switches.py` via `tools/gen_env_switch_table.py`
   (the table is generated, and `test_legacy_env_warn` is the manager's, not run here).
2. **The runner's setup** — after the slot drafters are created and bound (`generate.cpp:12288`) and beside their
   `prepare_rounds` (`:12308`): one `MtpPassRunner` per engine, `setup(o.mtp, draft_geometry, <a participant's
   session>, kVerifyMaxT, max(mtp_alone, mtp_shared), o.mtp_window, mtp /* the solo drafter: weights, head and
   rope table */, err)`, then `prepare(slot_mtp, o.spec, err)`. The pass drafter's `window_`/`cap_` come from the
   same `o.mtp_window` and a participant's session, so they match the participants (and `round_drafts` refuses any
   mismatch anyway).
3. **`pm_verdict`** (`generate.cpp:18536-18570`) — collect the window's drafting members into a
   `MtpPassRunner::Round` (row order; `tok = outb + L.first[t]`, `p = L.pos[L.first[t]]`, `a = keep[b]-1`,
   `t = L.n[t]`), keep the per-member residual-rows copy and the lane `prefill` as they are, then
   `D = runner.round_drafts(round, live == 1 ? mtp_alone : mtp_shared, why)`. On `D >= 1`: `round.drafts = D`,
   `runner.round_begin(round, err)`, and mark the members `G.dpend[t] = true` / `++G.drafting` as today. On `-1`:
   the existing per-slot `draft_launch` loop (log `why` once). The runner takes **one group's round at a time**
   (`round_begin` refuses while `live_`), so a second group whose drafts are still in flight goes slot by slot —
   the per-group arbitration is the runner's `live_` flag plus this branch.
4. **`pm_collect`** (`generate.cpp:18574-18594`) — for a group the runner owns, `runner.round_poll(err)` in place
   of the per-slot `draft_poll`; on `1`, copy `runner.drafts(z)` / `runner.probs(z)` (length `runner.drafts_n()`)
   into each member's `sl.draft` / `sl.n_draft`, set `sl.draft_ready`, clear `G.dpend[t]` / `--G.drafting` as
   today. The runner has already set each participant's `sure_`.
5. **The idle sites** — add the runner's `idle(err)` wherever the slot drafters' `idle` is checked before a new
   round (`generate.cpp:17913, 17963, 18011, 19094, 19149, 21502`), so a pass round's last K/V write has landed
   before the next window.

This is the one piece not written: it edits the 30k-line `generate.cpp` across six idle sites and the two pump
lambdas, and it cannot be exercised off-card (it only changes behaviour with the switch on and a card present).

## 6. The manager's card test (owed, not run here)

No GPU was touched. On a card, with the engine built from this branch:

- **A/B parity (the gate).** Decode 2, 4 and 8 chats (`--batch-mtp`, greedy) with `SAGUARO_MTP_DRAFT_PASSES=0`
  and `=1`. The accepted tokens must be **identical** arm for arm (the drafts, the probabilities and the commits
  are the per-slot path's — §2). Any divergence is a bug in the pass, not a tuning difference.
- **Draft/probability parity (deeper).** Where the harness exposes them, the per-slot drafts and their
  probabilities against the pass runner's `drafts(z)`/`probs(z)` for the same window — bit-identical, not
  merely equal-after-greedy.
- **The fallback.** A window whose slots' chain bounds differ (one slot near its context's end) or a coupled /
  chain-rule / forcing slot must go slot by slot with the switch on (`round_drafts` returns -1) and still decode
  identically.
- **Throughput (the point).** The draft-phase time and the aggregate tok/s at 2/4/8 slots, switch off vs on — the
  §3 saving made visible. Basalt's #2022 measured +1.32 / +3.23 / +6.66 % at 2/4/8/16; ours should land in that
  neighbourhood on the T4.
- **HIP.** `tools/check_hip_compat.py` is source-level (run here, green); the card A/B on an AMD box is the
  manager's (the multi-row forms are the same ones the window path uses; `branch_on`/`head_mix_multi_on` keep
  their HIP opt-in shapes in `record_pass_rest`).

## 7. Caveats and known edges (for the card test)

- **`SAGUARO_QSA_SPLIT_ATTN=1`** (off by default): the per-slot rest can take a split-attention path
  (`qsa_decode_attn_split`); the pass rest uses `qsa_decode_attn_batch_rows` (the unsplit form). The two are
  meant to be bit-identical, but the pass does not reproduce the split path — if the card A/B diverges with this
  on, that is why.
- **The shared expert stays a per-row loop** in `record_pass_rest` (`shared_rows`, `t < S`). The multi-row
  `shared_expert_multi` exists but needs the native types; lifting it is a follow-up, not a correctness issue
  (each row is bitwise the one-row call).
- **`SAGUARO_MTP_HEAD2`** (opt-in): `record_pass_rest` carries the head2 branch (per-row `mtp_head2_pick` +
  `mtp_head2_write` at `S`), mirroring `record_rest`; it is not separately card-tested here.
- **The pass drafter's VRAM**: its own arena (one more `max_t`-row carve) on the drafter's card, on top of the
  solo drafter it shares weights with. `vram_bytes()` reports it; the setup is beside the slot drafters', so a
  card that holds the slots holds this.
- **First round per composition captures** (the seed and chain graphs), which synchronises the pass stream — the
  same one-time cost the verifier's batch windows pay; later rounds replay the cache.

## 8. Disclosures

- The plan's "REPORT uncommitted" line yields to the run brief (commit it, the house way — `30806b1512`,
  `ea6b12fe39`, `e59b83cac8` all committed their REPORT past the shared `info/exclude` that names `REPORT-*.md`);
  this file is force-added by named path. The PLAN stays uncommitted. `scratch/REPORT-up-basalt-1212.md` is the
  copied source report, left uncommitted per the plan.
- No GPU, no `nvidia-smi`, nothing outside the worktree read or written (the one exception the plan names: the
  source report's `git show saguaro/q1-up-basalt-1212:REPORT-up-basalt-1212.md`, a ref in this repo). Relative
  paths only; no `cd`, no `git stash`, no `pkill -f`/`pgrep -f`; no sub-agents; named-path commits, no
  attribution lines.
- The build gate ran the plan's named target only (`mtp_pass_rows_test`, green) plus the engine build; the
  `generate.cpp` full-file syntax check and `test_legacy_env_warn` are owed to the wiring step (§5) and the
  manager, and were not run here (no wiring exists yet).
- Basalt #2022's measured figures (§3) are from its PR body (`gh pr view 2022 -R jesdga95/basalt`), not reproduced
  here; they are the reference the §3 estimate is sanity-checked against, not a claim about this tree.