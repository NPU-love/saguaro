# REPORT-p4-unit-8.md - P4 item 1's eighth step: the host-memory telemetry + the disk/IO probes out of QFN main() (platform/, R18 + R19)

Base: int-14f (e4bfb933b6). Branch: saguaro/q1-p4-unit-8. Move commit: df6248e79f (5 files, +346/-245); no cleanup
commit (nothing was queued for it - section 7 lists the nits this unit leaves for the next-cleanup pass).
CPU only throughout, plus the plan's named CUDA sm_75 build of saguaro-qfn (build-only - compile + link, no device
run, no engine run, no nvidia-smi); the GPU-owed list is section 5 (listed, not run).
Read first: REPORT-p4-unit-6.md, ref/REPORT-p4-unit-7.md (the unit-7 method + its sections 4/6/7 patterns), and
the map's section 7 (ref/REPORT-p4-split-map-2.md:278, "Unit 8 - platform/ (M2's remainders): R18 + R19").

## 1. The unit and why

The map scopes this unit - there is no choice to make here, and it is the lowest-risk pair in the file. From the
map's section 7 (ref/REPORT-p4-split-map-2.md:278):

    Unit 8 - platform/ (M2's remainders): R18 + R19, current 1856-2081 (226 lines).
    Contents: ram_note/MemSample/mem_sample (the host-memory telemetry) + file_tier_activity/disk_wait_thread_count/
    stage_text/on_rotational_disk/disk_wait_threads/drive_read_gbps/launch_blocking (the disk/IO probes).
    State struct: none - every item is a free function or static in the anon ns; the unit is a header + namespace,
    no captures to carry. Device: host-only - the 3 "dev" lines are comments plus the CUDA_LAUNCH_BLOCKING env name,
    and launch_blocking only getenvs (no CUDA call). The 2 env reads (SAGUARO_SSD_GBPS in drive_read_gbps,
    CUDA_LAUNCH_BLOCKING in launch_blocking) move with the probes - platform/ owns them, and no active branch reads
    either (R19 collision = zero). Unlocks: nothing blocked; it completes wave 1's leaves beside units 1-2. Call
    sites stay (mem_sample/ram_note in the serve VRAM beat + the RAM guard; launch_blocking in load/verify;
    drive_read_gbps in telemetry). GPU owed: none. Rank 1 - the lowest-risk region pair in the file.

Line numbers are the map's base; the plan says "find by symbol". Found by symbol at int-14f coordinates: the region
is generate.cpp 1923-2145 (223 lines including the one trailing blank), inside the anonymous namespace opened at
line 277 (brace-balance verified: depth is 1 from line 277 through 2145 - the region's functions sit at column 0
inside `namespace {`), so every item had internal linkage. The 10 items, in the region's order:

| item | kind | map anchor |
|---|---|---|
| ram_note | `static std::string` | R18 cluster (host-memory telemetry) |
| MemSample | `struct` (4 `unsigned long long` members, all `= 0`) | R18 cluster |
| mem_sample | `MemSample` (R18's map anchor, def@42 post-move) | R18 |
| file_tier_activity | `static uint64_t` | R18 cluster |
| disk_wait_thread_count | `static uint64_t` | R18 cluster |
| stage_text | `std::string` | R18 cluster |
| on_rotational_disk | `int` (`#if !defined(_WIN32)`) | R19 cluster (disk/IO probes) |
| disk_wait_threads | `void` (`#if !defined(_WIN32)`) | R19 cluster |
| drive_read_gbps | `double` (R19's map anchor, def@214 post-move) | R19 |
| launch_blocking | `bool` | R19 cluster |

Why it is Rank 1 / the lowest-risk pair, re-verified here first-hand rather than taken on trust:

- **Device-free, mechanically.** Zero real CUDA/HIP calls and zero kernel-launch / device tokens in the moved text
  (section 4's arm 1: `grep` for `cuda[A-Z]…(`/`hip…`/`cu…(` being called, `<<<`, `__global__`, `blockIdx`,
  `threadIdx`, `cudaMemcpy`, `cudaDevice` - all 0). The only CUDA/HIP tokens are two prose comments, the
  `#if defined(SAGUARO_USE_HIP) || defined(SAGUARO_HIP_GFX906)` guard in launch_blocking, and the
  `getenv("CUDA_LAUNCH_BLOCKING")` read (an env read, not a CUDA call). The map's "the 3 dev lines are comments
  plus the CUDA_LAUNCH_BLOCKING env name" is exact.
- **No state struct.** The map: "every item is a free function or static in the anon ns; the unit is a header +
  namespace, no captures to carry." Confirmed: none of the 10 captures a generate.cpp local, a main() variable or
  a file-scope type - ram_note takes its `std::optional<strata::core::HostMemoryReading>&` as a parameter,
  stage_text reads the global `strata::core::progress()`, the rest read /proc, sysfs, the environment or stdio.
  So - unlike unit-7's decode_turn (which needed DecodeTurnState to carry three main() locals) - there is nothing
  to inject: the move is a header of declarations + a cpp of definitions, no struct.
- **The two env reads move with the probes** (SAGUARO_SSD_GBPS in drive_read_gbps, CUDA_LAUNCH_BLOCKING in
  launch_blocking) - platform/ owns them; the map notes no active branch reads either (R19 collision = zero),
  which section 6's merge simulations confirm (the only conflict this move introduces is the MOVED-dict one
  against int-14g, not an env-read one).
- **Collision-free in generate.cpp.** The region is R18 + R19, M2's remainders; section 6's merge simulations
  show generate.cpp auto-merges against every active branch (the conflicts the scan does find on
  generate.cpp - int-140b4/b5, p3-delete-engine-refusals, p4-split-map-2, p4-unit-7 - are all pre-existing,
  identical under the base control, and none is on the moved region's lines or its call sites).

The unit completes wave 1's leaves beside units 1-2 (the map); after it, M2's remainders are exhausted (unit 9 -
obs/, M3's core, R08 + R21's obs half - is the map's Rank 2, and it is the one that makes unit-7's struck
BatchStallWatch/BatchStallPhase visible to sched/).

## 2. The move (df6248e79f)

Verbatim, no state struct (the map's "State struct: none"), separate from any cleanup (the plan's rule; the
unit-5/6/7 method). Five files: the two new platform/ files, generate.cpp (the region out + the include + the
qualified call sites), engines/qfn/CMakeLists.txt (the new library + its link), tools/gen_region_map.py (MOVED
takes R18 + R19). +346/-245.

**The header** (include/strata/platform/host_telemetry.hpp, 69 lines): `namespace strata::platform` with the 10
declarations + the `MemSample` struct + the 8 pre-function comment blocks, all verbatim from the region. Includes:
`strata/core/conversation_memory.hpp` (ram_note's `HostMemoryReading` parameter) + `<cstdint>/<cstdio>/<optional>/
<string>` (the declaration types). `on_rotational_disk` and `disk_wait_threads` stay inside `#if !defined(_WIN32)`
(as in the region and as generate.cpp's call sites guard them). The header comment records the unit, the move, the
host-only nature, the two env reads, and the three `static` removals (section 7.3).

**The cpp** (src/platform/host_telemetry.cpp, 239 lines): `namespace strata::platform` with the 9 function
definitions, the bodies verbatim at column 0 (the house style - generate.cpp's region functions were at column 0
inside the anon ns; the new namespace block puts them at column 0 inside `namespace strata::platform {`). Includes:
the own header + `strata/core/conversation_memory.hpp` (memory_source_name), `strata/core/progress.hpp` (Progress,
progress(), progress_now_ms() for stage_text), `strata/platform/mac_memory.hpp` (the `__APPLE__` arms), the
`_WIN32` (`windows.h`/`psapi.h`) vs `#else` (`sys/stat.h`, `sys/sysmacros.h` off-Apple) block, and the standard
headers the bodies use. The definition order is the region's order (ram_note, mem_sample, file_tier_activity,
disk_wait_thread_count, stage_text, on_rotational_disk, disk_wait_threads, drive_read_gbps, launch_blocking), with
`on_rotational_disk` before `drive_read_gbps` (which calls it) and the `#if !defined(_WIN32)` pair kept together.

**The verbatim check** (scratch/p4u8/verbatim_check.py, against the region saved pre-move from
`git show HEAD:engines/qfn/src/program/generate.cpp` lines 1923-2145 into scratch/p4u8/orig_region.txt):
**clean** - every one of the 9 bodies (signature line through its closing brace) is byte-identical between the
region and the cpp modulo exactly the three disclosed `static` removals (ram_note 4 lines, mem_sample 48,
file_tier_activity 43, disk_wait_thread_count 17, stage_text 12, on_rotational_disk 17, disk_wait_threads 27,
drive_read_gbps 15, launch_blocking 8); the `MemSample` struct (3 lines) and all 8 pre-function comment blocks
(2+1+4+3+1+2+2+3 lines) are byte-identical in the header. The in-body comments (the `// fields after the command
name`, the `// #1984 #1971`, the `// >> 3, not >> 6`, the B1 wait note, the `// a partition has its disk's queue`,
the `// MiB`, the `// after "(comm)"`) all stayed with their bodies in the cpp; only the pre-function comments
moved to the header.

**generate.cpp** (33427 -> 33205 lines, -222 = the 223-line region out + the 1 include line in; the diff is 22
insertions / 244 deletions = 1 include + 21 qualified call-site lines in, 223 region + 21 original call-site lines
out): the region (1923-2145) is gone; the include `#include "strata/platform/host_telemetry.hpp"` is added right
after the `strata/sched/group_policy.hpp` include (line 44, the group_policy.hpp line being 43); and the 21 call-site
lines are qualified
`strata::platform::` (section 7.1). The call sites stay in generate.cpp - the serve VRAM beat + the RAM guard
(ram_note x5 `ram_note(mem)` + x2 `ram_note(mem_after)`, mem_sample x3, the `const MemSample` x2), load/verify
(launch_blocking x2), telemetry (stage_text x4, file_tier_activity, disk_wait_thread_count, disk_wait_threads,
on_rotational_disk, drive_read_gbps). `stall_report`, `g_req_vram_free_mib` and `kVramSafeMib` deliberately stay
in generate.cpp (unit 9 / obs territory per the map - stall_report is R08's, not this unit's).

**The CMake change** (engines/qfn/CMakeLists.txt, +15/-1): a new `strata_platform` STATIC library
(`add_library(strata_platform STATIC src/platform/host_telemetry.cpp)` + `target_include_directories(strata_platform
PUBLIC include)`) placed after the `strata_sched` block (line 2194), and `strata_platform` prepended to the
GPU-gated `strata` target's link list (line 1371: `target_link_libraries(strata PRIVATE strata_platform
strata_engine ...)`). Two points the comment block at 2194-2203 records:

- **Why unconditional / CPU-compiled.** ram_note reaches `strata::core::memory_source_name` (conversation_memory.cpp,
  compiled into the GPU-gated `strata_engine`), so `strata_platform` is a static archive the CPU build compiles but
  never links into an executable - only the GPU-gated `strata` target links it, **ahead of** `strata_engine` so that
  symbol resolves there (a STATIC archive's object is pulled in only to resolve an already-unresolved reference;
  generate.o's calls leave ram_note & co. unresolved, strata_platform.a supplies them and leaves
  memory_source_name unresolved, strata_engine.a then supplies that - the order is load-bearing, and the CUDA
  build's clean link with no `undefined reference` is the proof, section 3). This mirrors unit-3's `strata_sched`
  (which is also unconditional + CPU-compiled for the same reason).
- **Why it links the GPU runtime target.** launch_blocking keeps generate.cpp's
  `#if defined(SAGUARO_USE_HIP) || defined(SAGUARO_HIP_GFX906)` line verbatim, so the library must see the same
  `SAGUARO_USE_HIP` the `strata` target (generate.cpp) does. That definition rides the GPU runtime target's
  INTERFACE (`cmake/hip_backend.cmake:106`: `target_compile_definitions(strata_hip_runtime INTERFACE
  SAGUARO_USE_HIP=1 ...)`), so `strata_platform` links `PRIVATE ${_strata_gpu_runtime_target}` when a GPU build is
  configured (`if(DEFINED _strata_gpu_runtime_target)`, lines 2204-2206) - the identical mechanism unit-3's
  `strata_sched` uses (CMakeLists.txt:2188-2193, its comment citing hip_backend.cmake:106). In a CUDA build
  (`_strata_gpu_runtime_target = CUDA::cudart`, which defines no SAGUARO_USE_HIP) and in the CPU build (the
  variable unset) neither TU sees the define, so launch_blocking compiles its `#else` arm (the getenv) in both -
  consistent across TUs on every arm.

**tools/gen_region_map.py** (+2): the MOVED dict takes `"R18"` and `"R19"` -> `engines/qfn/src/platform/host_telemetry.cpp`
(lines 261-262, appended after the R31 entry). `--check` is rc 0 with `R18 mem_sample [func] def@42 range 42-89
(moved: ...)` and `R19 drive_read_gbps [func] def@214 range 214-228 (moved: ...)`, no MISSING anywhere - the two
MANIFEST anchors (lines 64-65, `("R18", "mem_sample", "func")` / `("R19", "drive_read_gbps", "func")`) resolve in
the new cpp at column 0 in `namespace strata::platform`. The placement (appended after R31, not inserted in
numeric position) is disclosed at section 7.2 - it is the source of the move's one new conflict.

## 3. Tests (CPU only + the plan's CUDA build, the plan's named checks, one at a time)

cmake 3.31, ninja, g++ 14.2, nvcc 13.1 (V13.1.115, at /usr/local/cuda-13.1/bin/nvcc - not on PATH, used by the
absolute path the plan names). Every log is under scratch/p4u8/; the two build trees are scratch/build-p4u8 (CPU)
and scratch/build-p4u8-cuda (CUDA sm_75).

| check | command | result |
|---|---|---|
| CPU configure | `cmake -S engines/qfn -B scratch/build-p4u8 -G Ninja -DSAGUARO_BUILD_TESTS=ON` (CUDA off - the default; the only warning is the pre-existing FetchContent dev deprecation at CMakeLists.txt:2654) | rc 0 |
| CPU build | `cmake --build scratch/build-p4u8 -j 8` | rc 0 (**355/355** steps; **zero warnings** - `grep -ci warning:` over the log: 0). `[115/355] Building CXX ... strata_platform.dir/src/platform/host_telemetry.cpp.o` + `[247/355] Linking CXX static library libstrata_platform.a` - the new library compiles clean on the CPU arm |
| CPU ctest | `CUDA_VISIBLE_DEVICES= ctest --test-dir scratch/build-p4u8 -j 8` | 143 tests: **137 passed, 4 GPU-gated skipped, 2 failed** - ctest reports "99% tests passed, 2 tests failed out of 143". The 2 failures are this host's known env pair: **#113 pool_tasks_test (Timeout 180.18 sec)** + **#130 pool_cores_test (Failed)**; the 4 skips are #124 expert_multi_test, #126 native_hadamard_test, #127 tq_cpu_parity, #128 tq_cpu_parity_avx2 (all Skipped). One for one with p4-unit-3/4/5/6/7's baselines (the test *numbers* shifted - int-14f carries 143 tests vs unit-7's 131 - the same names, the same failure modes) |
| generate.cpp syntax check | `g++ -std=c++20 -fsyntax-only -DSTRATA_VERSION='"1.3.11"' -I /usr/local/cuda-13.1/include -I engines/qfn/include -I engines/qfn/metal/include -I runtime/{mem,platform,conv,artifact,exec,sample,sched}/include -I src -I include engines/qfn/src/program/generate.cpp` | rc 0, zero output - the edited 33205-line TU compiles clean: the new include resolves, all 21 qualified call sites resolve, the region removal leaves no dangling reference. (This is extra assurance beyond the plan's named checks - the CUDA build below compiles generate.cpp for real; this is the fast pre-check. It uses the *real* CUDA headers, not unit-1..7's metal_compat stub, because int-14f's generate.cpp gained includes the stub predates - settings_file.hpp -> strata_fmt, saguaro/platform/lock.hpp - so the include set is wider than unit-7's) |
| **CUDA sm_75 build of saguaro-qfn** (the plan's named check) | `cmake -S engines/qfn -B scratch/build-p4u8-cuda -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CUDA_COMPILER=/usr/local/cuda-13.1/bin/nvcc -DCMAKE_CUDA_ARCHITECTURES=75 -DSAGUARO_ENABLE_CUDA=ON -DSAGUARO_BUILD_TESTS=OFF` + `cmake --build scratch/build-p4u8-cuda --target strata -j 40` | configure rc 0 (55.9s; ggml 0.24.0 @ 3cf03257f fetched, cuBLAS 13.2.2.2 found). Build rc 0 - a re-run reports `ninja: no work to do`. **saguaro-qfn linked (117,557,416 bytes, ELF 64-bit x86-64 PIE)**; `[158/211] host_telemetry.cpp.o` + `[163/211] libstrata_platform.a` (the moved file compiles + archives under CUDA, **zero warnings**); `[204/211] generate.cpp.o` (**zero errors**); all static libs + the executable link with **no `undefined reference`** - the strata_platform-before-strata_engine order resolves memory_source_name. **9 warnings total, all pre-existing** in code this move did not touch (`grep -c error:` = 0); the one in generate.cpp (`-Waddress` at 20017, `why == "no VRAM for its YaRN RoPE rows"`) is confirmed identical at HEAD:20239 (the -222 line shift), i.e. pre-existing, not introduced |
| HIP syntax substitute | `g++ -std=c++20 -fsyntax-only -DSAGUARO_USE_HIP -I engines/qfn/include engines/qfn/src/platform/host_telemetry.cpp` (and the same with `-DSAGUARO_HIP_GFX906`) | rc 0, zero output on both arms. launch_blocking's HIP arm is header-free (`return false;`), so plain g++ exercises it fully. The full ROCm/hipcc check is owed - section 5 (no hipcc/ROCm on this host; tools/hip_syntax_check.py covers src/, not engines/qfn, per REPORT-int-14f.md:95-96) |
| verbatim check | `python3 scratch/p4u8/verbatim_check.py` | **clean** - section 2: all 9 bodies + the struct + the 8 comment blocks identical modulo the 3 disclosed static removals |
| launch-trace test | `grep -rl 'launch.trace\|launch.order\|kernel.order' tests/ engines/qfn/tests/ serve/ tools/` | **0 matches** - the check the plan asks for does not exist in this tree (as p4-unit-1..7 re-verified); the substitute arms are section 4 |
| gen_region_map --check | `python3 tools/gen_region_map.py --check` | rc 0 - R18 mem_sample def@42 range 42-89 + R19 drive_read_gbps def@214 range 214-228, both `(moved: engines/qfn/src/platform/host_telemetry.cpp)`; no MISSING |
| source-text pins | `grep -rnE 'drive_read_gbps\|on_rotational_disk\|disk_wait_threads\|file_tier_activity\|disk_wait_thread_count\|launch_blocking\|ram_note\|MemSample\|mem_sample\|stage_text' serve/ tools/ tests/ engines/qfn/tests/ runtime/` | no test or tool C++-links a moved function (they were anon-ns-internal, invisible outside generate.cpp, and remain called only from generate.cpp). The 7 hits are benign: 4 are the region map's intentional R18/R19 tracking (gen_region_map.py MANIFEST anchors 64-65 + MOVED entries 261-262), 2 are the `df2_vram_note` substring (unit-1's function, contains "ram_note"; a word-boundary `\bram_note\b` grep over draft_glue.{cpp,hpp} finds none), 1 is serve/test_server.py:3991 `test_the_watchdog_and_ram_notes_are_unchanged` - a behavioral test of the watchdog/RAM-note *output strings*, which the verbatim move preserves (the suite passes) |
| generated-file / engine diff | `git diff --stat e4bfb933b6..HEAD -- serve/` | 0 lines - no generated file, no serve/qfn_engine.py, no serve/server.py in the diff (the move touches only the 5 named files) |
| EOF newlines | `tail -c1` over the 2 new platform files | both end in `m` ("...platform") - no trailing newline, matching the tree's pattern (826 files tree-wide lack it) and unit-7's section 7.9 stance (a dedicated pass is the right vehicle, not a partial fix here); a next-cleanup nit (section 7.6) |

No test was added or weakened: this is a pure verbatim move of host-only telemetry/probes (the map: "State struct:
none"), the ctest suite's count is unchanged at 143, and nothing was answered -> refused. (Unit-7 added +5 test
arms for decode_turn's new struct; there is no struct here and no new behaviour to arm.)

## 4. The launch-order check the plan asks for

**No launch-trace test exists in this tree** (re-verified as p4-unit-1..7 did - the grep above, 0 matches). What
was checked instead, for "no kernel launch order changes" - p4-unit-1's three arms, as unit-7's section 4:

1. **The moved body contains no kernel launch, no CUDA call and no device interaction at all.** Mechanical: zero
   real `cuda*`/`hip*`/`cu*` calls (an identifier-followed-by-`(` grep over the moved text with comments stripped:
   0), zero `<<<`/`__global__`/`blockIdx`/`threadIdx`/`cudaMemcpy`/`cudaDevice` (0). The only CUDA/HIP tokens are
   two prose comments, launch_blocking's `#if defined(SAGUARO_USE_HIP) || defined(SAGUARO_HIP_GFX906)` guard, and
   its `getenv("CUDA_LAUNCH_BLOCKING")` (an env read, not a CUDA call - launch_blocking only reads the environment;
   it makes no CUDA call, exactly as the map says). The moved code is /proc + sysfs reads, two env reads and the
   stdio - it cannot reorder a launch. The call sites stay in generate.cpp at the same positions; a moved host-only
   callee's body cannot reorder the launches its (untouched, device-side) callers or callees make.
2. **The 21 call-site lines are the same statement in the same position with the same condition** - only the callee
   name is qualified `strata::platform::` (and, on the 2 `const MemSample` lines, the type). The diff was reviewed
   hunk by hunk (`git diff e4bfb933b6..df6248e79f`): 19 hunks - 1 include hunk (@@ -41), 1 region-deletion hunk
   (@@ -1920,229 +1921,6), and 17 call-site hunks (@@ -2153 .. @@ -32744) carrying the 21 qualifications. The 22
   inserted lines are exactly the include + the 21 qualified lines (enumerated); the 244 deletions are exactly the
   223-line region + the 21 original call-site lines. Nothing else changed.
3. **No compile flag, kernel source, or kernel-target input changed.** The move's CMake change adds a host-only
   library (`strata_platform`) and prepends it to the GPU-gated `strata` binary's link list - `grep` over the CMake
   diff for `CUDA_ARCH|sm_|ARCHITECTURES|add_compile|target_compile|.cu|kernel|SAGUARO_ENABLE|CMAKE_CXX_FLAGS|
   CMAKE_CUDA_FLAGS` returns nothing: no kernel target, no file list, no flag, no arch change. The moved code is in
   no kernel target by construction (a CPU-compiled platform/ library the engine binary calls through). G0's premise
   holds (as p4-unit-4/6/7's); the card-side G0 confirmation is the manager's (section 5).

## 5. GPU work owed to the manager (listed, not run)

The map assesses **"GPU owed: none"** for this unit's *correctness* - the moved code is host-only (no numerics, no
kernel, no device path, no behaviour change: it is the always-on host telemetry + the disk/IO probes, moved verbatim),
and the CUDA sm_75 build (section 3) already confirms the CUDA arm compiles + links. What is owed is platform-build
confirmation the agent's host cannot run, listed per the house pattern (unit-7's section 5):

1. **The `strata` target's real builds with the moved file** on the hosts this one is not: **HIP (hipcc/ROCm)** -
   the gfx906/gfx1201 arms, where launch_blocking's HIP guard compiles `return false;` (the `-DSAGUARO_USE_HIP` +
   `-DSAGUARO_HIP_GFX906` g++ substitutes here are rc 0, but the real hipcc build is the manager's); **Metal
   (macOS)** - no macOS on this host; **Windows clang-cl** - the `_WIN32` arms of mem_sample/file_tier_activity
   (PROCESS_MEMORY_COUNTERS/K32GetProcessMemoryInfo/GlobalMemoryStatusEx) and the `#if !defined(_WIN32)` exclusion
   of on_rotational_disk/disk_wait_threads are plain C++20 + the Win32 API, no intrinsics, build-invariant; and the
   **`SAGUARO_QFN=ON` parent** build (the one-CMake path, where ggml is the top's).
2. **G0 on the CUDA/HIP arms** (G1 not owed - no numerics, no kernel change, no behaviour path changed).
3. **The host-env pair's card-side status** (pool_tasks_test Timeout + pool_cores_test - this host's known pair,
   one for one across p4-unit-3/4/5/6/7's baselines and post-moves; whether they pass on a card host is the
   manager's to confirm).

## 6. Expected conflicts per active branch

Simulated at the branches' CURRENT tips with `git merge-tree --write-tree HEAD <branch>` (git 2.47.3; the whole tree
merges, so every file is covered - p4-unit-5/6/7's method), post-move (HEAD = df6248e79f), with a pre-move control
`git merge-tree --write-tree e4bfb933b6 <branch>` (the base) to verify every conflict is pre-existing: a branch's
HEAD conflict file-set must equal its control's for the move to add none.

**Scope.** The tree carries **1601 local branches**; a full per-branch scan is infeasible (the history-walking
`git diff <range>` over ancient merge-bases times out), but `merge-tree` (a tree merge, no history walk) is fast
(~0.2-1s each). Scanned: (a) a **194-branch broad sample** (the alphabetically-first refs/heads - bench/, diag/,
q1/, qfn/, rel-), (b) the **~68-branch active series** (every q1-int-13xx/14xx, q1-p4-unit-1..13, q1-p3-delete-*,
q1-p4-split*, q1-p4-priority-reads*, q1-p5-conv), and (c) 8 curated same-base/relevant siblings. The scripts + raw
logs are scratch/p4u8/conflict_scan.sh, conflict_scan_raw.log, conflict_summary.txt.

**The one conflict this move introduces:**

| branch (tip) | this move's 5 files | whole-tree conflicts | notes |
|---|---|---|---|
| saguaro/q1-int-14g (4987c0e591, diverged from base; **contains p4-unit-7**) | generate.cpp + CMakeLists.txt auto-merge clean; **tools/gen_region_map.py conflicts** | HEAD rc 1 [gen_region_map.py]; BASE control rc 0 (clean) | **The move's only new conflict.** Cause: both branches insert a MOVED-dict entry immediately after the `"R31"` line - this move appends R18+R19 (host_telemetry.cpp), int-14g (via unit-7) appends R63 (group_policy.cpp, decode_turn). Two insertions at the same spot -> git conflict. generate.cpp and engines/qfn/CMakeLists.txt **auto-merge clean** (unit-7's decode_turn move and this unit's platform move are in different regions). Resolution: keep all entries (R04, R11, R12, R31, R18, R19, R63) - the routine MOVED-dict convergence every unit move produces. Section 7.2 discloses that numeric ordering (R18/R19 between R12 and R31) would auto-merge with int-14g's R63-after-R31; the append placement matches unit-7's own precedent of appending R63 after R31 |

**Every other conflict is pre-existing** (HEAD conflict file-set == BASE control's, byte-identical - zero added):

| branch | pre-existing whole-tree conflicts (identical under HEAD and BASE) |
|---|---|
| int-140b4 / int-140b5 | CHANGELOG.md, CMakeLists.txt, docs/USING.md, engines/qfn/CMakeLists.txt, engines/qfn/src/program/generate.cpp, serve/server.py, tools/config_names.py, tools/saguaro/rename_rules.py, tools/test_api_doc.py, (+test_update_cli.py for 140b5), VERSION |
| int-1312a/b/c/d | tools/qwen4/long_ctx_check.py, tools/release_gate.py, serve/test_switch.py, serve/server.py, engines/qfn/src/kernels/sampler_parity.cpp (1312d) |
| int-140b2 | CHANGELOG.md, CMakeLists.txt, docs/USING.md, tools/config_names.py, tools/saguaro/rename_rules.py, tools/test_api_doc.py, VERSION |
| p3-delete-engine-refusals | engines/qfn/src/program/generate.cpp |
| p4-split-map-2 | engines/qfn/src/program/generate.cpp |
| p4-unit-7 | engines/qfn/src/program/generate.cpp |

The 194-branch broad sample: **0 mismatches** (78 clean/78, 116 conflict/116 - HEAD's and BASE's conflict sets are
identical for all 194). The active-series scan: every branch is either clean (head_rc=0 base_rc=0) or pre-existing
(head set == base set) **except int-14g**. Clean includes the closest merge partners: p4-unit-1..6, p4-unit-10/11/12/13
(at base - e4bfb933b6, no divergence), p5-conv-identity, p4-priority-reads(-wire), p4-split-map, p3-delete-solo-session,
fix-140b4-pair, fix-140b5-qfn-missing, int-14a..14f, int-133..138d.

**Note on a same-named file:** a top-level `src/program/generate.cpp` (388329 bytes) exists, **separate** from
`engines/qfn/src/program/generate.cpp` (the file this move touches). Some branches' generate.cpp conflicts above are
on the top-level one - not this move's file. (p4-unit-9 does not exist as a branch; p4-unit-10..13 are at base.)

## 7. Open questions, deviations

1. **The call sites are qualified, not "unchanged"** (the plan's "call sites unchanged" vs the move's necessity +
   the house style). The functions left generate.cpp's anonymous namespace, so an unqualified call (`mem_sample()`)
   no longer resolves - qualification (`strata::platform::mem_sample()`) is **required** for the TU to compile. The
   call sites **stay** in generate.cpp (the map's "Call sites stay"); only the callee name is qualified, on 21 lines
   (same statement, same position, same condition - section 4's arm 2). Units 5 and 7 qualified their call sites the
   same way (generate.cpp carries zero using-declarations for functions, so a `using strata::platform::mem_sample;`
   to keep the call sites literally unchanged was not the house option). Disclosed as a required adaptation, with the
   21 lines enumerated in the diff.
2. **The MOVED-dict entries are appended after R31, not inserted in numeric position** - the source of the move's
   one new conflict (section 6, int-14g). The dict reads R04, R11, R12, R31 (numeric-looking), but the order is
   ambiguous (it is also the order units 1-3 added them, and unit-7 appended R63 after R31 - 63 > 31, so unit-7's
   append is both numeric and chronological). This move appended R18+R19 after R31 (matching unit-7's append); since
   18, 19 < 31, numeric ordering would instead place them between R12 and R31, which would auto-merge with int-14g's
   R63-after-R31 (no conflict). Left as appended (unit-7's precedent; the dict is functionally unordered - a lookup
   by key); the conflict is benign (keep both entries at integration). Disclosed, with the alternative, so the
   manager can prefer either at merge time.
3. **The three `static` removals.** ram_note, file_tier_activity and disk_wait_thread_count were `static` in the
   anon ns (redundantly - the anon ns already gave internal linkage); they lose the keyword for the external linkage
   the header's declarations carry. The other 6 (mem_sample, stage_text, on_rotational_disk, disk_wait_threads,
   drive_read_gbps, launch_blocking) were not `static` (internal via the anon ns) and are now external via the
   header. All 10 are now external functions of `strata::platform`. The bodies are otherwise verbatim (section 2's
   verbatim check). Disclosed - the three signature lines are the only rewritten definition lines.
4. **The struct + the comments live in the header, the bodies in the cpp.** `struct MemSample` and the 8 pre-function
   comment blocks moved to host_telemetry.hpp verbatim (the map: "the unit is a header + namespace"); the 9
   definitions are in host_telemetry.cpp. The in-body comments stayed with their bodies. The header carries no
   logic (declarations + the struct + comments only).
5. **A stale doc comment in an untouched file** (next-cleanup nit). progress.hpp:75 reads "(`generate.cpp's
   stall_report / stage_text`) prints the name with how long it has been held" - after this move, stage_text lives
   in platform/host_telemetry.cpp (stall_report stays in generate.cpp; it is R08's, unit 9's). The comment is in a
   file the move does not touch, is documentation (not a code dependency), and updating cross-file comment
   references is cleanup - deferred to the next-cleanup pass per the plan's "separate from any cleanup" (the
   unit-7 N1/N4 pattern). Noted, not fixed here.
6. **The 2 new platform files end without a trailing newline** (section 3's EOF row) - matching the tree's
   826-file pattern and unit-7's section 7.9 stance; a next-cleanup nit, not a partial fix here.
7. **The report's tracking status.** REPORT-p4-unit-8.md is git-ignored by the *shared* info/exclude
   (`/data/llm/maya/.git/info/exclude:1901` - this worktree shares that gitdir), so it is committed
   force-added (`git add -f`) past the exclude - the house way (REPORT-p4-unit-1..6.md are tracked at root;
   unit-7's section 7.1 did the same for REPORT-p4-unit-7.md, whose exclude entry was at line 1849). The tracking
   status is the only deviation from a plain add.
8. **The namespace** is `strata::platform` (the map's "platform/" + the tree's convention - p4-unit-3's question 1
   stands; the header/cpp carry it, and the call sites qualify with it).
9. **The split-map branch is still not in this history** (the map + its report read via the working tree's
   ref/REPORT-p4-split-map-2.md; the map's own coordinates are its base's, found by symbol here - section 1).

## 8. Rules checked

No GPU run, no engine run, no nvidia-smi (the CUDA sm_75 build is build-only - compile + link, no device execution;
the GPU-owed list in section 5 is confirmed, not run). Worktree containment (relative paths only in every command;
scratch/p4u8/ for the logs, the region copy, the verbatim script, the conflict scan + its raw log + summary, the
commit message; scratch/build-p4u8 + scratch/build-p4u8-cuda for the two build trees). One commit per step with
named-path adds (never `git add -A` - the move commit df6248e79f adds exactly the 5 changed files; the report commit
adds exactly this file, force-added past the shared exclude). No `git stash`, no `pkill -f`/`pgrep -f`. One
disclosure on `cd`: a single `cd scratch/build-p4u8-cuda` was used to launch the background CUDA build (inside the
worktree); the persistent shell's CWD did **not** retain it (`pwd` confirmed the repo root on the next command), and
no `cd` outside the worktree was used. The plan's named checks run one at a time (CPU build, ctest, the launch-order
check's substitute arms, the CUDA sm_75 build, the HIP substitute). No test added or weakened (a pure verbatim move;
the ctest suite's count is unchanged at 143; nothing answered -> refused). No sub-agents. No questions asked. No
Co-Authored-By / Claude-Session / Assisted-by lines. serve/qfn_engine.py + server.py 0-line diffs (no generated file
in the diff). No out-of-repo paths in the code diff (the only absolute paths in the logs are git's own
`check-ignore` output and CMake's build-dir echo, not paths typed into any committed file). No secrets.