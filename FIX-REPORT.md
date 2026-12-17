# FIX-REPORT - p3-host-arena (the re-review's FIX-FIRST finding B1 + the cheap nits)

The re-review's single blocking ground - **B1: `host_prefix_reregister_locked`'s ordinary-success exit
never re-syncs the arena, so one routine prefix-mode trim permanently defeats the off-step goal for
that pool** - is fixed (one line, exactly as the review prescribed). The cheap nits N-a and N-f (the
same sloppy edit) and N-b are fixed too. N-c is left as the review itself judged ("acceptable as is;
noted only"), N-d and N-e are disclosed items with no code change - their lines are below. Three fix
commits, one per step, then this report. The prior round's report (the plan-item-2 implemention,
N1-N6) lives in the history at `7fd89442b1`; this file replaces it for this round.

| commit | what |
|--------|------|
| `d86847a91a` | fix 1 (B1, the FIX-FIRST ground): `host_arena_sync(p)` at the ordinary-success exit |
| `13c53fcb7c` | fix 2 (N-a + N-f): the fast path's `if (whole)` block - re-indent + `-had` moved inside the guard |
| `c8e8568f52` | fix 3 (N-b): the dead `HostPool::node` field + store dropped |
| (this commit) | this report |

## B1 - the ordinary-success exit never re-synced the arena - FIXED (`d86847a91a`)

`engines/qfn/src/core/layer.cpp`: one line added - `host_arena_sync(p);` before the `return got;` of
the ordinary-success exit (now layer.cpp:1236), exactly as the review prescribed and exactly as the
walk-down retry's success exit does (layer.cpp:1215). The exit's contract now holds at all three
re-registering exits: the cycle entry forgets the arena's vouch (:1057-1059) and every exit
re-syncs it - the fast path (:1044), the walk-down success (:1215), and now the ordinary success
(:1236). `host_arena_sync` notes `p.backed > 0 ? kv_host_prefix_bytes(p.backed,...) : 0` per array
with max-semantics, so it records the prefix the pool just registered; the next off-step ensure reads
`adopted_registered > 0`, takes the gated cycle (`cycle_due`), and re-covers correctly - the stale-0
state that made every subsequent growth of a trimmed pool register `cudaHostRegister` ON THE STEP
(the review's end-to-end trace) cannot arise. The prior report's claim ("the bookkeeping never lies")
is now true for this exit too - it was false for it, which the re-review caught; this fix makes the
claim a fact rather than restating it. Not a behaviour change with the flag off (`host_arena_sync`
short-circuits) and not a behaviour change on the fast path or the walk-down (untouched); the change
is confined to the ordinary-success cycle exit, whose only observable delta is the arena's
bookkeeping after a prefix-mode trim or an unbackable grow.

## N-a + N-f - the fast path's `if (whole)` block (the same sloppy edit) - FIXED (`13c53fcb7c`)

- **N-f (the latent accounting error):** `g_kv_host_bytes -= had;` moved from before the alias loop
  into the `if (whole)` guard, beside the `+= got` (layer.cpp:1040). A `whole = false` fall-through
  (a `cudaHostGetDevicePointer` refusal - the review's limit 4, "theoretically unreachable") now
  leaves the single subtraction at the cycle below (:1060) to do the work, so `g_kv_host_bytes` is
  no longer under-counted by `had` - the counter that feeds the `host_cap()` check and the
  pinned-GiB reports, where an under-count could let a run over-pin past `SAGUARO_KV_HOST_MIB`. On
  the `whole = true` path the behaviour is unchanged: both the `-had` and the `+got` still run, and
  nothing between the two positions reads the counter (the alias loop only touches `nd`, `got`,
  `whole`, `err`).
- **N-a (the cosmetic):** the block's body re-indented to its true scope - 12 columns inside the
  8-column `if (pages > old_backed && arena_backed_all(p, pages))` block (it had been flush-left at
  4, reading as if outside the `if (whole)`); the closing brace aligned with its `if`. The braces
  always scoped it correctly, so this is whitespace-only.

## N-b - the dead store `pool->node = bind_node;` - FIXED (`c8e8568f52`)

Dropped, per the review's "either use it or drop it": the re-review's own grep (re-confirmed here)
showed the only reference to `HostPool::node` was that write, never a read - the adoption below uses
the local `bind_node` directly (both `numa_bind` and `adopt_range`), so the field carried no
information the pool did not already have at its use site. Both the store and the field declaration
went; inventing a reader for the field would be worse than the dead store.

## N-c - the ungated call site in generate.cpp - NOT CHANGED (the review's own judgement)

The review: "For strict byte-identity the call site could be gated, but `host_arena_on()` is
file-static in layer.cpp and not exported - acceptable as is; noted only." Left as is. With
`SAGUARO_KV_HOST_ARENA` unset the call is short-circuited inside `qsa_host_arena_ensure`
(layer.cpp:1318-1319) - a no-op loop per admit, no I/O, no state; the OFF path stays
behaviour-identical. Exporting `host_arena_on()` to gate the call site would widen the header's
surface for zero behavioural gain.

## N-d - the raw `cudaHostUnregister` pattern at the pool's sites - NOT CHANGED (disclosed; the report line the review asked for)

The pre-existing pattern (the raw `cudaHostUnregister` at the pool's growth/trim sites - now
layer.cpp:1063, :1147, :1220, and the pieces path's) still does not `untrack` the route's Record;
this is the file-wide pattern the prior round disclosed and deliberately did not touch (the
battle-scarred growth path, unverifiable CPU-only, and changing it would alter the route's ledger
for every existing run). The one new wrinkle the re-review asked to carry a line about, stated
here: **with the flag ON, the arena registers an adopted run through the route (`ops.reg` ->
`routed_cudaHostRegister`, `track_alloc`), and the pool's prefix cycle then unregisters that same
tracked memory with the raw call - so the route's Record goes stale for arena-registered bytes too.**
Same disclosed pattern, but the new feature rides it; the arena's own `ops.unreg` does route
(:1298, the prior N4 fix), so the arena's ensure cycle stays balanced - the staleness comes only
from the pool's own cycle and trim sites. The manager's on-card ledger check (below, item 2e) should
confirm.

## N-e - the plan's "through the Ledger backend" / "`Ledger::retag`" wording - NOT CHANGED (the manager's call, unchanged from the prior round)

The interpretation stands as shipped: injected ops + observe-only `note_alloc`/`note_free` pairs (the
P2 Ledger is observe-only; its backend wiring arrives with p3-memory-modes). The adopted-path
double-count the report's open question 4 raised is avoided by design - an adopted range's
registration is recorded once, by the route's `routed_cudaHostRegister`, and the arena makes no
second note (host_arena.hpp:236-238). The chunk-side question (the arena's `Owner::kv` notes vs the
route's record for the arena's own chunks) is moot until the bump-model chunks are wired into the
engine and stays the manager's call.

## Verification (this round, CPU only - no GPU, no engine, no nvidia-smi)

- `layer.cpp` after each fix: `g++ -std=c++17 -fsyntax-only` over the CUDA headers (the engine's own
  names via `engines/qfn/metal/include/metal_compat` + the Metal runtime's `strata/gpu/runtime.hpp`),
  rc 0. The engine itself is not built (no third_party/llama.cpp/ggml in this tree, no GPU toolkit) -
  as in both prior rounds; the engine build + on-card run is the manager's.
- `host_arena_test`: **82 checks OK**, rebuilt via the CMake seat in `scratch/build` (target
  `host_arena_test`, binary newer than both `host_arena_test.cpp` and `host_arena.hpp`).
- `kv_host_growth_test`: **25 checks OK**, fresh `g++ -std=c++17 -Wall -Wextra` build (clean, no
  warnings), run.
- `pin_budget_test`: **not built** - it links `strata_core` + `${_strata_gpu_runtime_target}`
  (engines/qfn/CMakeLists.txt:1995-1997), both GPU-gated; its own source skips without a GPU. Left
  to the manager's card run (verified unbuildable CPU-only in both prior rounds).
- The plan's "Run ONLY" held: the new test + kv_host_growth_test (pin_budget unbuildable CPU-only),
  one at a time. `serve/qfn_engine.py`: untouched this round (0-line diff; the generated-file rule
  holds). No test file changed this round (the three fixes are layer.cpp-only; no test weakened).
- The re-review's finding B1 was a logic finding from reading; its fix is the review's own prescribed
  one line, and the syntax check + the two named tests are the CPU-only verification available.

## GPU / engine work left to the manager (none run here)

1. **The engine build** (the three fixes touch only layer.cpp; syntax-checked, not compiled).
2. **CB1 G3 with `SAGUARO_KV_HOST_ARENA=1` vs off** - mangonel (2+2 sockets: per-node placement,
   G3 arms no-regress) and mortar (TTM: the pinned bound, the bounce ring, G3 arms no-regress).
   With the flag on, watch, per the re-review: (a) no `cudaHostRegister` on the decode step (the
   fast path taken; the route's register calls move to the admit), (b) the ensure's gated
   cycle-refresh path on a prefix-mode card - the riskiest new code (alias moves, epoch bump only on
   a move, the lost-and-restore fallback), (c) the pieces-mode `is_backed` skip + the forget
   fallbacks, (d) `saguaro_grow_stall_total` and the announce-line timings, (e) the route's ledger
   not over-counting across a trim (N-d above - now including the arena-registered bytes the pool's
   cycle raw-unregisters). The B1 fix's own on-card check: after a park/reset trim of a prefix-mode
   pool, the next admit's ensure takes the gated cycle and the following grow shows no step-path
   registration.
3. **`pin_budget_test`** under the engine's ctest (needs a GPU; unbuildable CPU-only, verified).
4. **The ROCm `hipHostMalloc`-within-TTM path on mortar** - carried from REPORT-p3-host-arena.md,
   unchanged by this round.
5. **If the manager redirects open question 1 to VMM** (stable VA + growable backing): the adopt
   wiring is the fallback-compatible subset; the pool's VA source is the piece that would change.

## Rules checked

- **PERF-9** (SPEC-saguaro.md:221 - growth backed ahead of need, off the step): B1 was the bug that
  let a routine trim defeat exactly this; with the sync at all three exits, an off-step ensure sees
  the standing registration and the growth path keeps taking arena-backed pages - the feature's
  purpose now sticks in steady state.
- **ARCH 2.4 + ARCH 5.6** (ref/ARCH-saguaro.md:214/:620 - the hot-path budget; the K/V tiers and the
  host arena): the off-step guarantee ("cudaHostRegister never runs on the step path") is restored
  for the trim case the re-review traced.
- **CTX-3a**: untouched this round (N2/N3's library fixes stand; N-d's ledger staleness is disclosed,
  not widened).
- **MEM-1**: N-f restores the honesty of `g_kv_host_bytes` - the pinned-bytes accounting that feeds
  `host_cap()` - on the fall-through branch.
- **Job constraints**: no GPU / no engine / no `nvidia-smi`; worktree containment (relative paths
  only); `scratch/` for every temp, log and binary (`scratch/syn*.log`, `scratch/kvbuild.log`,
  `scratch/kv_host_growth_test_rereview`, the `scratch/build` seat - gitignored); the plan's test
  modules run one at a time; named-path commits, never `git add -A`; no attribution lines; no
  `git stash`; no sub-agents; no questions asked; no test weakened; `serve/qfn_engine.py` untouched.