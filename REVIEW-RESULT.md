# REVIEW-RESULT.md - re-review of `git diff cb55c074667806377473e022cdec0661b277a9b2..HEAD` (branch saguaro/q1-p2-route-allocs, 15 commits: the 6 reviewed - 22a6100906, 6247fe4c3e, a2f39d6735, 99c2709aaf, 27afea7512, 36a493ab84 - plus the 9 review-fix commits 08af95b117, 522a6488b0, a55fdfb3e0, 58f29fad0c, 0f7a29d5b5, e480975fc4, 245909fc53, 5900374e99, bab7abcec4) against PLAN-p2-route-allocs.md / REPORT-p2-route-allocs.md / FIX-REPORT.md

**Verdict: MERGE-WITH-NITS** - the first review's blocker F1 (the CUDA build) and its minor F2/F3 are fixed and independently re-verified here, F4-F8 are resolved as mapped in FIX-REPORT.md, and every plan item is delivered with nothing missing or deferred. No blocking finding; three observations (N1-N3) recorded, none needing a P2 action. The F2 fix is the review's own prescribed option (a) plus a re-track on the failed-free path, and its lock discipline is clean (tracked_mu is always released before the Ledger's mu_ is taken - no nested acquire anywhere in the route). Tests: nothing weakened (ledger_test.cpp is purely additive, 0 removed lines; the 163-file rewrite is token renames + includes, spot-checked; the check-line count in the diff goes 356 removed / 415 added, the removed being the renamed ones). The GPU-side work is listed for the manager at the end - nothing GPU was run or loaded here.

Rules checked: MEM-1, MEM-2, MEM-6 (part), CTX-3 (with ARCH 2.1, 5.1, 14, 17.1; D-039 - rule ids re-verified against ref/SPEC-saguaro.md this pass; the brief's plans/arch-next/SPEC-saguaro.md path does not exist in this worktree, ref/SPEC-saguaro.md is the spec here; tools/review_lint.py is absent from this tree as well)

## The fixes, verified (each re-checked against the tree and by a run, not from FIX-REPORT's memory)

### F1 (was blocker): the CUDA build broke - strata_mmq_w4a4 lacked the engine include dir - FIXED (08af95b117), re-verified by an actual build here

- engines/qfn/CMakeLists.txt:2499-2500 now reads `target_include_directories(strata_mmq_w4a4 PRIVATE ${_strata_gg}/include ${_strata_gg}/src ${_strata_mmq} ${CMAKE_CURRENT_SOURCE_DIR}/include)` - the prescribed one-liner, mirroring strata_mmq/saguaro_kq.
- Re-verified in this review: `cmake --build scratch/review-p2-route/build-cuda --target strata_mmq_w4a4 gdn_rec_parity` (the first review's configure, nvcc 13.1, arch 120) - **exit 0, zero errors** (log scratch/review-p2-route-pass2/f1f8_rebuild.log). Compile and link only; no binary was run. The coder's full-tree green build (scratch/review-p2-route/f1f2_full_build2.log, their evidence) stands on top of this: nothing but FIX-REPORT.md changed between their F8 fix (5900374e99) and HEAD (bab7abcec4 is docs-only, pathspec-checked).

### F2 (was minor): the free-path bookkeeping race - FIXED as the review's option (a) plus a re-track (522a6488b0), re-verified

- engines/qfn/include/strata/core/mem_route.hpp:209-237 - new `untrack(p, &r)` (erase under tracked_mu, then `note_free` with the REMOVED record's own where/dev/node/bytes/tag, after tracked_mu is released) and `retrack(p, r)` (re-insert + `note_alloc`). All five free wrappers (routed_cudaFree :270-276, cudaFreeHost :292-298, cudaHostUnregister :327-333, hipFree :349-355, hipHostFree :371-377) untrack BEFORE the raw call and retrack only when `had && e != cudaSuccess`. The old interleaving is closed: while the record is findable the address cannot be handed out again, and a failed free keeps the allocation standing so the re-insert cannot collide. `track_free` (:242-245) stays for vmm.cpp's driver-API handles, now a thin wrapper over untrack.
- Lock discipline checked line by line: tracked_mu and the Ledger's mu_ are never held at the same time (untrack :212-220 releases before note_free :221; track_alloc :190-194 and retrack :232-236 likewise; ledger's uncharge runs only under mu_ - ledger.hpp:137/:164/:202/:244 are all inside a `lock_guard(mu_)` scope). No nested acquire of a non-reentrant lock anywhere in the route.
- Ordering pinned by the committed mini test (route_mini_test.cpp:112-131): a snapshot of the owner row taken INSIDE the stub's raw free proves the un-record ran first, and the `stub_free_fails` hook exercises the failed-free re-track. Re-run here: 38 checks OK (built and run directly, plus the C++17/C++20 runner - see "What I ran").
- The race window itself needs threads; the manager's threaded on-card watch stays listed (task 4).

### F3 (was minor): an unpaired note_free wrapped the owner row - FIXED (a55fdfb3e0), re-verified by re-running the review's own probe

- runtime/mem/include/saguaro/mem/ledger.hpp:417-420 - `uncharge` now clamps the owner row (load/store under mu_, "now >= bytes ? now - bytes : 0") exactly like the conv row and the view's backed bytes. The test's clamp check gains the `cur_` assertion (ledger_test.cpp:504-510).
- Re-verified: the first review's probe (scratch/review-p2-route/probe_underflow.cpp) rebuilt against the fixed header prints `cur after unpaired note_free: 0 / underflow: no` (was 18446744073708503040 / YES). mem_ledger_test: 139 checks OK plain, ASan+UBSan and TSan - one at a time, rebuilt from source here.

### F4 (was nit): stale ledger.hpp header comments - FIXED (58f29fad0c)

- ledger.hpp:4-14: the mutex line now says note_alloc/note_free take mu_ from arbitrary engine threads while reserve/commit/unback/release/retag and table() keep the mem-thread/quiet-point rule; the observe-only line now says the engines record through the route but nothing allocates THROUGH the Ledger and no admission reads it. Both sentences now match the tree. Comment-only.

### F5 (was nit): the report's numbers - FIXED (0f7a29d5b5), recounts confirmed

- REPORT-p2-route-allocs.md:23/:72/:66 now state one counting convention: 141 raw cudaFree/cudaFreeHost/cudaHostUnregister call tokens in the 12 guarded files (the step 3 commit's "147" counted the six guard-macro definition tokens too; the original "137" was wrong), and 2182 routed_* call tokens tree-wide in 164 files = 2173 rewriter + 6 hand-routed in generate.cpp + 3 in guarded_waits.hpp, the 11 mem_route.hpp wrapper definitions not counted. My independent recounts this pass agree exactly: 2182 tokens, 164 files, 11 wrapper definitions. The "no nvcc/hipcc here" inaccuracy is corrected (REPORT:66, :101).

### F6 (was observation): pinned-host records land on node 0 - documented, not changed (e480975fc4), as the review itself scoped

- mem_route.hpp:22-26 carries the "Known gap, deliberate for P2 (review F6)" paragraph. The ambient Tag carries no node, so the route has none to pass; P3's claims work adds the source. Accepted as scoped.

### F7 (was observation): the route's executable coverage lived only in scratch - FIXED (245909fc53)

- tools/mem_route_mini/route_mini_test.cpp + stub/cuda_runtime.h (the 38-check version, including the F2 ordering checks) and tools/test_mem_route_mini.py are committed; the runner compiles at C++17 and C++20, skips without a compiler, and the CI `unittest discover -s tools -p "test_*.py"` step (.github/workflows/tests.yml:113) picks it up. Re-run here: both OK.

### F8 (new, blocker-class, found by the coder's full build after F1): gdn_rec_parity's swallowed namespace - FIXED (5900374e99), re-verified by an actual build here

- engines/qfn/src/prefill/gdn_rec_parity.cu:22-29 adds `#include "strata/prefill/gdn_chunk_sm75.hpp"` at global scope before the anonymous namespace (the .cuh include sits inside it, and the .cuh's own include of the header would declare `namespace strata::prefill` in there, shadowing ::strata for every later strata::mem_route:: reference). The kernels.cu:7 precedent is mirrored; the header is pure constexpr over <cstdint> (re-read: no CUDA names, pragma-once, so the .cuh's include is then a no-op and its `strata::prefill::` reference resolves to the same entity). Rebuilt here: gdn_rec_parity compiles and links clean (exit 0, zero errors, same log as F1). The header is CUDA-free, so the HIP/Metal shapes are unaffected by the edit.

## What I ran (no GPU: compile-only builds, CPU-only tests, one at a time; TMPDIR under scratch/)

- `python3 tools/lint/raw_alloc.py` - exit 0 on the repo.
- `python3 -m unittest tools.test_raw_alloc_lint -v` - 8/8 OK.
- `python3 -m unittest tools.test_mem_route_mini -v` - 2/2 OK (C++17 + C++20); the binary built and run directly reports 38 checks OK.
- `python3 engines/qfn/tests/core/guarded_waits_test.py` - all passed.
- `python3 tools/check_hip_compat.py` - passes (the pre-existing `<string>` SyntaxWarning from its internal eval, as the first review recorded).
- mem_ledger_test rebuilt from source with g++ -Wall -Wextra -Werror: 139 checks OK plain, under -fsanitize=address,undefined, and under -fsanitize=thread - one at a time.
- The first review's probe_underflow rebuilt against the fixed ledger.hpp - no wrap (above).
- Incremental CUDA build of strata_mmq_w4a4 + gdn_rec_parity in the first review's tree - exit 0, zero errors (above). Compile + link only; no binary was run.
- Recounts: 2182 routed tokens / 164 files / 11 wrapper definitions; 24 mem_route::Scope sites with the owner split weights 7, experts 7, kv 3, pinned_staging 3, scratch 3, comm 1 (matches REPORT section 4's table exactly); generate.cpp includes mem_route.hpp at :1 and guarded_waits.hpp last at :3287 (the include-order contract holds in the one file with hand-routed pre-guard frees).
- The 19 rewritten tests/hip files are HIP-only and not compilable here (no hipcc) - stub-verified only, manager task.

## Findings (none blocking; observations for the record)

### N1 (observation): vmm.cpp's handle-keyed track_free keeps the old un-record-after shape

- engines/qfn/src/core/vmm.cpp:173 and :364: `track_free` runs AFTER the raw cuMemRelease/hipMemRelease succeeded. In principle the same window F2 closed for pointers exists for handles: between the release and the track_free, another thread's vmm_chunk_new could be handed the same handle value, overwrite the record, and the late track_free would erase the new one. Unlike pointer reuse (every allocator hands freed addresses back promptly), driver-handle reuse after release is rare, VMM chunk traffic is low-frequency (load/eviction paths, not steady state), and the report's open questions already place the VMM path under P3's DeviceArena. No P2 action owed; if P3 does not absorb it, the same untrack-before/retrack-on-failure pattern applies verbatim.

### N2 (observation, inherent to the chosen shape): a failed raw free leaves a transient accounting dip

- With untrack-before-free, a raw free that FAILS charges note_free and then re-charges note_alloc via retrack (mem_route.hpp:270-276); a concurrent table() reader between the two sees the bytes briefly gone. Transient, observe-only, and the price of option (a) - the review's own prescription. Recorded so the on-card threaded watch does not mistake it for a phantom.

### N3 (observation, disclosed): the lint's token list is the plan's, not MEM-1's full text

- tools/lint/raw_alloc.py's tokens are ARCH 5.1's seven plus the host family; hipMemCreate/hipMemMap are not tokens (ARCH 5.1 names the CUDA driver API only - disclosed in REPORT section 7) and engine-host std::malloc >= 64 KiB (MEM-1's "engine-owned host") is neither routed nor linted (disclosed likewise). Both are outside this plan's own wording ("cudaMalloc/hipMalloc/VMM map/host pin"), so this is a carried disclosure, not a missing plan item; MEM-1's full text closes with P3/P7 work.

## Plan conformance (PLAN-p2-route-allocs.md, the 5-line plan - every item)

1. "engines/qfn: every cudaMalloc/hipMalloc/VMM map/host pin goes through the Ledger (owner tag each)" - **done**: 2182 routed_* call sites in 164 files (recounted), the manual VMM track_alloc/track_free in vmm.cpp on both the CUDA (:162/:173) and HIP (:355/:364) branches, the 24 owner Scope sites (split recounted, matches the report's table), the macro-routed frees through raw_wait (guarded_waits.hpp:7-14, mem_route included FIRST, the no-recursion property pinned by the committed mini test's macro-capture check). HIP and Metal shapes are stub-verified only (manager tasks 2-3).
2. "a lint (tools/) that fails on a raw allocation in engines/qfn" - **done**: tools/lint/raw_alloc.py, exits 0 on the repo, 8/8 tests, CI step added (.github/workflows/tests.yml:43-46).
3. "an allowlist for the other engines" - **done**: tools/lint/raw_alloc_allow.txt ships with zero active entries (MEM-1's only-shrinks rule; engines/qfn left it in P2; the lint test forbids an engines/qfn entry), malformed entries are a hard error (exit 2).
4. "Observe-only (no admission change)" - **done**: every wrapper performs the exact raw call and returns its error codes untouched; the ObserverBackend refuses everything; nothing reads the Ledger for admission. There is no feature switch in this diff - the routing is unconditional but the raw path is behaviourally identical (same calls, same arguments, same return codes); the only additions are the record and two short mutex transactions per allocation event. N2 is the one observable skew, transient and observe-only.
5. "Commit per area" - **done**: one commit per step plus the C++17 fixup, the report, and one commit per review finding.
6. "REPORT-p2-route-allocs.md with the count routed per owner, 'Rules checked'" - **done**: section 4's counts (recounted, exact) and section 5's Rules checked are present; the F5 number corrections are in.
7. "No GPU runs" - **honored by the diff and by this review**: nothing GPU was run or loaded here; my builds were compile + link only.

Binding clauses (brief, Ken 12-15): no PLAN-UPDATE or RCA file exists in the tree (git ls-files / diff name-only: zero matches) and none is needed - no item is missing or deferred. No test changed from answered to refused and no assertion weakened: ledger_test.cpp has 0 removed lines (purely additive, the F3 check strengthens), the rewrite's removed CHECK lines are the renamed ones (356 removed / 415 added, spot-checked full diffs of the CUDA-side and HIP-side test files: only `-raw` / `+routed_*` lines and the include).

## Housekeeping checks (the brief's list)

- serve/qfn_engine.py: 0-line diff (serve/ and tools/saguaro/ both empty in the full-range diff) - the generated-file rule is not engaged; no generator run due.
- Locks/threads: no nested acquire (checked line by line above); Scope is a thread_local RAII vector, no lock; no new threads.
- stdout: no new engine output; the mini test prints one line at exit. No interleaving risk.
- Generated files: none changed except through their source (none exist in this diff).
- Paths outside the repo / secrets: the diff's added lines carry no absolute path outside the repo's own toolchain mentions in prose and no secret-shaped string (scanned).

## Left to the manager (GPU / other-host work - carried from FIX-REPORT section, unchanged)

1. RUNNING the CPU-side test binaries the plan names - the builds are green here (compile + link): prefill_mmq_tab_test under the TAB configuration (TAB was off in every configure here, so its rewritten instances were never compiled), split_lend_complement_test under --wrap, and the rest of the engine's CPU suite; plus an on-card sanity pass.
2. The HIP gfx906 build and tools/hip_syntax_check.py / mangonel - the routed_hip* wrappers, the vmm.cpp HIP branch and the 19 rewritten tests/hip files are stub-checked only.
3. The Mac Metal build - the SAGUARO_GPU_METAL shape compiles over the stub, not over real Metal.
4. On-card verification of the Ledger table() once a build exists, and - since F2 changed the free path - a threaded run watching for the phantom the old shape could leave (N2's transient dip is expected on a failed free; a permanent one-row phantom is the old bug).
5. Optional: N1's VMM-handle shape if P3 does not absorb the VMM path into the DeviceArena; the lint's release-gate wiring is the manager's call (REPORT section 6 item 5).

## Evidence index (all under scratch/, uncommitted)

- scratch/review-p2-route-pass2/f1f8_rebuild.log - the F1/F8 incremental CUDA build (exit 0, zero errors).
- scratch/review-p2-route-pass2/mem_ledger_test{,_asan,_tsan} + probe_underflow - the rebuilt ledger test (139 x3) and the F3 probe (no wrap).
- scratch/review-p2-route-pass2/mini20 - the mini test built and run directly (38 checks OK).
- The first review's evidence (scratch/review-p2-route/: build.log, build-cuda/, f1f2_full_build*.log, gdn_* bisect, probe_underflow.cpp) was read and reused, not modified; the coder's scratch (scratch/p2-route-allocs/) likewise.

Review by: local read-only reviewer, pass 2. No GPU, no CUDA/HIP test binary run, no engine, no nvidia-smi; only REVIEW-RESULT.md written; the worktree otherwise untouched.