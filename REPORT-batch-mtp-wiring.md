# REPORT-batch-mtp-wiring - the MTP draft passes' wiring (1.3.8, shortlist-138 item 3)

Base `saguaro/q1-rel-137` (`cde67168cb`). The merged-but-unwired `MtpPassRunner` (Basalt #2022's class) is now
wired: `SAGUARO_MTP_DRAFT_PASSES` is read (default off), the runner is set up beside the slot drafters',
`pm_verdict`/`pm_collect` and the idle sites are carried out against 1.3.7's one shared decode step, the switch
table is regenerated and classified, `refused()` is logged once, and the NIT-3 profiling slot is decided. Code
only - no GPU touched; the card A/B (section 6) is the manager's.

## 1. Provenance - what is in the tree

The branch `saguaro/q1-batch-mtp-passes` (tip `e428f00756`, MERGE-WITH-NITS) is merged `--no-ff` at
`eac051467f`; the merge's tree is byte-identical to int-138a's merge 1 (`258c57a88e`, `git diff` empty - the
same base, the same resolutions: the branch's REVIEW-RESULT.md add/add kept the base's, its FIX-REPORT.md and
REPORT-batch-mtp-passes.md dropped per the house rule, copies under `scratch/`). The merge-1 nits
(`d39b56e465`, the same two-file content int-138a carried at `7305e292cd`: NIT-1's stale comment, NIT-2's
`setup` refusal of `max_rows > kAttnRowsMax`) follow. The wiring is `595db062fe`; the switch table and its
classification `f9ac07ac63`.

The machinery the merge brings (dead code until this run): the row-packing rules (`mtp_pass.hpp`, header-only,
the CPU test `mtp_pass_rows_test`), the `MtpDrafter` pass half (`mtp.hpp`/`mtp.cpp`: the no-KV pass drafter,
`record_front`'s append param, the pass block, the review's eight fixes) and `MtpPassRunner`
(`mtp_pass.cpp`: `setup`/`prepare`/`round_drafts`/`round_begin`/`round_poll`/`idle`, the bounded LRU graph
cache, `stage_records`, `prefetch_ple`).

## 2. What changed (the wiring, `595db062fe`)

All in `engines/qfn/src/program/generate.cpp` unless noted. The switch off, the path is byte-for-byte the
per-slot one: the runner is default-constructed and never touched, and the setup, the gather, the pass branch
and the `dpass` poll are all behind `mtp_passes_on` / `G.dpass`.

- **The switch** (`generate.cpp:7179-7195`, beside `slot_mtp`): a `static const bool` read once -
  `SAGUARO_MTP_DRAFT_PASSES` set and non-zero, the `atoi` shape of `SAGUARO_KV_VERIFY`/`SAGUARO_PCIE_AUTO_SPLIT`
  (default off, opt-in until the card A/B). The runner (one per engine), the two log-once flags and the
  `mtp_pass_idle` helper beside it.
- **The runner's setup** (`generate.cpp:12405-12425`, beside the slot drafters' `prepare_rounds`, inside the
  batch gate): `setup(o.mtp, draft_geometry, *bslot_ss.back()[0], kVerifyMaxT, max(mtp_alone, mtp_shared),
  o.mtp_window, mtp, err)` then `prepare(slot_ptrs, o.spec, err)`. The pass drafter shares the solo drafter's
  weights and head (bound by now - the slot drafters bind against it above), and is loaded against slot 0's
  last-stage session with the same window, so its attention window/cap match the participants'
  (`round_drafts` refuses any mismatch anyway). A setup failure ends the start (the switch asked for passes this
  card could not carry - the same treatment as the slot drafters' own setup failures); one stderr line on
  success, the A/B's proof the arm is on.
- **`pm_verdict`** (`generate.cpp:18650-18743`): the window's drafting members gathered into one
  `MtpPassRunner::Round` (row order; `tok = outb + L.first[t]`, `p = L.pos[L.first[t]]`, `a = keep[b]-1`,
  `t = L.n[t]`). The per-member residual-rows copy and the lane `prefill` stay exactly as they were - the copy
  feeds the participant's front (`draft_front`'s `stage_round` reads the bound `window_R` the copy writes; same
  stream, ordered). Then `round_drafts(round, live == 1 ? mtp_alone : mtp_shared, why)`:
  - `D >= 1`: `round.drafts = D`, `round_begin`, `G.dpass = true`, the members marked `dpend`/`drafting` as today.
  - `-1`: the `why` logged once (`generate.cpp:18722-18726`) and the gathered members' `draft_launch` - the
    same cap and the same `min_p` (`live == 1 ? spec_min_p : 0.0f`) the per-slot path gives, so the fallback is
    the per-slot path exactly.
  - A runner with a round in flight (another group's) is skipped at the gather (`!mtp_pass_runner.live()`): the
    window goes slot by slot - the per-group arbitration the spec names (`round_begin` refuses while `live_`;
    the gather's `live()` check keeps it from being asked).
  - One participant (the Mac's lone slot-drafted chat, `live == 1`): `round_drafts`' "fewer than two
    participants" -> the per-slot path with its `--spec-min-p` gating, unchanged.
- **`pm_collect`** (`generate.cpp:18745-18793`): for a `G.dpass` group, `runner.round_poll(err)` in place of the
  per-member `draft_poll`; on `1`, each member's drafts copied from `runner.drafts(z)`/`drafts_n()` (the runner
  set each participant's `sure_`; the probs have no `BSlot` destination - the per-slot path keeps none either),
  `dpend` cleared, `--drafting`, `draft_ready`, as today; the landed/`learn_round` tail unchanged. A refused
  launch (LOW-5's shape: `round_begin` true + `sure_` 0 + `drafts_n()` 0 at the first pass; `round_poll` 1 with
  the landed passes mid-round) ends the group's round with the passes landed so far and `refused()` logged once
  (`generate.cpp:18755-18760` - NIT-5 / the review's "the wiring should log it once"); the engine goes on, as a
  refused per-slot chain does.
- **The idle sites, re-counted against 1.3.7** - the spec's six (1.3.6's `17913/17963/18011/19094/19149/21502`)
  map to this tree, each now also checking the runner's idle (a round's last K/V writes land on the runner's own
  stream, which the slot drafters' idle does not cover):
  - `generate.cpp:18028` - `copy_to_slot`'s admission copy (solo -> slot);
  - `generate.cpp:18078` - the returning request's copy (slot -> solo);
  - `generate.cpp:18126` - the slot-to-slot copy;
  - `generate.cpp:19318` - `persist_slot`'s "the drafter is busy" check;
  - `generate.cpp:19375` - `takeover_save`'s solo idle;
  - `generate.cpp:21934` - the fast-lane resume's drafter idle (before its `kv_restore`/`set_prompt_len`).
  - **The recount's seventh**: `generate.cpp:19402` - `takeover_restore`'s restore into the slot's drafter. 1.3.6
    had the site (its `19176`) but the spec's list missed it; a slot released mid-round (`slot_end` does not
    drain the drafts) can be a takeover's target, and the restore rewrites its ring - the runner's idle belongs
    there exactly as at the other K/V sites.
  - The `pm_verdict` loop's own per-member `d.idle` stays as it is (the spec keeps the copy as it was; the
    group's previous round has landed by the `drafting == 0` window gate).
- **NIT-3 decided** (`engines/qfn/src/core/mtp.cpp:1882-1887`, `capture_pass`): the pass graphs stay
  **unprofiled** under `SAGUARO_MTP_PROFILE`. `kMpGraphs`' 17 slots are all taken (the round graph 0, the steps
  1..16); giving the seed/chain passes slots of their own needs `MtpProf`'s `collect`/`report` to grow with them
  (two more buckets and names) and a `collect` hook in the runner's round lifecycle - a debug-only follow-up if
  the passes are ever profiled, as the review framed it. `record_pass_rest`'s `g_mp.stamp` calls are no-ops
  there (`g_mp.base` is -1 outside a capture).
- **`PGroup.dpass`** (`generate.cpp:18396`): the per-group flag that tells `pm_collect` the group's round is the
  runner's.

## 3. INFO-1 confirmed - the multi-gate hold's acquisition order

The review's "no cycle today", re-verified against this tree before the passes ever launch
(`mtp_pass.cpp:263-264` is the tree's first two-gate hold - one reader gate per participant):

- The guards are taken **one per participant in row order** (`guards[z].emplace(parts[z]->kv_state_rw().host_gate)`,
  ascending `z` = the gather's ascending-`t` order) - `mtp_pass.cpp:263-264`.
- The hold's body **blocks on nothing**: the staleness check is an atomic epoch fold (`host_graph_stale`), the
  launch is `cudaGraphLaunch` (async); no `g_host_mu` is taken inside a guard (the appends bake the host bases -
  they read `st_.host`, they do not lock).
- The **recapture and the eviction sync run outside the gates** (`host_gated_launch`'s `recapture`;
  `graph_for`'s `cudaStreamSynchronize` runs before the gated launch - `mtp_pass.cpp:312-314`).
- The **exclusive side takes one pool gate at a time**, under `g_host_mu` first (`qsa_host_grow`'s
  `host_gate_lock(p.gate)` at `layer.cpp:1223` and its siblings; the expert `complement_gate_` at
  `expert_source.cpp:3690/3767`). No thread holds two exclusives.
- **Reader gates never block readers** (`host_gate_enter` spins only on the exclusive bit), so two multi-gate
  reader holders cannot form a cycle; an exclusive holder waits only for its one gate's readers to drain, and
  the runner's hold drains promptly (nothing blocking inside).
- The wiring **launches the runner from the serve thread only** (`pm_verdict`/`pm_collect` run in `pump`, the
  serve loop's) - the runner stays single-threaded, as the branch review verified.

No cycle exists; nothing to change.

## 4. Files changed

| file | change |
|------|--------|
| `engines/qfn/src/program/generate.cpp` | the wiring: switch, runner + helper + flags, setup, `pm_verdict`, `pm_collect`, `PGroup.dpass`, the seven idle sites |
| `engines/qfn/src/core/mtp.cpp` | the NIT-3 decision comment in `capture_pass` |
| `serve/env_switches.py` | regenerated: +1 name (`SAGUARO_MTP_DRAFT_PASSES`), 1880 switches |
| `tools/test_repeatable_switches.py` | the switch classified in REVIEW (inert under `--repeatable`) |
| (merge `eac051467f`) | `engines/qfn/CMakeLists.txt`, `mtp.hpp`, `mtp_pass.hpp`, `mtp.cpp`, `mtp_pass.cpp`, `mtp_pass_rows_test.cpp` - the machinery, byte-identical to int-138a's merge 1 |
| (nits `d39b56e465`) | `mtp_pass.hpp` (comment), `mtp_pass.cpp` (the `setup` bounds refusal) |

The classification's reason: `--repeatable` pins the batch slots to 1 (`repeatable.hpp`'s `apply`,
PLAN-solo-loop-removal step 3) and leaves `batch_mtp` to the engine, so under the mode the single slot is the
only possible drafting member - `live == 1`, and the passes need at least two participants (`mtp_pass_no`'s
`kMtpPassTooFew`): `round_drafts` sends every window slot by slot and the switch changes nothing. The
batch-slot family precedent (`SAGUARO_BATCH_MTP`, `SAGUARO_FAST_LANE*`, `SAGUARO_SLOT_TAKEOVER*`) puts these in
REVIEW with the mode's pinning as the reason, not in the frozen NEUTRAL baseline.

**NOTICE: no credit owed.** The plan's closing line credits NOTICE "when MIT code is ported". The pass machinery
is not a port: `MtpPassRunner`/`record_pass_rest` are this tree's own implementation of the shape Basalt #2022
describes (the branch's only Basalt reference is the idea's credit, a comment at `mtp_pass.hpp:8`; the kernels
are the multi-row forms the window path already runs; `record_pass_rest` is "a deliberate copy of record_rest's
body" - our own). The wiring ports no Basalt code either. `ref/basalt` is the Gemma-4 adapter reference (the
n3b roadmap's), not #2022's code, and the branch - reviewed to MERGE-WITH-NITS - touched no NOTICE.md; this run
keeps that. (The tree's existing Basalt credits - the suffix drafter, the PLE reader, the draft-acceptance bins
- are real code ports and are untouched.)

## 5. Tests run and their results (off-card, CPU only, one at a time)

- `mtp_pass_rows_test` (the plan's named test) green via direct `g++ -Wall -Wextra` under **C++17 and C++20**
  ("mtp_pass_rows_test: ok", zero warnings, fresh `scratch/bin` binaries). The CMake-target form was **not**
  run: this host cannot configure the build (`third_party/llama.cpp` is absent - the vendored prune; the same
  absence `tools/check_non_linux.py` reports). The two direct ways are the branch review's own re-run shape.
- `tools.test_repeatable_switches`: **5 OK** (the new read classified, the REVIEW entry's reader present, no
  overlap, nothing stale).
- `serve.test_legacy_env_warn`: **13 OK** (the table-is-what-the-scan-gives check included) - on
  `/opt/llm/saguaro/.venv/bin/python`; the system python lacks `jinja2`.
- `tools/gen_env_switch_table.py --check`: **rc 0** (1880 switches; the diff is exactly the one new name).
- `tools/check_non_linux.py`: **rc 0** (30 of 31; `mtp.cpp`'s pre-existing `ggml.h` skip - no llama.cpp
  checkout).
- `g++ -std=c++20 -fsyntax-only -Wall -Wextra` on `generate.cpp` and `mtp.cpp`: **rc 0, zero warnings** (the
  build compiles both as CXX; `STRATA_VERSION` and `SAGUARO_HAVE_DFLASH2` defined as the build does).
- `nvcc` (CUDA 13.1, `/usr/local/cuda/bin/nvcc`, **compile only, no GPU**) `-c` on `generate.cpp`, `mtp.cpp`
  and `mtp_pass.cpp`: **all rc 0**.
- `hipcc`: **not on this host** - the HIP/AMD arm stays the manager's (the multi-row forms are the same ones the
  window path uses; `branch_on`/`head_mix_multi_on` keep their HIP opt-in shapes in `record_pass_rest`).

No GPU was touched: no CUDA/HIP test binary run, no engine built or started, no `nvidia-smi`.

## 6. The manager's card A/B (owed; each run <= 5 min)

No GPU was touched by this run. The one build: the engine from this tree on the card host (CUDA, the manager's
sm_75/T4 shape; HIP on the AMD box for the HIP arm). Off-card this run proved the touched TUs compile under
nvcc 13.1 and the source-level HIP compatibility holds; the linked binary and every on-card figure are the
manager's. With the wiring, the binary carries the runner's symbols even with the switch off (the runner object
is constructed in `main`); the off behaviour is unchanged (section 2).

The branch REPORT section 6 gate, per int-138a section 8.3's arm 3:

1. **First start + the standing gate**: the merged tree's engine starts, the `SAGUARO_MTP_DRAFT_PASSES` stderr
   line appears with `=1` (and not with `=0`), the on-card smoke decodes.
2. **A/B parity (the gate)**: decode 2, 4 and 8 chats (`--batch-mtp`, greedy) with `SAGUARO_MTP_DRAFT_PASSES=0`
   and `=1`. The accepted tokens must be **identical** arm for arm (the drafts, the probabilities and the commits
   are the per-slot path's). Any divergence is a bug in the pass, not a tuning difference.
3. **Draft/probability parity (deeper)**: where the harness exposes them, the per-slot drafts and their
   probabilities against the runner's `drafts(z)`/`probs(z)` for the same window - bit-identical, not merely
   equal-after-greedy.
4. **The fallback**: a window whose slots' chain bounds differ (one slot near its context's end) or a coupled /
   chain-rule / forcing slot must go slot by slot with the switch on (`round_drafts` returns -1, the `why`
   logged once) and still decode identically - including the LOW-5 refusal shapes (a refused launch ends the
   round with the passes landed so far, `refused()` logged once, the engine goes on).
5. **Throughput (the point)**: the draft-phase time and the aggregate tok/s at 2/4/8 slots, off vs on - Basalt
   #2022 measured +1.32 / +3.23 / +6.66 % at 2/4/8/16; ours should land in that neighbourhood on the T4.
6. **The switch-combination arms**: `SAGUARO_QSA_SPLIT_ATTN=1` (the passes do **not** reproduce the split path -
   `qsa_decode_attn_batch_rows` is the unsplit form; a divergence with it on is why, not a new bug),
   `SAGUARO_MTP_HEAD2` (`record_pass_rest` carries the head2 branch, not separately card-tested), the lane-cell.
7. **HIP** on the AMD box (the same parity gate as 2).
8. **The VRAM watch** at the bounded pass-graph cache's bound (`kMaxCached` 8): a long `--batch-mtp` run under
   dynamic membership / `SAGUARO_REGROUP` must keep the drafter card's VRAM flat (the LRU eviction recaptures,
   it does not grow).

## 7. Open questions and follow-ups

1. **NIT-3's follow-up** (decided here, section 2): if the passes are ever profiled under `SAGUARO_MTP_PROFILE`,
   `MtpProf` needs two more graph buckets (the seed/chain passes) and a `collect` hook in the runner's round
   lifecycle. Debug-only, no correctness effect; left as the review framed it.
2. **`SAGUARO_QSA_SPLIT_ATTN` divergence** (caveat, not a defect): the pass rest uses the unsplit
   `qsa_decode_attn_batch_rows`; the per-slot rest can take `qsa_decode_attn_split`. The two are meant to be
   bit-identical, but the pass does not reproduce the split path - if the card A/B diverges with that switch on,
   that is why (the branch REPORT section 7).
3. **The shared expert stays a per-row loop** in `record_pass_rest` (`shared_rows`, `t < S`): the multi-row
   `shared_expert_multi` exists but needs the native types; lifting it is a follow-up, not a correctness issue
   (each row is bitwise the one-row call).
4. **The first round per composition captures** (the seed and chain graphs), which synchronises the pass stream -
   the same one-time cost the verifier's batch windows pay; later rounds replay the cache. The card A/B's
   throughput arm should not read this as a steady-state cost.
5. **The Mac's lone slot-drafted chat** (`live == 1`): with the switch on it logs the `why` once ("fewer than
   two participants") and drafts slot by slot with its `--spec-min-p` gating - unchanged behaviour, the log line
   is informational.
6. **The CHANGELOG/docs seat**: the switch has no CHANGELOG line and no `docs/SETTINGS.md` row yet - the plan
   sanctioned no docs/VERSION change (int-138a section 7.1's VERSION-bump consequence applies to any 1.3.8
   section). The manager's 1.3.8 docs pass should give the switch its row (off by default; the card A/B's
   verdict moves it, as the plan's default-off rule frames it).
7. **The build/link and the full engine build** are the manager's (this run compiled the touched TUs only; the
   host cannot configure - `third_party/llama.cpp` absent). The `mtp_pass_rows_test` CMake target and the
   release gate ride with that build.

## 8. Process notes

Worktree-only throughout (relative paths only; no `cd`, no `git stash`, no `pkill -f`/`pgrep -f`, no sub-agents,
no questions asked); `scratch/` holds every temp file and command output (the preserved branch reports/reviews,
the 1.3.6 `generate.cpp` snapshot the idle sites were mapped against, the syntax-check objects and the test
binaries under `scratch/bin`). Named-path commits throughout, never `git add -A`; no attribution trailers (no
Co-Authored-By, Claude-Session or Assisted-by lines); `PLAN-batch-mtp-wiring.md` stays uncommitted per the plan.
This report is force-added past the shared `info/exclude` that names `REPORT-*.md`, the house way. No GPU
touched; no paths outside the worktree read or written (the one exception the brief names: the venv python for
the serve suite).