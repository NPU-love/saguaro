# REVIEW-RESULT.md - review of `git diff d252157acece3dc63bfe47a89495773890747577..HEAD` (branch saguaro/q1-p2-ledger-lib, 4 commits) against PLAN-p2-ledger-lib.md / REPORT-p2-ledger-lib.md

**Verdict: FIX-FIRST** - one correctness bug in the library's main reporting surface (`table()` mislabels every non-device view; finding F1 below, reproduced). Everything else is sound: the plan's items are all delivered, the CPU test is real and passes plain / ASan+UBSan / TSan (re-run here), the feature is genuinely observe-only, and the one-source CUDA/HIP/Metal backend claim checks out against both shims.

Rules checked: MEM-1, MEM-2, MEM-3, MEM-6, MEM-11, CTX-3 (with ARCH 2.1, 5.1, 14, 17.1; D-007, D-012, D-039)

## Findings by severity

### F1 (major, blocking): `table()` mislabels the where/dev/node of every non-device view

- The slot layout is `[device 0..15][unified 16..31][host_pageable 32..47][host_pinned 48..63]` (`base_of`, runtime/mem/include/saguaro/mem/ledger.hpp:321-333), but `view_where` computes `static_cast<Where>(slot / kMaxSlots)` (ledger.hpp:350), which assumes the `Where` enum order - device=0, host_pageable=1, host_pinned=2, unified=3 (runtime/mem/include/saguaro/mem/types.hpp:20). The two orders disagree for three of the four kinds.
- Consequence: a unified slot is reported as `host_pageable`, a host_pageable slot as `host_pinned`, a host_pinned slot as `unified`; `view_dev`/`view_node` (ledger.hpp:351-352) derive from the wrong `where`, so dev/node are wrong too. The per-owner byte counts and the totals are still correct (`slot_of`, ledger.hpp:342-348, is self-consistent), but the MEM-2 table - the deliverable this step exists for, and the input of P2 item 5's `/metrics` and the reconcile - lies about what kind of memory each view is.
- Reproduced with a CPU-only probe (scratch/p2-review/table_probe.cpp, built against runtime/mem/include): reserve+commit one window per kind (unified dev 1, host_pageable node 0, host_pinned node 3, device 2) and `table()` prints `device dev=2`, `host_pageable node=1`, `host_pinned node=0`, `unified dev=3` - i.e. the three non-device views each carry the previous kind's label.
- Why the test missed it: runtime/mem/tests/ledger_test.cpp only calls `table()` for the device-0 view (lines 196-205) and the totals (lines 327-342); the per-device/host block (lines 172-190) and the unified block (lines 384-393) check `bytes()`/`backed()` directly, never `table()` for those slots.
- Fix (one line, coder's call): make `view_where` an explicit base->Where mapping matching `base_of`, or reorder `base_of` to the enum order - and add a `table()` check per kind so the labelling is pinned.

### F2 (minor): `free_host` un-tracks a pinned pointer before the free can fail

- runtime/mem/src/backend_cuda.cpp:58-66: `pinned_.erase(ptr)` runs first; if `cudaFreeHost` then fails, the pointer is no longer known to be pinned, and any retry calls `std::free` on a `cudaHostAlloc` pointer (UB/abort). The Ledger deliberately retries: a failed backend free keeps the chunk (ledger.hpp:131, 201, 449 - "bytes stay counted"). Failure-path only, but the two failure behaviours compose into a crash. Fix: erase from `pinned_` only after `cudaFreeHost` succeeds.

### F3 (nit): a failed chunk free orphans the chunk and skews reserved vs backed

- ledger.hpp:192-215 (`free_block`) and 442-460 (`release_locked`): when a chunk's `free_raw` fails, the reservation is erased and `reserved_` is decremented by the full reservation size, while the chunk stays in `chunks_` still charged and backed. The chunk becomes unreachable by `unback`/`release` (its res id is gone; only `retag` still finds it), and `backed` can end up above `reserved`. The report documents "bytes stay counted rather than vanish" as intentional; flagging the reserved/backed skew and the orphan for P3's unback work rather than blocking.

### F4 (nit, informational): the plan's "HIP side syntax-checks on mangonel" was not run here

- The plan names mangonel for the HIP syntax check; this box has no ROCm and mangonel is outside this worktree, so REPORT section 5.1 leaves it to the manager. That is the plan's own scoping, not a coder deferral - noted for the conformance list below.

### F5 (nit, informational): no CUDA/HIP CMake target compiles the backend yet

- backend_cuda.cpp is complete and name-mapped for both toolchains, but nothing on this branch builds it for CUDA or HIP (REPORT open question 2: the `saguaro_rt_<backend>` wiring rides with item 4 / ARCH 14's one-CMake-project). The plan names the Metal backend "under metal_compat" explicitly and that one IS wired (engines/qfn/metal/CMakeLists.txt:69-78); the plan's own acceptance wording for HIP is the mangonel syntax check. Recorded as a scoping judgement, not a missing item - see the conformance table.

## Checks that passed (with evidence)

- **Plan conformance** (PLAN-p2-ledger-lib.md, no PLAN-UPDATE/RCA named by it):

| # | Required item | Status |
|---|---|---|
| 1 | runtime/mem Ledger: owner tags, per device + host, reserve/commit/release, totals and per-owner views | done (53e8980a3e, a14b4e48c2) - but see F1: `table()` mislabels the non-device views; the per-owner/per-device numbers themselves are correct |
| 2 | CUDA and HIP backends | done at source level (53e8980a3e): `runtime/mem/src/backend_cuda.cpp` is the one source, every name it uses is mapped in include/maya/hip_compat (`python tools/check_hip_compat.py` re-run here: passes). Build wiring deferred to item 4 (F5, noted); the mangonel HIP syntax check is manager work per the plan's own wording (F4) |
| 3 | Metal backend under metal_compat | done (bdc189c4c1): the same source compiles into `strata_gpu_metal` with metal_compat first (engines/qfn/metal/CMakeLists.txt:69-78); the two shim names it needed exist (engines/qfn/metal/include/metal_compat/cuda_runtime.h:32, 44) and every other name the backend uses resolves there (cudaMalloc/Free/HostAlloc/FreeHost/HostRegister/HostUnregister/GetDevice/SetDevice/MemGetInfo, lines 68-119; `strata::gpu::kErrorInvalidValue` exists, engines/qfn/metal/include/strata/gpu/runtime.hpp:24). The real Mac build is macOS-only - manager work |
| 4 | Unit tests on CPU with a fake device backend | done (a14b4e48c2): `runtime/mem/tests/ledger_test.cpp`, registered as `mem_ledger_test` (CMakeLists.txt:411-418, under MAYA_BUILD_TESTS). Re-run in this review: 102 checks OK plain, under `-fsanitize=address,undefined`, and under `-fsanitize=thread` (all CPU-only) |
| 5 | REPORT-p2-ledger-lib.md: API, files, tests, "Rules checked" | done (33a1d0429c): sections 1-4 cover all four; the report's claims verified here match what it says (102 checks, check_hip_compat passes, observe-only) |

- No required item is missing or deferred by the coder: the only things left for the manager are the three GPU-host checks the plan itself places elsewhere (F4/F5, listed below).
- **No test changed from answered to refused/fails; no weakened assertion** - every test in the diff is new. The one gap is coverage, not weakening: `table()` is never checked for non-device slots, which is how F1 slipped through.
- **Locks**: `mu_` is a non-reentrant `std::mutex`; no nested acquisition anywhere - `alloc()` (ledger.hpp:169-190) releases `reserve()`'s lock before taking its own, and the locked public methods call only the `*_locked` twins (ledger.hpp:409, 442) while holding it. The step-2 race fix (chunk id returned under alloc's single acquisition) is present and the TSan run is clean.
- **Threads / stdout**: the library writes nothing to stdout; the test prints one line at the end. The concurrency block (two mutating threads + a lock-free reader, ledger_test.cpp:344-372) ends with zero leaked chunks/reservations/bytes.
- **Feature OFF is unchanged**: nothing outside runtime/mem references the Ledger (grep for `saguaro/mem`, `mem::Ledger`, `make_cuda_backend` across the tree: no hits outside runtime/mem and the metal CMake wiring). The top-level CMake change only adds a test target under `MAYA_BUILD_TESTS`; the metal library gains one observe-only source. No engine path can change.
- **Generated files**: serve/qfn_engine.py and the rest of serve/ untouched.
- **Paths / secrets**: no path outside the repo, no secrets in the diff.
- **ARCH 5.1 shape**: reserve/commit(=back)/unback/retag/note_overhead/bytes/table all present; `alloc`/`free_block` covers the one-shot shape; VMM lo/hi windows inside a reservation are P3's DeviceArena (report open question 1) - consistent with the plan's observe-only scope.
- **MEM-11**: `retag` (ledger.hpp:151-165) moves owner/conv only, never touches the backend, refuses cross-device moves - tested (ledger_test.cpp:240-287).

## Left for the manager (GPU / other-host work, none run in this review)

1. HIP syntax check on mangonel: `python tools/hip_syntax_check.py --rocm <rocm-install> runtime/mem/src/backend_cuda.cpp` (plan item; expect clean - every name is hip_compat-mapped, check_hip_compat.py passes here).
2. CUDA compile: `nvcc -std=c++20 -c runtime/mem/src/backend_cuda.cpp` on a CUDA host.
3. The Mac Metal build (`cmake -S engines/qfn/metal ...` on macOS) - the new source was syntax-checked here over metal_compat, the real build is the Mac's.
4. After F1/F2 are fixed: re-run `mem_ledger_test` (plain + TSan) and add the per-kind `table()` check the fix should carry.