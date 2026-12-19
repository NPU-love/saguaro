# REVIEW-RESULT - mu-7-host-no-carve (MU-7: the shared host stops allocating for a backend that owns its residency)

MERGE-WITH-NITS

Read-only review of `git diff dc22ce06f7880da28aa3752859bd76b80ba3e1f0..HEAD` (three commits: the declaration +
host branches `1c67745c7c`, the gpu::fake unit test + its CMake seat `ef7ba1eb58`, the report `9953a7fe7a`;
8 files, +483/-33) against PLAN-mu-7-host-no-carve.md and REPORT-mu-7-host-no-carve.md. Every load-bearing
claim was re-verified in this worktree, not taken on the report's word: the feature-OFF path read branch by
branch, the metadata-only load's null-safety, the prompt-loan subsumption, the expert-cache gate's
"--expert-cache 0 shape", the Metal arm's preserved mmap semantics, the CUDA-build blocker (no ggml source
tree anywhere in the worktree), the test's genuine exercise of the change, the commits, and a CPU-only test
pass I ran myself (the test module rebuilt and run, ctest 106/106, the stub-gate syntax checks on both changed
TUs plus the new header's Metal branch, five lints). No GPU, no engine, no `nvidia-smi`; the GPU/real-tree
list is the report's section 7 plus my confirmations, owed to the manager.

## What the diff is

`strata::core::ModelSpec` gains `weights_mapped_own_residency` (model_spec.hpp:27, first field, default
false). When a backend sets it the shared QFN host does no slot carve (the carve becomes untouched address
space - an anonymous mapping, the mechanism the Metal decode window's carve already was), no pinned
weight-upload staging, no device weight copies (the load goes metadata-only through the existing skipped-row
path), no weight arena and no expert-cache sizing (`o.expert_cache = 0`, the well-tested "--expert-cache 0"
shape); the prompt loan is subsumed (a 0-slot cache cannot meet the loan scan's 128-slot floor). CUDA and HIP
never set the flag, so every branch takes its former path. Nothing sets the flag today - the Metal side sets
it when MU-6's MetalStep declares own residency (REPORT section 6) - so no current build's behaviour changes.

## Plan conformance

Every item the PLAN requires, each done (commit) or not. The PLAN names ref/DESIGN-metal-unify.md MU-7
(DESIGN-metal-unify.md:406) and ref/PLAN-migration.md P4 item 4 (PLAN-migration.md:256-258) as binding;
their four suppressions (no slot carve, no host expert cache, no device weight copies, no prompt loan) are
rows 2-6. The ref row's deletion list (`purge_device_allocations`, G:7463-7468, :7812-7818, :9602-9610,
:12670-12677, :30922) is MU-6's, not this plan's: the plan scopes this job to "Linux side only: the flag,
the host branches that honour it, unit tests on gpu::fake", and the report lists the deletions for MU-6
(REPORT section 6.4). The ref row's card check (load time, footprint, G3) is the plan's "No card runs"
territory - owed to the manager below.

| # | Plan item | Status | Where |
|---|-----------|--------|-------|
| 1 | ModelSpec gains "weights mapped, own residency" | done - `1c67745c7c` | engines/qfn/include/strata/core/model_spec.hpp:27 (pure struct, no allocation - the ARCH 3 seat MU-6 grows) |
| 2 | host branch: no slot carve under the declaration | done - `1c67745c7c` | host_residency.hpp:71-83 (carve_session_state; untouched_carve_bytes :40, release :54); generate.cpp:7356 (solo), :7660 (batch); the batch failure free is flag-aware (:7666-7673, same `bytes` the carve used) |
| 3 | host branch: no pinned host staging | done - `1c67745c7c` | host_residency.hpp:92-105 (alloc_weight_upload_staging; the pair left null, failure cleanup inside); weights.cpp:272 |
| 4 | host branch: no expert-cache sizing | done - `1c67745c7c` | generate.cpp:9316-9317, before auto_cache (:9318); xcache.open sits inside `o.expert_cache > 0` (:9750), so a 0 count never opens the cache - the "--expert-cache 0" shape, verified |
| 5 | (ref item) no device weight copies | done - `1c67745c7c` | weights.cpp:291 every row takes the skipped-row path (metadata-only, arena_base never dereferenced); the arena is not allocated (generate.cpp:5545-5551); add_merged_views null-safe on every path (weights.cpp:561-578); report arena_bytes 0 (:522) |
| 6 | (ref item) no prompt loan | done - subsumed, verified | the loan scans need k+128 <= xcache.slots() (generate.cpp:11336, :11381, :11398) and fits_one refuses k+128 > slots (:12295); the borrow path itself requires xcache.slots() > 0 (:11806) - a 0-slot cache lends nothing. Report open question 2 asks the manager to confirm |
| 7 | CUDA/HIP byte-identical (they never set it) | done | flag defaults false (model_spec.hpp:27); every branch gated (weights.cpp:185,247,272,291,519-522; generate.cpp:5545,7356,7660,7670,9316,32312); the Metal arm's mmap semantics preserved exactly (host_residency.hpp:72-75 vs the old inline code - MAP_FAILED -> null + cudaErrorMemoryAllocation, same as before); weights.hpp:144's default arg leaves every existing caller unchanged; the test's unset half; ctest 106/106 |
| 8 | gpu::fake unit tests: no carve/staging when set, the unchanged plan when not | done - `ef7ba1eb58` | tests/mu7_host_residency_test.cpp (15 checks: unset carve grows the fake's device figure, set grows nothing; unset staging grows pinned by the chunk + its double, set leaves the pair null); rebuilt + re-run by me, rc 0; ctest #92 |
| 9 | REPORT marks where the Metal side must set it (Mac build check owed) | done - `9953a7fe7a` | REPORT section 6: the four Mac checks (the Metal path's macOS headers, the physical gate's pricing, the find().data consumers, MU-7's deletion list) |
| 10 | CPU host build + ctest | done | 228/228 build + 106/106 ctest (scratch/cpu_build.log, cpu_build_exclude.log, cpu_ctest2.log; the first run's 11 "Not Run" EXCLUDE_FROM_ALL targets disclosed and matching scratch/cpu_ctest.log); re-run by me: ninja up-to-date, ctest 106/106 sequential (scratch/review_ctest.log) |
| 11 | CUDA sm_75 build (-DCMAKE_CUDA_COMPILER=/usr/local/cuda-13.1/bin/nvcc) | blocked in this worktree - owed to the manager (finding 1) | no llama.cpp/ggml source tree exists here (verified: third_party/llama.cpp absent; engines/qfn/third_party holds headers only, no .c/CMakeLists; SAGUARO_GGML_DIR defaults empty -> FetchContent over the network); the changed TUs pass -fsyntax-only against the real CUDA 13.1 headers instead (REPORT section 5; logs empty = zero errors) and the stub gate re-run by me rc 0; listed for the manager (REPORT section 7) |
| 12 | No card runs | honoured | no GPU, no engine, no `nvidia-smi` in the coder's run or mine |
| 13 | REPORT-mu-7-host-no-carve.md | done - `9953a7fe7a` | 162 lines; the four open questions are the right ones for the manager |
| 14 | Named paths, plain commit messages, no attribution lines, no push | done | three single-purpose commits (1c67745c7c engine, ef7ba1eb58 test + CMake, 9953a7fe7a report); no Co-Authored-By/Claude-Session/Assisted-by lines; the branch has no upstream |

No test was turned from answered to refused and no assertion weakened: the diff adds tests/mu7_host_residency_test.cpp
and a CMake seat; no existing test file is touched (diff stat: 8 files, one new test).

## Findings

### Blocking

None. The declaration and all four host branches are correct as read; the feature-OFF path is byte-identical
at every branch; the test genuinely exercises the change; the CPU-only suite passes (my run: 106/106); the
one plan item not run here (the CUDA sm_75 build) is environmentally blocked in this worktree, independently
verified, disclosed, substituted with the strongest check this host allows, and listed for the manager - the
division the run's own brief draws ("everything you need is in the worktree"; "leave GPU tests to the
manager"). No lock, thread or stdout surface is added (the test's single stdout line is a test binary's own
print, its own process under ctest; engines' stdout stays protocol-only). serve/qfn_engine.py and every
generated file are untouched (the diff is hand-written sources, CMake and a test). No secrets, no out-of-repo
paths (the only absolute path in the added text is /usr/local/cuda-13.1/bin/nvcc - the plan's own compiler
path, PLAN-mu-7-host-no-carve.md:8).

### 1. The CUDA sm_75 build - blocked in this worktree, not a coder skip (the manager runs it)

The plan names the CUDA sm_75 build; the report did not run it and lists the blocker (REPORT section 7). I
verified the blocker independently: the engine's ggml comes either from -DSAGUARO_GGML_DIR (empty by default,
engines/qfn/CMakeLists.txt:2540) or from a FetchContent clone of the pinned llama.cpp commit
(engines/qfn/CMakeLists.txt:2588-2598), and no llama.cpp/ggml source tree exists in this worktree -
third_party/llama.cpp is absent, third_party/ggml and engines/qfn/third_party/ggml hold only headers,
patches, LICENSE and VERSION.txt, engines/qfn/third_party/ggml-tq only .cuh overlays, and no .c file or
CMakeLists exists under either third_party (find, empty). The pinned commit is
3cf03257f219afbe7334045ff7c6a06ac68c627d (engines/qfn/third_party/ggml/VERSION.txt). Completing the build
here would mean a network fetch of an external repo - outside what this run's brief allows ("everything you
need is in the worktree") and outside the worktree's own contents.

Why this is not FIX-FIRST: the item is not work the coder could have done here - it is the manager's
machine's work, exactly as the run brief assigns ("leave GPU tests to the manager (list them in your
REPORT)"), and the house precedent committed at this worktree's base is the same call on the same blocker
(the int-14d review at dc22ce06f7: "the top-level real-tree check owes a machine with
third_party/llama.cpp, absent here, listed for the manager", verdict MERGE-WITH-NITS). The coder did not
skip the item's substance: both changed TUs are host .cpp (the strata project is LANGUAGES CXX,
engines/qfn/CMakeLists.txt:18; generate.cpp has no raw kernel launches), so the nvcc-specific compilation
surface is untouched, and the CUDA-header compatibility risk - the only risk the flag's branches carry for
CUDA/HIP - is covered by the report's -fsyntax-only runs against the real CUDA 13.1 headers (scratch/wt_cuda.log,
scratch/gen_cuda.log, both empty = zero errors). I re-ran the tree's own compile gate for both TUs on this
host (the metal_compat stub gate, CUDART_VERSION 12060, STRATA_VERSION "0.1.49.2", the non-Metal host path -
the path the flag's branches drive): rc 0, zero output, both files (scratch/review_checks.log). I also
syntax-checked the new header's Metal branch (-DSAGUARO_GPU_METAL=1, the metal_compat shim): rc 0 - the part
of the Metal path the Mac build will exercise that this host can check (generate.cpp's Metal arm itself stays
uncheckable here: sys/sysctl.h, a macOS header, generate.cpp:78 - the report's scratch/gen_syntax_metal.log
records exactly that). The manager should run the full CUDA sm_75 and HIP gfx906 builds on a machine with
third_party/llama.cpp before the MetalStep lands on top of this (REPORT section 7).

### Observations (non-blocking; none changes today's behaviour - nothing sets the flag)

- O1 (the gate's seat, for MU-6): the expert-cache gate (generate.cpp:9316-9317) sits AFTER the earlier
  readers of o.expert_cache - the profile's 0-to-auto conversion (:6381, only with --expert-profile),
  give_order.cache_empty (:7634), the --prefill-head-alias validation (:8459), the WDDM pin cap (:8982-8983).
  Under the declaration those see the user's original figure, so "exactly the --expert-cache 0 shape" holds
  from :9317 on, not before. Harmless today (unreachable); when MU-6 sets the flag, either move the gate up
  or revisit those readers. Ties to the report's open question 1 (the gate zeroes an explicit --expert-cache
  N too - the unconditional reading the report took and asks the manager to confirm).
- O2 (the layer-split paths do not read the declaration): the stage weight arena (generate.cpp:6275), the
  stage load without spec (:6281) and the stage's own session carve (:7424) are not routed - while the
  batch-slot carves ON the stage devices are (:7660, the loop at :7638 covers k>0 = stages). Unreachable
  today, and unreachable for the planned single-device MetalStep (GpuStage is the CUDA multi-GPU construct),
  but MU-6's CudaStep + MetalStep model cannot be served by one global bool: the CUDA step needs the host's
  carve/staging/cache and the Metal step needs none of them, so the declaration must become per-backend when
  MU-6 grows ModelSpec (model_spec.hpp's own comment says as much). The report does not list this; noting it
  so MU-6 does not inherit a half-routed host by accident.
- O3 (SAGUARO_HC_Q8 under the declaration): WeightTable::load_hc_q8 (weights.cpp:605) allocates a device
  buffer (:624-625) and uploads the hc weights even under the declaration - the env var is not gated on it.
  The report's open question 3 discloses this ("left unchanged"; whether HC_Q8 applies when the backend maps
  the weights is a Metal-side question). Unreachable today. MU-6 should gate it or confirm it is moot.
- O4 (test coverage beyond the plan's ask): the plan's test ask is carve/staging, and that is tested (both
  states, both helpers, the fake's device/pinned figures - and the fake's cudaMalloc/cudaHostAlloc really do
  back allocated_bytes()/pinned_bytes(), src/gpu/fake/compat/cuda_runtime.h:112-131, so the test exercises
  the same code generate.cpp/weights.cpp call). The metadata-only load path and the cache gate have no
  direct unit test; the skipped-row mechanism they ride is pre-existing and the native_dense_ple_key_test.cpp:98
  pattern (a synthetic pack) shows a load() test is buildable if the manager wants one.
- O5 (cosmetic): the two new headers lack a trailing newline; the repo's convention is mixed (mem_route.hpp
  lacks one too, device.hpp/session.hpp carry one), and no lint covers it.
- O6 (pre-existing, the manager's call): tools/lint/stdout_lint.py is red on 12 files - identical to the
  base (verified: load_plan_test.cpp's flagged printf is present at the base and absent from the base
  allowlist; generate.cpp's two fputs-to-stdout lines are byte-identical base vs HEAD - the diff's only
  scanned-file change; the other ten files are untouched; the allowlist is untouched). The diff changes the
  lint state not at all; the house fix is the lint's own --update (precedent 06d8d6fc5d). Not this
  change's defect.

## Verification I ran (CPU-only; CUDA_VISIBLE_DEVICES empty, TMPDIR=scratch; logs under scratch/)

- The plan's test module: `ninja -C scratch/build mu7_host_residency_test` - no work to do (the binary
  matches HEAD's sources), then the binary itself: "mu7_host_residency_test: 15 checks OK", rc 0.
- The plan's "CPU host build + ctest": the build is current (ninja no-work-to-do, 228/228 per
  scratch/cpu_build.log), then `ctest -j1` in scratch/build: 106/106 Passed, mu7_host_residency_test #92
  (scratch/review_ctest.log) - matching the report's cpu_ctest2.log one for one; the first run's disclosed
  11 "Not Run" EXCLUDE_FROM_ALL targets match scratch/cpu_ctest.log (22 "Not Run" lines = 11 tests x 2).
  The build is CPU-only by configuration (CMakeCache: MAYA_ENABLE_CUDA=OFF, SAGUARO_QFN=OFF,
  MAYA_NATIVE_EXPERTS=OFF) - no GPU surface anywhere in it.
- The tree's own compile gate for the two changed TUs (the metal_compat stub gate, non-Metal host path - the
  path the flag's branches drive): g++ -std=c++20 -fsyntax-only with CUDART_VERSION=12060 and
  STRATA_VERSION="0.1.49.2" (the engine's own version, engines/qfn/CMakeLists.txt:18,80) - generate.cpp rc 0
  zero output, weights.cpp rc 0 zero output. The report's real-CUDA-13.1-header runs: scratch/wt_cuda.log and
  scratch/gen_cuda.log both empty (zero errors), as claimed.
- The new header's Metal branch: -DSAGUARO_GPU_METAL=1 over host_residency.hpp through the metal_compat
  shim - rc 0, zero output (scratch/metal_arm_check.cpp; scratch/review_checks.log). generate.cpp's Metal arm
  stays unverifiable on Linux (sys/sysctl.h - scratch/gen_syntax_metal.log, the report's own record).
- The lints: raw_alloc.py rc 0 (the new header's mmap/VirtualAlloc are outside ARCH 5.1's token list, and the
  routed_cudaMalloc/routed_cudaHostAlloc calls are the route's own spellings - MEM-1 intact); err_lint.py rc 0;
  layering.py rc 0 (the new includes stay in-layer); no_include_source.py rc 0; check_env_ban.py rc 0 (3118
  reads, 2266 pairs - unchanged from the base; the diff adds no env read). stdout_lint.py: 12 failures, all
  pre-existing at the base (observation O6).
- Byte-identical feature-OFF, branch by branch (read, not run): weights.cpp's upload=true keeps the arena
  check (:247), the same two routed_cudaHostAlloc calls in the same order with the same arguments and the same
  failure cleanup (host_residency.hpp:96-104 vs the old inline code), the same row loop (:291), the same frees
  (the pair is non-null on success, :519-520) and arena_bytes = pool (:522); generate.cpp's arena block runs
  as before (:5545-5551, the ce initialization subsumed), the carves are the routed cudaMalloc on non-Metal
  and the identical mmap on Metal (host_residency.hpp:72-81), the failure free is cudaFree/munmap as before
  (:7666-7673), the gate is a no-op (:9316) and the sbuf free is cudaFree (:32312). The weights.hpp default
  arg leaves every other caller unchanged (the only other load sites: generate.cpp:6281's stage load and
  engines/qfn/tests/core/native_dense_ple_key_test.cpp:98, both default).
- The loan subsumption, read: plan_lend's three scans all need k+128 <= xcache.slots()
  (generate.cpp:11336, :11381, :11398), fits_one refuses k+128 > slots (:12295) and the borrow path itself
  requires xcache.slots() > 0 (:11806) - with the cache never opened under the declaration (:9750), no chunk
  can be loaned; the prompt path runs on its own buffers, as the report claims.
- Commits: three, each single-purpose and named-path (1c67745c7c: the five engine files; ef7ba1eb58: the test
  + CMakeLists.txt; 9953a7fe7a: the report); no attribution lines in any message; the branch has no upstream
  (no push). Working tree clean before my write; REVIEW-RESULT.md is the only file I wrote or committed
  (scratch/ holds my logs, gitignored).
- Secrets / paths: scanned every added line - no key/secret patterns, no /tmp, /opt, /home or /data paths;
  the compile-command comment in the test uses relative paths; the only absolute path is the plan's own
  nvcc location (REPORT section 7, quoting PLAN-mu-7-host-no-carve.md:8). No conflict markers (grep, zero).

## Rules checked

Rules checked: none touched. plans/arch-next/SPEC-saguaro.md is not in this worktree (verified: no plans/
directory, no SPEC-saguaro.md anywhere), so there are no SPEC rule ids to name; the diff implements the
MU-7 design row (ref/DESIGN-metal-unify.md:406, ref/PLAN-migration.md:256-258) and the code's own ARCH 3
purity (ModelSpec, a pure struct) and MEM-1 routing notes (the routed carve/staging on the OFF path; the
untouched carve is deliberately outside the ledger - it is not a device allocation, and raw mmap was always
the Metal carve's mechanism). The tree's operative rules are the lints, and I ran them: raw_alloc, err_lint,
layering, no_include_source and check_env_ban all rc 0; stdout_lint red identical to the base (O6).
tools/review_lint.py: OK on this file.

## GPU / real-tree work owed to the manager (none run here)

Carried from REPORT section 7, with my confirmations: the full CUDA sm_75 engine build
(-DCMAKE_CUDA_COMPILER=/usr/local/cuda-13.1/bin/nvcc, MAYA_ENABLE_CUDA=ON SAGUARO_QFN=ON, the
saguaro-qfn/strata target) - blocked here by the missing third_party/llama.cpp ggml checkout (finding 1;
the pinned commit is engines/qfn/third_party/ggml/VERSION.txt's); the HIP gfx906 build (the same blocker);
the Mac/Metal build and REPORT section 6's four checks (the Metal path's macOS headers - unverifiable on
Linux, sys/sysctl.h; the physical gate's pool_bytes pricing under the declaration; the find().data consumers
under the metadata-only load - the PLE wiring's blk.1.ple_*, the router's blk.N.ffn_gate_inp.weight; MU-7's
deletion list with MU-6); and the MU-7 card check the ref row names (load time and footprint after load,
expect GBs less; G3) - the plan's "No card runs". Plus this review's observations for MU-6: O1 (the gate's
seat vs the earlier o.expert_cache readers), O2 (the layer-split paths; the per-backend scoping the global
bool cannot express) and O3 (SAGUARO_HC_Q8 under the declaration) - none reachable today, all for the
MetalStep's landing.