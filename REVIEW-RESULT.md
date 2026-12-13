# REVIEW-RESULT - batch-mtp-wiring (1.3.8, the MTP draft passes' wiring) - re-review after the HIGH-1 fix

**Verdict: MERGE.**

Scope: `git diff cde67168cba1de508992100b75664a22f5af2f84..HEAD` (base = q1-rel-137 / 1.3.7-rc7) against
PLAN-batch-mtp-wiring.md and REPORT-batch-mtp-wiring.md, re-reviewed after the prior review's FIX-FIRST
(`0037ef122c`, one HIGH) was fixed at `10fde1d9b8` and the FIX-REPORT landed at `1c3a552cd4`. The range: the
merge of the reviewed branch (`eac051467f`, branch tip `e428f00756`, itself MERGE-WITH-NITS), the two merge-1
nits (`d39b56e465`), the wiring (`595db062fe`), the switch table + classification (`f9ac07ac63`), the two REPORT
commits (`a6101b6746`, `7ed86c6ecc`), the prior review, the fix and the FIX-REPORT. The branch machinery was
reviewed separately to MERGE-WITH-NITS and is taken as reviewed here except for the merge's fidelity (verified,
section 2). This review verifies the fix against the prior review's finding (section 1) and re-verifies the whole
range against the plan, the report and the brief's checklist (section 2). No HIGH, MEDIUM or NIT-level findings;
three carried INFOs stand (all disclosed, non-blocking) and two observations are added (section 3). The
feature-OFF path is unchanged (section 2), and the one blocking finding is fixed and verified (section 1).

## 1. HIGH-1 (the prior review's FIX-FIRST) - the fix is correct and minimal (`10fde1d9b8`, +4/-2, generate.cpp only)

The prior review's finding: both new branches of `pm_verdict` marked the group's pending drafts at the member's
row count (`G.dpend[pround.t[z]]`, where `pround.t[z]` is `L.n[t]`, the member's rows - `Round::t` is documented
as "each front's rows (the window's kept count)", mtp.hpp:529) instead of the window position - a deadlock on
equal row counts (the common case, all `L.n == 1`), wrong-slot drafts on mixed counts (`G.slot[]` zero-init,
generate.cpp:18390), and an out-of-bounds `dpend[8]` onto the adjacent `dpass` byte (generate.cpp:18395-18396)
on the lone member whose window holds all 8 rows.

The fix is the prior review's sketch verbatim; every cited line re-verified at HEAD:

- `std::vector<int> pt` declared beside `pround` (generate.cpp:18657).
- The gather pushes the window position with the row count: `pt.push_back(t)` (18692) beside
  `pround.t.push_back(L.n[t])` (18691) - so `pt.size() == pround.slot.size()` at every point after the loop, and
  `pt` is ascending (the gather loop walks `t` ascending).
- The pass branch (`D >= 1`) marks `G.dpend[pt[(size_t) z]]` (18720) and the `-1` per-slot fallback
  `G.dpend[pt[(size_t) z]]` (18739) - `dpend` now at the window position everywhere, matching the per-slot path
  (18702) and both `pm_collect` loops (18765/18779).

Re-derived correctness, switch ON:

- **Bounds**: `pt[z]` is a window position `t < kVerifyMaxT` - the out-of-bounds write is gone by construction.
- **Balance**: `G.drafting` is incremented once per gathered member in both branches (18721, 18740);
  `pm_collect`'s dpass loop decrements once per true `dpend` entry (18764-18772) - and the true entries are
  exactly the gathered positions (the gather `continue`s at 18693, before the per-slot marking at 18702), so
  they balance and the group's next window is gated on the round's landing as today (19054's `drafting == 0`).
- **Copy alignment**: the gather and the collect loop both walk `t` ascending, and the runner's `drafts(z)` are
  in gather (row) order - it stores `landed_[z][pass_j]` per participant row (mtp_pass.cpp:199, 203) - so the
  z-th dpend-true position receives the z-th runner row (18768-18770), with `drafts_n()` the copy length
  (mtp.hpp:571, the landed count on both the full-chain and the refused shapes).
- **`Round::t` stays the row count**, which is what its two consumers need: the fallback's
  `draft_launch(pround.t[z], ...)` (18732, the T argument) and the runner's `draft_front(r.t[z], ...)`
  (mtp_pass.cpp:146). `Round` and the runner are untouched by the fix.
- **The report's "the `-1` fallback is the per-slot path exactly" now holds**: the launches matched already
  (same cap `live == 1 ? mtp_alone : mtp_shared` - 18709/18734 - and the same `min_p` `live == 1 ? (float)
  o.spec_min_p : 0.0f`, 18730-18735 vs the per-slot call's 18696-18699), and the marking now matches too.

Feature-off preserved: `pt`'s only push site is the gather branch, behind `mtp_passes_on &&
!mtp_pass_runner.live()` (18683); off, it stays empty and is never read (the round block needs
`!pround.dr.empty()`, 18705). Every other off-path byte is untouched (section 2).

The FIX-REPORT's account is accurate - its line citations (18657/18692/18720/18732/18739, the per-slot 18702,
`pm_collect`'s 18765/18779, the struct's 18390/18395/18396, mtp.hpp:529, mtp_pass.cpp:146) all verify at HEAD.

Coverage note, unchanged: the plan's named CPU test (`mtp_pass_rows_test`) pins mtp_pass.hpp's host rules only -
it cannot see the wiring - and the wiring's gather/dpass/dpend logic has no CPU coverage; the manager's card A/B
(section 5) is the gate, and its 2-chat parity arm is the one that catches this class (a hang on the group's
first drafting window).

## 2. The brief's checklist, re-verified over the whole range

- **Feature OFF unchanged (byte-identical paths): yes** - re-verified with the fix in. With `mtp_passes_on ==
  false`: the setup block is skipped (12410 `if (batch_mtp && mtp_passes_on)`); the gather branch is skipped
  (18683) and `pround` stays empty, so the round block (18705) never runs; `G.dpass` stays false (18396), so
  `pm_collect` takes the else branch (18777-18788) - the original per-slot loop verbatim; every `mtp_pass_idle`
  call short-circuits on `!mtp_passes_on` (7193-7195) without touching the runner; `pt` stays empty (section 1).
  The one textual move - `G.round_kept = keep[b]` set before the (skipped) gather check (18682) instead of after
  `draft_launch` - is observable only on the `draft_launch`-failure path, which returns false and ends the run
  either way (`round_kept`'s only read is the landed tail's `learn_round`, 18793). The runner's default
  construction is inert: `cs_ = nullptr` and every destructor branch null-guarded (~MtpPassRunner,
  mtp_pass.cpp:40-45; ~MtpDrafter, mtp.cpp:178-226), so the off binary's extra symbols cost no behaviour. The
  18124-18126 rewrap is cosmetic (same arguments). The switch read is `getenv` + `atoi`, once, `static const`
  (7183-7186; the single read repo-wide, generate.cpp:7184) - the same shape as `SAGUARO_KV_VERIFY`/
  `SAGUARO_PCIE_AUTO_SPLIT`, default off.
- **Locks: no nested acquire of a non-reentrant lock; the wiring adds none.** The runner is launched from the
  serve thread only (`pm_verdict`/`pm_collect` run in `pump`); the idle sites that run on a worker thread
  (takeover_save/takeover_restore's bodies) call only `idle()` - the immutable-after-setup `drafter_.stream()`
  plus `cudaStreamSynchronize` (mtp_pass.cpp:228-235, the per-slot `MtpDrafter::idle`'s own shape, mtp.hpp:207-210,
  null-safe for a never-set-up runner) - thread-safe, no runner state touched. The INFO-1 gate account re-verified
  against the code: the participant reader gates are taken one per participant in ascending row order under one
  hold (mtp_pass.cpp:263-264), the hold body blocks on nothing (the staleness check is an atomic epoch fold, 269;
  the launch is `cudaGraphLaunch`, async, 278), the eviction sync runs before the gated launch and inside the
  recapture, both outside the gates (mtp_pass.cpp:312-317 - the report cites 312-314, the sync is at 315), and no
  `g_host_mu` is taken inside a guard. `refused_` is reset per round (mtp_pass.cpp:130), so the log-once flag
  cannot misfire on a later good round.
- **Threads / stdout interleaving: consistent with the tree.** The new informational lines all go to stderr, each
  once per engine (the setup line 12422-12426, the one-shot why 18726-18728, the one-shot refused 18759-18762);
  the two `ERR batch MTP passes` printfs (18715, 18755) are stdout in the existing ERR style, serve-thread only.
  No new interleaving surface beyond the tree's existing pattern.
- **Generated file: correct.** `serve/qfn_engine.py` and `serve/server.py` are untouched by the range (and in
  this tree `qfn_engine.py` is the source - its own header line - so the extract generator does not apply; the
  new switch is an engine-side read with no serve-side counterpart needed). The one generated file touched,
  `serve/env_switches.py`, carries exactly the one new name (`SAGUARO_MTP_DRAFT_PASSES`) and
  `tools/gen_env_switch_table.py --check` is rc 0 here - 1880 switches counted, the table is what the scan gives.
- **Tests that exercise the change: partly, by nature.** `mtp_pass_rows_test` (the plan's named test) pins the
  host rules of mtp_pass.hpp - green here (section 4) - but cannot see the wiring; the classification test covers
  the switch table. The wiring itself is exercised only by the manager's card A/B (section 5).
- **No paths outside the repo, no secrets.** The code diff carries no absolute paths and no credentials; the only
  outside path in the range is the venv python the report names for the serve suite - the brief's stated
  exception. The merge commit's tree is byte-identical to int-138a's merge 1 (`git diff eac051467f 258c57a88e`
  empty - the report's claim verified), and the machinery files differ from the branch tip `e428f00756` by
  exactly the two nits (`d39b56e465`: the header comment, NIT-1, and the `setup` bounds refusal, NIT-2,
  mtp_pass.cpp:49-54 - identical to int-138a's `7305e292cd`, `git diff` empty) plus the NIT-3 decision comment
  (mtp.cpp:1882-1886, verified: `capture_pass` never sets `g_mp.base`, `MtpProf::stamp` is guarded on it,
  mtp.cpp:1093-1094, so the pass graphs stay unprofiled under `SAGUARO_MTP_PROFILE`). The merge's CMake side adds
  the `mtp_pass_rows_test` target (CPU-only, no GPU gate - engines/qfn/CMakeLists.txt:584-588) and
  `src/core/mtp_pass.cpp` to `strata_engine` under the CUDA-or-HIP gate (892) - both arms get the file.
  `mtp_pass.cpp`'s direct `#include <cuda_runtime.h>` (mtp_pass.cpp:24) follows the tree's HIP-compat shape (the
  hip_compat headers go first on the include path, CMakeLists.txt:310; layer.cpp:59/session.cpp:17/on_device.hpp:6
  include it the same way). No attribution trailers on any commit in the range (checked); commits are named-path,
  never `-A`; `PLAN-batch-mtp-wiring.md` and `REVIEW-BRIEF.md` stay uncommitted per the shared exclude.
- **The pass path around HIGH-1, re-verified after the fix**: the round's row order aligns (section 1); the
  `sure_` plumbing is consistent - the runner sets each participant's `sure_` via `set_sure` at the round's end
  (mtp_pass.cpp:205 full chain, 217 refused mid-round, 173 refused at the first pass with 0), and the window plan
  reads `slot_mtp[b]->sure_drafts()` (generate.cpp:16508) at plan time, after the round landed and after
  `draft_ready`, so the runner's set is current; the batch path's `min_p` is 0.0f (live > 1), so the per-slot
  path's `sure_ = live_n_` (mtp.cpp:2576) and the runner's `sure_ = landed_n_` agree. The refused shapes end the
  round with the passes landed so far and the engine goes on - the per-slot equivalents: `draft_launch`'s
  kRefused ends the round with `live_n_` 0 (mtp.cpp:2536) and its poll reports `n_draft` 0 with `sure_` 0
  (2542-2580); the pass shapes match (round_begin's first-pass refusal returns true, mtp_pass.cpp:171-176;
  round_poll's mid-round refusal returns 1, 215-220; `drafts_n()` 0 then, and `landed_` is assigned before the
  fronts, 133, so `drafts(z)` is never read off an empty vector). Cross-group arbitration holds: `live()` is
  constant within one `pm_verdict` pass (`round_begin` runs after the gather loop), so a window gathers all-or-
  none, a busy runner sends the next group slot by slot, and `round_begin` also refuses while `live_`
  (mtp_pass.cpp:124). The setup runs whenever a gather can: the gather needs `batch_mtp` (`mtp_active_max` is
  set only under it, generate.cpp:7135, and `window_plan::drafting` reads it, window_plan.hpp:33) and `pg`
  non-empty (18401 - `o.batch > 0`), the setup's own gate (12410, inside the same `o.batch > 0` block). The copy
  length `drafts_n() <= D <= kVerifyMaxT - 1` (the bound `min(max_t - 1, ...)`, mtp_pass.hpp:33-36, and the
  participants' `max_t` is the slot drafter's load width, generate.cpp:7316-7318) fits `BSlot::draft`'s
  `kVerifyMaxT` entries (generate.cpp:16242). The seven idle sites are all present and short-circuit correctly:
  18028 (copy_to_slot), 18078 (copy_from_slot), 18126 (slot-to-slot), 19320 (persist_slot - the double
  `e.empty()` guard keeps `idle()`'s own reason, mirroring the line above), 19377 (takeover_save), 19404
  (takeover_restore - the load-bearing one of the pair), 21936 (the fast-lane resume).

## 3. Findings

No HIGH, no MEDIUM, no NIT-level findings in this range. The INFOs, carried and added:

- **INFO-1 (carried, stands) - the plan's "Exact" line no longer holds after the wiring, as the report discloses.**
  The plan's Exact criterion says "the feature-off binary carries zero of the runner's symbols"; that was true of
  the merged branch but not of the wiring: `strata::core::MtpPassRunner mtp_pass_runner;` is constructed
  unconditionally in `main` (generate.cpp:7187), so the off binary carries the runner's symbols. REPORT section 6
  and the FIX-REPORT state this plainly, and the construction/destruction are verified side-effect free (section
  2) - behaviour off is unchanged. A `unique_ptr` behind the switch would keep the plan's literal criterion but
  touch every use site for zero functional gain; the FIX-REPORT's reason to keep it is right. Noted so the 1.3.8
  Exact record is honest.
- **INFO-2 (carried, stands) - the `--repeatable` classification is true for decode behaviour, not literally for
  stderr.** tools/test_repeatable_switches.py:72-73 classifies `SAGUARO_MTP_DRAFT_PASSES` inert because
  `--repeatable` pins batch to 1 (repeatable.hpp:94) and one participant never forms a pass round
  (`kMtpPassTooFew`, mtp_pass.hpp:76 - `round_drafts` sends the window slot by slot). Correct for the drafts -
  but with the switch ON under the mode two stderr lines still appear that a `=0` run does not: the setup-success
  line at start (12422) and the one-shot why on the first drafting window (18726-18728). The FIX-REPORT's reason
  to keep them is right (the setup line is the manager's first-start gate signal, card item 1; the why is the
  plan's log-once family). The classification tool is static (5 OK here), so nothing fails; flagged for the
  manager's harness only if it ever diffs stderr across switch values under the mode.
- **INFO-3 (carried, stands) - the takeover_save runner-idle check is conservative.** generate.cpp:19377 adds
  `mtp_pass_idle(e2)` before saving the SOLO drafter's KV (`mtp.kv_state()`, 19378-19380). The runner's stream
  writes only the participants' (slot drafters') pools - the pass drafter is `set_no_kv` (mtp_pass.cpp:59) and
  the solo drafter is only `rope_from` - so nothing on the runner's stream touches that KV. Harmless (the check
  short-circuits to true when the runner is idle or unset); the restore site's check (19404) is the load-bearing
  one of the pair, as the report argues.
- **INFO-4 (new, pre-existing, outside this range) - two REVIEW entries in the classification tool are stale
  against repeatable.hpp.** `SAGUARO_BATCH_MTP` ("--batch-mtp needs --batch 2 or more, pinned 0") and
  `SAGUARO_BATCH_SLOT_RECLAIM` ("--repeatable pins batch 0") read the same at the base `cde67168` (verified) -
  the mode has pinned batch to 1 since `65682bfcd8` (before this range; repeatable.hpp:94, and the engine's gate
  now reads "it needs --batch 1 or more", generate.cpp:6806), and `batch_mtp` is left to the engine (repeatable
  .hpp:96-98). Their conclusions still hold for the mode's determinism (one slot drafts per-slot, the drafts
  verified exactly), but the reasons are stale; the tool's stale-check tests readers, not reasons, so nothing
  fails. A separate house follow-up, not a finding against this diff.
- **INFO-5 (new, observation) - REPORT-batch-mtp-wiring.md's citations from the `pm_verdict` region on are ~2
  lines off at HEAD.** The report predates the HIGH-1 fix, which added 2 lines at 18657/18692: its `pm_verdict`
  (18650-18743) and `pm_collect` (18745-18793) ranges and its idle-site citations (19318/19375/19402/21934)
  now sit at 18652-18745 / 18747-18795 / 19320/19377/19404/21936; the citations before 18657 (the switch, the
  setup, 18028/18078/18126) verify as written. The FIX-REPORT carries the corrected positions (verified,
  section 1), and the house pattern keeps the report as history - no action.

## 4. Tests run in this review (CPU only, one at a time, off-card)

- `mtp_pass_rows_test` - direct `g++ -Wall -Wextra` under C++17 and C++20, fresh binaries under `scratch/bin`:
  both build with zero warnings and print "mtp_pass_rows_test: ok" (rc 0). The CMake-target form was not run -
  `third_party/llama.cpp` is absent on this host (verified), as the report says.
- `tools.test_repeatable_switches`: 5 OK (the new read classified, no overlap, nothing stale).
- `serve.test_legacy_env_warn`: 13 OK - includes the table-is-what-the-scan-gives check - on
  `/opt/llm/saguaro/.venv/bin/python` (the brief's stated exception; the system python lacks jinja2).
- `tools/gen_env_switch_table.py --check`: rc 0 (1880 switches counted; the one new name present).
- `tools/check_non_linux.py`: rc 0 (30 of 31; `mtp.cpp`'s pre-existing `ggml.h` skip - no llama.cpp checkout,
  as the report says).
- `g++ -std=c++20 -fsyntax-only -Wall -Wextra` on `generate.cpp` and `mtp.cpp` (`STRATA_VERSION` and
  `SAGUARO_HAVE_DFLASH2` defined as the build does, CUDA 13.1 headers on the path): rc 0, zero warnings.
- `nvcc` 13.1 (`/usr/local/cuda/bin/nvcc`, **compile only, no GPU**) `-c -std=c++20 -arch=sm_75` on
  `generate.cpp`, `mtp.cpp` and `mtp_pass.cpp`: all rc 0.
- `hipcc`: not on this host (verified) - the HIP arm stays the manager's; the source-level shape holds
  (mtp_pass.cpp's `cuda_runtime.h` include follows the tree's hip_compat pattern, section 2).

No GPU was touched by this review: no CUDA/HIP test binary run, no engine built or started, no `nvidia-smi`.

## 5. The manager's card list (owed; unblocked by `10fde1d9b8` - unchanged from the FIX-REPORT)

Rebuild the engine from this tree first (the full build/link is the manager's - this review compiled the touched
TUs only; the host cannot configure, `third_party/llama.cpp` absent), then the report's gate - each run <= 5 min:

1. First start + the standing gate: the engine starts; the `SAGUARO_MTP_DRAFT_PASSES` stderr line appears with
   `=1` and not with `=0`; the on-card smoke decodes.
2. A/B parity (the gate): 2, 4 and 8 chats (`--batch-mtp`, greedy) with `=0` and `=1` - accepted tokens identical
   arm for arm. The 2-chat arm is the one that catches HIGH-1's class (a hang on the group's first drafting
   window); it must pass, and a hang or a stall on any multi-slot run is the bug, not tuning.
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

This review supersedes the prior REVIEW-RESULT.md (the FIX-FIRST, kept in history at `0037ef122c`); named-path
commit of this file only; read-only otherwise - no code edited, no GPU touched; temp files and command output
under `scratch/`. Paths: the worktree only, plus the brief's stated exception (the venv python for the two
serve-side tools); the repo's own shared git metadata (objects/refs, and the common .git's `info/exclude` - read
once through git's own common dir to confirm this file's house force-add pattern) is git's, touched by git's
normal operation, and no other run's files were read, listed or written. No attribution lines.