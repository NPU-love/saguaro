# REPORT-p2-route-allocs - PLAN-p2-route-allocs.md (1.4 P2 item 4: route every QFN allocation through the Ledger with owner tags + the raw-alloc lint)

ref/PLAN-migration.md P2 item 4, ref/ARCH-saguaro.md 14 (and 5.1, 2.1, 17.1), ref/SPEC-saguaro.md MEM-1/MEM-2/MEM-6, ref/DECISIONS.md D-039.
Five commits (one per step, plus one fixup), all on branch `saguaro/q1-p2-route-allocs`: step 1 `22a6100906`, step 2 `6247fe4c3e`, fixup `a2f39d6735`, step 3 `99c2709aaf`, step 4 `27afea7512`. No GPU was used: no CUDA/HIP test binaries, no engine, no nvidia-smi; the GPU-side checks are listed for the manager at the end. The item is observe-only: every routed call performs the exact raw call - flags, device and error codes untouched - and records the result in the Ledger; the admission does not change.

## 1. What changed

**Step 1 (22a6100906) - the Ledger's observe-only accounting API.**

- `runtime/mem/include/saguaro/mem/ledger.hpp` - `note_alloc(Where, dev, node, bytes, Tag)` and `note_free(...)`. note_alloc charges the owner row, the per-conversation row and the view's backed bytes exactly as a commit would (reserved stays the planner's room - P3's DeviceArena fills it), never touches the backend, and refuses an invalid owner, zero bytes or a slot outside the space. note_free is the paired un-record and its backed clamp cannot underflow. The Ledger's mutex is the only lock (ARCH 2.1).
- `runtime/mem/tests/ledger_test.cpp` - a 19-check block on fresh owner+slots (blas_ws dev 5, graph_pool conv 21, vision pinned node 1): the charge, the per-conversation row through table(), the free, the peak staying, the three refusals, the clamp and the host-kind node slot. mem_ledger_test 138 checks OK plain, ASan+UBSan and TSan - one at a time.

**Step 2 (6247fe4c3e) - the routing layer.**

- `engines/qfn/include/strata/core/mem_route.hpp` (new) - the route. `routed_cudaMalloc / routed_cudaFree / routed_cudaHostAlloc / routed_cudaFreeHost / routed_cudaMallocHost / routed_cudaHostRegister / routed_cudaHostUnregister` (plus the `routed_hipMalloc / hipFree / hipHostMalloc / hipHostFree` spellings under the HIP guards) perform the exact raw call and then record it in the process Ledger via step 1's note_alloc / note_free, under the ambient owner `Scope` (RAII, thread-local; `Owner::other` outside any scope). One source for the three builds like the backend (ARCH 14 / 17.1): `<cuda_runtime.h>` resolves to the real CUDA header, the HIP shim (hip_compat maps every name) or metal_compat, so the wrappers' raw calls ARE cudaMalloc / hipMalloc / strata::gpu::malloc_device. Metal records every kind as `Where::unified` (SAGUARO_GPU_METAL, CTX-3). The Ledger is process-wide and leaked on purpose (a routed free can run at process exit - vmm.cpp's exit watch exists for the same reason); its backend is an `ObserverBackend` placeholder that refuses everything, because P2 records allocations, it does not allocate through them - P3's DeviceArena swaps in `make_cuda_backend()` and the wrappers lose their raw calls. Tracked pointers (ptr -> Record under their own mutex) make the frees' half exact: a pointer the route never saw (another library's) is a pure pass-through.
- `engines/qfn/include/strata/core/guarded_waits.hpp` - includes mem_route FIRST (the wrappers capture the raw calls before the guard macros exist - no recursion; the stub test pins it with a later cudaFree macro) and routes its checked frees through the layer (`raw_wait::free_device / free_host / host_unregister` call the routed wrappers), so a guarded free stays guarded AND reaches the Ledger.
- `engines/qfn/CMakeLists.txt` - one directory-scope `include_directories` line for `runtime/mem/include` (the engine, tests and benches all compile routed sources); the backend source is NOT compiled here yet.

**Fixup (a2f39d6735) - C++17 aggregate init.** Scope's `Tag` member init uses braces, not parentheses: Tag is an aggregate and C++17 (which a few qfn test targets pin via `cxx_std_17`) has no parenthesized aggregate init, C++20 restored it (P0960). The engine builds at C++20 so the old form compiled there, but mem_route.hpp must serve every standard its includers use. The stub mini test now passes at -std=c++17 and -std=c++20, plain and under ASan+UBSan.

**Step 3 (99c2709aaf) - every allocation in engines/qfn goes through the route.**

- The rewriter (scratch/p2-route-allocs/rewrite.py - a code-mask scanner: comments, strings and char literals skipped) qualified 2173 call sites in 163 files to `strata::mem_route::routed_*` and added the mem_route.hpp include to every rewritten file (verified: none missing). The 141 raw `cudaFree / cudaFreeHost / cudaHostUnregister` call tokens inside the 12 files that include guarded_waits.hpp are left alone by design - the guard macros route them through raw_wait (see step 2) - and generate.cpp's six pre-guard frees at the top of the file (before the guard include) are routed by hand. Counting convention (review F5): 141 is the masked token count of code in the 12 guarded files; the step 3 commit's "147" additionally counted the six guard-macro definition tokens in guarded_waits.hpp itself (three `#undef` + three `#define` - the macros, not call sites), and this report's original "137" was simply wrong; the design point is unchanged either way - the guard macros route every one of them. The two `__wrap_cudaFree` / `__wrap_cudaFreeHost` definitions in tests/core/split_lend_complement_test.cpp are linker-wrap shims, not call sites, and keep intercepting the raw symbol whoever calls it.
- `engines/qfn/src/core/vmm.cpp` - the driver-API VMM path cannot be text-rewritten (cuMemCreate / hipMemCreate are behind resolved function pointers), so it records by hand: `vmm_chunk_new` calls `track_alloc` with the allocation handle as the tracked pointer (a driver handle is never a process pointer) and `vmm_chunk_free` calls `track_free` once the raw release succeeded, on both the CUDA and the HIP v6 branch, skipping the exit-watch path exactly as the raw call does. The ambient Scope (kv / experts) tags the owner.
- 24 owner scopes (innermost wins) tag the big owners by hand - the full table in section 4. Everything else records as `Owner::other`, which is the honest state until P3's claims (MEM-6) refine it.

**Step 4 (27afea7512) - the raw-alloc lint.**

- `tools/lint/raw_alloc.py` (new) - fails the build on a raw allocation call under `engines/`. The token list is ARCH 5.1's seven (cudaMalloc, cuMemCreate, cuMemMap, hipMalloc, hipHostMalloc, cudaHostRegister, newBuffer) plus the host family the P2 routing item names (cudaMallocHost, cudaHostAlloc, cudaMallocManaged, hipHostRegister, hipMallocManaged). Comments, string and char literals are blanked before the scan (decltype(&cuMemCreate) and resolve("cuMemCreate", ...) do not count) and the lookbehind rejects a word character before the token, so the route's own routed_cudaMalloc never matches. Frees are not flagged: the route pairs them through its tracked pointers. Scope is engines/ (the plan: the lint fails on a raw allocation in engines/qfn, the allowlist is for the other engines at their P7 ports); runtime/mem is the ledger's own home ("outside mem/", ARCH 5.1) and is not scanned.
- Exempt by design, not by entry: the route (mem_route.hpp - the one place qfn calls the raw names), the HIP name mapping (hip_compat/), the Metal project (metal/, ARCH 17.1) and vendored code (third_party/).
- `tools/lint/raw_alloc_allow.txt` (new) - the expiring allowlist (MEM-1, SPEC 12-15 S-2, D-039): one entry per line, `path<TAB>phase<TAB>reason`, the phase being the milestone that removes the entry; malformed entries are an error (exit 2), never a silent pass. It ships with no active entries: engines/qfn left it in P2, as MEM-1's only-shrinks rule requires. Each other engine joins at its P7 port.
- `tools/test_raw_alloc_lint.py` (new) - 8 checks: the lint passes on the repo; a synthetic raw call under a synthetic root fails it with file:line; a file or directory entry turns the failure into a pass; a malformed entry is an error; comments/strings/literals/decltype pointers/routed_* spellings never count; no engines/qfn entry may exist in the allowlist; ARCH 5.1's seven tokens are all present.
- `.github/workflows/tests.yml` - a named CI step (the check_hip_compat precedent) plus the existing `unittest discover -s tools` step picks the test up.

## 2. Files

| File | State |
|---|---|
| `runtime/mem/include/saguaro/mem/ledger.hpp` | note_alloc / note_free (step 1) |
| `runtime/mem/tests/ledger_test.cpp` | +19 checks (step 1) |
| `engines/qfn/include/strata/core/mem_route.hpp` | new (step 2), brace-init fix (fixup) |
| `engines/qfn/include/strata/core/guarded_waits.hpp` | raw_wait routed through the layer (step 2) |
| `engines/qfn/CMakeLists.txt` | directory-scope runtime/mem/include (step 2) |
| 163 files under `engines/qfn/` | routed calls + the mem_route.hpp include (step 3) |
| `engines/qfn/src/core/vmm.cpp` | manual VMM track_alloc / track_free, both branches (step 3) |
| `tools/lint/raw_alloc.py`, `tools/lint/raw_alloc_allow.txt`, `tools/test_raw_alloc_lint.py` | new (step 4) |
| `.github/workflows/tests.yml` | +1 named CI step (step 4) |

The rewriter and the verification stub live in scratch/p2-route-allocs/ (rewrite.py, stub/cuda_runtime.h, route_mini_test.cpp) - scratch, not committed; the manager may archive them.

## 3. Tests run and their results (all CPU-only)

| Test | Result |
|---|---|
| `mem_ledger_test` (g++, fake backend) plain / ASan+UBSan / TSan - one at a time | 138 checks OK each |
| route mini test over the scratch CUDA stub: C++17 plain, C++20 plain, C++17 ASan+UBSan, C++20 ASan+UBSan | 31 checks OK each (the leaks ASan reports are the test's own stub_malloc and the deliberate Ledger leak) |
| the SAGUARO_GPU_METAL shape of mem_route.hpp compiles over the stub | clean |
| `python engines/qfn/tests/core/guarded_waits_test.py` (steps 2, 3, 4) | all passed |
| `python tools/check_hip_compat.py` (steps 2, 3, 4) | passes |
| code-mask rescan of engines/qfn after step 3 | 0 raw allocation-family call sites outside the exempt files |
| include check: every one of the 163 rewritten files has the mem_route.hpp include | none missing |
| `python tools/lint/raw_alloc.py` on the repo (step 4) | exit 0 |
| `python tools/test_raw_alloc_lint.py` (step 4) | 8 checks OK |
| `.github/workflows/tests.yml` parses as YAML | clean |

No engine was built at delivery time, and the original line here ("no nvcc/hipcc here") was inaccurate - what hid finding F1 (review REVIEW-RESULT.md): nvcc 13.1 is present at /usr/local/cuda/bin/nvcc (just not on PATH), and the review's compile-only sweep with it built ~150 of the 163 rewritten files clean - the one failure was F1, the strata_mmq_w4a4 include-dir break, fixed after the review. hipcc is still absent. No GPU binary was run; no engine; no nvidia-smi.

## 4. Routed counts per owner

Attribution is runtime (the ambient Scope at the allocation), so the static counts are: where the bytes come from, and who tags them.

**Call sites (step 3):** 2182 explicit `strata::mem_route::routed_*` call tokens tree-wide in 164 files - CUDA family 2068 (cudaMalloc 937, cudaFree 1002, cudaHostAlloc 54, cudaFreeHost 51, cudaMallocHost 7, cudaHostRegister 13, cudaHostUnregister 4), HIP spellings 114 (hipMalloc 46, hipFree 42, hipHostMalloc 13, hipHostFree 13) - split as 2173 rewriter-qualified + 6 hand-routed in generate.cpp (both inside the 163 files the rewriter touched) + 3 in guarded_waits.hpp (the raw_wait helpers; the include-side file, the 164th). The mem_route.hpp wrapper definitions themselves (11) are not call sites and are not counted. Plus the 141 macro-routed raw frees in the 12 guarded files (convention above) and 4 manual VMM track calls in vmm.cpp (2 track_alloc + 2 track_free).

**Owner scopes (24 sites in 13 files; innermost wins; everything else records as `Owner::other`):**

| Owner | Sites | Tags |
|---|---|---|
| weights | 7 | the two generate.cpp arenas (split stage included) + the image position table; `WeightTable::load`; `MtpDrafter::load / make_q4_dense / bind` (the draft model's weights) |
| kv | 3 | `BasinKvPool::init / export_rows_f16 / import_rows_f16` |
| experts | 7 | `FileExpertSource::claim_stage / pin_cache_complement / reserve_exchanges`; `ForesightSwap::init`; `ExpertCache::open / ensure_blocking_staging`; `RemoteExperts::open` |
| pinned_staging | 3 | the pinned_ring grow path (both slots); `numa_host_alloc` |
| scratch | 3 | `Verifier::init`; the `DeviceArena` constructor; the session replay residual |
| comm | 1 | `PeerExperts::open` (peer-access transfer buffers) |

The VMM chunks (kv and experts) take their owner from the ambient Scope at `vmm_chunk_new` - the handle-keyed Record carries the bytes and tag to `vmm_chunk_free`. The per-owner BYTE table (the one MEM-2 prints) needs a running process: the manager's on-card run fills it (section 6). `Owner::other` holds most sites by count until P3's claims (MEM-6) and the DeviceArena convergence (P3) refine attribution.

## 5. Rules checked

- **MEM-1** - one component (the Ledger) makes/records every allocation: qfn's every allocation and free goes through the route into the Ledger; raw calls outside the boundary files now fail the lint (CI step added); the lint is scoped per directory (engines/) with the expiring allowlist (path, phase that removes it) at `tools/lint/raw_alloc_allow.txt`; the allowlist only shrinks and engines/qfn left it in P2 (zero entries, pinned by a test).
- **MEM-2** - the Ledger knows per device and host backed per owner and per conversation: note_alloc charges the owner row, the conv row and the view (step 1, 19 checks).
- **MEM-6** (part) - a conversation's K/V is charged once, to the conversation: the kv scopes and the Tag's conv field carry it; the Scope takes a ConvId, current scopes pass kNoConv - per-conversation tagging lands with the claims work (P3).
- **CTX-3** - unified memory is one pool counted once: the Metal shape records every kind as `Where::unified`.
- **ARCH 2.1** - the Ledger's mutex is the only lock, taken around accounting at allocation events (where a commit would run), never inside a kernel launch; the route's tracked map has its own short mutex.
- **ARCH 5.1** - the lint's token list is exactly the section's seven plus the host family; the Ledger's note_alloc/note_free pair with the reserve/commit model (reserved stays the planner's).
- **ARCH 14** - one source for the three builds: mem_route.hpp resolves `<cuda_runtime.h>` to the real header, the HIP shim or metal_compat exactly as the backend does; check_hip_compat.py passes.
- **ARCH 17.1** - the Metal project keeps its own backend under the shim; the route records Metal as unified and the lint exempts metal/ by design.
- **D-039** - the allowlist mechanism (Ken 12-15, S-2) is the one built here: path + phase + reason, only shrinks.

## 6. What stays with the manager (GPU tasks)

1. The CUDA build of engines/qfn (full) and its CPU test suite - the rewritten files went through a real nvcc 13.1 in the review's compile-only sweep (all clean except F1, since fixed), but a full rebuild after the review fixes, the TAB configuration (prefill_mmq_tab_test) and running the test binaries stay with the manager.
2. The HIP build and the mangonel HIP syntax check (`tools/hip_syntax_check.py`) - the routed_hip* wrappers and the vmm.cpp HIP branch are compile-checked only against the stub.
3. The Mac Metal build - the SAGUARO_GPU_METAL shape compiles over the stub, not over real Metal.
4. An on-card run printing the Ledger's table(): the per-owner / per-conversation backed-bytes rows (MEM-2) - the runtime half of section 4's table.
5. Optional: the lint's named CI step is in tests.yml; wiring it into the release gate as well is the manager's call.

## 7. Open questions / follow-ups

- **P3 convergence** - the Ledger's backend (`make_cuda_backend()`) replaces the ObserverBackend; the routed wrappers lose their raw calls and allocate through the backend; the tracked-pointer map disappears (the backend owns the pointers). This report's route is the observe-only half of that design.
- **hipMemCreate / hipMemMap** (the HIP VMM path) are not lint tokens - ARCH 5.1's list names the CUDA driver API only - and vmm.cpp records them manually. If the manager wants them linted, either the wrappers grow a granularity hint or P3's DeviceArena absorbs the VMM path entirely.
- **std::malloc engine-host allocations >= 64 KiB** (MEM-1's "engine-owned host") are not routed or linted in P2: the plan item names cudaMalloc/hipMalloc/VMM/host pins, and plain host malloc in engine code is a separate sweep.
- **Top-level src/** (the maya / ik2 engines) is outside the lint's engines/ scope; per MEM-1 each joins the allowlist at its P7 port.
- **Per-conversation tagging** (MEM-6 claims) needs the Scope's ConvId filled by the conversation threads - P3.