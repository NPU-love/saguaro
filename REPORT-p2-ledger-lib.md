# REPORT-p2-ledger-lib - PLAN-p2-ledger-lib.md (1.4 P2 item 1: the runtime/mem Ledger library, observe-only)

ref/PLAN-migration.md P2 item 1, ref/ARCH-saguaro.md 14 (and 5.1, 2.1, 17.1), ref/SPEC-saguaro.md MEM-1/2/3/11, ref/DECISIONS.md D-007/D-012/D-039.
Three commits (one per step below), all on branch `saguaro/q1-p2-ledger-lib`. No GPU was used: no CUDA/HIP test binaries, no engine, no nvidia-smi; the GPU-side checks are listed for the manager at the end.

## 1. What changed

**Step 1 (53e8980a3e) - the library + the backend.**

- `runtime/mem/include/saguaro/mem/types.hpp` - the vocabulary: `Where` (device / host_pageable / host_pinned / unified - unified is one pool counted once, CTX-3), the fixed `Owner` tag set (weights, kv, experts, vision, scratch, blas_ws, graph_pool, comm, driver, pinned_staging, other), `Tag` (owner + conversation + dev/node), `Reservation` / `Chunk` / `Block` handles, and the table types (`OwnerRow`, `DeviceTable`, `Table`). The owner set is FIXED so the per-owner counters can be a fixed array of atomics (`stat` reads them lock-free, ARCH 2.1).
- `runtime/mem/include/saguaro/mem/backend.hpp` - the `Backend` interface (alloc/free device, alloc/free host pinned-or-pageable, register/unregister host, mem_get_info) + `make_cuda_backend()`. MEM-1: the raw allocation calls live ONLY in the backend file; everything else goes through this interface.
- `runtime/mem/include/saguaro/mem/ledger.hpp` - the `Ledger` (header-only, the kv_ctx_guarantee.hpp pattern). API:
  - registration: `register_capacity(where, dev, node, bytes)`, `note_overhead(where, dev, name, bytes)` (the named fixed overheads of MEM-3 / D-007, kept by name);
  - reserve/commit/release (ARCH 5.1's shape): `reserve()` (accounting only), `commit(r, lo, hi, &ptr)` (physical through the backend, charged to owner+conv), `unback(r, lo, hi)`, `release(r)`, `retag(chunk, tag)` (MEM-11: move a committed chunk between owners without unpinning; never between devices);
  - the one-shot shape: `alloc(where, dev, bytes, tag, &Block)` / `free_block(Block)` (ARCH 5.1's `Block alloc(Where, size_t, Tag)`);
  - views: `bytes(owner, dev)` and `bytes(owner, where, dev)` / `peak_of(...)` - lock-free atomics (ARCH 2.1); `reserved()` / `backed()` per view; `table()` - one view per registered slot with capacity, named overheads, reserved, backed, per-owner rows (conv == kNoConv) and per-conversation rows beside them, current AND peak (MEM-2), plus the totals.
  - Concurrency: the mutex is taken only for reserve/commit/unback/release/retag and the table() snapshot (ARCH 2.1: those run on the `mem` thread or at a quiet point, never on the steady decode path); a slot space of 16 devices + 16 unified + 16 host-pageable nodes + 16 host-pinned nodes.
  - Failure behaviour: a failed backend free keeps the chunk and its accounting (bytes stay counted rather than vanish from the table); a failed commit moves no accounting and leaks nothing (tested).
- `runtime/mem/src/backend_cuda.cpp` - the backend, ONE SOURCE FOR ALL THREE BUILDS: CUDA (`<cuda_runtime.h>` as it is), HIP (the same source through include/maya/hip_compat - ARCH 14 "CUDA and HIP from one source"; every name it uses is mapped there), Metal (the same source through engines/qfn/metal/include/metal_compat - ARCH 17.1 "mem:: gets a Metal backend under that shim"). So this one file IS the CUDA, the HIP and the Metal backend. It tracks its own pinned host pointers so `free_host` knows cudaFreeHost vs std::free; `mem_get_info` is the MEM-3 approximate source shape (free/total around our own allocations) for the platforms with no per-process figure.
- `engines/qfn/metal/include/metal_compat/cuda_runtime.h` - the two names the backend needed that the shim did not yet carry: `cudaErrorInvalidValue` (-> `strata::gpu::kErrorInvalidValue`) and `cudaHostRegisterDefault` (0).

**Step 2 (a14b4e48c2) - the CPU unit test + two real bugs it caught.**

- `runtime/mem/tests/ledger_test.cpp` - the whole Ledger on CPU against a fake device backend (the kv_ctx_guarantee_test pattern): 102 checks. The fake tracks every live allocation, so the test proves the ledger's accounting and the backend's bookkeeping agree to the byte.
- `CMakeLists.txt` - registered as `mem_ledger_test` in the `MAYA_BUILD_TESTS` block (with `Threads::Threads` for the concurrency block).
- Two bugs ASan/TSan caught and fixed in `ledger.hpp`:
  1. heap-use-after-free: `free_block` read the chunk's `lo`/`bytes` after erasing the map node;
  2. data race: `alloc`'s chunk-id lookup ran without the mutex while another thread erased; now `commit_locked` returns the chunk id under alloc's single lock acquisition (and `release` got a `release_locked` twin so alloc's failure path stays under one lock).

**Step 3 (bdc189c4c1) - the Metal backend under metal_compat.**

- `engines/qfn/metal/CMakeLists.txt` - `strata_gpu_metal` now also compiles `runtime/mem/src/backend_cuda.cpp` (path `${CMAKE_CURRENT_SOURCE_DIR}/../../../runtime/mem/src/...`) with metal_compat first on the include path (it already was, `BEFORE PUBLIC`), so on the Mac the same source compiles against metal_compat and becomes the mem:: Metal backend. runtime/mem/include joined the target's PUBLIC include dirs. Nothing calls `make_cuda_backend()` yet (observe-only).

## 2. Files

| File | State |
|---|---|
| `runtime/mem/include/saguaro/mem/types.hpp` | new |
| `runtime/mem/include/saguaro/mem/backend.hpp` | new |
| `runtime/mem/include/saguaro/mem/ledger.hpp` | new (step 1), fixed in step 2 |
| `runtime/mem/src/backend_cuda.cpp` | new |
| `runtime/mem/tests/ledger_test.cpp` | new (step 2) |
| `engines/qfn/metal/include/metal_compat/cuda_runtime.h` | +2 names (step 1) |
| `engines/qfn/metal/CMakeLists.txt` | backend wired into strata_gpu_metal (step 3) |
| `CMakeLists.txt` | mem_ledger_test registered (step 2) |

## 3. Tests run and their results (all CPU-only)

| Test | Result |
|---|---|
| `mem_ledger_test` via g++ -std=c++20 -Wall -Wextra -O1 -pthread (fake backend) | 102 checks OK |
| same under -fsanitize=address,undefined | 102 checks OK (after the use-after-free fix) |
| same under -fsanitize=thread | 102 checks OK (after the race fix) |
| cmake configure (MAYA_BUILD_TESTS=ON) + build + `ctest -R ^mem_ledger_test$` | configured clean, built clean, 1/1 passed |
| `g++ -fsyntax-only -std=c++20 -Wall -Wextra` of backend_cuda.cpp over the scratch CUDA stub (scratch/p2-ledger/cuda_stub) | clean (before and after step 3) |
| `g++ -fsyntax-only -std=c++20 -Wall -Wextra` of backend_cuda.cpp over metal_compat | clean (step 1 and step 3, with the two new shim names) |
| `python tools/check_hip_compat.py` | passes (every CUDA name the HIP build compiles has a mapping) |

No other test module was run (the plan names none). No GPU binary was built or run; no engine; no nvidia-smi.

## 4. Rules checked (the MEM/ARCH rules this step touches)

- **MEM-1** (one component makes every allocation, owner tag, raw calls only in the backend files): the Ledger is that component; the raw cudaX/hipX/Metal calls live only in `runtime/mem/src/backend_cuda.cpp`; everything else goes through `Backend`. The lint + `tools/lint/raw_alloc_allow.txt` allowlist mechanism is P2 item 4's (the tool does not exist in this branch yet - see open questions).
- **MEM-2** (per device and host: capacity, named fixed overheads, reserved, backed per owner and per conversation, current and peak): `register_capacity`, `note_overhead`, `reserved()`/`backed()` per view, `bytes()`/`peak_of()` per owner, per-conversation rows in `table()`, all tested.
- **MEM-3** (named overheads at load; the approximate source per platform): `note_overhead` keeps the names (driver, blas_ws, ...); `Backend::mem_get_info` is the cudaMemGetInfo/hipMemGetInfo-delta shape the Windows/WDDM and Windows-HIP reconcile will use. The reconcile itself (`ProcessUse` per platform, the leak detector) is P2 item 3, not this step.
- **MEM-11** (dedicated: give-way between our own owners by retagging locked chunks, never by unpinning): `retag()` moves owner/conv only, never touches the backend (tested: live count unchanged), and refuses to move a chunk between devices.
- **MEM-6** (a conversation's K/V is charged once, to the conversation): the Ledger charges committed bytes to owner+conv and keeps the per-conversation row; claims themselves are P3.
- **ARCH 2.1** (per-owner counters are atomics read lock-free by `stat`; mutex only for alloc/free/retag): `bytes()`/`peak_of()`/`reserved()`/`backed()` take no lock; the concurrency block runs two mutating threads against a reader the whole time (TSan-clean).
- **ARCH 5.1** (the Ledger's API shape): reserve/back/unback/retag/note_overhead/bytes/table are all present in the same shape (back == commit here; VMM reserve/back with lo/hi windows is the DeviceArena's, P3).
- **ARCH 14** (CUDA and HIP from one source, one hip_compat): `backend_cuda.cpp` is that one source; every name it uses is mapped in include/maya/hip_compat (check_hip_compat.py passes).
- **ARCH 17.1** (the Mac through 1.4: "MEM-1/2 ledger, owners - yes (mem:: Metal backend under metal_compat's malloc_device)"): the Metal build compiles the same source under metal_compat (step 3).
- **CTX-3** (unified memory is one pool counted once): `Where::unified` is its own slot space, tested.
- **D-007 / D-012 / D-039**: the named-overhead mechanism (D-007), the vision owner in the fixed set (D-012), the shim-extension house way (D-039).

## 5. GPU work left for the manager (none run here)

1. **HIP syntax check on mangonel** (the plan names it): `python tools/hip_syntax_check.py --rocm <rocm-install> runtime/mem/src/backend_cuda.cpp` - the tool takes explicit files; this box has no ROCm and the plan puts the check on mangonel. Expect: clean (every name is hip_compat-mapped; check_hip_compat.py passes here).
2. **CUDA compile of the backend**: `nvcc -std=c++20 -c runtime/mem/src/backend_cuda.cpp` on a CUDA host (no nvcc on this box; the scratch-stub syntax check is the local stand-in).
3. **The Mac Metal build**: `cmake -S engines/qfn/metal -B build-metal ...` + ninja on macOS (the metal project refuses non-APPLE; the new source was syntax-checked here over metal_compat, but the real build is the Mac's).
4. Nothing in the engines calls the Ledger yet, so no behaviour change can reach a card from this step; the first card-observable change is P2 item 4 (routing QFN's allocations through it) + item 5 (the /metrics and load table).

## 6. Open questions

1. **unback granularity**: P2's unback moves whole chunks (the backend's pointer primitives allocate per chunk); VMM sub-chunk unback (`back`/`unback` on arbitrary [lo,hi) windows inside a reservation) arrives with the DeviceArena in P3, per ARCH 5.1. The reservation's range bookkeeping already refuses overlapping commits, so the windows are ready for it.
2. **CUDA/HIP build wiring**: the backend source is ready for both toolchains, but no CUDA/HIP CMake target compiles it yet - the `saguaro_rt_<backend>` libraries of ARCH 14's "one CMake project" land with P2 item 4 (when the engines actually route through the Ledger) or with the QFN-joins-top-project work. The Metal build is wired (step 3) because the plan names it.
3. **The MEM-1 lint + allowlist** (`tools/lint/raw_alloc_allow.txt`, "raw allocation calls outside its backend files fail the build") is item 4's mechanism and does not exist in this branch; until it lands, the backend-file discipline is by convention (this report's file list is the allowlist's seed).
4. **Per-conversation rows persist at their peak** after a conversation releases (current goes to 0, the row stays for the peak report); there is no reset/forget API yet - P3's claims work should decide whether a finished conversation's row is dropped or kept for the run's peak report.
5. **`note_overhead` on the host kinds takes the node in its `dev` argument** (documented in the header); if the planner (P2 item 8) wants per-device host overheads keyed differently, the signature should grow a node parameter then.