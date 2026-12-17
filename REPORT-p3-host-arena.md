# REPORT-p3-host-arena - 1.4 P3 item 7: HostArena per NUMA node, no host registration on the step path

## Summary

- **3 commits on `saguaro/q1-p3-host-arena`** (base `int-p3a` = `bcd95ddcbc`), one per plan step:
  - `70d6a74f31` - **step 1:** the HostArena, `runtime/mem/include/saguaro/mem/host_arena.hpp`.
  - `953b1177c9` - **step 3:** the CPU test on `gpu::fake` + the fake's register-call counter + the CMake seat.
  - `a5c7e03ad2` - **step 2 (foundation):** the engine's `host_arena()` entry point.
- **Steps 1 and 3 are complete and verified CPU-only.** Step 2's growth-path rewiring - layer.cpp's per-grow
  `cudaHostRegister` (~:1003 / ~:1079 / ~:1293) becoming an arena sub-allocation - is **owed**, for the two reasons
  set out with the evidence in its section below. The accessor is the foundation both integration paths build on;
  it has no caller yet, so it changes no behaviour.
- **Tests (CPU only):** `host_arena_test` **35 checks OK** (also via ctest, and clean under
  `-fsanitize=address,undefined`), `kv_host_growth_test` **25 checks OK**. `pin_budget_test` **cannot build
  CPU-only** - it links `strata_core` + the GPU runtime target, both `SAGUARO_ENABLE_CUDA/HIP`-gated
  (`engines/qfn/CMakeLists.txt:719,732,1996`); its own comment says it "skips without a GPU". Left to the manager.
- **No GPU anywhere:** no CUDA/HIP binary, no engine build, no `nvidia-smi`. The engine's GPU work and the CB1 G3
  rows are listed for the manager below.

## Step 1 - the HostArena (`70d6a74f31`)

`runtime/mem/include/saguaro/mem/host_arena.hpp` (new, 377 lines): `saguaro::mem::HostArena`, a per-NUMA-node pool
of 1 GiB host chunks registered for DMA **ahead of need**, so the decode step never calls `cudaHostRegister`
(ARCH 5.6, PERF-9).

- **`HostArenaMode{shared, dedicated}`** - shared registers lazily, one chunk past the pre-grow watermark;
  dedicated registers all at load (`ensure_all`). A flag; `p3-memory-modes` sets it (plan item 1).
- **`HostArenaConfig`** - `chunk_bytes` (default `kHostArenaChunkBytes` = 1 GiB), `ttm_limit_bytes`,
  `pregrow_watermark_bytes`, `bounce_ring_bytes`, `alignment`.
- **Injected `HostArenaOps`** (`alloc`/`free`/`reg`/`unreg`/`log_once`) - the CPU test drives it against
  `gpu::fake`; the engine's accessor wires it to `numa_place` + `mem_route` (step 2). The arena itself never names
  a raw allocation, so MEM-1 holds in the library.
- **`ensure_ahead(node, backed)`** - registers chunks up to `backed` + one chunk; this is the registration the plan
  moves **off the step** (item 2). **`alloc(bytes, node, conv)`** is a bump sub-allocation from an already-registered
  chunk and **never registers** (the test counts this).
- **Ledger accounting** - every sub-allocation is noted under `Owner::kv` + the conversation id on its node's slot
  (`note_alloc`/`note_free`), and `retag` moves bytes to a new conversation (MEM-1, CTX-3a, plan item 1's
  "sub-allocation + `Ledger::retag`").
- **ROCm** - a chunk past the TTM pinned cap stays **pageable** and is staged through a pinned **bounce ring**,
  logged once (CTX-3a, ARCH 5.6: `hipHostRegister` does not pin).

## Step 3 - the CPU test (`953b1177c9`)

`runtime/mem/tests/host_arena_test.cpp` (new, 239 lines), 35 checks on `gpu::fake`:

- default 1 GiB chunk; **per-node placement** (each chunk read back on the node it was allocated on via
  `host_node_of`); **TTM bound** (registration stays inside `ttm_limit_bytes`); **bounce past the cap** (pageable +
  a 4 MiB bounce ring + logged once); **no register call inside `alloc`** (1 from `ensure_ahead`, 0 across 48
  allocs - the fake's new counter); dedicated-mode `ensure_all`; Ledger `kv`/`conv` rows + `release` + `retag`.

`src/gpu/fake/gpu_fake.{hpp,cpp}` gains `register_count()` (`State::register_calls`), incremented at the top of
`host_register` so it counts refused registrations too; `configure()` resets it. The CMake seat
(`host_arena_test`, top-level `CMakeLists.txt`, beside the other `runtime/mem` tests) links `maya_gpu_fake`.

## Step 2 (foundation) - the `host_arena()` accessor (`a5c7e03ad2`)

`engines/qfn/include/strata/core/layer.hpp` declares `strata::core::host_arena()` (a `saguaro::mem::HostArena`
forward declaration keeps the header light); `engines/qfn/src/core/layer.cpp` defines it - one process-wide arena,
built lazily and leaked on purpose (the `ledger()` pattern - a routed free can run at process exit), wired to the
platform so the same arena the CPU test drives against `gpu::fake` runs the engine's way here:

- `ops.alloc` - an anonymous mapping bound to the chunk's NUMA node (`strata::platform::numa_map`, strict under
  `SAGUARO_NUMA_PLACE=2`, the node falling back to the current card's node then 0).
- `ops.reg` / `ops.unreg` - the DMA pin through the route (`strata::mem_route::routed_cudaHostRegister`
  `Portable|Mapped`, the one place qfn calls the raw name, MEM-1) and `cudaHostUnregister`.
- the process Ledger (`strata::mem_route::ledger()`), so a sub-allocation is recorded under `Owner::kv` + the
  conversation on its node.
- shared mode + 1 GiB chunks by default; `p3-memory-modes` sets dedicated mode + the ROCm TTM limit.

Syntax-checked (`g++ -fsyntax-only` over the CUDA headers, 0 errors; `layer.cpp` and `generate.cpp` both clean).

## Step 2's owed work: the growth-path rewiring

The plan's item 2 - "layer.cpp's host growth takes pages from the arena instead of registering; the registration
moves to the arena's `ensure_ahead()` which the caller runs off the step" - is **not in this branch**. Two reasons,
both concrete:

**(a) A design conflict between the pool's grow-in-place model and the arena's bump model.** layer.cpp's elastic
host K/V is **grow-in-place**: `host_pool_make` (layer.cpp:833) reserves ONE contiguous VA range
(`strata::platform::reserve_range`, a `MAP_NORESERVE` mapping, layer.cpp:852); `host_prefix_reregister_locked`
(layer.cpp:945) re-registers a **superset of the same VA** (`p.base + p.off[i]`, layer.cpp:1005 / :1081), so the
conversation's live K/V stays in the **same physical pages** (a trim `MADV_DONTNEED`s the dropped run,
layer.cpp:983), and the kernels keep **one stable pointer per array** (`host_apply`, layer.cpp:916) because captured
graphs bake it - the pool epoch gates replay (layer.cpp:936-940). The HostArena's bump-chunk sub-allocation hands
out **new** memory per allocation, so it cannot back grow-in-place without either:

- **VMM-style stable-VA-plus-growable-backing** - `p3-conv-owned-kv` / the P3 `DeviceArena` territory, where a chunk
  is remapped under a fixed window; or
- **an adopt-and-pre-register model** - the arena pre-registers the pool's existing VA range ahead of need
  (`ensure_ahead`), and the growth path checks `is_backed` before registering, with the pool's unregister/register
  cycle (and its trim give-back) reconciled against arena-owned registration.

Both are real engine changes. Picking between them is a design decision this CPU-only run should not make
unilaterally, and neither can be verified here.

**(b) Verification is impossible from this run.** Both paths need the engine build + the CB1 G3 card run
(mangonel 2+2 sockets, mortar TTM) to verify. This tree has no `third_party/llama.cpp`/ggml, so the QFN engine
cannot build, and there is no GPU. Shipping subtly-wrong pinned-memory management unverified is the one thing this
job must not do, so the rewiring is left to the manager with the design above.

**Concrete path forward** (for the manager or a follow-up job):

1. Pick the model - adopt (VMM-free; the arena pre-registers the pool's VA) or VMM (stable VA + growable backing).
   The plan's "growth = sub-allocation + retag" reads as adopt; the pool's grow-in-place + captured-graph pointer
   stability pull toward VMM.
2. Wire `host_pool_make` to the arena (adopt the pool's VA range, or allocate the pool from it).
3. Rewire the growth path (`host_prefix_reregister_locked`, `host_unpin_locked`) to consume arena-backed pages and
   skip `cudaHostRegister` when `is_backed`.
4. Add the `ensure_ahead` call at `slot_admit_fit`'s tail (`engines/qfn/src/program/generate.cpp` ~G:18556) - the
   "registration off the step" the plan names (`p3-mem-thread-pregrow` later moves it to the mem thread).
5. Verify on-card (CB1 G3, rows below).

## Test results (CPU only)

- **`host_arena_test`: 35 checks OK.** Also via ctest (the `host_arena_test` seat) and clean under
  `-fsanitize=address,undefined` (`ASAN_OPTIONS=detect_leaks=0`; `gpu::fake` intentionally leaks its `State`).
- **`kv_host_growth_test`: 25 checks OK** (the plan's named regression; the growth arithmetic it covers is unchanged
  by this branch).
- **`pin_budget_test`: not built** - it links `strata_core` + `${_strata_gpu_runtime_target}`, both
  `SAGUARO_ENABLE_CUDA/HIP`-gated, so it cannot build CPU-only; its own comment says it skips without a GPU. Left to
  the manager's card run.
- **`layer.cpp` + `generate.cpp`: `g++ -fsyntax-only` over the CUDA headers, 0 errors** (the accessor's compile
  check; the engine itself is not built - no ggml/llama.cpp in this tree).

## Rules checked

- **CTX-3a** (capacity per place and kind; per-NUMA-node; DMA-pinned host <= TTM `pages_limit`; pageable and pinned
  are separate capacities): the HostArena places chunks per NUMA node, bounds DMA-pinned registration by
  `ttm_limit_bytes`, and past the cap keeps host K/V **pageable** and stages it through a pinned bounce ring, logged
  once. Covered by the library and the test's per-node + TTM + bounce checks.
- **MEM-1** (one ledger; owner tag + conversation id; no raw allocation outside its backend files): the HostArena
  records every sub-allocation under `Owner::kv` + the conversation on its node via the Ledger
  (`note_alloc`/`note_free`/`retag`), and the engine's accessor routes the DMA pin through `mem_route` - the one
  place qfn calls the raw name. The library names no raw allocation.
- **PERF-9** (hot-path budget; growth backed ahead of need, off the step; no ledger lock or device sync in steady
  state): the HostArena's `ensure_ahead` does the registration off the step (one chunk past the pre-grow
  watermark) and `alloc` never registers. The library delivers the mechanism; the layer.cpp wiring that makes the
  growth path consume it is the owed work above, so PERF-9's "no registration on the step path" is **not yet met
  end-to-end** in the engine.
- **ARCH 5.6** (host arena) + **ARCH 2.4** (hot-path budget): the library implements the ARCH 5.6 shape - 1 GiB
  chunks per NUMA node, registered ahead by the caller's thread, growth = sub-allocation + retag, ROCm TTM + bounce.
- **Job constraints:** no GPU / no engine / no `nvidia-smi`; worktree containment; relative paths only; `scratch/`
  for every temp and binary; named-path commits (never `git add -A`); no attribution lines; no `git stash`; no
  sub-agents; no questions asked; the plan's test modules run one at a time; no test weakened.

## CB1 G3 rows for the manager

The gate (`ref/P3-BREAKDOWN.md:81`): **"CB1 G3 mangonel (2+2) + mortar."** CB1 = card batch 1 (`CARD-TESTS.md`);
G3 = `tools/gate/run.py --gate G3` (`tools/maya_bench.py` + `tools/needle_bench.py`, interleaved arms).

| host | what the host arena must show | how |
|------|-------------------------------|-----|
| **mangonel (2+2 sockets)** | per-node placement: each card's host K/V chunks land on its own NUMA node (CTX-3a); the G3 arms do not regress (PERF-9) | `tools/gate/run.py --gate G3 --host mangonel --config <cfg>`; read the ledger's per-node bytes + `numa_place`'s binding |
| **mortar (TTM)** | DMA-pinned registration stays within TTM `pages_limit` (49 GB default); past it host K/V is pageable + staged through the bounce ring, logged once (CTX-3a, ARCH 5.6); the G3 arms do not regress | `tools/gate/run.py --gate G3 --host mortar --config <cfg>`; watch the one-time bounce log + `saguaro_grow_stall_total` |

These rows assume the step-2 growth-path integration is complete (the owed work above). Until then the growth path
still calls `cudaHostRegister` on the step, so PERF-9's "no registration on the step path" is not yet met and the
G3 arms would show today's behaviour.

## GPU work left to the manager

1. **Complete the step-2 integration** (the owed work above): pick the model, wire `host_pool_make` + the growth
   path + the `ensure_ahead` call site, and build the engine.
2. **CB1 G3 on mangonel (2+2) + mortar (TTM)** - the rows above.
3. **`pin_budget_test`** under the engine's ctest (needs a GPU).
4. **The ROCm `hipHostMalloc`-within-TTM path on mortar** - the accessor's `ops.reg` routes through `mem_route`; on
   ROCm it must be `hipHostMalloc` (which `hipHostRegister` does not pin), with the bounce ring past the cap.

## Open questions

1. **Integration model:** adopt (VMM-free; the arena pre-registers the pool's VA) vs VMM (stable VA + growable
   backing). The plan's wording reads as adopt; the pool's grow-in-place + captured-graph pointer stability pull
   toward VMM.
2. **Watermark source:** the arena tracks per-conversation bytes but not per-node used bytes; the `ensure_ahead`
   call site needs a per-node backed count (cells -> bytes is model-dependent).
3. **Ordering:** growth inside `slot_fit` needs registered memory before the tail `ensure_ahead` runs, so the first
   growth of each pool needs a fallback (register at load, or a one-time on-step register).
4. **Ledger double-counting:** the arena notes sub-allocations under `Owner::kv`, and `mem_route` also counts the
   registration - the ledger must not count the same bytes twice.