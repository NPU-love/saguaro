VERDICT: FIX-FIRST

# REVIEW-RESULT - p3-host-arena (1.4 P3 item 7): the HostArena per NUMA node (re-review after the fixes)

Read-only review of `git diff bcd95ddcbc54fccfb97f88c226f8a827bbb9d2b7..HEAD` (8 commits: the four
originals `70d6a74f31`/`953b1177c9`/`a5c7e03ad2`/`4bd80c73ce`, the prior review `4a296ca028`, and the
three fix commits `680d37727e`/`bb7619e647`/`2f22110687` + the fix report `7fd89442b1`) against
PLAN-p3-host-arena.md, REPORT-p3-host-arena.md and FIX-REPORT.md. Base verified: `bcd95ddcbc` is the
int-p3a tip. This re-reviews the state AFTER the prior FIX-FIRST (plan item 2 missing) was answered.

## Verdict, in one paragraph

The prior review's single blocking ground - **plan item 2 (the growth-path rewiring) missing /
deferred** - is **resolved**: item 2 is now implemented in the adopt model across `680d37727e` (the
arena's adopted-range API), `bb7619e647` (layer.cpp's growth path takes its pages from the arena) and
`2f22110687` (the `ensure_ahead` call at `slot_admit_fit`'s tail, generate.cpp:18556-18562, the
~G:18556 the plan names). Every plan item is present; no test was weakened; the feature-OFF paths are
behaviour-identical; `serve/qfn_engine.py` is untouched; locks/threads/stdout are clean; no
outside-repo paths, no secrets. **The verdict is nevertheless FIX-FIRST on one new correctness bug
(B1 below)**: `host_prefix_reregister_locked`'s ordinary-success exit does not re-sync the arena's
bookkeeping, which - once *any* routine prefix-mode trim or overshoot grow happens - silently and
permanently defeats this feature's entire purpose (PERF-9 / ARCH 2.4: "cudaHostRegister never runs on
the step path") for that pool, and contradicts both the function's own stated invariant and the
FIX-REPORT's explicit claim that "the bookkeeping never lies". It is a one-line fix. This is a
correctness FIX-FIRST, not a missing-plan-item one: the plan conformance table below is all-done.

## What changed since the prior review (the fixes, verified)

- `680d37727e` - the arena's adopted-range API (`adopt_range`, `ensure_ahead`'s two range shapes,
  `is_backed`, `note_registered`/`forget_registration`, `adopted_registered`, `RangeEnsure`) + the
  prior nits N1 (node<0 served), N2 (pageable recorded under `host_pageable`), N3 (one bounce ring
  per node), N5 (dedicated mode enforced by the arena). Test 35 -> 82 checks.
- `bb7619e647` - layer.cpp: `host_pool_make` adopts the pool's array runs; the prefix fast path takes
  an arena-backed growth without (un)registering; the cycle forgets/re-syncs the arena around the
  pool's own (un)register; the pieces loop skips an arena-held piece; the accessor's `ops.unreg` now
  routes (prior N4, for the arena). Gated on `SAGUARO_KV_HOST_ARENA` (opt-in).
- `2f22110687` - session.hpp/cpp + generate.cpp: `session_host_arena_ensure` / `qsa_host_arena_ensure`
  run at `slot_admit_fit`'s tail for the admitted slot on every card, `cells = upto + eslot_step`.
- `7fd89442b1` - FIX-REPORT.md + the `SAGUARO_KV_HOST_ARENA` row in docs/design/kv-vram-elastic.md.

## Findings

### Blocking (the FIX-FIRST ground)

- **B1 - the ordinary-success exit of `host_prefix_reregister_locked` never re-syncs the arena, so one
  routine trim permanently defeats the feature for that pool.** engines/qfn/src/core/layer.cpp.
  - The function's contract is that the cycle's entry forgets the arena's vouch
    (`forget_registration`, layer.cpp:1059-1061) and "whatever stands is re-synced by
    `host_arena_sync` at every exit" (layer.cpp:1057-1058). Two of the three re-registering exits
    honour that: the arena-backed fast path (`host_arena_sync`, layer.cpp:1046) and the walk-down
    retry's success (`host_arena_sync`, layer.cpp:1217). **The ordinary-success exit - the common
    case, where the pool's own re-registration of the new prefix simply succeeds - does not**
    (layer.cpp:1232-1244: `p.d = nd; p.backed = pages; ... return got;`, no `host_arena_sync`). The
    arena's `registered` for the run is therefore left at 0 while the pool has in fact registered
    `[base, base + kv_host_prefix_bytes(pages,...))`.
  - It is reached on every routine path: a prefix-mode **trim** (`qsa_host_trim` ->
    `host_prefix_reregister_locked(p, keep, ...)` with `keep < p.backed`, layer.cpp:1636 - trims run on
    every park/reset/idle), and any **grow the arena cannot fully back** (overshoot, or the first grow
    before any ensure: `arena_backed_all` false -> the cycle -> ordinary success, layer.cpp:1476/1487).
  - Consequence, traced end to end: with `registered` stale at 0, the next off-step ensure reads
    `adopted_registered == 0` (layer.cpp:1329), so `cycle_due` stays false and it takes the ungated
    fresh-registration branch (`ensure_ahead` grain==0, `registered == 0`, host_arena.hpp:311-314) ->
    `ops_.reg` = `routed_cudaHostRegister` = a thin `::cudaHostRegister` wrapper (mem_route.hpp:314-315)
    over `[base, base+target)` which **overlaps the pool's standing registration and is refused**;
    `registered` stays 0. The next grow's `arena_backed_all`/`is_backed` (host_arena.hpp:337-348)
    answers false, so the grow takes the cycle and registers **on the step** - and leaves `registered`
    at 0 again. There is no recovery in steady state (the gated cycle path needs `was > 0`; the
    walk-down sync needs a refused registration first). Net: **after any trim, every subsequent growth
    of that pool runs `cudaHostRegister` on the decode step** - exactly what plan item 2, PERF-9
    (SPEC-saguaro.md:221, "growth is backed ahead of need, off the step") and ARCH 2.4 exist to
    eliminate. Pieces mode is unaffected by contrast because its grow re-notes the prefix
    (`note_registered`, layer.cpp:1583-1585) and self-heals; prefix mode lacks that line.
  - The FIX-REPORT states the opposite as a done fact: "every cycle entry forgets the arena's vouch
    and every exit re-syncs it (`host_arena_sync` -> `note_registered`), so the bookkeeping never
    lies" (FIX-REPORT.md, B1 section). That claim is false for this exit, and the report's disclosed
    limits (overshoot "falls back ... for the overshoot"; pieces-mode best-effort) do not cover the
    prefix-mode trim case.
  - Not a safety bug: `is_backed` is conservative (false when `registered == 0`), so the growth path
    never skips a registration it should - the fallback is today's correct behaviour, and no DMA to
    unregistered memory can occur. The damage is that the feature's off-step optimisation does not
    stick, plus a report claim that is not true.
  - **Fix (one line):** add `host_arena_sync(p);` before the `return got;` at layer.cpp:1244, exactly
    as the walk-down exit does at layer.cpp:1217 (`host_arena_sync` notes
    `p.backed > 0 ? kv_host_prefix_bytes(p.backed,...) : 0` per array, max-semantics, so it records the
    prefix the pool just registered). With it, the next ensure sees `was > 0`, takes the gated cycle,
    and re-covers correctly.

### Non-blocking (nits and disclosed items - none blocks the merge on its own)

- **N-a (cosmetic).** layer.cpp:1039-1056 - the body of the fast path's `if (whole) {` block is
  under-indented (4 columns, flush-left) inside an 8-column block. Syntactically fine (braces scope
  it), but it reads as if it were outside the `if`. Re-indent to match. (N-a and N-f are the same
  sloppy edit; fix them together.)
- **N-f (latent accounting error, same block as N-a).** layer.cpp:1019 - the fast path's
  `g_kv_host_bytes -= had;` sits **outside** the `if (whole)` guard (it runs as soon as
  `pages > old_backed && arena_backed_all` passes, before the `cudaHostGetDevicePointer` loop decides
  `whole`). If `whole` ends up false (a `GetDevicePointer` refusal), control falls through to the
  cycle, which subtracts the same `had` **again** (layer.cpp:1062) - so `g_kv_host_bytes` is
  under-counted by `had`, which feeds the `host_cap()` check (layer.cpp:1461/1528) and the pinned-GiB
  reports; an under-count can let a run over-pin past `SAGUARO_KV_HOST_MIB`. The path is one the
  FIX-REPORT calls unreachable ("the cycle's alias refresh assumes `cudaHostGetDevicePointer` succeeds
  on registered memory ... theoretically unreachable", limit 4), and reaching it also needs the arena's
  `registered` to be too high (B1 makes it too *low*, so B1 cannot trigger it) - so it is latent, not
  live. But it is a real wrong-accounting branch in the new code: move the `-had` inside `if (whole)`
  (beside the `+= got` at layer.cpp:1042) so the fall-through leaves the single subtraction at
  layer.cpp:1062 to do the work.
- **N-b (dead store).** layer.cpp:891 - `pool->node = bind_node;` writes a new `HostPool::node` field
  that is never read anywhere (grep: the only `.node`/`->node` hit on the pool is this write; the
  adoption at layer.cpp:900-901 uses the local `bind_node`). Harmless; either use it or drop it.
- **N-c (feature-OFF call site).** generate.cpp:18561-18562 calls `session_host_arena_ensure`
  unconditionally; when `SAGUARO_KV_HOST_ARENA` is unset the work is short-circuited inside
  `qsa_host_arena_ensure` (layer.cpp:1319-1320), so the OFF path is behaviour-identical (a no-op loop
  per admit, no I/O, no state). For strict byte-identity the call site could be gated, but
  `host_arena_on()` is file-static in layer.cpp and not exported - acceptable as is; noted only.
- **N-d (disclosed, prior N4).** The pool's own growth/trim sites still call the raw
  `cudaHostUnregister` (e.g. layer.cpp:1065, :1547, :1595), which does not `untrack` the route's
  Record, so the route's ledger over-counts pinned host bytes across a trim - the pre-existing pattern
  the prior review flagged and FIX-REPORT discloses ("not a new deviation"). The arena's own
  `ops.unreg` is now routed (layer.cpp:1299, prior N4 fixed for the arena) and the arena's ensure cycle
  unregisters through it (balanced). One new wrinkle worth a line in the report: with the flag ON, the
  arena registers an adopted run through the route (`track_alloc`, mem_route.hpp:316-322) and the
  pool's prefix cycle then unregisters that same tracked memory with the raw call - so the route's
  Record goes stale for arena-registered bytes too. Same disclosed pattern, but the new feature rides
  it; the manager's ledger check on-card should confirm.
- **N-e (disclosed, prior N6 / open question 4).** The plan's "through the Ledger backend" /
  "`Ledger::retag`" wording is delivered as injected ops + observe-only `note_alloc`/`note_free` pairs
  (the P2 Ledger is observe-only; its backend wiring arrives with p3-memory-modes). The new adopted-path
  avoids the double-count the report's open question 4 raised: an adopted range's registration is
  recorded once, by the route's `routed_cudaHostRegister`, and the arena makes no second note
  (host_arena.hpp:236-238). The chunk-side question (the arena's `Owner::kv` notes vs the route's
  record for the arena's own chunks) is moot until the bump-model chunks are wired into the engine and
  stays the manager's call.

## Plan conformance

Every numbered item PLAN-p3-host-arena.md requires, plus its "Run ONLY" and report constraints. The
plan names no PLAN-UPDATE / RCA as binding (it cites other reports for context only).

| # | PLAN requirement | status |
|---|------------------|--------|
| 1 | `runtime/mem/include/saguaro/mem/host_arena.hpp`: 1 GiB chunks per NUMA node, allocated on that node, registered for DMA ahead of need; shared mode lazy (one chunk past the pre-grow watermark), dedicated mode all at load (a flag; p3-memory-modes sets it); growth = sub-allocation + `Ledger::retag` to `kv` + conv id; ROCm `hipHostMalloc` within the TTM limit, pageable + pinned bounce ring past it, logged once | done (`70d6a74f31`, `680d37727e`). Library delivered: per-node chunks, both modes (N5 enforced), sub-allocation + arena `retag`, TTM bound + per-node bounce ring (N3) + `host_pageable` split (N2), logged once. Disclosed interpretations: "through the Ledger backend"/`Ledger::retag` shipped as injected ops + observe-only notes (N6, manager's call); the ROCm `hipHostMalloc`-within-TTM path is engine/ops wiring left to the manager (no ROCm here) |
| 2 | layer.cpp's host growth takes pages from the arena instead of registering; the registration moves to `ensure_ahead()` run off the step (until p3-mem-thread-pregrow, at slot_admit_fit's tail ~G:18556) | done (`680d37727e`, `bb7619e647`, `2f22110687`) - this was the prior review's FIX-FIRST ground and is now implemented in the adopt model: `host_pool_make` adopts the runs, the growth path skips the registration the arena holds (`is_backed`), and `qsa_host_arena_ensure` runs at generate.cpp:18556-18562 inside `slot_admit_fit`. **Carries defect B1 above**, which once any prefix-mode trim occurs defeats the off-step goal for that pool; the plan's own "until then" (solo session keeps on-step growth until p3-mem-thread-pregrow) is disclosed and acceptable |
| 3 | CPU tests on gpu::fake (NUMA nodes + TTM cap): per-node placement, TTM bound, bounce past it, no register call inside `alloc` (count the fake's register calls) | done (`953b1177c9`, `680d37727e`). `runtime/mem/tests/host_arena_test.cpp`, 82 checks: per-node placement, TTM bound, bounce + logged once, `register_count()` unchanged across `alloc()`, plus the adopted-range API and N1/N2/N3/N5. Re-run in this review (see Verification) |
| - | "Run ONLY: the new tests + kv_host_growth_test, pin_budget tests" | done. This review ran `host_arena_test` (82 OK) and `kv_host_growth_test` (25 OK) one at a time; `pin_budget_test` cannot build CPU-only (links `strata_core` + the GPU runtime target, engines/qfn/CMakeLists.txt:1995-1997; its own source skips without a GPU, pin_budget_test.cpp:2,28) - a GPU test, left to the manager, as the plan's GPU-only constraint implies |
| - | REPORT-p3-host-arena.md with "Rules checked" + CB1 G3 rows for the manager (mangonel 2+2 sockets, mortar TTM) | done (`4bd80c73ce`; FIX-REPORT.md in `7fd89442b1`). Both carry "Rules checked" and the mangonel/mortar CB1 G3 rows; the FIX-REPORT adds the flag A/B + the cycle-refresh risk for the manager |

## Rules checked

Rules checked: CTX-3a (SPEC-saguaro.md:38 - per-NUMA-node capacity, pageable vs DMA-pinned separate, ROCm TTM `pages_limit`), MEM-1 (:49 - one ledger, owner tag + conv id, no raw allocation outside the backend), MEM-11 (:59 - dedicated mode, retag never unpin), PERF-9 (:221 - growth backed ahead of need, off the step; no ledger lock or device sync in steady state), VER-6 (:293 - this review's conformance pieces); ARCH 2.4 (ref/ARCH-saguaro.md:214 - hot-path budget) and ARCH 5.6 (:620 - K/V tiers and the host arena).

## Verification (this review, CPU only - no GPU, no engine, no nvidia-smi)

- `host_arena_test`: **82 checks OK**, rebuilt via the CMake seat in `scratch/build` (binary newer than
  both `host_arena_test.cpp` and `host_arena.hpp`), and rebuilt + re-run under
  `-fsanitize=address,undefined` (`ASAN_OPTIONS=detect_leaks=0`; gpu::fake intentionally leaks its
  `State`): 82 OK, no sanitizer report.
- `kv_host_growth_test`: **25 checks OK**, fresh `g++ -std=c++17 -Wall -Wextra` build (clean), run.
- `pin_budget_test`: **not built** - it links `strata_core` + `${_strata_gpu_runtime_target}`
  (engines/qfn/CMakeLists.txt:1996), both GPU-gated, and its source prints SKIP without a GPU
  (pin_budget_test.cpp:2,28). Left to the manager's card run, consistent with the plan.
- Engine files (`layer.cpp`, `session.cpp`, `generate.cpp`): **not built here** (no
  `third_party/llama.cpp`/ggml, no GPU toolkit). The coder and the prior review syntax-checked them
  (`g++ -fsyntax-only`, rc 0); B1 is a logic finding from reading, not a compile issue. The engine
  build + on-card run is the manager's.
- `serve/qfn_engine.py`: **0-line diff** (the generated-file rule holds; the generator route is absent
  from this tree by design).
- Scans: the code diff has no outside-repo paths and no secrets (the only "secret/path" grep hits are
  prose in the prior REVIEW-RESULT.md); no test weakened (`host_arena_test.cpp` is +406/-0 new,
  `kv_host_growth_test.cpp` is untouched, `gpu_fake` is +additive `register_count`); commits carry no
  attribution lines.
- `tools/review_lint.py`: OK (run on this file).

## GPU / engine work left to the manager (none run here)

1. **Fix B1** (the one-line `host_arena_sync` at layer.cpp:1244) before the on-card run - otherwise the
   A/B below will show registrations still on the step for any pool that has trimmed.
2. **The engine build + CB1 G3 with `SAGUARO_KV_HOST_ARENA=1` vs off** on mangonel (2+2 sockets:
   per-node placement, G3 arms no-regress) and mortar (TTM: the pinned bound, the bounce ring, G3 arms
   no-regress). With the flag on, watch: (a) no `cudaHostRegister` on the decode step (the fast path
   taken; the route's register calls move to the admit), (b) the ensure's gated cycle-refresh path on a
   prefix-mode card - the riskiest new code (alias moves, epoch bump only on a move, the lost-and-
   restore fallback), (c) the pieces-mode `is_backed` skip + the forget fallbacks, (d)
   `saguaro_grow_stall_total` and the announce-line timings, (e) the route's ledger not over-counting
   across a trim (N-d).
3. **`pin_budget_test`** under the engine's ctest (needs a GPU; unbuildable CPU-only, verified).
4. **The ROCm `hipHostMalloc`-within-TTM path on mortar** - the accessor's `ops.reg` routes through
   `mem_route`; on ROCm the plan wants `hipHostMalloc` within the TTM limit with the bounce ring past
   it (carried from REPORT-p3-host-arena.md, unchanged).
5. **If the manager redirects open question 1 to VMM** (stable VA + growable backing): the adopt wiring
   is the fallback-compatible subset; the pool's VA source is the piece that would change.