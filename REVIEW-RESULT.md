VERDICT: FIX-FIRST

# REVIEW-RESULT - p3-host-arena (1.4 P3 item 7): the HostArena per NUMA node

Read-only review of `git diff bcd95ddcbc54fccfb97f88c226f8a827bbb9d2b7..HEAD` (4 commits: `70d6a74f31`
step 1, `953b1177c9` step 3, `a5c7e03ad2` step 2 foundation, `4bd80c73ce` the report) against
PLAN-p3-host-arena.md and REPORT-p3-host-arena.md. Base verified: `bcd95ddcbc` is the int-p3a tip.

The verdict is FIX-FIRST on one binding ground: **plan item 2 - the growth-path rewiring - is missing
(deferred by the coder)**. The brief (Ken 12-15) is explicit: a required item missing or "deferred" by
the coder is FIX-FIRST, whatever the reason given. The reasons are real and well-evidenced (REPORT
§"Step 2's owed work": the pool's grow-in-place model vs the arena's bump model, and no engine build /
no GPU here to verify either path), but the brief leaves no room to pass them as a merge verdict.
Everything the branch DID ship is clean: the diff is 100 % additive (858 insertions, 0 deletions over
8 files), so every feature-OFF path is byte-identical; the shipped library and its test are correct as
far as CPU verification goes (all re-run in this review, including under ASAN+UBSAN); no test weakened;
no generated file touched; locks/threads/stdout clean; no outside-repo paths, no secrets. The findings
below are what the follow-up that completes item 2 must carry.

## Findings

### Blocking (FIX-FIRST triggers)

- **B1 - plan item 2 is missing (deferred).** PLAN item 2: "layer.cpp's host growth takes pages from
  the arena instead of registering; the registration moves to the arena's `ensure_ahead()` which the
  caller runs off the step (... until then call it where the slot is backed a step ahead,
  slot_admit_fit's tail ~G:18556)". Neither half is in the branch:
  - The per-grow registrations are untouched: `routed_cudaHostRegister` still runs at
    engines/qfn/src/core/layer.cpp:1005 (grow's prefix re-register), :1081 (walk-down re-register) and
    :1324 (the piece-mode growth loop) - the sites the plan names (~:1003/~:1079/~:1293, drifted) -
    still on the step path. The diff to layer.cpp is +30/-0: only the include (:4) and the unused
    `host_arena()` accessor (:1183-1201; declared layer.hpp:479).
  - No `ensure_ahead` call site: `grep` finds zero `ensure_ahead`/`host_arena` references in
    engines/qfn/src/program/generate.cpp, and `host_arena()` has no caller anywhere in the tree
    (verified by grep over engines/). So the accessor is dead code today - which is also why the
    feature-OFF behaviour is unchanged, but it means PERF-9's "no registration on the step path" is
    not met end-to-end (the report discloses exactly this, §"Rules checked" PERF-9 row).
  The coder's two reasons (design conflict grow-in-place vs bump-arena; verification impossible
  CPU-only) are recorded in REPORT §"Step 2's owed work" with a concrete path forward. They do not
  change the verdict per the brief; they go to the manager with the follow-up job.

### Non-blocking (for the follow-up that completes item 2)

- **N1 - `alloc()` never serves a `node < 0` request.** runtime/mem/include/saguaro/mem/host_arena.hpp:156
  (`if (c.node != node) continue;`) matches chunks by exact node, and every chunk is created with a
  concrete node (:297-318), while `HostArenaOps::alloc`'s contract says "node < 0: the allocator's
  choice" (:80-82). A sub-allocation asked for node -1 always returns nullptr. No caller yet; the
  integration must normalise the node before calling `HostArena::alloc` (or the contract reworded).
- **N2 - pageable (bounced) sub-allocations are recorded under `Where::host_pinned`.** The `note()`
  helper always uses `Where::host_pinned` (host_arena.hpp:286-292), including for chunks whose
  registration was refused past the TTM cap and stayed pageable (:310-315). CTX-3a separates "pageable
  and DMA-pinned memory ... separate capacities"; the ledger rows conflate them. No engine caller
  yet, so no live mis-count; the integration (and the /metrics rows) should record the two kinds
  apart - or document why the chunk's registered status does not split the row.
- **N3 - one arena-wide bounce ring, on whichever node bounced first.**
  `ensure_bounce_ring_locked` returns early once `bounce_ring_ != nullptr` (host_arena.hpp:341-348),
  so if both NUMA nodes pass the TTM cap, the ring sits on the first node and the other node's
  staging crosses nodes. Per-node rings are the obvious fix when the engine wiring lands.
- **N4 - `ops.unreg` calls the raw `cudaHostUnregister`, not the route's.** layer.cpp:1196 vs
  `ops.reg` through `routed_cudaHostRegister` (:1193-1195). `routed_cudaHostUnregister` exists
  (engines/qfn/include/strata/core/mem_route.hpp:327) and untracks the route's Record; the raw call
  leaves the Record stale. This follows layer.cpp's own existing pattern (raw `cudaHostUnregister` at
  :757, :899, :965, :1037, :1049 - no untrack anywhere in the file), so it is not a NEW deviation,
  but the report's phrase "the one place qfn calls the raw name" glosses over it; the follow-up should
  use the routed unregister (or fix the file's pattern wholesale) so the route's bookkeeping stays
  balanced.
- **N5 - `HostArenaConfig::mode` is inert inside the arena.** Nothing reads `cfg_.mode`
  (host_arena.hpp:65); `ensure_ahead` and `ensure_all` are plain caller choices, so "dedicated" is
  only as strong as the caller never calling `ensure_ahead` again. The test's dedicated case passes
  by calling `ensure_all` manually (host_arena_test.cpp:196-201). Fine for now ("a flag;
  p3-memory-modes sets it"), but p3-memory-modes should own the enforcement - or the arena should
  refuse `ensure_ahead` in dedicated mode.
- **N6 - the plan's "through the Ledger backend" / "`Ledger::retag`" wording is delivered as an
  interpretation.** The arena makes no Ledger-backend allocation: chunks come through the injected
  ops (engine side: `numa_map` + `mem_route`, layer.cpp:1186-1195), bytes are recorded with the
  observe-only `note_alloc`/`note_free` pair, and `retag` is the arena's own note-pair
  (host_arena.hpp:184-204), not `Ledger::retag` (which retags committed chunks by ChunkId - the
  arena's chunks are not committed chunks). The reason is sound and disclosed in-file
  (host_arena.hpp:186-189: the P2 Ledger is observe-only, runtime/mem/include/saguaro/mem/types.hpp:6
  "nothing in the engines calls the Ledger yet"; the backend wiring arrives with p3-memory-modes) and
  in the report's MEM-1 row. Whether the plan's literal wording is satisfied is the manager's call;
  the related risk is the report's own open question 4 (the arena's `Owner::kv` notes vs the route's
  `track_alloc` could double-count the same bytes once both fire on the same chunk - live only after
  integration).

## What was verified clean

- **Feature OFF = byte-identical.** The whole diff is additive: 858 insertions, 0 deletions
  (`git diff --numstat`). The only touch inside existing code is one counter line in the fake's
  `host_register` (src/gpu/fake/gpu_fake.cpp:406) plus the `register_count()` getter (:468-471);
  `configure()` resets it with the whole State (gpu_fake.cpp:182-188, `s = State{}`), and no existing
  behaviour reads the counter. `host_arena()` has no caller (grep over engines/), layer.cpp's diff is
  +30/-0 and generate.cpp is untouched, so no engine path changes.
- **The tests really exercise the change.** host_arena_test.cpp pins all four of plan item 3's
  behaviours on gpu::fake: per-node placement read back through `host_node_of` (:99-122); the TTM
  bound - `registered_bytes` and the fake's `pinned_bytes()` never pass the cap (:124-150); bounce
  past it - refused chunk joins pageable, 4 MiB ring in place, logged exactly once (:146-157);
  no register call inside `alloc` - the fake's `register_count()` (which counts refused calls too,
  gpu_fake.cpp:406) moves across `ensure_ahead` (+1) and never across 48 allocs (:160-182). Plus
  dedicated `ensure_all` (:184-202) and the Ledger `Owner::kv`/conv rows + `release` + `retag`
  (:204-235). The fake's counter itself is exercised by the test. The engine-side accessor has no
  test (impossible CPU-only; syntax-check only) - disclosed, and part of B1's follow-up.
- **No test weakened.** No existing test file is in the diff (the only test changes are the new
  host_arena_test.cpp and the additive fake counter); kv_host_growth_test and kv_host_growth.hpp are
  untouched by the branch, matching the report's "the growth arithmetic it covers is unchanged".
- **Locks / threads / stdout.** HostArena has one non-reentrant `mu_`; every public method takes it
  once and never nests - `note()` calls into the Ledger's own mutex (ledger.hpp:182-205), and the
  Ledger never calls back (observe-only). The fake's `register_count()` takes only the fake's mutex,
  from the test with nothing held. The one-shot bounce log is a single `fprintf(stderr, ...)` line
  (host_arena.hpp:359) - no stdout interleave risk; the test captures it through `ops.log_once`.
  The accessor's process-wide arena is a function-local static (thread-safe init, layer.cpp:1184),
  leaked on purpose - the documented `ledger()` pattern.
- **Generated files.** serve/qfn_engine.py: 0 lines in the diff. The brief's generator route
  (engines/qfn/serve/server.py + tools/saguaro/extract_qfn_engine.py) does not exist in this tree
  (verified absent - `3b064de7d9` made serve/qfn_engine.py the source, per the int-p3a review), so
  there is nothing to regenerate and no hand-edit risk.
- **No paths outside the repo, no secrets.** The diff scanned: no `/data`, `/tmp`, `/opt`, `/home`
  paths, no key/secret/token/password strings. Commit messages carry no attribution lines
  (trailers scanned). Commits are named-path per step; the report was force-added past the shared
  info/exclude, the house pattern.
- **CMake seat.** CMakeLists.txt:2309-2318, inside `MAYA_BUILD_TESTS`, beside the other gpu::fake
  tests, linking `maya_gpu_fake maya_warnings` - the same pattern as `gpu_fake_test` (:2284); the
  fake library carries `Threads::Threads` itself (:2281). Builds and passes via ctest here.

## Test re-runs (this review, CPU only)

- `host_arena_test`: rebuilt from the current tree (touched the four changed sources + CMakeLists,
  `cmake --build scratch/build --target host_arena_test`) - **35 checks OK**; `ctest -R host_arena_test`
  **1/1**; rebuilt under `-fsanitize=address,undefined` into scratch/ and run with
  `ASAN_OPTIONS=detect_leaks=0` - **35 checks OK**, no sanitizer report. (The report's leak note is
  accurate: gpu::fake intentionally leaks its State.)
- `kv_host_growth_test`: fresh `g++ -std=c++17 -I engines/qfn/include` build into scratch/ -
  **25 checks OK**, matching the report.
- `pin_budget_test`: the report's claim verified - it cannot build CPU-only: it links `strata_core` +
  `${_strata_gpu_runtime_target}` (engines/qfn/CMakeLists.txt:1995-1997), and `strata_core` exists
  only under `if(SAGUARO_ENABLE_CUDA OR SAGUARO_ENABLE_HIP)` (:719-721); its own comment says "skips
  without a GPU". Correctly left to the manager.
- `engines/qfn/src/core/layer.cpp`: `g++ -std=c++17 -fsyntax-only` over the CUDA headers
  (/usr/local/cuda/include) - **rc 0**, confirming the accessor compiles (compile only; no GPU
  code built or run).
- Not run, per the plan's "Run ONLY" and this review's same constraint: nothing else. (The fake's
  change is additive and reset by `configure()`, so the other fake-based tests' behaviour cannot
  move; they were not re-run.)

## GPU work owed to the manager (none run here - no GPU, no engine, no nvidia-smi)

Carried from REPORT-p3-host-arena.md and verified against the tree:

1. **Complete plan item 2** (B1): pick the integration model (the report's open question 1: adopt /
   pre-register the pool's VA vs VMM stable-VA-plus-growable-backing), wire `host_pool_make` + the
   growth path (layer.cpp:1005/:1081/:1324) to the arena, add the `ensure_ahead` call at
   slot_admit_fit's tail (generate.cpp ~G:18556), and address N1-N6 above (node normalisation,
   pageable-vs-pinned ledger rows, per-node bounce ring, routed unregister, dedicated-mode
   enforcement, ledger double-counting).
2. **CB1 G3 on mangonel (2+2 sockets) + mortar (TTM)** - the report's rows; they assume item 2 is
   complete (today the G3 arms would show the old on-step behaviour).
3. **`pin_budget_test`** under the engine's ctest (needs a GPU; unbuildable CPU-only, verified).
4. **The ROCm `hipHostMalloc`-within-TTM path on mortar** - the accessor's `ops.reg` routes through
   `mem_route::routed_cudaHostRegister`; on ROCm the plan wants `hipHostMalloc` within the TTM limit
   with the bounce ring past it.

## Plan conformance

PLAN-p3-host-arena.md carries its requirements as items 1-3 plus the run constraint and the report
requirement. No PLAN-UPDATE or RCA file exists in this tree (verified: `ls` + `git ls-files`), and the
plan's two references (the P2 ledger-lib and route-allocs REPORTs) name no binding items beyond the
plan itself.

| # | Plan requirement | Status |
|---|------------------|--------|
| 1 | HostArena: 1 GiB chunks per NUMA node, allocated on that node, registered for DMA ahead of need (shared: lazily, one chunk past the pre-grow watermark; dedicated: all at load, a flag); growth = sub-allocation + retag to `kv` + conv id; ROCm: within the TTM limit, past it pageable + pinned bounce ring, logged once | done (`70d6a74f31`, runtime/mem/include/saguaro/mem/host_arena.hpp - all shapes present and tested; two wording interpretations disclosed and listed as N6: "through the Ledger backend" delivered as injected ops + observe-only ledger notes, and `retag` as the arena's note-pair because the P2 Ledger is observe-only) |
| 2 | layer.cpp's host growth takes pages from the arena instead of registering; the registration moves to `ensure_ahead()` run off the step, call site at slot_admit_fit's tail (generate.cpp ~G:18556) | **missing** - deferred by the coder (REPORT §"Step 2's owed work"; B1). Only the caller-less `host_arena()` accessor shipped (`a5c7e03ad2`, layer.cpp:1183-1201); the per-grow `routed_cudaHostRegister` at layer.cpp:1005/:1081/:1324 is unchanged, and generate.cpp has no `ensure_ahead` call |
| 3 | CPU tests on gpu::fake (NUMA nodes + TTM cap): per-node placement, TTM bound, bounce past it, no register call inside `alloc` (counting the fake's register calls) | done (`953b1177c9`, runtime/mem/tests/host_arena_test.cpp - 35 checks, all four pinned, verified re-run here incl. ASAN+UBSAN; the fake's `register_count()` added, gpu_fake.cpp:406/:468) |
| 4 | Run ONLY: the new tests + kv_host_growth_test + pin_budget tests | done with the verified exception - the coder ran host_arena_test + kv_host_growth_test (both re-verified here: 35 OK / 25 OK); pin_budget_test cannot build CPU-only (CMake gating verified, engines/qfn/CMakeLists.txt:719-721/:1995-1997) and is left to the manager; nothing else was run |
| 5 | REPORT-p3-host-arena.md with "Rules checked" + CB1 G3 rows for the manager (mangonel 2+2 sockets, mortar TTM) | done (`4bd80c73ce` - both sections present, the owed-work evidence and the four open questions included) |
| 6 | CPU only: no GPU, no engine, no nvidia-smi | done (verified - the report ran nothing on a GPU; this review re-ran CPU-only: no CUDA/HIP test binary, no engine build, no nvidia-smi) |

Rules checked: CTX-3a, MEM-1, PERF-9 (the plan's own SPEC rules, ref/SPEC-saguaro.md - plans/arch-next/
does not exist in this worktree); MEM-11 (cited by the code's dedicated-mode comments, present at
ref/SPEC-saguaro.md:59); ARCH 5.6 + ARCH 2.4 (ref/ARCH-saguaro.md, as cited). Note on CTX-3a: N2
(pageable recorded as host_pinned) and N3 (one ring for both nodes) are the review's CTX-3a findings;
PERF-9's "no registration on the step path" is not met end-to-end until item 2 lands (B1, disclosed).