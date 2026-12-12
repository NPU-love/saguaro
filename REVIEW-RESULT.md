# REVIEW-RESULT — batch-mtp-passes (SAGUARO_MTP_DRAFT_PASSES prototype), re-review after the fixes

**Verdict: MERGE-WITH-NITS** — all eight findings of the prior review (FIX-FIRST, `ea27639586`: HIGH-1, MEDIUM-2,
MEDIUM-3, LOW-4, LOW-5, NIT-6, NIT-7, NIT-8) are fixed by the eight named-path commits
(`b4f878d9ff`, `a7160b7043`, `2ad80f93bf`, `83746a2e40`, `930e059fad`, `d0709ebcd0`, `e0cf21cd45`, `bce7804ab0`)
plus FIX-REPORT.md (`f3ba2418e9`), and each fix is verified against the code below (§1). The feature-off path is
re-verified unchanged after the fixes (§2), the plan's named CPU test is green here (§4), the sm_75 build is
up-to-date with the fixes compiled in, and the binary still carries zero `MtpPassRunner` symbols — the machinery
remains dead code until the REPORT §5 wiring. Five NITs remain (§3); none blocks the merge: one stale comment,
one latent bounds hardening, one profiling gap, two wiring-step notes.

Reviewed: `git diff 5e3df4a14f8b8631b72e6be5b3d7d430d3127e5f..HEAD` — 14 commits (the three prototype steps
`f75ff46f9a`/`7b53bb3197`/`2835bf87ce`, the REPORT `8dfb4eaedc`, the prior review `ea27639586`, the eight fixes,
FIX-REPORT `f3ba2418e9`) — against PLAN-batch-mtp-passes.md, REPORT-batch-mtp-passes.md and FIX-REPORT.md. This
file supersedes the prior REVIEW-RESULT (kept in history at `ea27639586`). Read-only re-review; this file is the
only artifact written. No GPU touched, nothing outside the worktree.

## 1. The eight fixes — each verified

### HIGH-1 — the pass drafter's head is now bound (`b4f878d9ff`) — FIXED

`MtpPassRunner::setup` (`engines/qfn/src/core/mtp_pass.cpp:60-66`) now does the slot drafters' template
(`generate.cpp:12281-12288`'s `load(…, &mtp)` + `bind(…, &mtp)`): after `load` shares the draft layer's weights,
it reads the head inputs off `rope_from` via the new `bound_wt()`/`bound_head()` (`mtp.hpp:99-100`, the inputs
`bind` was given — `wt_`/`head_`, null before bind), refuses an unbound `rope_from`
(`mtp_pass.cpp:62-65`), and calls `drafter_.bind(*wt, head, nullptr, err, &rope_from)`. Verified against
`MtpDrafter::bind` (`mtp.cpp:886-919`): the `shared` path shares `dhead_`/`dhead_type_`/`dvocab_`/`n_dvocab_`
and `head2_`/`head2_rows_` (read-only, `owns_*` false), allocates this drafter's own `head2_scratch_`/
`head2_guess_` (`mtp.cpp:986-996`) and the `head_logits_` carve sized `max_t_ * n_vocab_` (`mtp.cpp:900-904`,
`max_t_` = the setup's `max_rows` = kVerifyMaxT = 8 ≥ every pass's S); `head_->weights()`/`head_->type()`
(`record_pass_rest`'s head, `mtp.cpp:2119`/`2127-2130`) and `wt_->find("token_embd.weight")` (the chain front,
`mtp.cpp:1205`) now have their tables. The null `window_R` is sound: `window_R_` is read only by `capture_round`
(`mtp.cpp:1634/1639`), `capture_round_front` (`mtp.cpp:1804/1807`), `stage_source_R` (`mtp.cpp:2771-2774`) and
`draft_first` (`mtp.cpp:2913`) — none of which ever runs on the pass drafter (its fronts run on the participants;
its own round/step/front graphs never capture). `bind(shared)`'s `shared->head_ != head` check cannot fail by
construction (head is `rope_from`'s own). The REPORT §5.2 wiring call now holds as written.

### MEDIUM-2 — the combine lands before the writes read it (`a7160b7043`) — FIXED

`record_pass_rest` hoists `native_moe_combine_multi` above the per-row loop (`mtp.cpp:2056-2061`) and guards the
loop's per-row combine with `!(T > 1 && native_moe_combine_enabled())` (`mtp.cpp:2063-2064`), so every switch
combination lands exactly one combined `y_` before any `gr_write`/`gr_write_multi`/fused-head read consumes it:
T > 1 + native on → multi combine first, loop skips (the broken `SAGUARO_NO_MULTI_GR=1` + `--native` case now
writes the combined `y_`); T > 1 + native off → the loop's per-row `moe_combine`, then the writes; T = 1 → the
loop's per-row combine, as before. `record_rest` is untouched (its `T = 1` is hard-wired, `mtp.cpp:1321`, and the
cumulative diff shows no change to it). `gr_write_multi` (`mtp.cpp:2098-2099`) still runs after the loop, reading
the combined `y_`.

### MEDIUM-3 — the pass-graph cache is bounded (`2ad80f93bf`) — FIXED

`graph_for` (`mtp_pass.cpp:297-322`) evicts the least recently used composition once `kMaxCached` (8,
`mtp.hpp:612`) is cached: every use stamps `Entry::used` from `use_clock_` (`mtp_pass.cpp:323`, `mtp.hpp:605`),
the victim's two `cudaGraphExec_t`s are destroyed after a `cudaStreamSynchronize` of the pass stream
(`mtp_pass.cpp:309-315` — an evicted graph may be in flight; the verifier's `evict_batch_graph` shape, #997), and
its graphs re-capture on its next round. Verified safe on the points that matter: the eviction runs only on a
cache miss, so the current round's entry (just stamped MRU) is never the victim; the sync is gate-free
(`graph_for` runs before `host_gated_launch` and inside its recapture, which `host_gate.hpp:252-264` runs outside
the gates); the `exec` reference `launch_pass_at` holds across its recapture
(`mtp_pass.cpp:251`, `266-270`) stays valid because the recapture's `graph_for` finds the same entry (hit path —
no erase, no push_back, no reallocation). The declined alternative (evict-on-OOM) is reasonable: `capture_pass`'s
bool/err interface cannot diagnose an instantiate OOM without string-matching, and the bound removes the growth
failure mode outright; the residual "capture fails under pressure exhausted by other allocations" is the
engine-level `vram_relief` condition, and the FIX-REPORT leaves it as manager watch item 7.

### LOW-4 — the runner's own `window_`/`cap_` are checked (`83746a2e40`) — FIXED

`round_drafts` (`mtp_pass.cpp:96-105`) now compares the pass drafter's `attention_window()`/`attention_cap()`
(`mtp.hpp:274-275`, the `window_`/`cap_` pair) against every participant's, mismatch → slot by slot with `why`
naming it. This closes the gap the REPORT §5.2 claim left open: `record_pass_rest` runs `window_ids` and
`qsa_decode_attn_batch_rows` with the runner drafter's `window_`/`cap_` and its `cap_`-sized scratch
(`pass_setup`, `mtp.cpp:1717-1727` area; the cap feeds the grid size and the page-table indexing), so a setup
session whose window argument or `max_cells` differed would have computed attention over the wrong cell range.
The claim "round_drafts refuses any mismatch anyway" now holds for the runner's own drafter too.

### LOW-5 — a refused launch degrades gracefully (`930e059fad`) — FIXED

`launch_pass_at`'s `kRefused` sets `refused_` instead of writing an error (`mtp_pass.cpp:279-284`); at the first
pass `round_begin` returns **true** with the round ended, `sure_` 0 for every participant and `drafts_n()` 0
(`mtp_pass.cpp:165-170`) — the shape `draft_launch`'s own `kRefused` has (`mtp.cpp:2528`: `live_ended_ = true;
return true`, no drafts); mid-round `round_poll` returns **1** with the passes landed so far, `sure_` = the landed
count and `drafts_n()` = `landed_n_` the copy length (`mtp_pass.cpp:197`, `209-214`, `mtp.hpp:567`) — as a
host-copy bump ends the per-slot chain early with its landed drafts (`mtp.cpp:2548`, `sure_ = live_n_` at
`2568`). The new `refused()` accessor (`mtp.hpp:575`) lets the caller log it once; the `-1` engine-end stays for
real failures only (`kFailed`, event/staging errors). Verified the state machine around it: `refused_`/`landed_n_`
reset per round (`mtp_pass.cpp:124-125`); a first-pass refusal leaves `pass_ev_` unrecorded this round and
`round_poll` short-circuits on `!live_` (`mtp_pass.cpp:178`), so no stale event is queried; the landed columns
`landed_[z][0..landed_n_-1]` are exactly the ones written (`mtp_pass.cpp:192-197`); the next round re-records
`pass_ev_` normally. The wiring spec's copy length (`drafts_n()`, REPORT §5.4) matches.

### NIT-6 — the dead public API is gone; the tested rule is the runner's (`d0709ebcd0`) — FIXED

`MtpDrafter::launch_pass` (decl + def), `pass_backed`, `route_resident_set()` and `forcing()` are removed —
repo-wide grep finds zero references left (the runner launches via `cudaGraphLaunch` directly, reads the mode
refusals through `pass_compatible_with`, and `host_graphs_current` stays for `stage_round`/`host_launch`).
`round_drafts` (`mtp_pass.cpp:88`) and `round_begin` (`mtp_pass.cpp:120`) now gate the counts through
`mtp_pass_no` (`mtp_pass.hpp:75-80`) — the one the unit test pins — instead of inlined copies, so the tested rule
and the runner cannot drift (`round_drafts` passes a nominal drafts count; its real drafts check rides in
`mtp_pass_drafts`, commented at the call).

### NIT-7 — the seed copies no dead workspace; no shared dummy (`e0cf21cd45`) — FIXED

`pass_seed` (`mtp.cpp:1753-1763`) copies the three live buffers only (`R_`, `xq_`, `inj_`). Verified the claim
behind dropping `lo_`/`rs_`: `fused_gr.hpp:11-14` documents them as the read's workspace (`lo[k] = silu(...)`,
`rs[c] = rsqrt(...)` — written by `fused_gr_down` before the up kernel reads them), the per-slot path seeds
neither (`copy_row_to_first` takes `R_`/`inj_`/`mixed_` and re-quantizes, `mtp.cpp:1646-1647`), and the rest's
first gr read (`mtp.cpp:2040-2054` area) writes both before anything reads them. The `xq_` copy equals the
per-slot re-quantize (the participant's `xq_` row `a` IS `quantize(mixed_ row a)` — deterministic, and intact at
seed time: the participant's chain never runs). `record_pass_rest`'s `fuse_head_gr` branch now points
`inject_out` at null (`mtp.cpp:2089`): verified in `fused_gr.hpp:14` ("`inject[c] = w_inject[c] . xn` when
`w_inject` is given", and the struct's "hc floats (when w_inject)") that the gr read writes `inject_out` only
when `w_inject` is set — the branch sets `w_inject = nullptr`, so the S rows share no HC-float buffer. The
comments (mtp.hpp, mtp.cpp, REPORT §2's seed bullet) now say three buffers.

### NIT-8 — the REPORT citation drift (`bce7804ab0`) — FIXED

REPORT §1 now cites `set_rope_slot(b)` and the bind at `generate.cpp:12281-12288` and `prepare_rounds` at
`generate.cpp:12308-12313` — both verified against the file (the bind loop opens at 12281 with
`bind(last_st->wt, …, &mtp)` at 12282-12283; the `prepare_rounds` loop at 12308-12313). The two declined notes
are reasonable as framed: §4's "built and committed" is true now that the bind fix landed, and the missing
trailing newlines match the existing `mtp_reserve_test.cpp` under the repo's mixed convention (verified: the
three new files end without a newline, `mtp_reserve_test.cpp` too, `mtp.cpp` has one).

## 2. The brief's checklist — re-verified after the fixes

- **Feature OFF unchanged (byte-identical paths).** No `getenv("SAGUARO_MTP_DRAFT_PASSES")` anywhere in the
  tree (repo-wide grep; the name appears only in comments) — the switch is not read yet, so nothing can take the
  pass path. `set_no_kv`'s only caller is the runner's `setup` (`mtp_pass.cpp:53`), so `no_kv_` is false for
  every existing drafter and `load`'s K/V carve (`mtp.cpp:522-566`) runs exactly as before. `record_front`'s new
  `append` parameter defaults `true` — the existing call sites (`mtp.cpp:1186` via `record_forward`, `1643` via
  `capture_round`) are unchanged and the `if (!append)` early return (`mtp.cpp:1280-1283`) is unreachable for
  them; the only `false` caller is `capture_pass` (`mtp.cpp:1899`). The destructor/`drop_host_graphs` additions
  (`mtp.cpp:185-187`, `2390-2397`) are no-ops on null (the new members default-null). Nothing constructs an
  `MtpPassRunner` (no reference outside `mtp.hpp`/`mtp_pass.cpp`; the linked `saguaro-qfn` — 111,433,376 bytes,
  rebuilt 02:57 after the fixes — carries zero `MtpPassRunner` symbols, while `mtp_pass.cpp.o` carries 21: the
  dead static-library object the build compiles but never links). The fixes touch only the pass methods, the
  runner and the REPORT — none reaches the per-slot path (`record_rest`, `capture_round`, `capture_step`,
  `draft_launch`, `draft_poll` all untouched; the cumulative diff's only edit to shared code is the defaulted
  `append` parameter and the `!no_kv_` wrap).
- **Locks, threads, stdout.** The host gate is re-entrant per thread on the reader side
  (`host_gate.hpp:153-186`, `detail::ReaderHolds`), so `launch_pass_at`'s S participant guards
  (`mtp_pass.cpp:256-260`) nest safely even if two participants shared a gate; the guards are taken in one
  ascending-z order by the single pump thread, and the give sites take `g_host_mu` BEFORE any pool gate
  (`layer.cpp:1197`, `1223`) while the pump never takes `g_host_mu` — no lock-order inversion between the
  multi-gate hold and the exclusive side. Recapture runs OUTSIDE the gates (`host_gated_launch`,
  `host_gate.hpp:252-264`), and the eviction's `cudaStreamSynchronize` (`mtp_pass.cpp:309`) is gate-free (it runs
  before the gated launch and inside the recapture). No `g_host_mu`-taking call sits inside a guard:
  `stage_records`/`prefetch_ple` are host-only, and `graph_epoch()` is a pure atomic load
  (`qsa_host_epoch_fold_step`, `layer.hpp:524-527` — `host_gate->epoch.load(acquire)`), safe under the gates.
  The staleness fold is never the `kHostEpochNone` sentinel (seed 1, `host_gate.hpp:290`), so
  `host_graph_stale(e->epochs[z], parts[z]->graph_epoch())` (`mtp_pass.cpp:261-264`) cannot false-negative; the
  epochs are stamped BEFORE `capture_pass` bakes the participants' host bases (`mtp_pass.cpp:326-329`), so a bump
  in the gap reads stale and re-captures. The runner is single-threaded (the pump) per the wiring spec; the pass
  stream is ordered behind the fronts via events (`mtp_pass.cpp:152-158`); the per-pass staging is written only
  after the previous pass's event landed (`mtp_pass.cpp:181-208`), so no host write races a graph's mapped read.
  No new stdout on any runtime path (the new `mtp.cpp` block has no printf; the only output near the feature is
  the pre-existing once-at-setup stderr line "shared draft weights", `mtp.cpp:698`) — no line-interleaving risk.
- **Generated files.** `serve/qfn_engine.py`, `serve/server.py`, `generate.cpp` and `serve/env_switches.py` are
  untouched by the diff (`git diff --name-only … -- serve/ tools/` is empty) — and nothing needs regenerating
  yet: the engine reads no new switch, so the generated table is correct as-is until the wiring adds the read
  (REPORT §5.1 defers it, correctly).
- **Tests exercise the change.** `mtp_pass_rows_test` (the plan's named test) pins the host rules against the
  formulas they mirror: `mtp_pass_cell == coupled_draft_cell` (`coupled_draft.hpp:86`, swept over p/a/j), the
  step record == `stage_round`'s `put()` (`mtp.cpp:2466-2474`), the pos row == `put()`'s
  `c[0] + rope_off()` (`mtp.cpp:2471-2473`), the chain bound == `stage_round`'s `max_steps`
  (`mtp.cpp:2460`, including the never-negative clamp), the round gates (`mtp_pass_no`), and the cap-levels-
  differing-bounds case. `round_drafts`/`round_begin` now gate through the same `mtp_pass_no` the test pins
  (NIT-6 fix), so the tested rule and the runner cannot drift. Run here, green (below). The GPU half is
  untestable off-card (the plan's scope); the manager's card A/B is the real exactness gate (listed below).
- **Build.** `scratch/build-t4` up-to-date and green: `ninja -n strata`/`ninja -n saguaro-qfn` say "no work to
  do"; `mtp.cpp.o` (02:54:01) and `mtp_pass.cpp.o` (02:54:41) postdate the last source edits (02:53:31 /
  02:51:46 / mtp.hpp 02:53:13); `generate.cpp.o` (02:57:28) was rebuilt against the changed `mtp.hpp`; the
  binary (02:57:29) postdates all — the FIX-REPORT's "rebuilt green, no warnings" state is what the tree holds.
- **No paths outside the repo, no secrets.** The diff's added lines are grep-clean for `/data/`, `/tmp/`, `/opt/`,
  `/home/`, keys and secrets (the only hit is the prior review's own disclosure sentence); the REPORT references
  in-repo git refs only; the PLAN stays uncommitted as the plan asked; the source report copy sits in `scratch/`,
  uncommitted. No attribution lines in any of the 14 commit messages (`git log --format=%B` grep: 0). The
  REPORT's commit against the plan's "REPORT uncommitted" line is disclosed in REPORT §8 and follows the house
  precedent (verified: `30806b1512`, `ea6b12fe39`, `e59b83cac8` all committed their REPORTs past the shared
  `info/exclude` for the same reason).
- **The audit and the arithmetic (re-checked).** The REPORT §1 citations all verify: `generate.cpp:18536-18570`
  (the draft loop), `18561` (the per-slot `draft_launch`, with `min_p = 0.0f` at `live > 1` — `18562-18563`),
  `18547` (the residual-rows copy), `18574-18594` (`pm_collect`), `12281-12288`/`12308-12313` (the bind /
  `prepare_rounds` loops), the six idle sites (`17913`, `17963`, `18011`, `19094`, `19149`, `21502` — all check
  the slot drafters' `idle`); `mtp.cpp:1185` (the one-row guard), `1321` (`T = 1`), `1610-1659` (`capture_round`),
  `1663-1692` (`capture_step`). The answer (yes — the batch MTP drafts one slot at a time, the draft layer's
  weights re-read per slot per draft) is correct on the cited code. §3's formula and all three table rows check
  ((S-1)·D·164.94 + (S-1)·(D-1)·20.3 → 1050.5 / 2451.3 / 5044.6; the component sums are self-consistent against
  the stated geometry: q_proj 2048×8192×1.125 B ≈ 18.87 MB, o_proj ≈ 9.44, head 65536×2048×0.8203 B ≈ 110.2,
  router 2048×256×2 B ≈ 1.05, fc_embedding/fc_hidden 2048×2048×1.125 ≈ 4.72 each, k+v_proj ≈ 2.36, per-row
  experts 8×884,736 ≈ 7.08 MB). "S ≤ 8 per pass, 16 slots = two groups of eight" holds: `kAttnRowsMax = 8`
  (`qsa_decode_attn.hpp:36`), `kVerifyMaxT = 8` (`verify_kernels.hpp:22`, the MTP window's hard cap — the wide
  64-row form is verify-only and `mtp.load refuses more`, `generate.cpp:3186`), and the draft loop runs
  `t < kVerifyMaxT`. The exactness arithmetic re-checks: the pass's staged records/cells/positions equal
  `stage_round`'s `put()` per participant (`mtp_pass_cell = p+a+j = coupled_draft_cell`; the step record and the
  slot-rope-resolved pos identical — `stage_records` uses the participant's own `pass_resolve`/`graph_rope_off`,
  `mtp_pass.cpp:236-242`); the seed's live buffers (R_, xq_, inj_) cover the per-slot `copy_row_to_first` set
  plus the deterministic re-quantize; the chain appends land at the per-slot steps' cells (`pass_append` at the
  participant's ring with the participant's own format, `mtp.cpp:1766-1782`, the rotation on the first
  participant's format at `1899-1904` — uniform formats guaranteed by `pass_compatible_with`); `sure_ = D` matches
  the per-slot path because the batch path passes `min_p = 0.0f` at `live > 1` and the passes refuse a chain rule
  and coupled sampling; the multi-row kernels carry their per-row-bitwise contracts
  (`qsa_decode_attn.hpp:78-81` "the same per-query arithmetic (bit-identical outputs)", with the per-row fallback
  at `qsa_decode_attn.cu:1236-1242` using the same per-row scratch stride `scratch + r*stride`;
  `fused_gr.hpp:66-67` "every token's outputs are bitwise fused_gr_read(a[t])"); every arena buffer
  `record_pass_rest`/`capture_pass` indexes is sized for S rows (`xq_` = 8 rows of NH·HD ≥ S rows of max(N,
  NH·HD); `head_logits_` = max_t_·n_vocab_; `pass_attn_scratch_` = max_t_·`qsa_decode_attn_scratch_floats(cap_,
  s)` matching `batch_rows`' per-row stride; `ident_` = max_t·cap_; the mapped step/pos/out/prob words sized for
  max_t rows), and `row_[0] == 0` is guaranteed (the arena memset, `mtp.cpp:622`; the pass drafter never stages
  `m_row_`), so `capture_pass`'s `mtp_select(…, row_, …)` reads row 0 and lands `m_out_[z]`/`m_prob_[z]` where
  `round_poll` reads them; `FusedGrArgs`' fields all have default member initializers (`fused_gr.hpp:24-51`), so
  the branches that leave `w_inject`/`inject_out`/`bo_prev`/`inj_prev` unset are well-defined (as in
  `record_rest`); the PLE read-ahead mirrors `draft_launch`'s (`mtp_pass.cpp:344-353` vs `mtp.cpp:2575-2582` —
  same `ngram_rows`/`prefetch_rows` shape, same prev-pair update; `ple_session()` is never null after `load`,
  `mtp.cpp:361`, so it equals the per-slot `ple_ss_ ?: ss_`); the refusal shapes match `draft_launch`/`draft_poll`
  (LOW-5 above). The FIX-REPORT's own claims verify: the binary size (111,433,376), zero `MtpPassRunner` symbols,
  the test green via CMake and direct `g++` (reproduced here).

## 3. Findings by severity (all NIT — none blocks)

### NIT-1 — stale header comment: `mtp_pass_runner.hpp` does not exist

`mtp_pass.hpp:3` says "The runner itself (mtp_pass_runner.hpp / src/core/mtp_pass.cpp) is the GPU half", but no
`mtp_pass_runner.hpp` exists — the runner is declared in `mtp.hpp:484-616`. One-word comment fix; fold into the
wiring step.

### NIT-2 — `round_drafts`' bounds array assumes `max_rows_ <= kAttnRowsMax` (latent)

`mtp_pass.cpp:108` declares `int bounds[strata::kernels::kAttnRowsMax]` (8) and fills `bounds[z]` for every
participant up to `max_rows_`, which the count gate (`mtp_pass.cpp:88`, via `mtp_pass_no`) only bounds by
`max_rows_`. The documented setup contract ("at most kVerifyMaxT", `mtp.hpp:529-530`; kVerifyMaxT = 8) and the
planned wiring (`setup(…, kVerifyMaxT, …)`) keep it safe, and `capture_pass` independently rejects
`S > kAttnRowsMax` (`mtp.cpp:1874`) — but a future caller passing `max_rows > 8` would overflow the stack array
in `round_drafts` before that check ever runs. A one-line `setup` refusal (`max_rows > kAttnRowsMax`) or a clamp
closes it; worth taking with the wiring, since the wiring is where a wrong `max_rows` would first appear.

### NIT-3 — pass graphs are not profiled (`capture_pass` never sets `g_mp.base`)

`capture_round` (`mtp.cpp:1620`), `capture_step` (`1684`) and `capture_round_front` (`1799`) set `g_mp.base`
before capturing, but `capture_pass` (`mtp.cpp:1872-1913`) does not, so `record_pass_rest`'s `g_mp.stamp(...)`
calls are no-ops (`MtpProf::stamp` requires `base >= 0`, `mtp.cpp:1090-1092`) — a `SAGUARO_MTP_PROFILE=1` run
shows nothing for the pass graphs. Debug-only, no correctness effect; a follow-up if the passes are ever profiled.
(Side note in the same vein: `capture_round_front` and `capture_round` share profile slot 0 — harmless, the two
never capture in the same round.)

### NIT-4 — the three new files lack a trailing newline (informational, left as framed)

`mtp_pass.hpp`, `mtp_pass.cpp`, `mtp_pass_rows_test.cpp` end without a newline — consistent with the existing
`mtp_reserve_test.cpp` under the repo's mixed convention (the prior review's informational note; the FIX-REPORT
left it as the review framed it). No action owed.

### NIT-5 — the wiring spec should carry the refusal shape explicitly

REPORT §5.4's copy length (`drafts_n()`) matches the LOW-5 fix, and §5.3's `round_begin` usage behaves correctly
under a refusal (it returns true, not false — an engine-end-on-false wiring still serves the round short), but
neither section names `refused()`/the logged degradation. The contract is documented on the API
(`mtp.hpp:557-560`, `570-575`) and the FIX-REPORT's manager list item 3 covers it; the wiring step should log
`refused()` once, as §5.3 logs `why` for `round_drafts`' -1.

## 4. Run here (CPU-only — the plan's named test and the build state)

- `mtp_pass_rows_test`: green — via the CMake target (`scratch/build-t4/qfn`: "no work to do", `ok`, rc 0) and
  via direct `g++ -Wall -Wextra` under C++17 and C++20 (fresh binaries under `scratch/`, no warnings, `ok`, rc 0
  each), run alone as the brief requires.
- Build state verified, not rebuilt: `ninja -n` says "no work to do" for `strata` and `saguaro-qfn`; the objects
  and the binary postdate every source edit (timestamps in §2); the binary carries zero `MtpPassRunner` symbols.
- `tools/check_hip_compat.py`: NOT re-run (not a plan-named test module; the REPORT ran it green, and the fixes
  add no kernel or API surface — the eviction reuses `cudaStreamSynchronize`/`cudaGraphExecDestroy` already in
  `mtp_pass.cpp`, and the `inject_out` null is a host-side argument the kernel validation reads on every
  platform). Listed for the manager below.
- No GPU, no engine run, no `nvidia-smi`; nothing outside the worktree read, listed or written; relative paths
  only; no `cd`, no `git stash`, no `pkill -f`/`pgrep -f`; no sub-agents.

## 5. Left to the manager (GPU — none run here)

1. **The §6 A/B parity gate** (after the REPORT §5 wiring — the runner is dead code until it lands): decode
   2/4/8 chats, `--batch-mtp` greedy, `SAGUARO_MTP_DRAFT_PASSES=0` vs `=1` — accepted tokens identical arm for
   arm. Any divergence is a pass bug, not a tuning difference.
2. **Draft/probability parity**: the per-slot drafts+probs vs the runner's `drafts(z)`/`probs(z)` — bit-identical,
   not merely equal-after-greedy.
3. **The fallback**: differing chain bounds / coupled / chain-rule / forcing / route-resident slots →
   `round_drafts` -1 → slot by slot, identical decode with the switch on; plus the LOW-5 refusal shapes —
   a first-pass refusal (round_begin true, `refused()` true, zero drafts, `sure_` 0) and a mid-round refusal
   (round_poll 1 with the landed passes, `drafts_n()` the copy length).
4. **Throughput**: draft-phase time and aggregate tok/s at 2/4/8 slots, off vs on (the §3 saving; Basalt #2022's
   +1.32/+3.23/+6.66 % neighbourhood).
5. **The switch-combination arms** (MEDIUM-2 fixed): `SAGUARO_NO_MULTI_GR=1` + `--native` + passes on (the
   combine order — now expected identical, not wrong), `SAGUARO_FUSE_HEAD_GR=1` (the `inject_out` null change),
   `SAGUARO_QSA_SPLIT_ATTN=1` (the disclosed non-reproduction, REPORT §7), `SAGUARO_MTP_HEAD2=1` (the head2
   branch, REPORT §7), `SAGUARO_ATTN_LANECELL=1` and the pre-75/gfx906 per-row attention fallbacks
   (`qsa_decode_attn.cu:1228-1235`).
6. **HIP**: `tools/check_hip_compat.py` + the AMD-box card A/B (the multi-row forms keep their HIP opt-in shapes
   in `record_pass_rest`; `branch_on`/`head_mix_multi_on` keep their HIP opt-in shapes).
7. **VRAM under dynamic membership** (MEDIUM-3 fixed — now a watch item): a long run with conversations
   arriving/ending and regrouping — the drafter card's VRAM should stay flat at the cache bound (8 compositions);
   watch the eviction's re-capture cost and sync stall under heavy churn, and any capture that still fails under
   pressure exhausted by other allocations.

## 6. Disclosures

- Read-only review otherwise: the only file written is this one (`REVIEW-RESULT.md`, superseding the prior
  review's, committed past the shared `info/exclude` that names it — the house way per `ea27639586` and the
  REPORT/FIX-REPORT commits); the scratch test binaries (`scratch/review2_mtp_pass_rows_c17`,
  `scratch/review2_mtp_pass_rows_c20`) are untracked temp artifacts under `scratch/`, per the brief.
- The plan's "REPORT uncommitted" line was already yielded to by the coder (REPORT §8, house precedent verified
  in §2 above); the PLAN stays uncommitted. No code was edited, no GPU touched, no engine run.
- This review re-ran the prior review's gates independently (the named CPU test under both standards, the build
  state, the symbol check, the citation and arithmetic checks) rather than trusting the FIX-REPORT's claims;
  every FIX-REPORT claim reproduced.