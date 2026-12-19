# FIX-REPORT.md - mu-1-metal-ledger: fixes for REVIEW-RESULT.md (FIX-FIRST)

Fix pass over the review's findings, one commit each. Base of the pass: 71eae5e02 (the review commit). Every
check re-run CPU-only, one at a time, logs under scratch/; no GPU binary, no engine, no nvidia-smi; relative
paths only; worktree-contained; no sub-agents.

## Findings -> what changed

### F1 (BLOCKER) - mtl_rt.mm's free_lazy no longer compiles (undeclared `bytes`) - FIXED

- Commit 94b3ba335. engines/qfn/metal/src/mtl_rt.mm:214 back to the base's shape:
  `const size_t pg = 16384, sz = (b.bytes + pg - 1) / pg * pg;` (step 1 had left a bare `bytes`, undeclared in
  every scope). Verified against the base first-hand (`git show ba4dc3f9b:engines/qfn/metal/src/mtl_rt.mm`:
  the same line reads `b.bytes`), so the fix pairs with alloc_lazy's logical-bytes record: free() un-records
  the logical bytes while munmap needs the page rounding of `b.bytes`. One word; conformance row 4
  ("same sizes, same order, same buffers") restored - with the regression the Metal engine did not build at all,
  and free_lazy is the live K/V-resize path (window.cpp:3424, kv_resize's `re` lambda).
- Not verifiable on this host (the file is Objective-C++, compiled only on macOS): see the owed list below.

### N1 (nit, comment) - ctx_figures' comment claims a Ledger read the body does not make - FIXED

- Commit 667fd491d. engines/qfn/metal/src/engine/window.cpp:3578-3581 reworded to "the same buffers the
  Ledger's kv and drafter rows count" (the review's own suggested wording). The body still sums the slots' own
  buffers directly - unchanged, comment-only; the figures are the same numbers the Ledger carries.

### N2 (disclosure gap, info) - REPORT open question 1's drift list undersells the Monitor line - FIXED

- Commit 86e11a3b2. REPORT-mu-1-metal-ledger.md open question 1 rewritten as the full drift list: the weights
  row's host routed device copies (the largest term - still uploaded on Metal, weights_mapped_own_residency
  false in production / true only in tests/mu7_host_residency_test.cpp:60,91, recorded under Scope Owner::weights
  at engines/qfn/src/core/weights.cpp, recorded Where::unified by the routed cudaMalloc, and NOT un-recorded by
  purge_device_allocations at engines/qfn/metal/src/gpu/runtime.cpp:327 - so generate.cpp's `weights`, and the
  Monitor's line with it, carry the purged copies too), plus plekw_ (window.cpp:893) and the dense buffer
  (stream.cpp:198) in the weights row; the prompt row's MTP prefill embedding rows (window.cpp:2712); the pool
  row's smap term (stream.cpp:482) and the shape difference between the old arena_live_ (stream.h:55, original
  minus retired) and the Ledger's current chunk bytes after give-way/grow_back rewraps. All citations
  re-verified at the source before writing. No code changed - the drifts are real and disclosed; the list now
  says all of it. The fix to the purge gap itself is MU-9/P3's, as open question 2 and the review scope it.

### N3 (info) - the report's check_non_linux skip list omits native_expert.cpp - FIXED

- Commit a2c2a858d. REPORT section 3's check_non_linux row now names all four phase-2 skips (mtp.cpp,
  pool.cpp, native_expert.cpp, generate.cpp - all pre-existing) and labels the phase-1 skip (mtp.cpp, ggml.h).
  Confirmed by a re-run at the fixed HEAD: rc 0, 32 of 33 checked, the four skips named
  (scratch/fix_check_non_linux.log - identical to the review's log).

### N4 (info) - P4-SPLIT-MAP.md's R07 row names the deleted hook and the stale range - FIXED

- Commit cd0046741. docs/dev/P4-SPLIT-MAP.md's R07 row updated: the unit column reads the process Ledger's
  owner rows (the window_vram_parts seam it replaced is deleted), the range follows the tree (542-562, comment
  block + function), and the anchor lines are current (metal_vram_parts at generate.cpp:549, pipe_dbg_env at
  636). The manifest's R07 anchor (`metal_vram_parts`, func) still resolves, so gen_region_map's --check is
  unaffected - not re-run (the plan names no region-map check; the review grep-verified the anchors).

### N5 (info) - the fake context pins the hook, not the .mm - NOT CHANGED (by design)

No fix is possible or wanted: the plan asked for "a host unit test of the hook with a fake context", and that
is exactly what mtl_ledger_test.cpp is - it pins the hook's contract (the two shapes, owners, the table,
alloc_lazy's logical bytes, rewrap, wrap_view, degenerate) but structurally cannot see .mm-only errors; F1 was
the proof. Changing the test to model the munmap size would test mtl_rt.mm's internals, not the hook, and still
could not compile it here. The manager should read the 36 green checks as hook coverage, not engine coverage -
the macOS Metal build (owed 1 below) is the engine's compile check. Noted here so the record carries it.

## Checks re-run at the fixed HEAD (CPU only, one at a time)

| Check | Result | Log |
|---|---|---|
| tools/check_non_linux.py . | rc 0: 32 of 33 checked, the four named skips (N3's confirmation) | scratch/fix_check_non_linux.log |
| cmake --build scratch/build --target mtl_ledger_test | rc 0 (nothing to rebuild - the test does not compile the changed .mm/.cpp, as N5 says) | scratch/fix_build.log |
| ctest -R "^mtl_ledger_test$" | 1/1 Passed (36 checks OK inside the test) | scratch/fix_ctest_mtl_ledger.log |
| tools/test_check_env_ban.py | OK | scratch/fix_test_check_env_ban.log |
| tools/test_config_names.py | OK | scratch/fix_test_config_names.log |
| tools/test_engine_env_names.py | OK | scratch/fix_test_engine_env_names.log |
| tools/check_env_ban.py on the tree | rc 0, "3125 reads, all in the allowlist (2271 pairs)" | scratch/fix_env_ban.log |

The full ctest suite was not run (the brief names the modules above; the pass touched no other test or
runtime source - the code changes are one word in mtl_rt.mm and one comment in window.cpp).

## GPU / Mac work owed to the manager (none run here)

1. **The macOS Metal build at the fixed HEAD** (the qfn-metal CI job or a Mac configure of
   engines/qfn/metal) - this is the compile check F1 broke and that no tool on this host can perform; it would
   have caught F1 at mtl_rt.mm:214 before merge. Watch with it REPORT section 4's items: window.cpp's
   mem_route.hpp include under metal_compat and mtl_rt's runtime/mem/include seat.
2. **GM reconcile - MU-1's acceptance card check: Ledger vs phys_footprint within 256 MiB** at load, after a
   100K conversation, after a give-way, after a drop (REPORT section 4; ref/MU-1-row.md). If load comes out
   over, REPORT open question 2 is right that the host code's routed records - the purged device copies
   included, N2's additions - are the first suspect; the fix (route-aware purge or a Metal-only exclusion) is
   MU-9/P3's.
3. **The Monitor's VRAM line after MU-1 against the pre-MU-1 line** (REPORT section 4's third item) - read the
   drift list with N2's now-complete additions (REPORT open question 1).

## Process notes

Seven commits in this pass: the five fixes (94b3ba335, 667fd491d, a2c2a858d, 86e11a3b2, cd0046741 - one per
finding, named paths only, never git add -A) plus this report. No Co-Authored-By / Claude-Session /
Assisted-by lines. serve/qfn_engine.py untouched. scratch/ holds this pass's logs alongside the coder's and
the review's. No cd, no git stash, no pkill -f/pgrep -f; no sub-agents; no questions asked; relative paths
only; no path outside the worktree read, listed or written.