# REVIEW-RESULT.md - re-review of `git diff d252157acece3dc63bfe47a89495773890747577..HEAD` (branch saguaro/q1-p2-ledger-lib, 7 commits: steps 1-4, the first review 5a7854172d, and the fixes eceabb77ff / 39ef0100e6 / 26416a094b) against PLAN-p2-ledger-lib.md / REPORT-p2-ledger-lib.md / FIX-REPORT.md

**Verdict: MERGE-WITH-NITS** - the first review's blocking finding F1 (table() mislabels every non-device view) is fixed and independently re-verified here, F2 (free_host un-tracks a pinned pointer before the free can fail) is fixed as prescribed, and the plan's items are all delivered. What remains is the previously-scoped F3 nit (the reserved/backed skew when a backend free fails, deferred to P3's unback work) plus the three GPU-host checks the plan itself places on the manager. Nothing blocks the merge.

Rules checked: MEM-1, MEM-2, MEM-3, MEM-6, MEM-11, CTX-3 (with ARCH 2.1, 5.1, 14, 17.1; D-007, D-012, D-039 - rule ids verified against ref/SPEC-saguaro.md; the brief's plans/arch-next/SPEC-saguaro.md path does not exist in this worktree, ref/SPEC-saguaro.md is the spec here)

## The fixes, verified

### F1 (was major, blocking): FIXED and re-verified (eceabb77ff)

- The fix is the review's first prescribed option and better: a `kSlotKinds[4] = {device, unified, host_pageable, host_pinned}` table in slot order is now the one source BOTH `base_of` (runtime/mem/include/saguaro/mem/ledger.hpp:330-335) and `view_where` (ledger.hpp:352-355) read, so the slot layout and the labels cannot drift again; `view_dev`/`view_node` (ledger.hpp:356-357) follow the corrected `where`. The slot layout itself is unchanged.
- Independently re-verified with the first review's own probe (scratch/p2-review/table_probe.cpp, rebuilt in this review): `table()` now prints `device dev=2 / unified dev=1 / host_pageable node=0 / host_pinned node=3` - all four kinds labelled correctly (before the fix: the three non-device views each carried the previous kind's label).
- The coverage gap the review named is closed: runtime/mem/tests/ledger_test.cpp:395-459 adds a per-kind `table()` block (one reserve+commit window per kind - unified dev 1, host_pageable node 0, host_pinned node 3, device 2 - each view's `where`/`dev`/`node`/`backed` and its owner row pinned, 17 new checks). Each of those checks fails against the old `view_where`: `view_of(Where::unified, 1, ...)` looks for a view labelled `unified`, which the old cast never produced for slots 16..31 (they read as `host_pageable`), so `vu`/`vhp`/`vp` would be null and the check fails.
- `mem_ledger_test` re-run in this review: 119 checks OK plain, under `-fsanitize=address,undefined`, and under `-fsanitize=thread` (102 + the 17 new F1 checks; all CPU-only, one at a time).

### F2 (was minor): FIXED as prescribed (39ef0100e6)

- runtime/mem/src/backend_cuda.cpp:58-72: `pinned_.count(ptr)` decides the path; `cudaFreeHost` runs; the `pinned_.erase` happens only on success (line 66). A failed free keeps the pointer known pinned, so a Ledger retry (the deliberate retry: a failed backend free keeps the chunk, "bytes stay counted") takes the `cudaFreeHost` path again instead of `std::free`-ing a `cudaHostAlloc` pointer. Success path unchanged. No nested lock: `pinned_mu_` is taken in `alloc_host` and `free_host` only, never under another lock and never re-entered.
- `tools/check_hip_compat.py` re-run in this review: passes (the fix adds no CUDA names). The real CUDA compile and the mangonel HIP syntax check stay with the manager (below).

### F3 (nit, unchanged): accepted as scoped - still open, not blocking

- The first review flagged this explicitly "for P3's unback work rather than blocking", and the coder's deferral (FIX-REPORT.md section F3) follows that scoping rather than sidestepping it: the skew (ledger.hpp:447-465 `release_locked` and ledger.hpp:192-215 `free_block` erase the reservation and decrement `reserved_` by the full size even when a chunk's `free_raw` fails, so the chunk is orphaned and `backed` can end above `reserved`) only manifests on a backend free failure, and the fix shape the FIX-REPORT sketches (keep the reservation live on a failed free) is exactly the failure-path rework P3's DeviceArena brings. F3 is not a PLAN item, so the deferral does not trip the plan-conformance rule; it stays recorded here as the one known nit in the merge.

### F4 / F5 (informational): unchanged, manager work - see the list at the end.

## Plan conformance (binding)

PLAN-p2-ledger-lib.md items; the plan names no PLAN-UPDATE or RCA as binding:

| # | Required item | Status |
|---|---|---|
| 1 | runtime/mem Ledger: owner tags, per device + host, reserve/commit/release, totals and per-owner views | done (53e8980a3e, a14b4e48c2) - the first review's F1 labelling bug in `table()` is now fixed (eceabb77ff) and re-verified |
| 2 | CUDA and HIP backends | done at source level (53e8980a3e): `runtime/mem/src/backend_cuda.cpp` is the one source, every name mapped in include/maya/hip_compat (`tools/check_hip_compat.py` re-run here: passes; F2's edit 39ef0100e6 adds no names). Build wiring is item 4's (first review's F5, scoping judgement, not a missing item); the mangonel HIP syntax check is manager work per the plan's own wording |
| 3 | Metal backend under metal_compat | done (bdc189c4c1): the same source compiles into `strata_gpu_metal` with metal_compat first on the include path (engines/qfn/metal/CMakeLists.txt:73-80); the two shim names it needed exist (engines/qfn/metal/include/metal_compat/cuda_runtime.h:32, 44). The real Mac build is macOS-only - manager work |
| 4 | Unit tests on CPU with a fake device backend | done (a14b4e48c2, extended eceabb77ff): `runtime/mem/tests/ledger_test.cpp`, registered as `mem_ledger_test` (CMakeLists.txt:415-418 under MAYA_BUILD_TESTS). Re-run in this review: 119 checks OK plain, ASan+UBSan, TSan |
| 5 | REPORT-p2-ledger-lib.md: API, files, tests, "Rules checked" | done (33a1d0429c), plus FIX-REPORT.md for the fix round (26416a094b): sections 1-4 of the report cover all four; FIX-REPORT covers every finding of the first review with what changed or why not |

- No required item is missing, and nothing required was deferred by the coder: the only deferrals are (a) F3, a nit the first review itself scoped as non-blocking and not a plan item, and (b) the three GPU-host checks the plan places on other hosts.
- **No test changed from "answered" to "refused/fails"; no weakened assertion.** Every test in the diff is new; the fix commits only ADD checks (102 -> 119), and the F1 block is the check the fix was required to carry.
- No PLAN-UPDATE or RCA is named by the plan, so none were checked.

## Checks that passed (with evidence, this review)

- **Tests re-run (the plan's one test module, one at a time, all CPU-only)**: `mem_ledger_test` built with `g++ -std=c++20 -O1 -Wall -Wextra -pthread -Iruntime/mem/include` - 119 checks OK plain; same under `-fsanitize=address,undefined` - 119 OK; under `-fsanitize=thread` - 119 OK. The F1 probe rebuilt and run: all four kinds labelled correctly (output above). `tools/check_hip_compat.py` (python, CPU): passes.
- **Tests really exercise the change**: the F1 block pins each kind's `where`/`dev`/`node`/`backed` and owner row through `table()` and fails against the old `view_where` (argued above); the probe confirms it end-to-end.
- **Locks**: `mu_` (non-reentrant) still has no nested acquisition - the fixes touch no locking path; the F2 change keeps `pinned_mu_` a single acquisition per call (backend_cuda.cpp:60-69) with `cudaFreeHost` inside the critical section, which is safe (no callback re-enters the backend). TSan clean.
- **Threads / stdout**: unchanged; the library writes nothing to stdout, the test prints one line at the end.
- **Feature OFF unchanged**: still observe-only - grep for `saguaro/mem`, `mem::Ledger`, `make_cuda_backend`, `mem_ledger` outside runtime/mem and scratch/ hits only the test registration (CMakeLists.txt:415-418) and the metal CMake wiring (one extra source + include dir, macOS-only target). No engine path, no serve/ file, no behaviour change can reach a card.
- **Generated files**: `git diff d252157..HEAD -- serve/` is empty; serve/qfn_engine.py and the generator untouched.
- **Paths / secrets**: no path outside the repo in the diff; no secrets. The metal CMakeLists references runtime/mem via `${CMAKE_CURRENT_SOURCE_DIR}/../../../` (in-repo).

## Left for the manager (GPU / other-host work - none run in this review)

1. HIP syntax check on mangonel: `python tools/hip_syntax_check.py --rocm <rocm-install> runtime/mem/src/backend_cuda.cpp` (expect clean - every name is hip_compat-mapped, check_hip_compat.py passes here, the F2 edit adds no names).
2. CUDA compile: `nvcc -std=c++20 -c runtime/mem/src/backend_cuda.cpp` on a CUDA host.
3. The Mac Metal build (`cmake -S engines/qfn/metal ...` on macOS) - the new source feeds `strata_gpu_metal` there.
4. (Optional, P3) F3: close the failed-free failure path (keep the reservation live when a chunk free fails) as part of the DeviceArena unback rework - FIX-REPORT.md section F3 sketches the shape.