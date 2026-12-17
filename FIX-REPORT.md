# FIX-REPORT - p3-host-arena (REVIEW-RESULT.md's FIX-FIRST findings + the cheap nits)

Verdict was FIX-FIRST on one binding ground - **B1: plan item 2 (the growth-path rewiring) missing,
deferred by the coder** - plus non-blocking findings N1-N6. B1 is now implemented (the code half;
the on-card verification is the manager's, listed below). N1/N2/N3/N5 are fixed in the library, N4 is
fixed where this branch's own code is concerned (the file's pre-existing pattern is disclosed), N6 is
the manager's call and is not a code change. Three fix commits, one per step, then this report.

| commit | what |
|--------|------|
| `680d37727e` | fix 1: the HostArena's adopted-range API (B1's mechanism) + N1/N2/N3/N5 + the test (35 -> 82 checks) |
| `bb7619e647` | fix 2: layer.cpp/layer.hpp - the growth path takes its pages from the arena + N4 |
| `2f22110687` | fix 3: session + generate.cpp - the ensure call at slot_admit_fit's tail (the plan's ~G:18556) |
| (this commit) | the docs row for SAGUARO_KV_HOST_ARENA + this report |

## B1 - plan item 2 missing (deferred) - FIXED

The plan's item 2: "layer.cpp's host growth takes pages from the arena instead of registering; the
registration moves to the arena's `ensure_ahead()` which the caller runs off the step (... until then
call it where the slot is backed a step ahead, slot_admit_fit's tail ~G:18556)". Neither half was in
the branch. Both are now, in the **adopt model** - the report's open question 1 answered: the pool
keeps its grow-in-place VA (one contiguous range, stable device pointers baked into captured graphs),
and the arena **adopts the pool's array runs and owns their DMA registration**, put ahead of need off
the step. VMM (stable VA + growable backing) was NOT chosen: it is p3-conv-owned-kv / the P3
DeviceArena's territory, and the plan's wording ("takes pages from the arena instead of registering",
"the registration moves to ensure_ahead()") reads as adopt. The manager can still redirect - the
adopt wiring is fallback-compatible everywhere (below).

**The arena side (`680d37727e`, runtime/mem/include/saguaro/mem/host_arena.hpp).** The adopted-range
API: `adopt_range(node, ptr, bytes)` records a caller-owned range (idempotent; dedicated mode
registers it right there - adoption IS the pool's load-time moment, MEM-11); `ensure_ahead(ptr,
bytes[, grain])` - the plan's `ensure_ahead()`, as a range overload beside the chunk shape - puts the
registration ahead: grain 0 (prefix mode) cycles a standing registration to the superset with a
restore-on-refusal (`RangeEnsure::{already,registered,restored,lost,refused}` tells the caller what
happened); grain > 0 (pieces mode) registers piece by piece, touching no standing registration;
`is_backed(ptr, bytes)` is what the growth path checks before it registers; `note_registered` /
`forget_registration` keep the recorded prefix honest against the pool's own on-step cycle;
`adopted_registered` is the view the ring logging reads. No Ledger note is made for an adopted
range's registration: the engine's `ops.reg` routes through `mem_route::routed_cudaHostRegister`,
which already records those bytes - open question 4's double-count is avoided on the new path (the
pre-existing chunk-note-vs-route-record question stays the manager's, see N6). The arena never frees
or unmaps adopted memory (the pools own it; the registrations die with the process).

**The growth path (`bb7619e647`, engines/qfn/src/core/layer.cpp + layer.hpp).** Gated on the new
`SAGUARO_KV_HOST_ARENA=1` (opt-in; off = today's per-grow registration byte for byte - the review's
praised feature-OFF property is kept):

- `host_pool_make` adopts the pool's array runs on the pool's binding node (`adopt_range`).
- Prefix mode: `host_prefix_reregister_locked`'s new fast path takes a fully arena-backed GROWTH
  without (un)registering - the standing registration covers the target, its aliases stand, the
  announce line is byte-identical. A trim always re-cycles (the registration must shrink with the
  prefix). Every cycle entry `forget_registration`s the runs (the arena must not vouch for a range
  it is about to change) and every exit re-syncs (`host_arena_sync` -> `note_registered`), so the
  bookkeeping never lies. The off-step ensure's cycle (`qsa_host_arena_ensure`) runs under the pool's
  gate with the device quiet (the pool's grow's own rule), refreshes the aliases the kernels hold and
  bumps the epoch only when one moved; a cycle that lost the standing prefix AND its restore falls
  back to the pool's own re-register (the disaster path - the same refusal its grow would have hit;
  a never-backed pool has no dead alias, so it skips that).
- Pieces mode: the grow loop skips a piece the arena holds (`is_backed`) - `cudaHostRegister` never
  runs for it; the trim (`host_unpin_locked`), the failed-round give-back and the no-alias bail
  `forget_registration` what their unpins may have killed (conservative: the growth falls back to
  its own registration until the next off-step ensure re-covers the run).
- The three sites the review named: the grow's prefix re-register (old :1005) is now skipped when the
  arena holds it; the walk-down re-register (old :1081) and the pieces loop's registration (old
  :1324) remain as the disclosed fallback for when the arena cannot back (first grow before any
  ensure, a refusal past the TTM cap, a trim's re-register, an overshoot - open question 3's
  "first-growth ordering fallback" is exactly this, and it is today's behaviour).
- N4: the accessor's `ops.unreg` now routes (`routed_cudaHostUnregister`), so the route's Record stays
  balanced against `ops.reg`.

**The call site (`2f22110687`, session.hpp/cpp + generate.cpp).** `session_host_arena_ensure` walks
the session's host copies the way `session_host_fit` walks them; `slot_admit_fit`'s tail - the
plan's ~G:18556, right after the loop that backs the decoding slots beside the admitted one a step
ahead, before `elastic_idle` - runs it for the admitted slot on every card with
`cells = upto + eslot_step`. The ensure predicts the next growth target with the SAME arithmetic
`qsa_host_grow` will run (`kv_host_grow_pages` over the pool's pages), so the decode path's grow
finds the pages already pinned. `p3-mem-thread-pregrow` moves the call to the mem thread.

**Disclosed limits of what ships here** (all fallback to today's behaviour, none verifiable CPU-only):

1. The solo session's host copies have no ensure call site (the plan names slot_admit_fit's tail;
   "until then") - they keep today's on-step growth until p3-mem-thread-pregrow.
2. The ensure's target is a prediction: a conversation that outgrows it between admits falls back to
   the on-step registration for the overshoot (today's cost, not worse).
3. Pieces mode's arena registration is piece-granular and best-effort: the pool's piece lifecycle
   (trim/give-back unpins) forces the conservative forget, so a pieces-mode pool alternates between
   arena-covered and on-step registration after any trim.
4. The cycle's alias refresh assumes `cudaHostGetDevicePointer` succeeds on registered memory (it
   does; a failure would keep the old pointer - theoretically unreachable).
5. The engine is NOT built in this tree (no third_party/llama.cpp/ggml) and there is no GPU: the
   engine-side code is syntax-checked only (`g++ -fsyntax-only`, rc 0 - layer.cpp and session.cpp at
   -std=c++17, generate.cpp at -std=c++20 -DSTRATA_VERSION, the engine's own bar). The on-card
   verification is the manager's (below).

## N1 - `alloc()` never serves a `node < 0` request - FIXED

`HostArena::alloc` now matches `node < 0` against any node's chunk (the ops contract's "the
allocator's choice") and records the bytes on the chunk's OWN node, so the Ledger row stays honest
(`680d37727e`). Pinned by a test check (two nodes, `alloc(4096, -1, conv)` served + charged +
released).

## N2 - pageable (bounced) sub-allocations recorded under `Where::host_pinned` - FIXED

`note()` now takes the chunk's real status: a DMA-registered chunk's bytes are `Where::host_pinned`,
a chunk past the TTM limit that stayed pageable and bounces is `Where::host_pageable` - CTX-3a's two
capacities stay apart in the ledger. `Sub` remembers its chunk's status at sub-allocation, so
`release`/`retag` un-record and move the right kind. Pinned by a test (both nodes past the cap: the
bounced node's sub-allocation lands under `host_pageable`, never `host_pinned`; release un-records
it).

## N3 - one arena-wide bounce ring, on whichever node bounced first - FIXED

The bounce ring is now per node (`std::unordered_map<int, BounceRing> rings_`): every node that
bounces gets its own ring, so neither node's staging crosses nodes. `bounce_ring_bytes()` is the
total; the destructor frees every ring; the trade is still logged once. Pinned by a test (two nodes
past the cap: two 4 MiB rings, the fake's pinned total inside the cap).

## N4 - `ops.unreg` calls the raw `cudaHostUnregister`, not the route's - FIXED (accessor); pre-existing sites disclosed

The accessor's `ops.unreg` now routes (`routed_cudaHostUnregister`), balancing the route's Record
against `ops.reg` (`bb7619e647`). The review's other option - fixing layer.cpp's file-wide pattern
wholesale (the raw `cudaHostUnregister` at the probe :757, `host_unpin_locked` :899, the cycle
:965/:1037/:1049/:1101/:1121, the pieces loop :1333/:1376) - was NOT taken: those sites are
pre-existing (the review itself: "not a NEW deviation"), they are the battle-scarred growth path
this CPU-only job cannot verify, and changing them would alter the route's ledger bookkeeping for
every existing run. Consequence, disclosed: those unpins leave the route's Record stale (the ledger
over-counts pinned host bytes across a trim) exactly as before this branch.

## N5 - `HostArenaConfig::mode` inert inside the arena - FIXED

Dedicated mode is now enforced by the arena (`680d37727e`): `ensure_ahead` refuses in dedicated mode
BOTH shapes (the chunk shape returns 0; the range shape refuses - nothing is ever registered after
load), `ensure_all` remains the load-time call, and `adopt_range` registers the whole range at
adoption (the pool's load-time moment). Pinned by a test (dedicated: ensure_ahead registers nothing;
ensure_all works; adoption registers at load; a covered range answers `already`). p3-memory-modes
still owns choosing the mode; the arena now owns what the mode means.

## N6 - the plan's "through the Ledger backend" / "`Ledger::retag`" wording - NOT CHANGED (the manager's call)

The review is explicit that whether the plan's literal wording is satisfied "is the manager's call";
the interpretation (injected ops + observe-only `note_alloc`/`note_free` pairs, the arena's own
`retag` because the P2 Ledger is observe-only and its backend wiring arrives with p3-memory-modes)
stands as shipped. What this fix adds on the double-counting risk (the report's open question 4):
the adopted ranges' registrations are recorded ONCE - by the route's `routed_cudaHostRegister`
(`track_alloc`) when the off-step ensure registers them - and the arena makes NO second note for
them, so the new path cannot double-count. The pre-existing chunk-side question (the arena's
`Owner::kv` notes vs the route's registration record for the arena's own chunks) is untouched and
stays the manager's.

## Verification (CPU only - no GPU, no engine, no nvidia-smi)

- `host_arena_test`: **82 checks OK** (was 35; the new checks pin the adopted-range API - both range
  shapes, the cycle, note/forget, is_backed containment - and N1/N2/N3/N5). Via ctest: 1/1. Rebuilt
  under `-fsanitize=address,undefined` (`ASAN_OPTIONS=detect_leaks=0`; gpu::fake intentionally leaks
  its State): 82 OK, no sanitizer report.
- `kv_host_growth_test`: **25 checks OK** (fresh `g++ -std=c++17` build; the growth arithmetic it
  covers is unchanged by this fix).
- `pin_budget_test`: **cannot build CPU-only** - it links `strata_core` + `${_strata_gpu_runtime_target}`,
  both `SAGUARO_ENABLE_CUDA/HIP`-gated (engines/qfn/CMakeLists.txt:719-721/:1995-1997); its own
  comment says it skips without a GPU. Left to the manager, as the review verified.
- Engine files: `g++ -fsyntax-only` - layer.cpp rc 0, session.cpp rc 0 (-std=c++17), generate.cpp
  rc 0 (-std=c++20 -DSTRATA_VERSION, the engine's own bar). The engine itself is not built (no
  third_party/llama.cpp/ggml in this tree).
- `tools/review_lint.py`: OK.
- Nothing else was run - the plan's "Run ONLY" held: the new test + kv_host_growth_test (pin_budget
  unbuildable CPU-only), one at a time.

## GPU work owed to the manager (none run here)

1. **The engine build + CB1 G3 with `SAGUARO_KV_HOST_ARENA=1` vs off** - the flag's A/B is the
   verification this CPU-only run could not do: mangonel (2+2 sockets: per-node placement, the G3
   arms do not regress) and mortar (TTM: the pinned bound, the bounce ring, the G3 arms do not
   regress). Watch, with the flag on: (a) no `cudaHostRegister` on the decode step (the fast path
   taken; the route's register calls move to the admit), (b) the epoch/alias behaviour on a
   prefix-mode card (a card that fails the probe) - the ensure's cycle-refresh path is the riskiest
   new code, (c) the pieces-mode card (mortar passes the probe -> pieces mode: the is_backed skip +
   the forget fallbacks), (d) `saguaro_grow_stall_total` and the announce line's timings.
2. **`pin_budget_test`** under the engine's ctest (needs a GPU; unbuildable CPU-only, verified).
3. **The ROCm `hipHostMalloc`-within-TTM path on mortar** - the accessor's `ops.reg` routes through
   `mem_route`; on ROCm the plan wants `hipHostMalloc` within the TTM limit with the bounce ring
   past it (carried from REPORT-p3-host-arena.md, unchanged by this fix).
4. **If the manager redirects open question 1 to VMM** (stable VA + growable backing, the
   p3-conv-owned-kv shape): the adopt wiring above is the fallback-compatible subset - the pool's VA
   source is the piece that would change.

## Rules checked

- **CTX-3a**: N2 (pageable vs pinned recorded apart) + N3 (per-node rings) are the review's CTX-3a
  findings, both fixed; the adopted ranges' registrations stay inside the TTM cap (the ensure's
  refusal leaves the growth path's own registration - today's bound - standing).
- **MEM-1**: the arena names no raw allocation; the engine's ops route through `mem_route` (and now
  unregister through it too - N4); the adopted ranges' bytes are recorded once, by the route.
- **PERF-9**: the mechanism is delivered end-to-end in code - registration off the step (the ensure
  at slot_admit_fit's tail), the growth path skips it when the arena holds it. End-to-end *proof*
  (no registration observed on the step path) needs the card run above; with the flag off the step
  path is byte-identical to today.
- **MEM-11**: dedicated mode enforced by the arena (N5).
- **ARCH 5.6 + ARCH 2.4**: the adopt shape keeps the pool's ARCH-5.6 growth (grow-in-place, stable
  pointers) while moving the registration off the step, as ARCH 2.4's rule requires.
- **Job constraints**: no GPU / no engine / no `nvidia-smi`; worktree containment (relative paths
  only); `scratch/` for every temp and binary (`scratch/host_arena_test_san_fix`,
  `scratch/kv_host_growth_test_fix` - gitignored); the plan's test modules run one at a time;
  named-path commits, never `git add -A`; no attribution lines; no `git stash`; no sub-agents; no
  questions asked; FIX-REPORT.md force-added past the shared info/exclude (the house pattern).