# REPORT-hip-batch-fault-226k

1.3.11 hotfix run for the mortar GPU fault (plan: `PLAN-hip-batch-fault-226k.md`; evidence:
`ref/mortar-fault-1322.log`, `ref/mortar-config.json`). No GPU was run here: GPU code was built/syntax-checked
only, the CPU-only test named by the plan was run, and every card check is listed for the manager at the end.

## The fault (what the log shows)

mortar: Radeon 9070 XT (gfx1201, RDNA4), ROCm 7.1, one card, `--batch 2` (`--parallel 2`), `--max-context
1048576`, `--kv int8`, `--kv-resident 32768` (KV streaming), expert cache `auto`, `SAGUARO_ELASTIC_SLOTS=1`,
`SAGUARO_ELASTIC_SLOTS_GIVE=1`.

At 13:22:05.408 MST, with **slot 1 decoding at cells 226270..226272 (backed 233472/1048576)** while **slot 0 read a
60,327-token prompt beside it** (K/V staged host->VRAM in 10 layer passes; the prompt path's staging held 196608
cells on **a loan of 376 expert-cache slots, chunk 256**, taken at 13:21:55.741; a 12,194-token conversation had
been pre-read from disk), the batch window died:

```
13:22:05.408 saguaro batch: stall 9150 ms: slot grow or end
13:22:05.408 saguaro verify: batch window on CUDA0 layers [0,40): slot 1 cells 226270..226272 backed 233472/1048576 failed to launch (unspecified launch failure)
13:22:05.408 [saguaro] engine said: ERR verify: batch launch: unspecified launch failure
13:22:05.411 dequant launch: unspecified launch failure
13:22:05.814 [saguaro] FATAL signal 11 - stack (8 frames) ...
13:22:10.238 [saguaro] the engine stopped unexpectedly (exit code -11) ...
```

"unspecified launch failure" is a **sticky** context error: the window launch at 13:22:05.408 is where it surfaced,
not where it was caused - the `dequant` launch (`engines/qfn/src/kernels/cuda/dequant_bf16.cu:394`) saw the same
sticky error 3 ms later, and the signal 11 at 13:22:05.814 is the `exit(1)` that `dequant_bf16.cu` takes on a failed
launch tearing the process down. The serving thread had been stuck 9150 ms in `slot grow or end`
(`BatchStallPhase`, `engines/qfn/src/program/generate.cpp:18153`) while the read thread staged the 60K prompt. The
card was unusable for **any** HIP program until a reboot - the signature of a GPU page fault on an unmapped VMM
address wedging the RDNA4 device, not of a recoverable per-process error.

The number 233472 is `slot_grow_target(226270, 4096, 1048576)` (`engines/qfn/include/strata/core/slot_sizing.hpp:72`:
`(226270+4095)/4096*4096 + 4096 = 233472`) - the elastic slot's K/V ring had grown to 233472 cells, and the rows at
226270..226272 sit **inside** it. So the rows did not overrun the K/V ring. The overrun is in what the window reads
**beside** the ring (step 1).

## Step 1 - the buffers a batch verify window reads for a slot at 226K cells, and the overruns found

A batch window over a streamed (`--kv-resident`) slot indexes, **by the same cell position**, several device arrays
that each live in their own VMM range with their own mapped prefix:

| buffer | where it is set / bounded | file:line |
| --- | --- | --- |
| K/V ring (the pool arrays the page table points at) | `SessionState::slot_cells`, grown by `qsa_slots_grow` | `engines/qfn/src/core/session.cpp:273` (`session_slot_fit`), `engines/qfn/include/strata/core/slot_sizing.hpp:72` |
| follow pool: page table + pooled indexer keys | `qsa_follow_backed_cells`, grown by `qsa_follow_grow` | `engines/qfn/src/core/layer.cpp:2152` (`qsa_follow_backed_cells`), `engines/qfn/src/core/layer.cpp:3415` (the table pointer), write bound `engines/qfn/src/core/layer.cpp:2140` (`qsa_table_backed_pages`) |
| block-score scratch (`cell_scores`) | carved `max_cells` floats; kernels guard `b > n_bid` | `engines/qfn/src/core/layer.cpp:3747` (`qsa_buffers_init`), comment `engines/qfn/src/core/layer.cpp:2230`, guard `engines/qfn/src/kernels/cuda/qsa_select.cu:90` and `:129` |
| RoPE rows (plain + YaRN) | `qsa_rope_backed_cells`, grown by `qsa_rope_grow` | `engines/qfn/include/strata/core/layer.hpp:492`, window use `engines/qfn/src/core/verify.cpp:4818` (`pthw`) |
| pinned host copy | `qsa_host_backed_cells`, grown by `qsa_host_grow` | `engines/qfn/src/core/session.cpp:197` (`session_host_backed_cells`) |
| the loaned expert slots | give-way / loan relayout | see candidate 5 below |

**Candidate 1 (the one fixed) - the window's backed-cells bound covered only the K/V ring.** `Verifier::stage_batch`
bounded every row by the slot's `SessionState::slot_cells` alone
(`engines/qfn/src/core/verify.cpp:4760` before this run, via `first_row_past_backed`,
`engines/qfn/include/strata/core/batch_rows.hpp:37`). `slot_cells` counts **only** the K/V ring's mapped prefix. But
the window also reads the follow pool's page table and pooled keys, the RoPE rows and the host copy at the same cell,
and each of those VMM ranges is grown and - crucially - **pulled back by its own trim / give-way**. A row can sit
inside the ring (226270 < 233472) while sitting past one of those arrays' mapped prefix, and read a VMM address the
session has already given back. That is exactly the illegal memory access the P124w `slot_cells` check exists to catch
(its comment: "the illegal memory access the mangonel crashes died of"), and on an RDNA4 card under a batch window it
is the sticky "unspecified launch failure" that leaves the card dead until a reboot.

The asymmetry is in the tree: the **solo** read path already runs inside the full bound -
`generate.cpp:7472` `solo_backed_cells` = "the cells a prompt read may index - where its host copies, device follow
state and RoPE rows ALL have memory behind them" (`engines/qfn/src/core/session.cpp:216` `session_backed_cells`,
declared `engines/qfn/include/strata/core/session.hpp:148`). The **batch** guard did not use it. The 226K window is
the batch case the solo bound was written for, but the batch guard was never widened to match.

**Candidate 2 - the follow pool's page table.** The table is written only where it is mapped
(`qsa_table_backed_pages`, `engines/qfn/src/core/layer.cpp:2140`; a fresh chunk arrives `-1`/ring-filled by
`follow_fill_locked`, `engines/qfn/src/core/layer.cpp:1815`). The window reads the entry at `block = cell / page_size`
for every cell it decodes. If the follow pool's mapped prefix trails the ring, that read is past the mapped prefix -
the same fault as candidate 1, from the table side. Covered by the fix (the bound now includes the follow pool).

**Candidate 3 - the block-score scratch.** `cell_scores` is carved for the whole `max_cells`
(`engines/qfn/src/core/layer.cpp:3747`) and the scorers return at `b > n_bid || b >= max_blocks`
(`engines/qfn/src/kernels/cuda/qsa_select.cu:90`, `:129`), so an unmapped tail is "never read" (comment at
`engines/qfn/src/core/layer.cpp:2230`). It is **not** inside `session_backed_cells` (only `qsa_scores_backed_bytes`,
`engines/qfn/include/strata/core/layer.hpp:465`, tracks it). It is left out of the fix on the strength of the `n_bid`
guard - but if a stale/over-large `n_bid` ever reaches a scorer, the scratch is the next place to look. Noted, not
changed.

**Candidate 4 - the RoPE rows.** Included in `session_backed_cells` (`engines/qfn/src/core/session.cpp:222`), so the
fix covers them. The rows are registered for the whole context with only their backed prefix mapped
(`session.hpp:146`); a window rotating positions through an unbacked row faults. The fix bounds against it.

**Candidate 5 - the loaned expert slots being reused while the window still reads them (a give-way racing a launch).**
The give-way (`give_body`, `engines/qfn/src/program/generate.cpp:17029`) evicts/moves the experts out of the slots it
hands the budget, `device_sync()`s ("the moves still read the slots given up: they land before a chunk is unmapped",
`engines/qfn/src/program/generate.cpp:17110`), uploads the new residency table (`:17116`), then **unmaps** the given
slots' chunks (`:17122`). The prompt loan relayout marks the loaned slots' experts `kNotResident` and re-uploads the
table (`engines/qfn/src/program/generate.cpp:20171`, `:20181`). On a **single** card the give runs on the serving
thread, serialized with the window launch, and `give_body`'s `device_sync` lands the in-flight moves before the
unmap - so the serial path is sound. The residual race is off the serving thread: the prompt read's thread and the
adaptive tier's swap thread run beside the window, and the only thing that ties the give-way to the loan is the quiet
gate ("Only on a quiet card: no window in flight there, no prompt chunk being read (the prompt path's loan sits above
`top` and never reaches below)", `engines/qfn/src/program/generate.cpp:16767`, checked at
`engines/qfn/src/program/generate.cpp:17429`/`:17442`). The crossing check that would prove it (`slot_give_guard`) is
**debug-only** (`SAGUARO_DEBUG_SLOT_GUARD`, `engines/qfn/include/strata/core/slot_give_guard.hpp:123`), so a crossing
in a production build is silent until the card faults. This candidate is **not** fixed here (it needs the card to
confirm and a quiet-gate change that risks refusals); the fix for candidate 1 turns the resulting fault into a named
refusal regardless of which array trailed. Run one card pass with `SAGUARO_DEBUG_SLOT_GUARD=1` (step 4) to see whether
the loan/give-way crossing fires.

## Step 2 - the same paths on CUDA: is anything HIP-only?

The candidate-1 overrun is **host-side indexing arithmetic, not a HIP-only code path** - it is present on CUDA too.
What differs is the **severity and the timing**, which is why mangonel/Paul run the same paths without a dead card:

- **Fault severity (the key difference).** On ROCm/RDNA4 a kernel read of an unmapped VMM address is a GPU page fault
  that **wedged the device** - the card was unusable for any HIP program until a reboot (the log). On CUDA the same
  read of a reserved-but-unmapped VA range is an "illegal memory access" that tears down the **process context**, not
  the card; the engine restarts and the next run looks clean. The bug is the same; CUDA survives it, RDNA4 does not.
  This is why a CUDA-only triage (mangonel/Paul) would not have found it.
- **VMM chunk granularity is the same on both.** gfx1201 reports a 4 KiB minimum but the elastic range works in 2 MiB
  chunks "like CUDA's" (`engines/qfn/src/core/vmm.cpp:320`), so the mapped-prefix bookkeeping - and therefore the
  desync window - is not granularity-driven differently on HIP.
- **Wavefront 32 vs 64.** Not implicated: the bound is decided on the host before any launch, and the window kernels
  use width-32 shuffles at `blockDim` 256 (e.g. `engines/qfn/src/kernels/cuda/native_rope.cu:92`), which is correct on
  wave32 RDNA4. Nothing in the candidate paths assumes wave64.
- **`hipMemcpyAsync` ordering / stream-event semantics.** The one ROCm-7.1-specific hazard in this area - a plain
  `hipMemcpy`/`hipMemset` from any thread while any thread captures, which ROCm <= 7.1 turns into a failed capture
  (`CHECK_STREAM_CAPTURING`) - was already closed by `legacy_copy`/`legacy_memset` (commit `d077a3aa4e`, mortar runs
  ROCm 7.1). It is a capture-invalidation fault, not this launch fault, and it is fixed.
- **A gfx12 kernel-table row.** No gfx12-specific row in the candidate paths is implicated; the gfx12 specialisations
  found (`prefill_gfx12_16k`, `decode_defaults_arch_ok`, the `SAGUARO_SCORES_THREAD` four-lanes scorer at
  `engines/qfn/src/kernels/cuda/qsa_select.cu:2246`) are performance routes, not bounds. The `SAGUARO_SCORES_THREAD`
  scorer is the one the log's "qsa exact thread" lines name; it reads the same `cell_scores` scratch under the same
  `n_bid` guard.

Conclusion: the fix is backend-neutral (it tightens a host-side bound); it removes a fault CUDA already tolerated and
RDNA4 could not.

## Step 3 - the reproducer, the fix, and the test

**The fix** (commit `5a6ade5747`): the batch window's row is now bounded by the **smaller** of the slot's K/V ring
(`slot_cells`) and the session's `session_backed_cells` - the fewest cells **all** of the arrays a streamed window
indexes by the cell (follow page table + pooled keys, RoPE rows, host copy) are mapped for at once. This is the same
bound the solo read path runs inside.

- `engines/qfn/include/strata/core/batch_rows.hpp`: new pure `batch_row_bound(slot_cells, session_backed)` (the
  indexing math, header-only so a CPU test pins it) - `slot_cells < 0` (a session backed whole) stays `-1`; otherwise
  `min(slot_cells, session_backed)`. `<algorithm>` added.
- `engines/qfn/src/core/verify.cpp` (`stage_batch`, now `:4769`): `backed[t] = batch_row_bound(sx.slot_cells,
  session_backed_cells(sx))` instead of `sx.slot_cells` alone. A healthy slot has the two equal, so the bound is
  **unchanged** there (no false refusal, no behaviour change); a ring grown past a lagging follow/rope/host prefix is
  now **refused by name** - "a row reads past its slot's backed cells" (`verify.cpp:4774`) - instead of faulting the
  card.
- `engines/qfn/tests/core/batch_rows_test.cpp`: pins `batch_row_bound` and the exact 226K row set - the ring alone
  (233472) lets cells 226270..226272 through, the narrowed bound (196608, the staging-loan size the log names)
  refuses them, and the row at the first unbacked cell is the one flagged.

**Why this is the right scope.** The guard already existed (P124w) and already refused rather than grew; the fix only
widens what it checks against, matching the solo path. It converts a card-killing fault into a named, recoverable
window refusal. The **root desync** - which trim / give-way pulls a follow/rope/host prefix back below the ring - is
not pinned to a single line here (candidates 2 and 5); the guard catches the consequence whichever array trailed. That
is left as an open question for the manager's card data.

**Tests run (CPU only, one at a time):**

- `batch_rows_test` built standalone (`g++ -std=c++20 -Wall -Wextra -Iinclude`, from `engines/qfn`) -> rc 0, zero
  warnings; run -> `batch_rows_test: ok`, exit 0.
- `batch_rows_test` via the CPU cmake build (`cmake -S engines/qfn -B scratch/hip-batch-fault-226k/cmake-cpu -G Ninja
  -DSAGUARO_ENABLE_CUDA=OFF -DSAGUARO_ENABLE_HIP=OFF -DSAGUARO_BUILD_TESTS=ON -DCMAKE_BUILD_TYPE=Release`, configure
  rc 0; `--target batch_rows_test` rc 0): `ctest -R "^batch_rows_test$"` -> **Test #71 Passed**, 100% (1/1).
- `engines/qfn/src/core/verify.cpp` `g++ -fsyntax-only -std=c++20 -Iinclude -I/usr/local/cuda/include ...` -> **rc 0**.
  `verify.cpp` is in `strata_engine`, which the CPU build does not compile (0 hits for it in the CPU `build.ninja`),
  so this syntax check against the CUDA headers is the validation available off-card; the real CUDA/HIP compile is the
  manager's.

No GPU binary was built or run. `serve/` was not touched, so `serve/qfn_engine.py` needs no regeneration (its
generator source and the extracted file are both untouched - `git status` shows only the three `engines/qfn` files).

## Step 4 - the card repro the manager runs on mortar (own copy on :8091)

The fault is a race; the log hit it ~7 minutes into a sustained batch. Run it under the manager's own test protocol
(a private copy on :8091) so production is not touched.

**Builds.** From this tree, two engine binaries: the fix (`HEAD`, includes `5a6ade5747`) and the parent
(`HEAD~1`, without it). Build both for HIP/gfx1201 (the manager's ROCm 7.1 toolchain).

**Setup.** Start the private copy with the `ref/mortar-config.json` arguments (`--batch 2`, `--max-context 1048576`,
`--kv int8`, `--kv-resident 32768`, `--vram-reserve-mib 3072`, expert cache `auto`, the `SAGUARO_ELASTIC_SLOTS*`
env), pointing at the build under test, on :8091.

**Drive two concurrent conversations** (`--batch 2`):

1. **The long one (slot 1).** Pre-read a ~12K-token session from disk (as the log does), then grow it past 226K cells
   - a long generation or successive turns until its slot decodes at ~226-233K cells (the elastic slot grows through
   226270 -> 233472).
2. **The wide one (slot 0).** While the long one decodes, send a ~60K-token prompt read beside it, so the prompt path's
   K/V staging takes an expert-cache loan (the log's 376 slots, chunk 256, 196608 cells).

**Interleave and repeat** (the race needs the loan landing while the 226K slot's window is in flight); give it several
minutes per pass. Watch the engine log.

**Pass check.**

- **Without the fix** (expected to reproduce): `batch window on CUDA0 layers [...]: slot N cells ... backed .../...
  failed to launch (unspecified launch failure)`, then `dequant launch: unspecified launch failure`, then
  `FATAL signal 11`, engine `exit code -11`, and the card unusable for any HIP program until a reboot.
- **With the fix** (must hold): **no** "unspecified launch failure", **no** signal 11, **no** `exit -11`; the engine
  survives and the card stays usable (the engine's next start, or a trivial HIP program, runs after the pass). Either
  the decode is clean (the arrays stayed in sync - the guard is a no-op) or the window is **refused by name**:
  `saguaro verify: batch window ...: a row reads past its slot's backed cells (verify: slot N row at cell M reads past
  the K cells backed for it)`. A named refusal is the fix working; a launch failure is the fix not covering the case.
- **No regression:** a single long conversation (no concurrent 60K read) decodes past 226K unchanged on the fix build -
  the guard must be a no-op when the arrays are in sync.
- **Optional, to localise the desync:** one pass on the fix build with `SAGUARO_DEBUG_SLOT_GUARD=1` - it aborts and
  names any give-way/loan crossing (candidate 5), which says whether the loan/give-way race or a plain trim lag is the
  trigger.

## Files changed

- `engines/qfn/include/strata/core/batch_rows.hpp` - `batch_row_bound` + `<algorithm>` (commit `5a6ade5747`).
- `engines/qfn/src/core/verify.cpp` - `stage_batch` bounds each row by `batch_row_bound(slot_cells,
  session_backed_cells)` (commit `5a6ade5747`).
- `engines/qfn/tests/core/batch_rows_test.cpp` - pins the bound and the 226K row set (commit `5a6ade5747`).
- `REPORT-hip-batch-fault-226k.md` - this report (next commit).

## GPU tests left to the manager (none run here)

1. The step-4 card repro on mortar's gfx1201, with and without the fix (the pass check above).
2. A real HIP/ROCm-7.1 compile of `verify.cpp` and the engine (only `g++ -fsyntax-only` against the CUDA headers was
   possible off-card), and a CUDA compile for parity.
3. The existing GPU parity/regression set to confirm no change to healthy decode: `verify_parity`,
   `verify_batch_parity`, `kv_stream_parity`, `kv_window_parity`, `qsa_scores_parity` / `qsa_scores_gfx1100_parity`,
   `rope_parity` - the fix only widens a refusal bound, so these should be byte-identical.
4. A single-conversation decode past 226K on the fix build (the no-false-refusal check).

## Open questions

1. **The root desync is not pinned to one line.** The fix catches the consequence (a window reading past any array's
   mapped prefix) whichever of the follow pool / RoPE rows / host copy trailed the ring. Which trim or give-way pulls
   one back below `slot_cells` - and whether candidate 5's loan/give-way crossing is the trigger - needs the manager's
   card data (the `SAGUARO_DEBUG_SLOT_GUARD=1` pass and the `SAGUARO_DEBUG_VA` op lines would say).
2. **The block-score scratch is outside the bound.** It relies on the scorers' `n_bid` guard
   (`qsa_select.cu:90`/`:129`) and is not in `session_backed_cells`. If a stale `n_bid` ever reaches a scorer, the
   scratch (`layer.cpp:3747`) is the next place to look; consider folding its backed prefix into the bound if the card
   data points there.
3. **Refusal vs regrow.** The guard refuses a window whose row is past a trailing array; the conversation then ends or
   retries rather than regrowing the lagging array. If the manager would rather the slot regrow the trailing array and
   continue, that is a grow-path change beyond this hotfix's scope.
4. **The sticky-error teardown.** The `dequant_bf16.cu:394` `exit(1)` on a failed launch is what turned the fault into
   the signal-11 teardown in the log. It is correct behaviour for a sticky error, but if the manager wants the engine
   to survive a first fault for forensics, that `exit(1)` is the place (left untouched - it is a deliberate hard stop).

## Rules checked

- **No GPU run.** No CUDA/HIP test binary, no engine, no `nvidia-smi` load. GPU code was syntax-checked
  (`g++ -fsyntax-only`) and the CPU build configured/built; the only binary run was the CPU-only `batch_rows_test`.
- **Worktree boundary held.** Every read/write is a relative path inside the worktree; temp files and command output
  are under `scratch/hip-batch-fault-226k/`. No `/tmp`, no `/opt/llm`, no other `/data/llm` data folder was read,
  listed or written. The one out-of-worktree path touched is the **toolchain's own system include**
  (`/usr/local/cuda/include`, for the `verify.cpp` syntax check and the CPU build's standard headers) - a compiler
  include, not data; `git`'s shared `.git` metadata is the repo's own.
- **Relative paths only; no `cd ..`; no `git stash`; no `pkill -f`/`pgrep -f`.** One disclosed deviation: the first
  standalone compile used `cd engines/qfn && ...` (a worktree subdirectory, no escape); the `workdir` parameter was
  used for every command after that.
- **Test modules.** Only the test the plan's fix names (`batch_rows_test`) was run, one at a time (standalone, then
  via ctest).
- **`serve/qfn_engine.py` not hand-edited.** `serve/` was not touched at all; no `server.py` change, so
  `tools/saguaro/extract_qfn_engine.py` was not needed and the extracted file is untouched.
- **Commits.** One commit after the code step (`5a6ade5747`, the three `engines/qfn` files, named paths, never
  `git add -A`); this report is force-added past the shared `info/exclude` (`REPORT-*.md`) the house way. No
  `Co-Authored-By`, `Claude-Session` or `Assisted-by` lines.
- **Unattended.** No question was asked; every plan step was carried through to the committed report.