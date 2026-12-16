# FIX-REPORT.md - the REVIEW-RESULT.md findings, fixed

Two commits on top of the review (5a7854172d): `eceabb77ff` (F1) and `39ef0100e6` (F2), plus this report. No GPU was used: no CUDA/HIP test binaries, no engine, no nvidia-smi; everything below is CPU-only inside this worktree. The GPU-host checks are listed for the manager at the end.

## Finding -> what changed (or why not)

### F1 (major, blocking): `table()` mislabels the where/dev/node of every non-device view - FIXED (eceabb77ff)

- `runtime/mem/include/saguaro/mem/ledger.hpp`: the slot layout (`base_of`: device 0..15, unified 16..31, host_pageable 32..47, host_pinned 48..63) and the `Where` enum order (device, host_pageable, host_pinned, unified) disagree for three of the four kinds, and `view_where` cast `slot / kMaxSlots` through the enum - so unified read as `host_pageable`, host_pageable as `host_pinned`, host_pinned as `unified`, and `view_dev`/`view_node` followed the wrong `where`. Fix: one source of truth - a `kSlotKinds[4]` table in slot order that BOTH `base_of` and `view_where` now read, so the slot layout and the table's labels cannot drift apart again (the review's "explicit base->Where mapping matching base_of" option; the slot layout itself is unchanged, so nothing else moves).
- `runtime/mem/tests/ledger_test.cpp`: the gap that let it through - `table()` was never checked for the non-device slots. Added a per-kind block (the review's suggestion): one reserve+commit window per kind mirroring the review's probe (unified dev 1, host_pageable node 0, host_pinned node 3, device 2), then `table()` must show a view with the right `where` AND `dev`/`node` AND `backed`, carrying the right owner row - 17 new checks. Each of them fails against the old `view_where` (the mislabelled views are exactly what `view_of` looks for and does not find).
- Verified (CPU-only): the review's own probe (`scratch/p2-review/table_probe.cpp`, rebuilt) now prints `device dev=2 / unified dev=1 / host_pageable node=0 / host_pinned node=3` (before: `device dev=2 / host_pageable node=1 / host_pinned node=0 / unified dev=3`); `mem_ledger_test` 119 checks OK plain, under `-fsanitize=address,undefined`, and under `-fsanitize=thread` - the review's left-for-manager item 4 ("re-run plain + TSan, add the per-kind table() check") is done here.

### F2 (minor): `free_host` un-tracks a pinned pointer before the free can fail - FIXED (39ef0100e6)

- `runtime/mem/src/backend_cuda.cpp`: `free_host` erased from `pinned_` first, so a failed `cudaFreeHost` left the pointer no longer known pinned and any Ledger retry (the Ledger deliberately retries - a failed backend free keeps the chunk, "bytes stay counted") reached the `std::free` branch on a `cudaHostAlloc` pointer: UB/abort. Fix as the review prescribed: `pinned_.count(ptr)` decides the path, `cudaFreeHost` runs, and the erase happens only on success - a failed free keeps the pointer known pinned, so the retry takes the `cudaFreeHost` path again. Failure-path only; the success path is unchanged.
- Verified (CPU-only): `g++ -fsyntax-only -std=c++20 -Wall -Wextra` clean over the scratch CUDA stub (the house pattern - no nvcc on this box); `tools/check_hip_compat.py` still passes (no new names - `std::set::count`/`erase` only). The real CUDA compile and the mangonel HIP syntax check stay with the manager (below).

### F3 (nit): a failed chunk free orphans the chunk and skews reserved vs backed - NOT CHANGED, per the review's own scoping

- The review flags this "for P3's unback work rather than blocking": the skew (reservation erased and `reserved_` decremented while a failed-to-free chunk stays charged and backed, so `backed` can end up above `reserved`, and the chunk is unreachable by `unback`/`release`) only manifests when a backend free fails, and the report's "bytes stay counted rather than vanish" is the documented deliberate behaviour. P3's DeviceArena brings VMM sub-chunk unback and reworks exactly this failure path, so a fix here would be reworked there; the failure paths also have no test hook today (the fake backend never fails a free the Ledger can hit), so pinning a fix would mean inventing semantics P3 is about to replace. Left as the review scoped it: flagged, not blocking. If the manager wants it closed before P3, the shape would be: on a failed chunk free, keep the reservation live (skip the `reserved_` decrement and the erase in `release_locked`/`free_block`) so the chunk stays reachable by a later retry - but that is a P3-shaped decision, not a nit fix.

### F4 (nit, informational): the HIP side syntax check on mangonel was not run - NOTHING TO CHANGE HERE, manager work

- This box has no ROCm and mangonel is outside this worktree - the plan's own scoping puts that check on the manager. Listed in the GPU section below. (`tools/check_hip_compat.py` passes here, re-run after the F2 edit: every name the backend uses is mapped in include/maya/hip_compat.)

### F5 (nit, informational): no CUDA/HIP CMake target compiles the backend yet - NOTHING TO CHANGE HERE, item 4's wiring

- The review recorded this as a scoping judgement, not a missing item: the `saguaro_rt_<backend>` wiring rides with P2 item 4 / ARCH 14's one-CMake-project, and the plan's acceptance wording for HIP is the mangonel syntax check (F4). The Metal side IS wired (engines/qfn/metal/CMakeLists.txt) and untouched by these fixes. No action.

## Tests run (all CPU-only, the plan's one test module, one at a time)

| Check | Result |
|---|---|
| `mem_ledger_test` via g++ -std=c++20 -O1 -Wall -Wextra -pthread (fake backend) | 119 checks OK (102 + the 17 new F1 checks) |
| same, -fsanitize=address,undefined | 119 checks OK |
| same, -fsanitize=thread | 119 checks OK |
| the review's table probe (scratch/p2-review/table_probe.cpp, rebuilt) | all four kinds labelled correctly |
| backend_cuda.cpp via g++ -fsyntax-only over the scratch CUDA stub | clean |
| tools/check_hip_compat.py | passes |

## Left for the manager (GPU / other-host - none run here)

1. HIP syntax check on mangonel: `python tools/hip_syntax_check.py --rocm <rocm-install> runtime/mem/src/backend_cuda.cpp` (expect clean - every name is hip_compat-mapped, check_hip_compat.py passes; the F2 edit adds no names).
2. CUDA compile: `nvcc -std=c++20 -c runtime/mem/src/backend_cuda.cpp` on a CUDA host.
3. The Mac Metal build (`cmake -S engines/qfn/metal ...` on macOS) - the backend source feeds `strata_gpu_metal` there; the F2 edit is plain C++ over names the shim already maps.
4. Nothing else: the review's item 4 (re-run `mem_ledger_test` plain + TSan after F1/F2, carry the per-kind `table()` check) was done here on CPU - see the table above.