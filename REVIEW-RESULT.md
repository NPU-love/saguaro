VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT - p3-host-arena (1.4 P3 item 7): the HostArena per NUMA node (third review, after the B1 fixes)

Read-only review of `git diff bcd95ddcbc54fccfb97f88c226f8a827bbb9d2b7..HEAD` (14 commits: the four
originals `70d6a74f31`/`953b1177c9`/`a5c7e03ad2`/`4bd80c73ce`, the two prior reviews `4a296ca028`/
`e4be773292`, the item-2 implementation `680d37727e`/`bb7619e647`/`2f22110687` + its fix report
`7fd89442b1`, and this round's fixes `d86847a91a`/`13c53fcb7c`/`c8e8568f52` + the updated
FIX-REPORT.md `1f5e55626f`) against PLAN-p3-host-arena.md, REPORT-p3-host-arena.md and
FIX-REPORT.md. Base verified: `bcd95ddcbc` is the int-p3a tip.

## Verdict, in one paragraph

The prior review's single blocking ground - **B1: `host_prefix_reregister_locked`'s ordinary-success
exit never re-synced the arena** - is **fixed and verified** (`d86847a91a`: one line,
`host_arena_sync(p)` at layer.cpp:1236, exactly as prescribed). I re-traced the fix end to end
against the tree (below): with it, the invariant "the arena's recorded prefix reflects exactly what
stands" holds at every exit of the re-register cycle and every pool-side (un)registration site, the
stale-0 state that let a routine trim defeat the off-step goal permanently cannot arise, and the
FIX-REPORT's "the bookkeeping never lies" claim is now a fact for all three re-registering exits.
The cheap nits N-a + N-f (`13c53fcb7c`) and N-b (`c8e8568f52`) are fixed correctly; N-c is left as
the prior review itself judged ("acceptable as is; noted only"); N-d/N-e stay disclosed items with
no code change. Every plan item is present (item 2 included - it is implemented in the adopt model
with `qsa_host_arena_ensure` at the plan's ~G:18556, generate.cpp:18556-18562); no test was
weakened or turned from answered to refused; the feature-OFF paths are behaviour-identical;
`serve/qfn_engine.py` is untouched; locks/threads/stdout are clean; no outside-repo paths, no
secrets. **MERGE-WITH-NITS**: the remaining findings are one report-accuracy nit (O1), the three
carried disclosed items (N-c/N-d/N-e), and the inherent verification gap (O2 - the engine wiring
cannot be exercised CPU-only) - none blocks the merge on its own; the manager's on-card run is the
real verification and is listed below.

## The B1 fix, verified against the tree (not from the fix report's memory)

- The fix (`d86847a91a`): `host_arena_sync(p);` before the `return got;` of the ordinary-success
  exit (layer.cpp:1236). The three re-registering exits of `host_prefix_reregister_locked` now all
  re-sync: the arena-backed fast path (layer.cpp:1044), the walk-down retry's success
  (layer.cpp:1215), and the ordinary success (layer.cpp:1236). The two zero exits (`pages <= 0`,
  layer.cpp:1084-1091; the walk-down's total failure, layer.cpp:1224-1228) set `p.backed = 0` and
  need no sync: the cycle's entry already forgot the vouch (layer.cpp:1057-1059), so `registered`
  stays 0 - which is exactly "nothing stands". The invariant is complete.
- `host_arena_sync` (layer.cpp:846-851) notes `p.backed > 0 ? kv_host_prefix_bytes(p.backed,...) : 0`
  per array; `note_registered` is max-semantics clamped to the adopted extent (host_arena.hpp:355-361),
  so it records the prefix the pool just registered and can never lower a higher standing value.
- End-to-end trace of the prior review's B1 scenario, now fixed: prefix-mode trim to `keep` pages
  (`qsa_host_trim` -> `host_prefix_reregister_locked(p, keep, ...)`, layer.cpp:1635) -> the cycle's
  entry forgets -> the pool re-registers `prefix(keep)` -> the ordinary-success exit syncs -> the
  arena's `registered = prefix(keep)` > 0. The next off-step ensure reads `was > 0`
  (`adopted_registered`, layer.cpp:1328), `cycle_due` is true (layer.cpp:1329), and the gated cycle
  (layer.cpp:1350-1399: gate exclusive, device sync, `ensure_ahead`'s range cycle, alias refresh,
  epoch bump only on a move) re-covers the superset. The stale-0 -> ungated fresh-registration ->
  overlap-refusal -> on-step-every-grow cascade cannot arise.
- The same trace holds for an overshoot grow the arena cannot fully back (layer.cpp:1475/1486:
  `arena_backed_all` false -> the cycle -> ordinary success -> sync records the pool's own new
  prefix) and for the first grow before any ensure (registered 0 -> cycle -> sync).
- N-f (`13c53fcb7c`): `g_kv_host_bytes -= had;` moved inside the `if (whole)` guard beside the
  `+= got` (layer.cpp:1039-1040). A `whole = false` fall-through now leaves the single subtraction
  at the cycle (layer.cpp:1060) to do the work - no double subtraction, no under-count of the
  counter that feeds `host_cap()` (layer.cpp:1460) and the pinned-GiB reports. On the `whole = true`
  path nothing between the old and new position of `-had` reads the counter (the alias loop only
  touches `nd`/`got`/`whole`/`err`), so the behaviour there is unchanged. N-a: the block's body is
  re-indented to its true scope (whitespace-only). Both confined to the arena fast path, which
  requires `arena_backed_all` (layer.cpp:1016) - false with the flag off, so the OFF path is
  untouched.
- N-b (`c8e8568f52`): the dead `HostPool::node` field and its store dropped; my own grep re-confirms
  no remaining reference (the adoption at layer.cpp:896-899 uses the local `bind_node`).
- The fix commits touch only `engines/qfn/src/core/layer.cpp` (1/35/2 lines) - no test file, no
  generated file, nothing else.

## Findings

### Blocking

None.

### Nits (none blocks the merge on its own)

- **O1 (new, report accuracy).** FIX-REPORT.md:98 (and REPORT-p3-host-arena.md:97) justify the
  engine's non-build with "no third_party/llama.cpp/ggml in this tree" - but `third_party/ggml` and
  `engines/qfn/third_party/{ggml,ggml-tq}` ARE in this tree. The accurate reason is the absent GPU
  toolkit: no `nvcc`/`hipcc` here, and `strata_core` is CUDA/HIP-gated (engines/qfn/CMakeLists.txt:719),
  so the engine cannot build CPU-only regardless of ggml. The conclusion (engine build left to the
  manager) is unchanged; the wording should be corrected when the report is next touched.
- **N-c (carried, disclosed - the prior review's own judgement stands).** generate.cpp:18561-18562
  calls `session_host_arena_ensure` ungated; with `SAGUARO_KV_HOST_ARENA` unset the work
  short-circuits inside `qsa_host_arena_ensure` (layer.cpp:1318-1319) - a no-op loop per admit, no
  I/O, no state, behaviour-identical. `host_arena_on()` is file-static (anonymous namespace,
  layer.cpp:631-1272) and not exported; gating the call site would widen the header for zero
  behavioural gain. Noted only.
- **N-d (carried, disclosed).** The pool's own growth/trim sites still call the raw
  `cudaHostUnregister` (layer.cpp:1063/:1147/:1220, pieces path :1546/:1594), which does not
  `untrack` the route's Record - the pre-existing file-wide pattern (the route's ledger over-counts
  across a trim). The new wrinkle the prior review asked to carry a line about, now stated in
  FIX-REPORT.md:76-82: with the flag ON, the arena registers an adopted run through the route
  (`ops.reg` -> `routed_cudaHostRegister`, track_alloc) and the pool's prefix cycle then
  raw-unregisters that same tracked memory, so the route's Record goes stale for arena-registered
  bytes too. The arena's own `ops.unreg` does route (layer.cpp:1298), so the arena's ensure cycle
  stays balanced; the staleness comes only from the pool's sites. Accounting, not safety (the real
  pin state is correct). The manager's on-card ledger check (item 2e below) should confirm.
- **N-e (carried, disclosed - the manager's call).** The plan's "through the Ledger backend" /
  "`Ledger::retag`" wording is delivered as injected ops + observe-only `note_alloc`/`note_free`
  pairs (the P2 Ledger is observe-only; its backend wiring arrives with p3-memory-modes, which the
  plan itself names as the flag-setter). The adopted path avoids the report's open-question-4
  double-count by design: an adopted range's registration is recorded once, by the route, and the
  arena makes no second note (host_arena.hpp:236-238). The chunk-side question (the arena's
  `Owner::kv` notes vs the route's record for the arena's own 1 GiB chunks) is moot until the
  bump-model chunks are wired into the engine - no live double-count exists today.
- **O2 (disclosed, inherent - not a defect).** The engine wiring (layer.cpp/session.cpp/
  generate.cpp) is exercised by no test: the engine cannot build CPU-only here (O1's accurate
  reason), so the B1 fix and the whole adopt integration are verified by reading + syntax-check
  only. The arena library itself is genuinely tested (host_arena_test, 82 checks, incl. the
  adopted-range API, both range shapes, the cycle, note/forget, N1/N2/N3/N5) and the growth
  arithmetic by kv_host_growth_test (25 checks). The manager's on-card A/B below is the real
  verification; the plan's item 3 (CPU tests on gpu::fake) is delivered as written.

## Plan conformance

Every numbered item PLAN-p3-host-arena.md requires, plus its "Run ONLY" and report constraints. The
plan names no PLAN-UPDATE / RCA as binding (it cites other reports for context only).

| # | PLAN requirement | status |
|---|------------------|--------|
| 1 | `runtime/mem/include/saguaro/mem/host_arena.hpp`: 1 GiB chunks per NUMA node, allocated on that node, registered for DMA ahead of need; shared mode lazy (one chunk past the pre-grow watermark), dedicated mode all at load (a flag; p3-memory-modes sets it); growth = sub-allocation + `Ledger::retag` to `kv` + conv id; ROCm `hipHostMalloc` within the TTM limit, pageable + pinned bounce ring past it, logged once | done (`70d6a74f31`, `680d37727e`). Library delivered: per-node chunks, both modes (N5 enforced by the arena), sub-allocation + arena `retag`, TTM bound + per-node bounce ring (N3) + `host_pageable` split (N2), logged once. Disclosed interpretations (N-e): "through the Ledger backend"/`Ledger::retag` shipped as injected ops + observe-only notes (the manager's call); the ROCm `hipHostMalloc`-within-TTM wiring is engine/ops work left to the manager (no ROCm here) |
| 2 | layer.cpp's host growth takes pages from the arena instead of registering; the registration moves to `ensure_ahead()` run off the step (until p3-mem-thread-pregrow, at slot_admit_fit's tail ~G:18556) | done (`680d37727e`, `bb7619e647`, `2f22110687`; B1 fix `d86847a91a`). The adopt model: `host_pool_make` adopts the pool's array runs (layer.cpp:896-899), the growth path skips the registration the arena holds (prefix fast path layer.cpp:1016-1054; pieces `is_backed` skip layer.cpp:1532-1535), and `qsa_host_arena_ensure` runs at `slot_admit_fit`'s tail (generate.cpp:18556-18562, the ~G:18556 the plan names) with the same `kv_host_grow_pages` arithmetic `qsa_host_grow` will run (layer.cpp:1324 vs :1456). The prior review's B1 is fixed (verified above); the plan's own "until then" (solo session keeps on-step growth until p3-mem-thread-pregrow) is disclosed and acceptable |
| 3 | CPU tests on gpu::fake (NUMA nodes + TTM cap): per-node placement, TTM bound, bounce past it, no register call inside `alloc` (count the fake's register calls) | done (`953b1177c9`, `680d37727e`). `runtime/mem/tests/host_arena_test.cpp` (new, +406/-0), 82 checks: per-node placement (`host_node_of` read-back), TTM bound, bounce + logged once, `register_count()` unchanged across `alloc()` (the fake's new counter, incremented before the cap checks so refused registrations count too), dedicated mode, Ledger kv/conv rows + release + retag, the adopted-range API and N1/N2/N3/N5. Re-run in this review (below) |
| - | "Run ONLY: the new tests + kv_host_growth_test, pin_budget tests" | done. This review ran `host_arena_test` (82 OK) and `kv_host_growth_test` (25 OK) one at a time, both freshly built; `pin_budget_test` cannot build CPU-only (links `strata_core` + `${_strata_gpu_runtime_target}`, engines/qfn/CMakeLists.txt:719/:1995-1997, both GPU-gated; its own source prints SKIP without a GPU, pin_budget_test.cpp:2,28) - a GPU test, left to the manager, consistent with the job's GPU constraint |
| - | REPORT-p3-host-arena.md with "Rules checked" + CB1 G3 rows for the manager (mangonel 2+2 sockets, mortar TTM) | done (`4bd80c73ce`; FIX-REPORT.md in `7fd89442b1`/`1f5e55626f`). Both carry "Rules checked" and the mangonel/mortar CB1 G3 rows; the FIX-REPORT maps every prior finding to what changed or why not, with the B1 fix's own on-card check added |

No test changed from answered to refused/fails; no assertion weakened (`host_arena_test.cpp` is
new, `kv_host_growth_test.cpp` is 0-line, `gpu_fake` is additive `register_count`).

## Rules checked

Rules checked: CTX-3a (ref/SPEC-saguaro.md:38 - per-NUMA-node capacity, pageable vs DMA-pinned
separate, ROCm TTM `pages_limit`), MEM-1 (:49 - one ledger, owner tag + conv id, no raw allocation
outside the backend), MEM-11 (:59 - dedicated mode, retag never unpin), PERF-9 (:221 - growth backed
ahead of need, off the step; no ledger lock or device sync in steady state), VER-6 (:293 - this
review's conformance pieces); ARCH 2.4 (ref/ARCH-saguaro.md:214 - hot-path budget) and ARCH 5.6
(:620 - K/V tiers and the host arena).

## Verification (this review, CPU only - no GPU, no engine, no nvidia-smi)

- `host_arena_test`: **82 checks OK** - freshly compiled from the current sources
  (`g++ -std=c++20 -Wall -Wextra`, the CMake seat's own flags, against `libmaya_gpu_fake.a`), and
  the CMake target `host_arena_test` in `scratch/build` builds and passes (binary newer than both
  `host_arena_test.cpp` and `host_arena.hpp`).
- `kv_host_growth_test`: **25 checks OK** - fresh `g++ -std=c++17 -Wall -Wextra` build (clean, no
  warnings), run.
- `pin_budget_test`: **not built** - links `strata_core` + `${_strata_gpu_runtime_target}`
  (engines/qfn/CMakeLists.txt:1995-1997), both GPU-gated (strata_core itself is CUDA/HIP-gated at
  :719), and its source prints SKIP without a GPU (pin_budget_test.cpp:2,28). Left to the manager's
  card run, consistent with the plan.
- Engine files: `layer.cpp` `-fsyntax-only` rc 0 (`-std=c++17` over the metal_compat CUDA headers -
  my own run on the fixed tree), `session.cpp` rc 0 (same), `generate.cpp` rc 0 (`-std=c++20
  -DSTRATA_VERSION="0.0.0" -DCUDART_VERSION=12000`; the two errors my first run showed -
  `CUDART_VERSION` at :7947, `STRATA_VERSION` at :15993 - are pre-existing lines outside the diff,
  artifacts of the syntax-check environment, not the change). The engine itself is not built here
  (no `nvcc`/`hipcc`; strata_core is GPU-gated) - the build + on-card run is the manager's.
- `serve/qfn_engine.py`: **0-line diff** (the generated-file rule holds; no generated file is in the
  diff at all).
- Feature-OFF byte-identity: every new code path is gated on `host_arena_on()` (layer.cpp:826-832,
  read once) or `arena_backed_all` (false when off, :837): the adoption (layer.cpp:896), the fast
  path (:1016), the cycle's forget/sync (:1057-1059, :847), `host_unpin_locked`'s forget (:941),
  the pieces skip/note/forget (:1532/:1582/:1599), `qsa_host_arena_ensure`'s early return
  (:1318-1319). The N-f edit sits inside the fast path (unreachable when off); the N-b edit removed
  a dead field. The OFF path is behaviour-identical (the generate.cpp call site is a no-op loop per
  admit - N-c).
- Locks/threads/stdout: the acquisition order is `g_host_mu` -> the pool's gate -> the arena's
  `mu_` -> the Ledger's/route's mutexes, consistently in `qsa_host_grow` (layer.cpp:1440 -> :1466),
  `qsa_host_trim` (:1617 -> :1627) and `qsa_host_arena_ensure` (:1320 -> :1350) - no nesting cycle
  (the Ledger and route never call back into the arena or `g_host_mu`; the gate's reader rule -
  no `g_host_mu` under a reader hold, host_gate.hpp:17-22 - is untouched). The ensure's gated cycle
  follows the grow protocol exactly (gate exclusive, device sync, alias refresh, epoch bump only on
  a move). No new stdout writes; the arena's bounce notice is one stderr line, logged once; the
  announce lines are unchanged single-line fprintfs.
- Scans: the code diff has no outside-repo paths and no secrets (the only grep hits are prose in
  the review/report files); the 14 commits carry no attribution lines.

## GPU / engine work left to the manager (none run here)

1. **The engine build** (the three fix commits touch only layer.cpp; syntax-checked, not compiled).
2. **CB1 G3 with `SAGUARO_KV_HOST_ARENA=1` vs off** on mangonel (2+2 sockets: per-node placement,
   G3 arms no-regress) and mortar (TTM: the pinned bound, the bounce ring, G3 arms no-regress).
   With the flag on, watch: (a) no `cudaHostRegister` on the decode step (the fast path taken; the
   route's register calls move to the admit), (b) the ensure's gated cycle-refresh path on a
   prefix-mode card - the riskiest new code (alias moves, epoch bump only on a move, the
   lost-and-restore fallback), (c) the pieces-mode `is_backed` skip + the forget fallbacks,
   (d) `saguaro_grow_stall_total` and the announce-line timings, (e) the route's ledger not
   over-counting across a trim (N-d - now including the arena-registered bytes the pool's cycle
   raw-unregisters). The B1 fix's own on-card check: after a park/reset trim of a prefix-mode pool,
   the next admit's ensure takes the gated cycle and the following grow shows no step-path
   registration.
3. **`pin_budget_test`** under the engine's ctest (needs a GPU; unbuildable CPU-only, verified).
4. **The ROCm `hipHostMalloc`-within-TTM path on mortar** - the accessor's `ops.reg` routes through
   `mem_route`; on ROCm the plan wants `hipHostMalloc` within the TTM limit with the bounce ring
   past it (carried from REPORT-p3-host-arena.md, unchanged).
5. **If the manager redirects open question 1 to VMM** (stable VA + growable backing): the adopt
   wiring is the fallback-compatible subset; the pool's VA source is the piece that would change.

Rules checked: CTX-3a, MEM-1, MEM-11, PERF-9, VER-6 (ref/SPEC-saguaro.md); ARCH 2.4, ARCH 5.6
(ref/ARCH-saguaro.md). tools/review_lint.py OK (run on this file). REVIEW-RESULT.md the only file
written and committed; no code edited; no GPU, no engine, no nvidia-smi; relative paths only;
scratch/ for every binary and log (gitignored); the plan's test modules run one at a time; no
sub-agents; no questions asked; no cd .., no git stash; named-path commit, no git add -A; no
attribution lines.