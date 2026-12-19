# REPORT-p4-unit-10.md - P4 item 1's tenth step: the first conv/ slice out of QFN main() (the map's M7, R22)

Base: int-14f (e4bfb933b). Branch: saguaro/q1-p4-unit-10. Move commit: 73cf6b502 (3 files, +323/-225: the new
header, generate.cpp, the env ledger) + the map tool's MOVED entry f7b4a6023 (1 file, +1).
CPU only throughout: no GPU binary, no engine, no nvidia-smi; the GPU-owed list is section 5 (listed, not run).
Read first: ref/REPORT-p4-split-map-2.md section 7 "Unit 10" + the R22 row (section 4), REPORT-p4-unit-5.md +
REPORT-p4-unit-6.md (the house move pattern), unit-8's move commit df6248e79f + its report (the parallel-unit
precedent this report's section 6 answers), unit-7's review (the merge-simulation method re-used here).

## 1. The unit and why

The plan scopes this unit to conv/ - the map's M7 first slice, R22: the conversation checkpoint machinery
JobThread, fnv1a, conv_state_sizes, ConvStreams, ConvSyncScope, checkpoint_save / checkpoint_restore (+
checkpoint_failure_is_survivable), ConvCheckpoint, CheckpointPool. The map ranks R22 "Rank 3 - collision-free"
and names it "the barrier-removal unit unit-7 named"; its GPU debt is "card-build verification of the conv/
headers (ConvStreams/ConvSyncScope CUDA types behind the compat guards) ... the manager's build, CB1". The plan
says "moves only": one verbatim move commit, header + namespace strata::conv, call sites unchanged, separate
from any cleanup, behaviour identical.

The placement: **engines/qfn/src/conv/checkpoint.hpp** - the plan's explicit path ("into engines/qfn/src/conv/"),
which is also the tree's engine-private home: the src/<dir>/*.hpp headers generate.cpp already carries
(src/program/overrides.hpp, slot_binding.hpp, conv_chunks.hpp, ...), and generate.cpp's own ../ includes
(../../metal/src/engine/ctx_check.h, ../core/conversation_copy.hpp, ../prefill/wmma_gemm.h) are the shape the
new header's one relative include uses. The research-phase draft had the header under include/strata/conv/
(units 1-3's library-header pattern - spec/draft_glue.hpp, turbo/registry.hpp, sched/group_policy.hpp); the
plan's explicit path plus the code's engine-private character (only generate.cpp's TU consumes it, unlike the
spec/turbo/sched library tiers other targets link) settled it on src/conv/ before the move commit - the
committed history carries only src/conv/. Header-only, so no CMake seat and no Metal file-list entry: the
strata target sits under the GPU gate (engines/qfn/CMakeLists.txt:791's if(SAGUARO_ENABLE_CUDA OR
SAGUARO_ENABLE_HIP), enclosing the whole GPU block through the target at :1348) and lists sources only (the
Metal host list, engines/qfn/metal/CMakeLists.txt:110-133, is .cpp entries; unit-8's move needed a CMake seat
because it added a .cpp - the contrast this move does not).

The parallel-unit constraint (units 8-13 on the same base, touch ONLY this unit's region and its new files)
held, with the two forced ledgers disclosed: config/env_reads_allow.txt (CFG-2 - "a read that moves is a read
that gets reviewed"; the two env reads moved with the code) and tools/gen_region_map.py's MOVED dict (unit-8's
R18/R19-entry precedent, keeping --check rc 0 on this branch).

## 2. The move (73cf6b502, f7b4a6023)

**What moved.** The R22 block as int-14f carries it: generate.cpp lines 2330-2553 (224 lines), from JobThread's
doc comment to CheckpointPool's closing brace - found by symbol per the plan (the map's row "current 2266-2493,
228 lines" is the map's own base; the region's coordinates shifted between that base and int-14f, and the
extract is the actual int-14f text). StageThreads (SAGUARO_CKPT_THREADS) stays: it is not in the map's R22
contents nor the plan's list, the extract carries 0 hits for it, and its read (generate.cpp:426) is untouched.

**The new file.** engines/qfn/src/conv/checkpoint.hpp, 302 lines: the 39-line prologue (what is here in the
block's order; the CUDA-typed bundle and why no CMake seat is needed; the narrow_sync relative-include note;
the behaviour-identical note with the two env reads), #pragma once, the includes (<cuda_runtime.h>;
../core/conversation_copy.hpp for strata::core::conversation_detail::narrow_sync; strata/core/capture_lock.hpp,
strata/core/conversation_cache.hpp, strata/core/conversation_snapshot.hpp, strata/kernels/cpu/pool.hpp,
strata/platform/aux_cpus.hpp, strata/platform/thread_name.hpp; the _WIN32 <windows.h> block under the NOMINMAX
guard; the std headers), then namespace strata::conv { the 224-line body } at lines 77-300.

**The verbatim check** (scratch/p4u10/verbatim_check.py): the body between the namespace braces, reversed
through exactly the five disclosed rewrites, is byte-identical to the pre-move extract
(scratch/p4u10/base_region.txt, the 224 lines as git carried them): CLEAN. The five rewritten lines - the free
functions gain `inline` because a header-defined function needs it (in generate.cpp they sat in the file's
anonymous namespace); every other line is the moved one:

    checkpoint.hpp:172  inline uint64_t fnv1a(const void* data, size_t n, uint64_t h = 1469598103934665603ull) {
    checkpoint.hpp:180  inline ConvStateSizes conv_state_sizes(const strata::core::ModelGeometry& g, const strata::core::SessionState& ss) {
    checkpoint.hpp:224  inline bool checkpoint_save(ConvCheckpoint& c, const strata::core::SessionState& ss, const strata::core::ModelGeometry& g) {
    checkpoint.hpp:235  inline bool checkpoint_failure_is_survivable() {
    checkpoint.hpp:242  inline bool checkpoint_restore(const ConvCheckpoint& c, strata::core::SessionState& ss, const strata::core::ModelGeometry& g) {

**generate.cpp: +19/-224 (33,427 -> 33,222 lines), exactly two hunks.** (1) The include line
`#include "../conv/checkpoint.hpp"` before <cuda_runtime.h>, after the _WIN32 block - the header's own
<windows.h> include is then a no-op there and the Windows include order is unchanged; it sits beside the file's
other ../ includes. (2) Where the block stood (inside the anonymous namespace): the 6-line pointer comment +
the 12 using-declarations re-exporting the block's names (JobThread, ImgKey, ConvCheckpoint, fnv1a,
ConvStateSizes, conv_state_sizes, ConvStreams, ConvSyncScope, checkpoint_save, checkpoint_failure_is_survivable,
checkpoint_restore, CheckpointPool). The anonymous namespace's implicit using-directive carries them into
main()'s scope, so **every call site is textually unchanged** (the plan's "call sites unchanged") - the
whole-TU syntax check (section 3) is the proof that all of them resolve. Unit-8's move took the other road
(21 call sites qualified); this plan says call sites unchanged, and the re-export is that road. Zero
interaction either way: different regions, and the moved body references none of unit-8's symbols (section 6).

**The two env reads moved with the code** (the map's R22 row, env=2): SAGUARO_ADAPT_JOB_CPU (JobThread's loop)
and SAGUARO_KV_VERIFY (checkpoint_restore). config/env_reads_allow.txt's (file,name) pairs follow - the diff
is exactly three lines: +2 for the new header's pairs, -1 for generate.cpp's SAGUARO_ADAPT_JOB_CPU (its only
read was inside the block). generate.cpp's SAGUARO_KV_VERIFY pair stays: two more reads of it sit outside R22
(generate.cpp:14051, :25897). tools/check_env_ban.py rc 0 after: "3144 reads, all in the allowlist (2289
pairs)".

**The MOVED entry (f7b4a6023).** tools/gen_region_map.py's MOVED takes R22 -> engines/qfn/src/conv/checkpoint.hpp,
appended after R31 in unit-8's R18/R19 entry pattern ("CheckpointPool (P4 conv/ move)"). Without it the tool's
--check reports R22 MISSING (rc 1) and its two real-file tests fail; with it: --check rc 0, R22 resolved
("def@264 range 264-300 (moved: engines/qfn/src/conv/checkpoint.hpp)"), and tools.test_gen_region_map's 26
tests OK. The append-after-R31 position is the same insertion point unit-8's and unit-7's entries take - the
benign append-vs-append conflict unit-8's report already discloses (section 6).

**Commits.** 73cf6b502 the move (the header, generate.cpp, the ledger - named-path adds) + f7b4a6023 the MOVED
entry (the tool) + this report (force-added past the shared info/exclude that names it, line 1907 - unit-7's
precedent, git check-ignore verifies). No attribution lines, no push, no PR.

## 3. Tests (CPU only, the plan's named checks, one at a time)

Toolchain: cmake 3.31.6, ninja 1.12.1, g++ 14.2.0 (Debian), git 2.47.3, nvcc 13.1.115
(/usr/local/cuda-13.1/bin/nvcc). No ROCm, no Metal toolchain, no GPU on this host; nothing GPU was run.

- **The syntax gate** (the metal_compat stub method of units 5-8): generate.cpp -fsyntax-only with the stub
  (scratch/p4u10/stub/cuda_runtime.h, a copy of engines/qfn/metal/include/metal_compat/cuda_runtime.h),
  -std=c++20 -DCUDART_VERSION=12060 -DSTRATA_VERSION='"1.3.11"' and the tree's include set: rc 0, zero output,
  before the move (baseline) and after it (final state). This is the 33,222-line TU's only compile gate on
  this host, and it covers every call site in main().
- **Baseline (pre-move)**: configure rc 0; full build 353/353 rc 0, zero warnings (scratch/build-p4u10-base);
  ctest 141/143 - pool_tasks_test #113 Timeout (180.25s) + pool_cores_test #130 Failed, the known host-env
  pair one for one with units 3-8, and the 4 GPU-gated skips (#124 expert_multi_test, #126 native_hadamard_test,
  #127 tq_cpu_parity, #128 tq_cpu_parity_avx2).
- **Post-move**: the incremental CPU build is "ninja: no work to do" - generate.cpp is no source of any CPU
  target (the strata target is GPU-gated), so the CPU side is layout-invariant; fresh configure rc 0 + full
  build 353/353 rc 0 zero warnings (scratch/build-p4u10-new) + ctest 141/143, the known pair one for one +
  the 4 skips; the final-state ctest re-run after the last commit: 141/143, the same set (scratch/p4u10/
  ctest-final.log). One interim run carried platform_numa_test #58 Failed under -j4 - it passes standalone
  (rc 0) and is in no diff file: the load flake on this 2-node NUMA host, unit-7 review's N2 precedent, the
  same test.
- **The CUDA sm_75 build (the plan's named check)**: configure rc 0 with -DSAGUARO_ENABLE_CUDA=ON
  -DCMAKE_CUDA_COMPILER=/usr/local/cuda-13.1/bin/nvcc -DCMAKE_CUDA_ARCHITECTURES=75 ("Strata: CUDA enabled,
  arch 75", CUDAToolkit 13.1.115 found); the strata target builds rc 0 and saguaro-qfn links
  (117,532,072 bytes, scratch/build-p4u10-cuda; TMPDIR=scratch/p4u10/tmp - no /tmp writes). The warnings are
  the pre-existing ones only: 31 nvcc #177-D "declared but never referenced" in untouched kernel files
  (s2_gemv_quads.cu, gdn.cu, gr.cu, shared_expert.cu, ...), #128-D/#20199-D in iq_kernels.cu, and one -Waddress
  at generate.cpp:20034 - byte-identical to base line 20239 (verified against git show), untouched main() code.
  The generate.cpp compile emitted exactly that one warning; the new header and the changed include region
  produced none. The post-relocation rebuild: rc 0, the same single pre-existing warning. The binary was
  built, never run.
- **HIP**: tools/check_hip_compat.py rc 0, before and after the relocation ("every CUDA name and header the
  HIP build compiles has a mapping, no inline PTX, no void* arithmetic, and no CUDA-only declaration the HIP
  build uses") - the moved code introduces no new CUDA names: cudaStream_t / cudaEvent_t / cudaError_t /
  cudaSuccess / cudaGetDevice / cudaEventSynchronize / cudaGetLastError are all pre-existing and mapped in
  include/maya/hip_compat/. tools.test_hip_compat: 10 tests OK. tools/hip_syntax_check.py (the mangonel check)
  needs ROCm (--rocm), absent here - listed for the manager (section 5).
- **Pins**: the moved names greped over serve/ tools/ tests/ engines/qfn/tests/ runtime/ hit only
  tools/gen_region_map.py (the R22 anchor - handled by the MOVED entry) and two comment-only mentions:
  engines/qfn/tests/core/commit_watch_test.cpp:3 ("a slot's deferred commit event (ConvStreams::run,
  generate.cpp)") - now stale, ConvStreams::run lives in src/conv/checkpoint.hpp; a test-file comment outside
  this unit's region, queued next-cleanup in unit-7's cleanup-commit pattern - and runtime/tuning/qfn.toml:188
  ("the ConvSyncScope's cudaEventSynchronize ..."), which names no path and stays accurate. No source-text pin
  on any moved name.
- **Generated / driver side**: serve/qfn_engine.py, serve/server.py, engines/qfn/serve/, wire/, tuning/ carry
  zero-line diffs; no generated file in the diff; the extract tool is not owed.
- **No test seat change**: the plan says "moves only" - no test was added or weakened; the 143-test suite is
  the verification.

## 4. The launch-order check the plan asks for

The launch-trace test does not exist in this tree - re-verified here: grep -rl "launch.trace|launch.order|
kernel.order" over tests/ engines/qfn/tests/ serve/ tools/ -> 0 matches (rc 1), as p4-unit-1..8 found. The
substitute arms (the p4-unit-1 pattern, as units 5-8 re-used them):

1. **The move cannot reorder a launch.** The moved body is byte-identical (section 2) and carries no kernel
   launch at all - its whole CUDA surface is host-side synchronisation: narrow_sync (the library's narrowed
   wait, the device_sync_override hook's function), cudaGetDevice, cudaEventSynchronize, cudaGetLastError,
   device_sync() (10 cuda-mentioning lines, enumerated in the extract). A definition move cannot reorder a
   launch at any call site when every call site is the same text in the same TU: generate.cpp still includes
   the header and the five functions are inline in it.
2. **Call sites unchanged.** The generate.cpp diff is exactly two hunks (the include line + the block ->
   using-declarations); zero call-site lines changed; the whole-TU syntax check (33,222 lines, every main()
   call site) rc 0 proves the re-exported names resolve.
3. **No compile flag, kernel source or kernel-target input changed.** Zero CMake change in the move commit
   (the second commit touches only the map tool); no kernel file touched; the moved code sits in no kernel
   target (a header the engine executable's TU includes). G0's premise holds; the card-side confirmation is
   the manager's (section 5).

## 5. GPU work owed to the manager (listed, not run)

- The map's unit-10 GPU note, verbatim: "the card-build verification of the conv/ headers (ConvStreams/
  ConvSyncScope CUDA types behind the compat guards) - the engine build is the manager's (CB1)": the CUDA +
  HIP + gfx906-compat + Metal + Windows clang-cl builds of the strata target with src/conv/checkpoint.hpp.
  The CUDA sm_75 build is done here (rc 0, section 3); HIP/Metal/Windows need their toolchains. The Metal
  build compiles the same generate.cpp (engines/qfn/metal/CMakeLists.txt:167) and its file list is unchanged
  (headers are not listed); the header's <cuda_runtime.h> resolves to metal_compat there, which the syntax
  gate's stub already covers.
- The HIP syntax check proper: tools/hip_syntax_check.py (mangonel) with --rocm - no ROCm on this host; the
  runnable halves (check_hip_compat + test_hip_compat) pass (section 3).
- G0 on the CUDA/HIP arms (the launch-order premise's card-side confirmation; G1 not owed - no device
  behaviour change is claimed).
- The host-env pair's card-side status (pool_tasks_test #113 / pool_cores_test #130 - the known pair, one for
  one with units 3-8).

## 6. Expected conflicts per active branch

The simulations (scratch/p4u10/merge_sims.py, unit-7 review's method: git merge-tree --write-tree at each
branch's CURRENT tip, the conflicted-file set diffed against a pre-move control at e4bfb933b; rc 0 = zero
unexpected conflicts added by this unit):

- **unit-8 @ 89a9e157e** (R18+R19 -> strata/platform/, move commit df6248e79f): the one conflict is
  tools/gen_region_map.py's MOVED dict - their R18/R19 entries and this unit's R22 both append after R31:
  the append-vs-append conflict unit-8's own report discloses ("benign, keep both"); the resolution keeps
  every entry. **generate.cpp auto-merges CLEAN** - their hunks (the R18/R19 ranges and the 21 qualified
  call sites) and mine (the include at 237, the block at 2330-2553) do not overlap, and the moved body
  references none of their symbols (grep over the extract for ram_note, MemSample, mem_sample,
  file_tier_activity, disk_wait_thread_count, stage_text, on_rotational_disk, disk_wait_threads,
  drive_read_gbps, launch_blocking, host_telemetry -> 0 hits). The merged generate.cpp sanity-checked
  first-hand: 33,000 lines, 0 markers, this unit's include + using block present (1 each), their
  host_telemetry include + 10 qualified strata::platform:: calls present. They did not touch the env ledger
  (their move commit carries no ledger file), so config/env_reads_allow.txt cannot conflict with this unit.
- **unit-7 @ 618d88c56** (R63's decode_turn -> group_policy): a stale branch - based on d26ba0f25e (their
  generate.cpp 31,271 lines vs int-14f's 33,427), not on this base. The merge conflicts in {REVIEW-RESULT.md
  (modify/delete), generate.cpp (content)} - the identical file set as the pre-move control, zero added by
  this unit. Hunk-level, verified first-hand: the merged generate.cpp carries exactly one conflict region,
  lines 26419-26425 - the decode_turn call site (their qualified strata::sched::decode_turn(decode_turn_state)
  vs the base's unqualified decode_turn() plus the 1.3.11 grow-wait sleep line): pre-existing branch
  staleness, the 1.3.11 line postdates their base, nothing to do with this move. This unit's regions (237,
  2331-2347) auto-merge with no markers. Their branch needs the integration's rebase treatment regardless.
- **unit-9**: no branch in the repo at simulation time (the branch list carries units 1-8 and 10-13) -
  nothing to simulate; the map ranks R22 collision-free, and when unit-9's branch appears the same
  control-diff applies.
- **units 11/12/13**: at the base (e4bfb933b) - merge-tree CLEAN for all three (degenerate: base + this
  unit's commits; their own moves will meet this unit's hunks the same way unit-8's did - disjoint regions).
- The feature-branch family unit-7's review simulated (engine-refusals, delete-solo, int-14d, p5-conv,
  layer-pause, rocm-pressure) is merged into int-14f - this base - and is out of the plan's named scope
  (units 8-13); not simulated here.
- REVIEW-RESULT.md remains the structural shared-file conflict (every unit's review overwrites it - unit-7's
  report); this unit wrote no review.

## 7. Open questions, deviations

1. The placement (section 1): src/conv/ per the plan's explicit path; the research-phase draft's
   include/strata/conv/ never reached a commit. The map's "conv/ headers" note is satisfied (a header; the
   plan's path).
2. The map's R22 coordinates (2266-2493, 228 lines) are the map's base; the block at int-14f is 2330-2553
   (224 lines), found by symbol per the plan. The extract is the actual int-14f text; the verbatim check
   diffs against it.
3. The re-export road (12 using-declarations) vs unit-8's qualification road (21 call sites rewritten): this
   plan says "call sites unchanged", and the re-export is that road; both are verbatim moves with zero
   interaction (section 6).
4. The stale comment (commit_watch_test.cpp:3) - queued next-cleanup, not this unit's region (a test-file
   comment; touching it would breach the parallel-unit constraint for a comment).
5. The MOVED-dict append conflict - disclosed, benign, keep-all (unit-8's precedent); integration meets it
   with unit-8's R18/R19, and with unit-7's R63 entry when that (stale) branch merges.
6. The env ledger's forced 3-line diff (CFG-2) - disclosed; if a parallel unit also moves env reads, the
   ledger merge is line-based (this unit's entries sort at engines/qfn/src/conv/, far from the include/
   entries) - likely clean, worst case the same benign keep-both shape.
7. Unit-9's absent branch (section 6).
8. No new test arms: the plan says "moves only"; the 143-test suite is the verification (section 3).

## 8. Rules checked

No GPU binary, no engine run, no nvidia-smi (the CUDA build produced a binary; it was never executed);
worktree containment (relative paths only; scratch/p4u10/ for the stub, the extract, the scripts, the logs
and the merged-file sanity copy; scratch/build-p4u10-{base,new,cuda} for the build dirs; TMPDIR=scratch/
p4u10/tmp for nvcc - no /tmp writes; the only reads outside the worktree are the read-only toolchain
binaries); one commit per step with named-path adds (never git add -A - the move commit the 3 files, the
MOVED commit the tool, this report force-added past the shared info/exclude per unit-7's precedent, git
check-ignore verifying); no git stash; no cd; no sub-agents; no questions asked; no attribution lines
(Co-Authored-By / Claude-Session / Assisted-by); the plan's named checks run one at a time (the ctest runs,
the tool suites); no test weakened (no test touched); serve/qfn_engine.py untouched; no push, no PR (the
run instructions' "no push").