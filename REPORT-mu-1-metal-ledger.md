# REPORT-mu-1-metal-ledger - MU-1: every Metal allocation recorded in the Ledger with its owner

Plan: PLAN-mu-1-metal-ledger.md (base rel-140b9 / v1.4.0-beta.9; DESIGN ref/DESIGN-metal-unify.md row MU-1,
ref/MU-1-row.md, Ken's answers ref/DECISIONS-ken-metal-unify.md). Branch saguaro/q1-mu-1-metal-ledger, three
work commits + this report. Off-card only (this host has no Mac): no GPU binary run, no engine, no nvidia-smi;
CPU-only checks, one at a time; all temp output under scratch/; relative paths only.

## 1. What changed

The window's buffers were the Ledger's one blind spot on Metal (DESIGN 1: "The Ledger cannot see the window's
K/V, arena, dense weights or prompt buffers" - mtl::Context is the second Metal face beside strata::gpu). MU-1
routes every mtl::Context allocation through one thin recording hook in mtl_rt, so each lands in the process
Ledger with its owner, and makes the Monitor's VRAM parts read the Ledger instead of the window's own sums.
No behaviour change: same sizes, same order, same buffers - only the record is new.

**Step 1 (4fac0c566) - the route.** NEW engines/qfn/metal/src/mtl_ledger.hpp: the observe-only hook, the
mem_route pattern minus the CUDA names mtl_rt must not pull in. note_alloc / note_free / note_replace over a
tracked-handle map into the Ledger under Where::unified device 0 (one pool, CTX-3). The engine injects the
process Ledger once (use(&mem_route::ledger())); the standalone kernel programs (which link mtl_rt alone)
record into a fallback Ledger of the route's own, so nothing is lost and nothing changes for them.
mtl_rt.h/.mm: alloc / alloc_lazy / wrap carry an owner (default Owner::other), the owner travels with the
mtl::Buffer, free / free_lazy un-record BEFORE the release (mem_route review F2: the handle cannot be re-taken
under the record), rewrap (the arena giving way to a K/V and growing back) moves the bytes to the new buffer
under the same owner, alloc_lazy counts the logical bytes not the page rounding. wrap_view (new): a second
view over memory the Ledger already counts (a prompt buffer inside an arena chunk) records nothing, so the
pages are charged once - by the arena's own buffer. mtl_rt's CMake target gains runtime/mem/include (PUBLIC,
so the engine and the kernel-tree tests see the Ledger headers through it).

**Step 2 (ee4cf7a10) - the owners.** window.cpp: the injection at init (the one Ledger, not a second);
Owner::weights - the mapped model wrap, the Q8_0 HC copy, the PLE conv weight, the drafter's weight buffers
(mnorm_, mq8_, Wm_, Wme_); Owner::kv - the slot K/V, scales, pooled rows and the indexer's tail/dead (as
vram_parts always counted them); Owner::drafter - the drafter's K/V sets and their tail/dead; Owner::scratch -
the prompt chain's (prompt_chain.inc) and the prompt GEMM's buffers and the MTP prefill's embedding rows,
except the prompt buffers placed inside the arena's chunks (wrap_view, recorded nowhere); kv_resize's grow
keeps each buffer's own owner. stream.cpp: the dense buffer Owner::weights, the arena chunks and smap
Owner::experts (the give-way's rewrap keeps the chunk's owner through the route); region_in_arena() tells the
prompt's placement apart (a chunk region is a view; a standalone region is the prompt's own allocation).
Untagged sites - the window's run scratch, the RoPE/score tables, the coop probe - stay Owner::other, as
vram_parts' "act stays what is left" has always treated them.

**Step 3 (d2cba6293) - the reader.** generate.cpp's metal_vram_parts reads the Ledger's owner rows on the
unified pool: weights <- Owner::weights, kv <- Owner::kv + Owner::drafter (the drafters' K/V, as the window's
own sum always counted them), pool <- Owner::experts, prompt <- Owner::scratch. The row's deletion: the
window_vram_parts seam (G:543-560's call, its declaration, Window::vram_parts and the window.cpp definition)
is gone; the three call sites (the start's line, the first request's, the beat's) keep their shapes.

## 2. Files

| File | What |
|---|---|
| engines/qfn/metal/src/mtl_ledger.hpp | NEW - the recording route (hook, tracked handles, fallback Ledger) |
| engines/qfn/metal/src/mtl_rt.h | the owner parameter on alloc/alloc_lazy/wrap, Buffer::owner, wrap_view |
| engines/qfn/metal/src/mtl_rt.mm | the hook calls in every allocation/free path |
| engines/qfn/metal/CMakeLists.txt | mtl_rt's include dir: runtime/mem/include (PUBLIC) |
| engines/qfn/metal/tests/mtl_ledger_test.cpp | NEW - the host unit test (fake context) |
| CMakeLists.txt | the ctest seat mtl_ledger_test (beside mem_ledger_test) |
| engines/qfn/metal/src/engine/window.cpp | the injection, the owner tags, the seam's deletion |
| engines/qfn/metal/src/engine/stream.cpp / stream.h | the arena's owners, region_in_arena() |
| engines/qfn/metal/src/engine/prompt_chain.inc | the prompt chain's scratch tags |
| engines/qfn/src/program/generate.cpp | metal_vram_parts reads the Ledger; the seam declaration gone |

## 3. Tests run (CPU only, one at a time) and their results

| Check | Result |
|---|---|
| mtl_ledger_test (new ctest seat; scratch/build configure rc 0) | 36 checks OK, ctest 1/1 Passed - the plan's two shapes pinned: alloc -> a Ledger entry with the owner and the bytes, free -> the entry gone; plus owners apart, the table's five owner rows, alloc_lazy's logical bytes, rewrap, wrap_view, the degenerate shapes, the fallback-vs-injected Ledger |
| tools/check_non_linux.py | rc 0: 32 of 33 sources checked (both worlds compile and define the same strata:: symbols), 1 phase-1 skipped (mtp.cpp, ggml.h, no checkout - named by the tool); phase 2: 640 kernel entry points declared, 561 called, all defined in every backend, 4 phase-2 skips, all pre-existing - mtp.cpp and native_expert.cpp (ggml.h, no checkout), pool.cpp (a platform header declares nothing for it in this box's Mac-approximation world), generate.cpp (its strata_fmt/sf_json.h include the Metal build resolves through the repo's src/ seat, which the tool's include list lacks) |
| the changed generate.cpp part, verified by hand (the mu-2 report's shape, since the tool skips the file) | the new metal_vram_parts body, verbatim (scratch/mvp_body.inc), compiled in the non-Linux world (-U__linux__, SAGUARO_GPU_METAL=1, the tool's stub headers): rc 0 (scratch/mvp_check.cpp) |
| tools/test_check_env_ban.py | Ran 11 tests, OK; the tool itself on the tree: rc 0, 3125 reads all in the allowlist (2271 pairs) - MU-1 adds no env read |
| tools/test_config_names.py | Ran 29 tests, OK |
| tools/test_engine_env_names.py | Ran 8 tests, OK |
| tools/gen_region_map.py --check | rc 0 (the R07 metal_vram_parts and R01 metal_engine anchors still resolve) |

Not run (this host): the Metal build (macOS only), any GPU test, the engine. No serve/qfn_engine.py, no
wire/, no tuning/ file touched; no test weakened.

## 4. The Mac check owed (the manager's)

- **The Metal build compiles.** window.cpp, stream.cpp, prompt_chain.inc and mtl_rt.mm are macOS-only and no
  tool here compiles them (check_non_linux's set is the shared host sources; mtl_rt.mm is .mm). The qfn-metal
  CI job (or a Mac configure of engines/qfn/metal) is the compile check. Watch: window.cpp's new
  `#include "strata/core/mem_route.hpp"` under metal_compat (generate.cpp proves the include works in the
  Metal world), and mtl_rt's new runtime/mem/include seat.
- **GM reconcile (MU-1's acceptance, the row's card check): Ledger vs phys_footprint within 256 MiB** at load,
  after a 100K conversation, after a give-way, after a drop - on the M2 Max, the production config, the
  Qwen4-35B-A3B UD-Q4_K_XL, streaming and resident modes. The reconcile reads the process Ledger's table
  (strata::mem_route::ledger().table()); the window's parts are in it now.
- The Monitor's VRAM line figures after MU-1 (weights / kv / pool / prompt=) against the pre-MU-1 line: the
  drifts below (§5) should be visible and explainable there.

## 5. Open questions

1. **Figures drift, by design, and the reconcile must bound them.** The full drift list (every item a truer
   count of what the process holds; none was measurable here):
   - **weights row**: the old sum was W_ + Q8_ only; it now also counts the drafter's weight buffers
     (mnorm_, mq8_, Wm_, Wme_), plekw_ (the PLE conv weight, window.cpp), the dense buffer (stream.cpp), and -
     the largest term - the host code's routed device copies: on Metal the shared host still uploads them
     (spec.weights_mapped_own_residency is false in production, set true only in tests/mu7_host_residency_test.cpp)
     under Scope Owner::weights (weights.cpp), the routed cudaMalloc records them Where::unified, and
     purge_device_allocations (gpu/runtime.cpp) frees them WITHOUT un-recording (open question 2's mechanism) - so
     the row, and the Monitor's line with it, carries the purged copies too.
   - **prompt row**: the old figure was the stream's standalone_bytes_ only (0 in the arena); it now counts the
     prompt GEMM's standalone buffers, the prompt chain's, and the MTP prefill's embedding rows (window.cpp).
   - **pool row**: the Ledger's current chunk bytes differ in shape from the old arena_live_ (original minus
     retired, stream.h) after give-way/grow_back rewraps, and the row now carries the smap term (stream.cpp).
   Open question 2 frames the host's routed records as a reconcile suspect; the Monitor's own line is affected
   the same way - read the drift list with it when the Mac's GM reconcile (MU-1's acceptance) sees these first.
2. **The Metal ledger carries the host code's routed records too** (kRouteUnified: on Metal every routed
   cudaX allocation is Where::unified). Two consequences the reconcile will see: the host's device weight
   copies are recorded at upload and NOT un-recorded when purge_device_allocations frees them (the route
   records, the purge does not un-record - a pre-existing P2 gap; MU-9's one-runtime merge is where it closes),
   and the host's pinned staging rides the same pool. If the reconcile comes out over 256 MiB at load, this is
   the first suspect; the fix (route-aware purge, or a Metal-only exclusion of the host's records from the
   reconcile) is MU-9/P3 work, not MU-1's.
3. **Owner::kv is one row, no conversation.** MU-1 records owners; the per-conversation tag (and the claims
   that carry it) is MU-2's.
4. **pc_setup's `b = PromptBufs{...}` reassignment drops the old prompt chain's buffers without freeing them**
   (a pre-existing MTLBuffer leak when the chunk size grows): the Ledger keeps counting them, consistent with
   the memory still being held, but the records are never un-tracked. Worth folding into MU-6/MU-7's prompt
   path work.
5. **ci-metal-configure is not in this tree** (no tools/check_metal_cxx.py at this base - the plan's "if it is
   in the tree" clause): the Metal C++ pre-check rides neither this branch nor its checks.
6. **The window's run scratch stays Owner::other** (R_, the activations, the RoPE/score tables): `act` keeps
   its meaning (what is left). If MU-2's evictables want a named scratch tier on unified, the tags are the
   one-line changes at the sites listed in step 2.