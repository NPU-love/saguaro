# FIX-REPORT - batch-mtp-wiring: the REVIEW-RESULT's findings, resolved

The review (REVIEW-RESULT.md, verdict FIX-FIRST) carries one HIGH finding and three INFO observations, no
nit-level findings (the branch's NIT-1/NIT-2 were fixed in `d39b56e465` and NIT-3 decided at mtp.cpp:1882-1887
before this range, all verified by the review). One code fix, committed as `10fde1d9b8` (named path:
engines/qfn/src/program/generate.cpp, +4/-2). No GPU touched by this run: no CUDA/HIP binary run, no engine
built or started, no `nvidia-smi`; the compiles below are compile-only. Temp files under `scratch/fix/`.

## HIGH-1 - `G.dpend` marked at the member's row count instead of its window position: FIXED

**What was wrong (the review's account, re-verified against the code before the fix):** `PGroup::dpend`
(generate.cpp:18395, `bool dpend[kVerifyMaxT]`) is indexed by the window position `t` everywhere else - the
per-slot path sets `G.dpend[t]` (18702) and `pm_collect` reads `G.dpend[t]` (18765/18779) - but the wiring's two
new branches set `G.dpend[pround.t[z]]`, and `pround.t[z]` is `L.n[t]`, the member's ROW COUNT (the gather pushes
`pround.t.push_back(L.n[t])`; `Round::t` is documented as "each front's rows (the window's kept count)",
mtp.hpp:529). The window position was not carried in `Round`, so both branches marked the wrong entry: with the
switch on, equal row counts across members (the common case - all `L.n == 1`) collided on one `dpend` entry and
the group deadlocked (`G.drafting` incremented per member, `pm_collect` decrementing once per true entry), mixed
row counts marked non-member positions whose zero-init `G.slot[]` (18390) routed the drafts to slot 0's BSlot -
possibly another group's - and a lone member whose window held all `kMaxRows = 8` rows took the fallback and
wrote `dpend[8]`, one past the array onto the adjacent `dpass` byte (18396), a spurious `dpass` then polling an
idle or another group's round and reading `drafts(z)` off a possibly-empty `landed_` (UB).

**What changed (the review's fix sketch, verbatim - wiring-only):**

- `pm_verdict` declares a parallel `std::vector<int> pt` beside `pround` (generate.cpp:18657).
- the gather pushes the window position with the row count: `pt.push_back(t);` beside
  `pround.t.push_back(L.n[t]);` (18692) - so `pt.size() == pround.slot.size()` at every point after the loop,
  and `pt` is ascending because the gather loop walks `t` ascending.
- the pass branch (`D >= 1`) sets `G.dpend[pt[(size_t) z]] = true;` (18720, was `pround.t[z]` at 18718).
- the `-1` per-slot fallback sets `G.dpend[pt[(size_t) z]] = true;` (18739, was `pround.t[z]` at 18737).

**What did NOT change, and why that is right:** `Round` and the runner are untouched - `Round::t` stays the row
count, which is what its two consumers need (the fallback's `draft_launch(pround.t[z], ...)` at 18732 and the
runner's `draft_front(r.t[z], ...)` at mtp_pass.cpp:146; the review verified both launches match the original
per-slot call's cap and `min_p`). With `dpend` at the gathered members' positions, the `pm_collect` copy aligns:
the gather and the collect loop both walk `t` ascending and the runner's `drafts(z)` are in gather (row) order, so
the z-th `dpend`-true position is the z-th runner row (the review's alignment argument), and `G.drafting` balances
against `pm_collect`'s per-entry decrements. The out-of-bounds write is gone by construction: `pt[z]` is a window
position `t < kVerifyMaxT`. The report's `pm_verdict` bullet ("the `-1` fallback is the per-slot path exactly")
now holds: the fallback's launches matched already, and with 18739 fixed its marking does too.

**Feature-off unchanged (the review's section-3 property preserved):** `pt` is declared but never populated when
the switch is off - its only push site is the gather branch, behind `mtp_passes_on && !mtp_pass_runner.live()` -
and never read (the round block requires `!pround.dr.empty()`, which stays false off). An empty local vector has
no observable effect; every other off-path byte is untouched (the per-slot `G.dpend[t]` at 18702, `pm_collect`'s
else branch, the `mtp_pass_idle` short-circuits).

## The INFO observations - not changed, and why

- **INFO-1 (the plan's Exact line: "the feature-off binary carries zero of the runner's symbols" no longer holds -
  the runner is constructed unconditionally in `main`, generate.cpp:7187).** Not changed. The review grades it
  "not a defect; noted so the 1.3.8 Exact record is honest", and the off behaviour is unchanged (verified). A
  `unique_ptr` behind the switch would keep the plan's literal criterion, but it would touch every runner use site
  (setup, `pm_verdict`, `pm_collect`, the seven idle sites) and add null-path risk for zero functional gain - not
  the cheap change this run's scope asks for, and the disclosure already makes the record honest. The 1.3.8 Exact
  record should read as REPORT section 6 states it: behaviour off is unchanged; the binary carries the runner's
  symbols.
- **INFO-2 (the `--repeatable` "inert" classification is true for decode behaviour; two stderr lines still appear
  with the switch ON under the mode - the setup line at start, the one-shot why on the first drafting window).**
  Not changed. The classification is correct for what the mode pins (draft behaviour), the tool is static and
  green (5 OK, re-run here), and the review flags this only "for the manager's harness if it ever diffs stderr
  across switch values under `--repeatable`". Removing the two lines would be the wrong direction: the setup line
  is the manager's first-start gate signal (card item 1: "the `SAGUARO_MTP_DRAFT_PASSES` stderr line appears with
  `=1` and not with `=0`"), and the why line is the one-shot log the plan requires ("`refused()` logged once"
  family). Nothing fails; noted for the harness.
- **INFO-3 (the takeover_save runner-idle check at generate.cpp:19375 is conservative - it gates on a runner whose
  stream never writes the solo drafter's KV).** Not changed. The review grades it "harmless": the check
  short-circuits to true when the runner is idle or unset, and the restore site's check (19402) is the
  load-bearing one of the pair. Removing a conservative sync from a save path is a behaviour change with no
  upside; the review's word is that it stays.

## Verification (CPU only, one at a time; compiles are compile-only)

- `g++ -std=c++20 -fsyntax-only -Wall -Wextra` on `engines/qfn/src/program/generate.cpp` (STRATA_VERSION and
  SAGUARO_HAVE_DFLASH2 as the build defines them, CUDA 13.1 headers and `engines/qfn/third_party/ggml` on the
  path): **rc 0, zero diagnostics** - the review's own syntax-check shape.
- `nvcc` 13.1 (`/usr/local/cuda/bin/nvcc`, **compile only, no GPU**) `-c -std=c++20` on the same file: **rc 0**
  (the report's offline-equivalent shape; object under `scratch/fix/`).
- `mtp_pass_rows_test` (the plan's named test; direct g++ build, the review's re-run shape - the CMake target
  still not runnable, `third_party/llama.cpp` absent): **ok under C++17 and C++20**, zero warnings. It pins
  mtp_pass.hpp's host rules and cannot see the wiring - unchanged by this fix, re-run to confirm green.
- `tools.test_repeatable_switches`: **5 OK** (the switch table untouched by this fix).
- `serve.test_legacy_env_warn`: **13 OK** on `/opt/llm/saguaro/.venv/bin/python` (the brief's stated exception;
  the system python lacks jinja2).
- `tools/gen_env_switch_table.py --check`: **rc 0** (the table is still what the scan gives; this fix adds no
  switch).

Coverage note, as the review states: the wiring's gather/dpass/dpend logic has no CPU coverage - the named test
cannot see it - so the card A/B below is the gate, and its 2-chat parity arm is the one that would have caught
HIGH-1. After this fix it must pass; a hang or a stall on any multi-slot run is the bug, not tuning.

## The manager's card list (owed; the review's section 6, now unblocked by `10fde1d9b8`)

Rebuild the engine from this tree first, then the report's gate - each run <= 5 min:

1. First start + the standing gate: the engine starts; the `SAGUARO_MTP_DRAFT_PASSES` stderr line appears with
   `=1` and not with `=0`; the on-card smoke decodes.
2. A/B parity (the gate): 2, 4 and 8 chats (`--batch-mtp`, greedy) with `=0` and `=1` - accepted tokens identical
   arm for arm. The 2-chat arm is the one that caught HIGH-1's deadlock; it must pass.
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

## Run notes

One code commit (`10fde1d9b8`, the fix) and this report's commit, both named-path (`git add -f` for this file -
it is named in the shared `info/exclude`, the house way the REPORT/REVIEW-RESULT commits were added); never
`git add -A`; no attribution trailers. No questions asked; no sub-agents; relative paths only; no `cd`, no
`git stash`, no `pkill -f`/`pgrep -f`; scratch under `scratch/fix/` (syntax-check logs, the nvcc object, the two
fresh test binaries under `scratch/bin/`). PLAN-batch-mtp-wiring.md, REVIEW-BRIEF.md and REVIEW-RESULT.md stay
as they are (the review's commit stands; this file is the only new one).