# REVIEW-RESULT - batch-mtp-wiring (1.3.8, the MTP draft passes' wiring)

**Verdict: FIX-FIRST.**

Scope: `git diff cde67168cba1de508992100b75664a22f5af2f84..HEAD` (base = q1-rel-137 / 1.3.7-rc7) against
PLAN-batch-mtp-wiring.md and REPORT-batch-mtp-wiring.md. The range is the merge of the reviewed branch
(`eac051467f`, branch tip `e428f00756`, itself MERGE-WITH-NITS), the two merge-1 nits (`d39b56e465`), the wiring
(`595db062fe`), the switch table + classification (`f9ac07ac63`) and the two REPORT commits. The branch machinery
(mtp_pass.hpp/mtp_pass.cpp, the MtpDrafter pass half) was reviewed separately to MERGE-WITH-NITS and is taken as
reviewed here except for the merge's fidelity (verified, section 4). This review covers the wiring - the new code -
and the brief's checklist. One HIGH finding: the wiring marks the group's pending drafts at the wrong index, which
deadlocks the group (and in an edge case writes out of bounds) whenever the switch is ON - the feature's own path.
The switch-OFF path is unchanged (verified, section 3), so 1.3.7's baseline is safe; the fix is small and should
land before the manager's card A/B.

## 1. HIGH-1 - `G.dpend` is marked at the member's ROW COUNT, not its window position (generate.cpp:18718, 18737)

`PGroup::dpend` is indexed by the window position `t` (0..kVerifyMaxT-1) everywhere else: the per-slot path sets
`G.dpend[t] = true` at generate.cpp:18700, and `pm_collect` reads `G.dpend[t]` at 18763/18777 (the declaration is
generate.cpp:18395, `bool dpend[kVerifyMaxT]`). But the wiring's two new branches index it by `pround.t[z]`:

- the pass branch (`D >= 1`), generate.cpp:18718: `G.dpend[pround.t[(size_t) z]] = true;`
- the per-slot fallback (`-1`), generate.cpp:18737: `G.dpend[pround.t[(size_t) z]] = true;`

and `pround.t[z]` is the member's row count, not its window position: the gather pushes
`pround.t.push_back(L.n[t])` at generate.cpp:18690, `Plan::n[t]` is "... and its rows"
(window_plan.hpp:88), and `Round::t` is documented as "each front's rows (the window's kept count)"
(mtp.hpp:529) - the runner itself uses it correctly as the row count (`draft_front(r.t[z], ...)`,
mtp_pass.cpp:146; the fallback's `draft_launch(pround.t[z], ...)` at generate.cpp:18729 is likewise correct).
The window position `t` is simply not carried in `Round`, so both branches mark the wrong entry.

Consequences, all with `SAGUARO_MTP_DRAFT_PASSES=1`:

- **Group deadlock (the common case).** Two or more members with equal row counts - e.g. all `L.n == 1`, the
  steady-state window - all write the same `dpend[1]`. `G.drafting` is incremented per member (generate.cpp:18719)
  but `pm_collect` decrements once per true `dpend` entry (18763-18772), so `G.drafting` never reaches 0: the
  group's next window waits forever (`drafting == 0` gate) and the conversation hangs, with one member's drafts
  copied into another member's `BSlot` (`G.slot[t]` at the row-count index) and `draft_ready` set on the wrong
  slot. A 2-chat `--batch-mtp` run - the card A/B's first parity arm - hangs on its first drafting window.
- **Wrong-slot drafts / cross-group state (mixed row counts).** `L.n = [1, 2]` in a 2-member group marks
  `dpend[1]` and `dpend[2]`; position 2 is not a member of the group, and `G.slot[]` is zero-initialized
  (generate.cpp:18390), so `bs[G.slot[2]]` is slot 0's BSlot - possibly another group's slot - receives the
  round's drafts with `draft_ready = true`. The real members never get their `dpend` cleared, their drafts are
  lost, and the next window plans them without drafts. (Verification is exact, so output stays correct, but the
  drafts are garbage-consumed and the state is corrupt.)
- **Out-of-bounds write (edge, reachable).** A lone drafting member whose window holds all `kMaxRows = 8` rows
  (one token row + 7 draft rows: `plan()` gives `n[t] = 1 + give[t]`, `give <= kMaxRows - 1`, window_plan.hpp:99
  and the budget loop) makes `mtp_pass_drafts` return -1 (`kMtpPassTooFew`) -> the fallback branch ->
  `G.dpend[8] = true` - one past the array, onto the adjacent `PGroup::dpass` byte (generate.cpp:18396). The
  group's per-slot round then runs with `dpass` spuriously true: `pm_collect` takes the runner branch, polls a
  runner that may be idle (`round_poll` returns 1 when `!live_`, mtp_pass.cpp:184) or carrying another group's
  round, and copies `drafts(z)` - `landed_[z].data()` on a possibly-empty `landed_` (mtp.hpp:567) - which is
  undefined behaviour; meanwhile the member's own `dpend[0]` was never set, so its launched per-slot drafts are
  never polled and its next `draft_launch` hits a busy drafter.

The report's claim that the `-1` fallback is "the per-slot path exactly" (REPORT section 2, the `pm_verdict`
bullet) does not hold because of 18737 - the fallback launches the same drafts with the same cap and `min_p`
(verified: 18729-18733 matches the original call at 18694-18697) but marks `dpend` at the wrong index.

**Fix sketch (small, wiring-only).** Carry the window position alongside the round - e.g. a parallel
`std::vector<int> pt` in `pm_verdict` pushed with `t` at each gather (18684-18691) - and set
`G.dpend[pt[z]]` in both branches (18718, 18737). `Round`/the runner need no change (`Round::t` stays the row
count). With `dpend` at the gathered members' positions, the `pm_collect` copy aligns: the gather and the collect
loop both walk `t` ascending and the runner's `drafts(z)` are in gather (row) order, so the z-th `dpend`-true
position is the z-th runner row. The rest of the pass path checked out around this bug (section 3).

Note on coverage: the plan's named CPU test (`mtp_pass_rows_test`) pins the host rules of mtp_pass.hpp only - it
cannot see this - and the wiring is otherwise exercised only on-card. The card A/B would have caught HIGH-1 (the
2-chat parity arm hangs), but it is a wiring-level defect cheap to fix before the manager spends a card run.

## 2. Findings below the line (none blocking on their own)

- **INFO-1 - the plan's "Exact" line no longer holds after the wiring, as the report discloses.** The plan's
  Exact criterion says "the feature-off binary carries zero of the runner's symbols"; that was true of the merged
  branch (nothing constructed `MtpPassRunner`) but not of the wiring: `strata::core::MtpPassRunner
  mtp_pass_runner;` is constructed unconditionally in `main` (generate.cpp:7187), so the off binary carries the
  runner's symbols. REPORT section 6 states this plainly ("the binary carries the runner's symbols even with the
  switch off (the runner object is constructed in main); the off behaviour is unchanged"). Behaviour with the
  switch off is unchanged (section 3), so this is a wording deviation, disclosed - a `unique_ptr` behind the
  switch would have kept the plan's literal criterion. Not a defect; noted so the 1.3.8 Exact record is honest.
- **INFO-2 - the `--repeatable` classification is true for decode behaviour, not literally for stderr.**
  `tools/test_repeatable_switches.py:72-73` classifies `SAGUARO_MTP_DRAFT_PASSES` inert because `--repeatable`
  pins batch to 1 and one participant never forms a pass round (`kMtpPassTooFew`). Correct for the drafts - but
  with the switch ON under the mode, two stderr lines still appear that a `=0` run does not: the setup-success
  line at start (generate.cpp:12422-12424; setup runs, `batch_mtp` stays on) and the one-shot why line on the
  first drafting window (18722-18726, "fewer than two participants"). The classification tool is static (5 OK
  here), so nothing fails; flagged for the manager's harness if it ever diffs stderr across switch values under
  `--repeatable`.
- **INFO-3 - the takeover_save runner-idle check is conservative.** generate.cpp:19375 adds `mtp_pass_idle(e2)`
  before saving the SOLO drafter's KV (`mtp.kv_state()`, 19376-19378). The runner's stream writes only the
  participants' (slot drafters') pools - the pass drafter is `set_no_kv` (mtp_pass.cpp:59) and the solo drafter
  is only `rope_from` - so nothing on the runner's stream touches that KV. Harmless (the check short-circuits to
  true when the runner is idle or unset); the report counts it among the seven sites (REPORT section 2). The
  restore site's check (19402) is the load-bearing one of the pair, as the report argues.

## 3. The brief's checklist, verified

- **Feature OFF unchanged (byte-identical paths): yes.** With `mtp_passes_on == false`: the setup block is
  skipped (12405 `if (batch_mtp && mtp_passes_on)`); the gather branch is skipped (18681) and `pround` stays
  empty, so the round block (18702) never runs; `G.dpass` stays false, so `pm_collect` takes the else branch
  (18774-18784) - the original per-slot loop verbatim; every `mtp_pass_idle` call short-circuits on
  `!mtp_passes_on` (7193-7195) without touching the runner. The one textual move - `G.round_kept = keep[b]`
  now set before the (skipped) gather check instead of after `draft_launch` (18680 vs the old position) - is
  observable only on the `draft_launch`-failure path, which returns false and ends the run either way. The
  runner's default construction is inert (`cs_ = nullptr`, mtp.hpp:414). The 18126-18128 rewrap is cosmetic
  (same arguments). The switch read is `getenv` + `atoi`, once, `static const` (7183-7186) - the same shape as
  `SAGUARO_KV_VERIFY`/`SAGUARO_PCIE_AUTO_SPLIT`, default off.
- **Locks: no nested acquire of a non-reentrant lock, and the wiring adds none.** The runner is launched from
  the serve thread only (`pm_verdict`/`pm_collect` run in `pump`); the idle sites that run on the worker thread
  (takeover, 19360-19380's "worker thread's body") call only `idle()`, which reads the immutable-after-setup
  `drafter_.stream()` and does a `cudaStreamSynchronize` (mtp_pass.cpp:228-234) - thread-safe, no runner state
  touched. The report's INFO-1 re-verification matches the code: the participant reader gates are taken one per
  participant in ascending row order under one hold (mtp_pass.cpp:263-265), the hold body blocks on nothing
  (atomic epoch fold, async `cudaGraphLaunch`), the eviction sync runs before the gated launch and inside the
  recapture, both outside the gates (mtp_pass.cpp:312-317 - the report cites 312-314, one line off, the sync is
  at 315), and no `g_host_mu` is taken inside a guard. `refused_` is reset per round (mtp_pass.cpp:131), so the
  log-once flag cannot misfire on a later good round.
- **Threads / stdout interleaving: consistent with the tree.** New informational lines all go to stderr, each
  logged once (setup 12422, why 18722-18726, refused 18755-18760); the two `ERR batch MTP passes` printfs
  (18712, 18751) are stdout in the existing ERR style (unflushed, like the per-slot ERR at 18697-18698). No
  new interleaving surface beyond the tree's existing pattern.
- **Generated file: correct.** `serve/qfn_engine.py` and `serve/server.py` are untouched by the range (and in
  this tree `qfn_engine.py` is the source - "This file is the source: edit it directly" - so the extract
  generator does not apply; the new switch is an engine-side read with no serve-side counterpart needed). The
  one generated file touched, `serve/env_switches.py`, carries exactly the one new name and
  `tools/gen_env_switch_table.py --check` is rc 0 here - the table is what the scan gives (1880 switches,
  counted).
- **Tests that exercise the change: partly, by nature.** `mtp_pass_rows_test` (the plan's named test) pins the
  host rules of mtp_pass.hpp - green here (section 5) - but cannot see the wiring; the classification test
  covers the switch table. The wiring's gather/dpass/dpend logic has no CPU coverage (see HIGH-1's note) and is
  exercised only by the manager's card A/B, which the report specifies (section 6 of the REPORT; re-listed in
  section 6 below, now gated on the HIGH-1 fix).
- **No paths outside the repo, no secrets.** The code diff carries no absolute paths and no credentials; the
  only outside path in the range is the venv python the report names for the serve suite - the brief's stated
  exception. The merge commit's tree is byte-identical to int-138a's merge 1 (`git diff eac051467f 258c57a88e`
  empty - the report's claim verified), the machinery files differ from the branch tip `e428f00756` by exactly
  the two nits (`d39b56e465`: the header comment, NIT-1, and the `setup` bounds refusal, NIT-2 - both present at
  mtp_pass.cpp:50-55), and the NIT-3 decision comment is at mtp.cpp:1882-1887 as cited. No attribution trailers
  on any commit in the range (checked). Commits are named-path, never `-A`; `PLAN-batch-mtp-wiring.md` and
  `REVIEW-BRIEF.md` stay uncommitted per the shared `info/exclude`.
- **The pass path around HIGH-1 checked out:** the round's row order (gather ascending `t`, `pm_collect`
  ascending `t`, `drafts(z)` in gather order) aligns once `dpend` is right; the `sure_` plumbing is consistent
  (the runner sets each participant's `sure_` via `set_sure`, mtp_pass.cpp:203/219/225; the window plan reads
  `slot_mtp[b]->sure_drafts()`, generate.cpp:16508); the refused shapes end the round with the landed passes and
  the engine goes on (round_begin's first-pass refusal returns true with `sure_` 0, mtp_pass.cpp:170-174;
  round_poll's mid-round refusal returns 1, 222-226); the cross-group arbitration holds (`live()` is constant
  within one `pm_verdict` pass - `round_begin` runs after the gather loop - so a window gathers all-or-none, and
  a busy runner sends the next group slot by slot); `idle()` on a never-set-up runner is safe (`stream()` null,
  mtp_pass.cpp:229) for the switch-ON-without-`--batch-mtp` cases (persist_slot, 19318); the copy length
  `drafts_n() <= cap` matches the per-slot path's bound on `sl.draft`.

## 4. The merge's fidelity

`eac051467f`'s tree == `258c57a88e`'s (int-138a's merge 1): `git diff` empty. The 98-file delta between the
branch tip and the merge is the 1.3.6->1.3.7 base change (the branch was written against 1.3.6 - the plan's
"the branch's wiring spec was written against 1.3.6"), not resolution drift; the machinery files themselves
carry only the two nits on top of the reviewed branch tip (verified above). The CMake side of the merge adds the
`mtp_pass_rows_test` target and `src/core/mtp_pass.cpp` to `strata_engine` under the CUDA-or-HIP gate
(engines/qfn/CMakeLists.txt:584-588, 892) - both arms get the file. The report's account of the merge (section
1) matches.

## 5. Tests run in this review (CPU only, one at a time, off-card)

- `mtp_pass_rows_test` - direct `g++ -Wall -Wextra` under C++17 and C++20, fresh binaries under `scratch/bin`:
  both build with zero warnings and print "mtp_pass_rows_test: ok" (rc 0). The CMake-target form was not run -
  `third_party/llama.cpp` is absent on this host, as the report says (verified).
- `tools.test_repeatable_switches`: 5 OK (the new read classified, no overlap, nothing stale).
- `serve.test_legacy_env_warn`: 13 OK - includes the table-is-what-the-scan-gives check, on
  `/opt/llm/saguaro/.venv/bin/python` (the system python lacks jinja2, as the report says).
- `tools/gen_env_switch_table.py --check`: rc 0 (the regenerated `serve/env_switches.py` is exactly the scan's
  output; 1880 switches counted).

No GPU was touched by this review: no CUDA/HIP binary run, no engine built or started, no `nvidia-smi`.

## 6. The manager's card list (owed; unchanged from REPORT section 6, now gated on the HIGH-1 fix)

Fix HIGH-1 first, rebuild, then run the report's gate - each run <= 5 min:

1. First start + the standing gate: the engine starts; the `SAGUARO_MTP_DRAFT_PASSES` stderr line appears with
   `=1` and not with `=0`; the on-card smoke decodes.
2. A/B parity (the gate): 2, 4 and 8 chats (`--batch-mtp`, greedy) with `=0` and `=1` - accepted tokens
   identical arm for arm. **This is the arm that would have caught HIGH-1 (the 2-chat run hangs); after the fix
   it must pass, and a hang or a stall on any multi-slot run is the bug, not tuning.**
3. Draft/probability parity: per-slot drafts and probabilities against `drafts(z)`/`probs(z)` for the same
   window - bit-identical where the harness exposes them.
4. The fallback: differing chain bounds, coupled / chain-rule / forcing slots go slot by slot with the switch on
   (the `why` logged once) and decode identically - including the LOW-5 refusal shapes (`refused()` logged once,
   the engine goes on) and the lone-participant chat (`live == 1`, the `why` logged once, `--spec-min-p` gating
   unchanged).
5. Throughput: draft-phase time and aggregate tok/s at 2/4/8 slots, off vs on - Basalt #2022's neighbourhood is
   +1.32 / +3.23 / +6.66 %.
6. The combination arms: `SAGUARO_QSA_SPLIT_ATTN=1` (a divergence with it on is the known unsplit-vs-split
   caveat, REPORT section 7.2, not a new bug), `SAGUARO_MTP_HEAD2`, the lane-cell.
7. HIP on the AMD box (the same parity gate as 2; `hipcc` is not on this host, so the HIP arm is uncompiled here).
8. The VRAM watch at `kMaxCached` 8: a long `--batch-mtp` run under dynamic membership / `SAGUARO_REGROUP` keeps
   the drafter card's VRAM flat (LRU eviction recaptures, it does not grow).

---

This review supersedes the prior REVIEW-RESULT.md (the slot-picture-saves review, kept in history); named-path
commit of this file only; read-only otherwise - no code edited, no GPU touched, no paths outside the worktree
(the venv python for the serve suite is the brief's stated exception); temp files under `scratch/`.