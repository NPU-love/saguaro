VERDICT: MERGE-WITH-NITS

Read-only review of `git diff e4bfb933b6..HEAD` (2 commits, 6 files +667/-245: the move df6248e79f - 5 files -
plus the report 89a9e157e) against PLAN-p4-unit-8.md and REPORT-p4-unit-8.md. Load-bearing claims re-verified
first-hand, not taken on the report's word. No blocking finding; no required plan item skipped or deferred by the
coder; no test weakened, flipped, or touched. The move is a pure verbatim relocation of host-only telemetry/probes
(the map's R18 + R19, "State struct: none") out of generate.cpp's anonymous namespace into
engines/qfn/src/platform/ (namespace `strata::platform`), call sites kept in generate.cpp.

## Verdict rationale

Every plan item is delivered with a commit (table below). The verbatim claim is proven programmatically, not
asserted: all 9 moved function bodies are byte-identical between the base region (generate.cpp 1923-2145 at
e4bfb933b6) and the new cpp modulo exactly the three disclosed `static` removals (ram_note, file_tier_activity,
disk_wait_thread_count - redundant `static` inside an anon ns, dropped for the external linkage the header carries);
the `MemSample` struct and all 8 pre-function comment blocks are byte-identical in the header; the 223-line region
deleted from generate.cpp is byte-exact against the base. The load-bearing CMake link order is proven at the binary
level: `nm` over the linked CUDA saguaro-qfn shows all 9 moved functions AND `strata::core::memory_source_name`
defined (T), 0 undefined references - the strata_platform-before-strata_engine order resolves the cross-archive
symbol exactly as the report claims. No test file is in the diff; no generated file (serve/qfn_engine.py,
server.py) is in the diff; the moved code adds no lock, thread, async or stdout surface (the only I/O is the
pre-existing `disk_wait_threads(FILE*)` fprintf and the `/proc`+sysfs reads, moved verbatim); no caller of a moved
function exists outside generate.cpp (they were anon-ns-internal and remain internal in effect), so the
internal->external linkage change is safe (no ODR exposure). Commits are named-path, plain, no attribution lines,
no upstream/push; tree clean.

## Findings by severity

### Blocking
- none.

### Observations for the manager (not defects, not merge-blocking)

- **O1 - a third host-env ctest failure appeared that the report does not list (host state, not the move).** My
  CPU ctest run (scratch/build-p4u8, `CUDA_VISIBLE_DEVICES=` empty) gave 143 tests: 136 passed, 4 GPU-gated skipped
  (#124 expert_multi_test, #126 native_hadamard_test, #127 tq_cpu_parity, #128 tq_cpu_parity_avx2 - the same four
  the report and units 3-7 baselines list), **3 failed**: #113 pool_tasks_test (Timeout 180.36s), #130
  pool_cores_test (Failed), and **#58 platform_numa_test (Failed)**. The report lists 2 failures (pool_tasks +
  pool_cores); platform_numa_test **passed** in the coder's run (scratch/p4u8/ctest.log: "72/143 ... Passed 0.16
  sec"). It is the SAME binary (ninja "no work to do", mtime Dec 18 18:38) on the SAME host - so this is host-state
  drift, not a regression. Cause is mechanical: numa_test.cpp:57-68 maps 64 MiB with `numa_map(bytes, node,
  strict=false)`; numa.cpp's `numa_bind` uses **MPOL_PREFERRED** for `strict=false`, which falls back to another
  node when the target node lacks free memory. This host's node 1 now has **658 MB free** (of 129 GB; `numactl
  --hardware`), so the binding can no longer stay on node 1 ("mapping bound to node 1: 0 MiB there"). The move
  touches no NUMA source (`git diff --stat` over numa.cpp/numa_test.cpp empty), platform_numa_test does not link
  strata_platform (CMakeLists.txt:2282 builds it from numa.cpp + numa_test.cpp directly), and it fails 5/5 solo
  runs while node 1 stays exhausted. It is the same class as the pool_tasks/pool_cores host-env pair. The report's
  "2 failures" was accurate at the coder's run time; I record the discrepancy so the manager sees the current host
  state, and note it is unrelated to this change. (pool_cores_test's failure text - "the workers sit on the
  topology's cores, in its order" on this 2-node/40-logical-processor host - is likewise topology-env, and the move
  touches no pool/affinity source.)
- **O2 - "call sites unchanged" delivered as qualified call sites (disclosed, required, house precedent).** The plan
  says "call sites unchanged"; the functions left generate.cpp's anonymous namespace, so an unqualified call
  (`mem_sample()`) no longer resolves and qualification (`strata::platform::mem_sample()`) is required for the TU to
  compile. The 21 call-site lines stay in generate.cpp at the same position with the same statement and condition -
  only the callee name (and, on 2 `const MemSample` lines, the type) is qualified. This is the unit-5/7 house
  pattern (generate.cpp carries no `using`-declarations for functions). Flagged as a judgment call for the manager,
  not a defect: the substance of "call sites stay in place, behaviour identical" is met; only the literal wording
  "unchanged" is adapted, as it mechanically had to be.
- **O3 - the MOVED-dict append placement is the source of the move's one new conflict (disclosed, benign).**
  tools/gen_region_map.py appends R18+R19 after the "R31" entry rather than in numeric position (between R12 and
  R31). int-14g (via unit-7) appends R63 after R31, so both branches insert at the same spot -> a git conflict on
  gen_region_map.py at merge time (generate.cpp and CMakeLists.txt auto-merge clean). Resolution is the routine
  MOVED-dict convergence (keep R04, R11, R12, R31, R18, R19, R63). The report discloses this with the
  numeric-ordering alternative (which would auto-merge); the manager can prefer either at integration. Not a defect
  in this branch.
- **O4 - two cleanup nits the move surfaces, correctly left out of scope.** (a) progress.hpp:75 still names
  "generate.cpp's stall_report / stage_text" - after the move stage_text lives in platform/host_telemetry.cpp
  (stall_report stays in generate.cpp; it is R08's, unit 9's). (b) The 2 new platform files end without a trailing
  newline (matching the tree's 826-file pattern). Both are documentation/cosmetic, in the plan's "separate from any
  cleanup" scope, and disclosed (REPORT 7.5/7.6); deferring them to the next-cleanup pass is correct, not a skip of
  a required item.

### GPU / platform work owed to the manager (listed, not run - correct per the run brief's division)

The moved code is host-only (no numerics, no kernel, no device path); the map assesses "GPU owed: none" for
correctness. What is owed is platform-build confirmation this host cannot run, listed per the house pattern (REPORT
section 5): the real **HIP (hipcc/ROCm)** gfx906/gfx1201 builds (no hipcc and no /opt/rocm on this host - verified;
the g++ `-DSAGUARO_USE_HIP` / `-DSAGUARO_HIP_GFX906` substitutes are rc 0, and launch_blocking's HIP arm is
header-free `return false;`, so plain g++ exercises it fully; tools/hip_syntax_check.py globs only `src/*.cu`
(:69), not engines/qfn, so it does not cover the moved file); **Metal (macOS)** and **Windows clang-cl** builds;
the **SAGUARO_QFN=ON** parent build; **G0** on the CUDA/HIP arms; and the card-side status of the host-env pair
(pool_tasks/pool_cores) plus platform_numa (O1). None run here - no GPU, no engine, no nvidia-smi.

## Checks I re-ran (CPU only, one at a time; logs under scratch/review-p4u8/)

- **Verbatim proof** (scratch/review-p4u8/verbatim_check.py against the base region extracted from
  `git show e4bfb933b6:engines/qfn/src/program/generate.cpp` 1923-2145): 9/9 bodies byte-identical modulo the 3
  disclosed `static` removals; struct + 18 comment lines byte-identical; region deletion byte-exact. rc 0.
- **CPU build** (`cmake --build scratch/build-p4u8`, tree current - "ninja: no work to do"): rc 0. The moved TU
  recompiled standalone with the project's warning set (`-O3 -std=c++20 -Wall -Wextra -Werror`): rc 0, zero output.
- **CPU ctest** (`CUDA_VISIBLE_DEVICES=` empty, `TMPDIR=scratch`): 143 tests, 136 passed, 4 GPU-skipped, 3 failed
  (pool_tasks Timeout, pool_cores, platform_numa - all host-env, see O1). The 4 skips and the pool_tasks/pool_cores
  pair match the report and the units 3-7 baselines one for one.
- **CUDA sm_75 build** (build-only, no device run): the report's tree (scratch/build-p4u8-cuda) is current
  ("ninja: no work to do"); saguaro-qfn linked (117,557,416 bytes, ELF 64-bit x86-64 PIE - matches the report);
  cuda_build.log has 0 `undefined reference` / `: error`. `nm -C` over the binary confirms all 9 moved functions +
  `strata::core::memory_source_name` defined (T) - the link order resolves.
- **HIP syntax substitute** (`g++ -std=c++20 -fsyntax-only -DSAGUARO_USE_HIP` and `-DSAGUARO_HIP_GFX906` over
  host_telemetry.cpp): rc 0, zero output on both arms.
- **gen_region_map.py --check**: rc 0; R18 mem_sample def@42 and R19 drive_read_gbps def@214 both resolve as
  `(moved: engines/qfn/src/platform/host_telemetry.cpp)`; 0 MISSING.
- **Launch-order check**: the plan names "the launch-order check p4-unit-1 used"; no launch-trace/order test exists
  in this tree (`grep -rl 'launch.trace|launch.order|kernel.order'` over tests/ engines/qfn/tests/ serve/ tools/ =
  0 matches, as units 1-7 re-verified). The report's substitute arms hold: the moved body contains no kernel launch,
  no CUDA/HIP call and no device token (the only CUDA/HIP tokens are two prose comments, launch_blocking's
  `#if defined(SAGUARO_USE_HIP)` guard, and its `getenv("CUDA_LAUNCH_BLOCKING")` - an env read, not a CUDA call);
  the 21 call-site lines are the same statement/position/condition with only the callee qualified; and the CMake
  diff changes no compile flag, kernel source, arch or kernel target.
- **Scope/hygiene**: diff is 6 files (REPORT + CMakeLists + host_telemetry.hpp/.cpp + generate.cpp +
  gen_region_map.py); no test file, no serve/ generated file; no absolute path in any code file (the one
  `/data/llm/maya/.git/info/exclude` reference is in the report's prose, disclosing the force-add mechanism - house
  pattern); no secrets; commits single-purpose named-path adds, no Co-Authored-By/Claude-Session/Assisted-by
  trailers, no upstream, tree clean.

## Plan conformance

| # | PLAN-p4-unit-8.md requirement | status |
|---|---|---|
| 1 | Move R18 + R19 (ram_note/MemSample/mem_sample + file_tier_activity/disk_wait_thread_count/stage_text/on_rotational_disk/disk_wait_threads/drive_read_gbps/launch_blocking) out of QFN main() into engines/qfn/src/platform/, one verbatim move commit, header + namespace strata::platform | done (df6248e79f; 5 files +346/-245; verbatim proven programmatically) |
| 2 | No state struct (map section 7: "State struct: none") | done (header of declarations + cpp of definitions + the MemSample struct; no captures to carry) |
| 3 | Call sites stay in generate.cpp, behaviour identical | done (21 call sites stay in place; callee qualified strata::platform:: as the move requires - disclosed, unit-5/7 precedent; see O2) |
| 4 | CPU build + ctest | done (CPU build rc 0, moved TU clean under -Wall -Wextra -Werror; ctest 143 with host-env failures only - see O1) |
| 5 | The launch-order check p4-unit-1 used | done (no such test exists in the tree - verified 0 matches; the report's substitute arms hold: no kernel launch in the moved code, call sites identical except qualification, no compile-flag/kernel-input change) |
| 6 | CUDA sm_75 build of saguaro-qfn (-DCMAKE_CUDA_COMPILER=/usr/local/cuda-13.1/bin/nvcc) | done (build-only rc 0; saguaro-qfn linked 117,557,416 bytes ELF PIE; nm confirms moved symbols + memory_source_name resolved, 0 undefined reference) |
| 7 | The HIP syntax check | done (g++ -fsyntax-only with -DSAGUARO_USE_HIP and -DSAGUARO_HIP_GFX906, rc 0 zero output both arms; no hipcc/ROCm on this host and hip_syntax_check.py covers only src/*.cu, so the full ROCm build is platform work the host cannot run - listed for the manager per the run brief's division, REPORT section 5) |
| 8 | REPORT-p4-unit-8.md: regions moved, lines, expected conflicts | done (89a9e157e; regions + line counts + the one new int-14g MOVED-dict conflict with its alternative, REPORT sections 2/6/7.2) |
| 9 | Named paths, plain commit messages, no attribution lines, no push | done (2 commits, named-path adds, no Co-Authored-By/Claude-Session/Assisted-by trailers, no upstream, tree clean) |

No numbered item is absent or parked by the coder, so no FIX-FIRST trigger applies. No test was changed from
answered to refused and no assertion weakened (the diff adds and touches no test; the ctest count is unchanged at
143; the only new failure, platform_numa, is host memory-state drift unrelated to the move - O1).

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md and ref/SPEC-saguaro.md are both absent from this
worktree; this is a pure verbatim move of host-only telemetry/probes - no SPEC rule's behaviour, no numerics, no
kernel, no engine/spec surface, no spec.lock change). tools/review_lint.py on this file: OK.

REVIEW-RESULT.md is the only file written; no code edited; no GPU, no engine, no nvidia-smi (the CUDA sm_75 build
is build-only - compile + link, no device execution); no path outside the worktree; relative paths only; no cd, no
cd .., no git stash, no pkill -f/pgrep -f; scratch/review-p4u8/ for all temp files and logs; no git add -A; no
sub-agents; no questions asked; no Co-Authored-By / Claude-Session / Assisted-by lines.