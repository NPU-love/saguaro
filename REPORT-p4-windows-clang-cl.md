# REPORT-p4-windows-clang-cl - D-021 item 2: clang-cl for the engine C++ on Windows

Base: int-p6a (3a4977c09b), branch saguaro/q1-p4-windows-clang-cl. Plan: PLAN-p4-windows-clang-cl.md (D-021,
ref/DECISIONS.md:35 - clang-cl for ALL engine C++ on Windows; MSVC only as nvcc's host compiler; hipcc's clang
for HIP; CI builds exactly what ships; setup checks VS's clang component and says how to add it). D-015's MSVC
wording is superseded (D-021); D-014/D-020 read for the two-toolkit and setup-context wording.

Run: unattended, CPU-only, no GPU / engine / nvidia-smi touched, no path outside the worktree read, listed or
written (the one exception git's own `check-ignore` resolution makes for the report's exclude entry - the house
pattern), temp files and logs under scratch/p4/, one commit per numbered step with named-path adds (never
`git add -A`), no stash, no cd, no sub-agents, no questions asked, serve/qfn_engine.py 0-line diff, no
attribution lines.

## The commits

| step | commit | files |
|---|---|---|
| 1 - CMake | 33dd5f157b | CMakeLists.txt |
| 1 nit - comment accuracy | 4cc5dd01d2 | CMakeLists.txt (comments only) |
| 2 - setup detection + pick | 537785850b | saguaro.py, tools/build.py, docs/WINDOWS.md, tools/test_setup_clangcl.py |
| 3 - CI | 69d0135eb5 | .github/workflows/windows.yml |
| 4 - off-Windows checks | (in 537785850b's test file + the verifications below) | see "Step 4" |
| report | (this file, committed per the run instruction - see open question 1) | REPORT-p4-windows-clang-cl.md |

Diff vs the base: 6 files, +535/-154 (plus this report).

## Step 1 - CMakeLists.txt / cmake/ (commit 33dd5f157b + the nit)

**Selection.** The plan's own mechanism - "CMAKE_CXX_COMPILER clang-cl, or a toolchain file the setup passes" -
is what already carries the pick (saguaro.py's compile_engine passes -DCMAKE_C_COMPILER / -DCMAKE_CXX_COMPILER;
step 2 extends it to every target; the CI passes the same). What was missing was the CMake side honouring
clang-cl, so a new detection block after project() sets `_maya_clang_cl` (a NORMAL variable, never a cache
entry - the Linux CMakeCache stays byte-identical, proven below): ON when WIN32 and a Clang-ID compiler whose
driver is named `clang-cl` at the end of its path, case-folded. The name is what every flow in the repo passes
(the setup's full path, the CI's $CLANG_CL, a hand `-DCMAKE_CXX_COMPILER=clang-cl`); ROCm's clang.exe - the HIP
build's compiler on Windows, D-021's "hipcc's clang for HIP" - does not carry the name and keeps its own path.
A `message(STATUS)` names the pick on Windows configures. No toolchain file was added (nothing needed one: the
setup passes the compiler, as the plan allows).

**nvcc's host stays cl.** No CMAKE_CUDA_HOST_COMPILER is set anywhere on Windows (the 12-08 split, kept): nvcc
takes the cl of the vcvars64 environment. The plan's "-ccbin = MSVC cl.exe" is this, unchanged.

**Flags spelled for clang-cl** (the plan's three): under MAYA_PORTABLE - the static runtime TWICE over
(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded, the MSVC line's own switch extended, AND explicit /MT on the C and
C++ objects plus -Xcompiler=/MT on CUDA's host code so cl's objects carry the same CRT; whether CMake's own
switch reaches clang-cl's objects depends on the CMake version and cannot be probed off Windows - the same flag
twice is harmless, a missing /MT would break the prebuilt's "no redistributable needed" promise), /O2 on Release
CXX, and /arch:AVX2 at directory level under MAYA_CPU_X86 (the per-file /arch: source properties come after it
in the compile line and both compilers take the last /arch, so the AVX-512 kernels keep their level).

**MSVC-only workarounds - kept, extended to clang-cl (each still needed):**
- the Release /Zi + link.exe /DEBUG /OPT:REF /OPT:ICF pair (#31's PDB-for-minidumps; clang-cl emits the same
  PDBs and links with link.exe as cl does);
- the /arch:AVX512 / /arch:AVX2+/fp:strict per-file source properties of maya_kernels_cpu's kernels (clang-cl
  takes cl's /arch: spelling);
- /fp:strict at the three no-contraction parity sites (ds4_q6k_mmv_test, ik2_lane.cpp, ling_parity.cpp - the
  CPU lane's rows must match the GPU's bit for bit);
- cmake/win_cpu_guard.cmake's seed (the guard reads the CPU via CPUID, not the compiler; only its caller's
  condition widened);
- -Xcompiler=/bigobj on maya_mmq (nvcc's host is cl's whatever compiles the C++);
- the saguaro_kernel_variants clang-cl OPTIONS list (_maya_iqv_z_opts - its condition is now the detection
  itself, same meaning, robust either way).

**Removed for clang-cl (what clang-cl makes unnecessary):**
- -ffp-contract=off on non-x86: clang-cl is MSVC mode, whose default FP model is already precise (no
  contraction, the same reading the /fp:strict sites take MSVC for) - the GCC spelling is not needed there;
- -Wall / -Wextra / -Werror from maya_warnings: clang-cl gets MSVC's own /W4 /utf-8 /WX - the one compiler
  family's dialect and the levels the MSVC half of this build uses. (Stated honestly in the nit commit:
  -Wall/-Wextra DO compile under clang-cl - engines/qfn's Windows build passes them through strata_warnings'
  compiler-ID genex - so this is a dialect choice, not a fix; HIP keeps ROCm clang's -Wall/-Wextra, CUDA keeps
  -Xcompiler=/W4.)

**The new block - the gap that kept glm/ds4/mm3 on cl** (the p1-windows-ci review's M-1,
REVIEW-RESULT at 6e79a57b7f): past the MAYA_NATIVE_EXPERTS section, every src/kernels/cpu/*.cpp carrying an
/arch: level gets the /clang: feature flags clang-cl checks intrinsics against but /arch: alone leaves off
(/arch:AVX512 -> the ten-flag set, /arch:AVX2 -> avx2/fma/f16c, /arch:AVX -> avx), a flag a file already
carries not repeated. The same shape as engines/qfn/CMakeLists.txt's closing block (the repo's proven
implementation of exactly this). Files without a per-file /arch: level (the pool, the probe, exl3_cpu.cpp and
the AVX1 rows - their ISAs are per-function `__attribute__((target(...)))`, which clang-cl takes, as engines/qfn's
q2_avx2.cpp / iq_avx2.cpp already prove on its Windows build) are left alone. The saguaro_kernel_variants
build-tree copies carry their own explicit OPTIONS and live outside the glob. Placement past the section (not
inside it) covers expert.cpp / q2_avx2.cpp - whose /arch: levels the block above maya_kernels_cpu sets with or
without MAYA_NATIVE_EXPERTS.

**cmake/ files: none changed.** win_cpu_guard is compiler-agnostic (CPUID via win_cpu_features.py); hip_backend
and metal_backend are not Windows-clang-cl paths; the only change a cmake/ file needed was its caller's
condition (above).

**engines/qfn/CMakeLists.txt: untouched, deliberately.** Its own clang-cl handling (the P6 per-file block, the
AVXVNNI check's /arch: flags, the closing glob block) stands as the repo has it, keyed `MSVC AND Clang` - the
repo's own comment reads "clang-cl (CMake: MSVC + Clang)", i.e. it encodes the assumption that CMake's MSVC
variable is TRUE for clang-cl, and its Windows builds (the 12-08 hand build, the win-builtins fixes, the CI's
build/ group) are the evidence that assumption holds in practice. The new top-level code does NOT depend on
that assumption (name-based detection; every widened condition is `MSVC OR _maya_clang_cl`, a no-op when MSVC
is true and the fix when it is false). If a Windows run ever shows MSVC false for clang-cl, engines/qfn's
blocks are the ones to widen the same way - flagged in open question 4.

## Step 2 - saguaro.py setup on Windows (commit 537785850b)

- **find_vs_clang_cl()** - the plan's detection: vswhere (the Visual Studio Installer's copy under
  ProgramFiles(x86), else the standalone one on PATH - setup.find_vcvars's rule) with `-latest -prerelease
  -products * -requires Microsoft.VisualStudio.Component.VC.Llvm.Clang -property installationPath`, then
  `VC\Tools\Llvm\x64\bin\clang-cl.exe` under the installation named. Any miss (no vswhere, no instance with
  the component, no file) reads None. setup.out never raises, so a probe that will not run reads None too.
- **find_clang_cl()** now tries the component FIRST (D-021's own source; its clang-cl is the one tied to the
  installed MSVC toolset; a PC with the component and no standalone LLVM now builds), then LLVM's folder under
  the 64-bit Program Files (the 12-08 order, kept), then PATH. The ProgramW6432-first rule (review N1) is
  untouched. Behaviour change disclosed in open question 3: a PC with BOTH switches from LLVM's to the
  component's clang-cl - both are clang-cl; the component is the one D-021 names.
- **check_pc's Windows block**: the clang-cl check leaves the `family in ("qfn", "qwen4")` gate - D-021
  compiles ALL the engines' C++ with it - and reports the component three ways: found, the ok line names it;
  missing while standalone LLVM carries the build, a say line with the exact step to add it (VS Installer >
  Modify > Individual components > 'C++ Clang tools for Windows'); neither present, the setup stops with both
  steps (VS_CLANG_GET: the component's, then LLVM's winget line - LLVM_GET itself unchanged).
- **compile_engine**: the -DCMAKE_C_COMPILER / -DCMAKE_CXX_COMPILER=clang-cl pair moves from
  `WIN and target == QFN_TARGET` to EVERY Windows target (maya, maya-ds4, maya-mm3, hy4, ik2, ling, qfn); the
  no-clang-cl failure's hint is VS_CLANG_GET now. No -DCMAKE_CUDA_HOST_COMPILER on any line (nvcc's host stays
  cl). compile_vision_qfn's soft pick is unchanged (check_pc's gate makes it fire whenever the reader is built;
  open question 7).
- **tools/build.py's check_tools**: same gate (Windows + CUDA + clang-cl missing, before anything downloads),
  message and hint updated to the component-or-LLVM wording.
- **docs/WINDOWS.md**: the LLVM bullet becomes the clang-cl bullet (every engine's C++, the three sources in
  the setup's order, both install ways) and the --check line names them.
- **No change on Linux/macOS**: every edited path is WIN-gated or compiler-order-preserving; the test module
  pins both (`test_linux_and_mac_lines_are_unchanged`, `test_linux_lines_are_unchanged`).

## Step 3 - CI (commit 69d0135eb5)

.github/workflows/windows.yml, one configure group instead of two:

- the clang-cl pick step now mirrors saguaro.py's find_clang_cl order - VS component (vswhere, the same
  query), then Program Files LLVM, then PATH, then `choco install llvm` when none of the three is there - so
  CI compiles with the clang-cl the setup would pick on that PC ("CI builds exactly what ships");
- the CUDA group is ONE configure (build/, -DSAGUARO_QFN=ON, clang-cl for C and C++) building all five targets
  (`--target saguaro-qfn maya maya-ds4 maya-mm3`) plus vision-qfn from its own project as before; the
  build-maya/ cl group is gone - its targets' CPU kernels get the /clang: feature flags from step 1's block
  instead of a second compiler;
- the smoke step's paths move to build/ (./build/saguaro-glm.exe etc.);
- nvcc's host stays the msvc-dev-cmd cl (no CMAKE_CUDA_HOST_COMPILER anywhere);
- the HIP group is untouched: ROCm's clang for C, C++ and HIP (D-021: hipcc's clang for HIP), skipping with a
  notice where the runner has no HIP SDK; step 1's detection excludes it by name (clang.exe);
- the stub comments (hy4 / ik2 / ling) say the three join the clang-cl group when their items land, and their
  commented build lines name build/;
- **both CUDA toolchains**: the plan's condition is "if the repo already builds two" - it does not (the only
  cuda-version in any workflow is windows.yml's 12.8), so this job builds one; D-014's second-toolchain CI
  rides the release side, not this file (open question 9).

Verified off Windows: the YAML parses (pyyaml: 1 job, 17 steps), every bash `run:` block passes `bash -n`
(12/12); actionlint is not on this host (the review's lint rides with the rest - open question 10). The compile
itself is the runner's to prove (below).

## Step 4 - off-Windows checks (tests in commit 537785850b's file; verifications below)

The plan's two test deliverables, both in tools/test_setup_clangcl.py (committed with step 2's pin updates -
one file, no partial staging; open question 2):

- **the setup's detection logic, mocked vswhere output** - VsClangComponentDetection, six tests: the query's
  exact argument list (-requires Microsoft.VisualStudio.Component.VC.Llvm.Clang -property installationPath),
  the component's clang-cl returned when the file is there, no-instance / no-file / no-vswhere (without
  asking) / standalone-vswhere-on-PATH; plus ClangClFound's new component-wins test (the pick order).
- **a CMake script-mode test that the WIN32 branch picks clang-cl** - Win32ClangClSelection, twelve tests
  running the REAL blocks from CMakeLists.txt under `cmake -P` (the house pattern): the detection block picks
  clang-cl and only clang-cl (case-folded; not a plain clang driver - ROCm's; not cl; never off Windows); the
  real /clang: append loop (the ten-flag AVX-512 set, the three-flag AVX2 set, the one-flag AVX set, dedupe,
  no-op without an /arch: level); the real glob line over the tree (every kernel file the /arch: blocks name);
  and the MAYA_PORTABLE block pinned by TEXT - /MT on C+CXX, -Xcompiler=/MT on CUDA's host, /O2 on Release,
  /arch:AVX2 under MAYA_CPU_X86 - because `add_compile_options` and `set_source_files_properties` are not
  scriptable under `cmake -P` (probed: scratch/p4/probe/).
- **the Linux configure stays byte-for-byte the same**: the before/after pair -
  `cmake -S . -B scratch/p4/cache-{before,after} -DCMAKE_BUILD_TYPE=Release -DMAYA_NATIVE_EXPERTS=OFF`, run
  before any edit and again on the final tree - CMakeCache.txt identical modulo the build-dir lines (the
  "For build in directory" comment, CMAKE_FIND_PACKAGE_REDIRECTS_DIR, maya_BINARY_DIR, CMAKE_CACHEFILE_DIR;
  diffed with the dir name normalised: zero differences), configure logs identical modulo the timing line and
  the build-dir path. The detection variable is a normal variable, so no cache entry exists to differ. (A
  NATIVE_EXPERTS=ON pair was not run: no llama.cpp checkout in this tree and the FetchContent clone is heavy;
  the section's changes are condition widenings and source-file properties - nothing cache-shaped - and the
  whole file's syntax parses in every configure, taken branches included.)

## Tests run and results (CPU-only, one module at a time)

- `python -m unittest tools.test_setup_clangcl` - **48 OK** (final tree; the module the plan's step-4 tests
  live in). Progression: at step 1's commit, 25 of 29 OK with 4 failures that are this worktree's NAME (the
  tests' `"clang-cl" in c` filter matches `saguaro-q1-p4-windows-clang-cl`'s own path - pre-existing on this
  branch's path, disclosed in the step 1 commit); step 2 hardened those filters (`endswith("clang-cl.exe")`)
  and repinned the changed behaviour; 48 OK from there on, re-run on the final tree.
- `cmake` configure pair - byte-identical CMakeCache (above), rc 0 both sides.
- `cmake -P` probes - IN_LIST and file(GLOB) scriptable; set_source_files_properties / add_compile_options not
  (the text-pin design constraint).
- `python3 -m py_compile saguaro.py tools/build.py` - clean; import smoke: find_vs_clang_cl() and
  find_clang_cl() return None on Linux (no vswhere, no LLVM), VS_CLANG_GET renders.
- windows.yml - pyyaml parse + bash -n (above).
- Not run (the plan names no others): no serve/tools suite pass - this diff touches no runtime code path the
  suites exercise beyond the mocked units above.

## What could not be verified without a Windows host (Ken runs it)

1. **The five CUDA targets compiling under clang-cl** - the CI run on the next push to main / saguaro/dev
   (compile-only, no GPU), and a stock setup build on a Windows PC. saguaro-glm / saguaro-ds4 / saguaro-mm3's
   C++ under clang-cl is NEW ground (they were on cl until this change); step 1's block is what makes it
   plausible, not proven, off Windows.
2. **CMake's MSVC variable for clang-cl** - the repo's engines/qfn blocks assume TRUE (open question 4); this
   run's code works either way, but the assumption's truth is a Windows-run fact.
3. **CMAKE_MSVC_RUNTIME_LIBRARY reaching clang-cl's objects** - hence the /MT spelled twice; if clang-cl ever
   errors on the duplicate (it is accepted as an identical repeat everywhere probed off Windows), drop one
   spelling - a one-line change.
4. **MAYA_PORTABLE + CUDA + clang-cl's one CRT** - /MT on C/C++, -Xcompiler=/MT on nvcc's host (cl),
   cudart_static by the WIN32 rule: the prebuilt release build is the real test.
5. **The /arch: precedence** - directory /arch:AVX2 (MAYA_PORTABLE) vs per-file /arch:AVX512 under clang-cl
   (last /arch wins, as under cl - the repo's own comment for cl; clang-cl's translation not probeable here).
6. **The MSVC-mode flags clang-cl takes** - /W4 /utf-8 /WX /Zi /DEBUG /OPT:REF /OPT:ICF /fp:strict /bigobj
   (host-side): all are clang-cl's designed vocabulary, none probeable off Windows.
7. **`__attribute__((target(...)))` under clang-cl** in exl3_cpu.cpp / ds4_iq_cpu.cpp's guarded branches -
   the precedent is engines/qfn's q2_avx2.cpp / iq_avx2.cpp (same guards, same attribute, clang-cl Windows
   build).
8. **ggml under clang-cl** - the FetchContent'd llama.cpp's ggml CMake handles MSVC-style compilers (upstream
   supports clang-cl); the win_cpu_guard seed feeds its FindSIMD cache the same as under cl.
9. **The vswhere probe on a real host** - the component query, the installationPath -> VC\Tools\Llvm\x64\bin
   \clang-cl.exe resolution, and check_pc's three report shapes in the real setup flow.
10. **The CI workflow run itself** - the clang-cl step's vswhere branch on the runner image, the one configure
    building five targets, the smoke paths.
11. **GPU tests: none owed from this change** - the diff is CMake / Python / workflow / docs / test only; no
    GPU code, no engine, no card run, and the CI job is compile-only by design (no GPU on the runner). The
    GPU items owed from earlier waves (REPORT-int-p6a's list: the full CUDA build, the HIP gfx906 build, the
    route-allocs CPU test binaries under TAB/--wrap, the on-card Ledger table, the reconcile run's sources,
    settings_file_test's ctest seat) ride unchanged; the Windows builds above are the manager's/Ken's, not GPU
    tests.

## Open questions

1. **The report's tracking**: the plan says "REPORT-p4-windows-clang-cl.md untracked"; the run instruction
   says commit it. Committed, force-added past the shared info/exclude that names it (line 1755, git's own
   check-ignore resolution) - the house way (REPORT-int-p6a, REPORT-p4-unit-1/2's precedent); the tracking
   status is the only deviation.
2. **Step 4's tests landed with step 2's commit**: the pin updates (forced by step 2's behaviour change) and
   the new test classes share one file, and partial staging was not an option (no interactive add). Disclosed
   here and in the step 2 commit message.
3. **find_clang_cl's new order** (VS component first): a PC with both the component and standalone LLVM now
   compiles with the component's clang-cl. Both are clang-cl; the component is D-021's named source and is
   tied to the installed MSVC toolset. If Ken's Windows PCs should keep LLVM's, the order is one line to flip.
4. **engines/qfn/CMakeLists.txt's `MSVC AND Clang` conditions** encode "MSVC is TRUE for clang-cl" (the repo's
   own reading, proven by its Windows builds). This run's top-level code does not depend on it. If a Windows
   run shows otherwise, widen those blocks with the same name-based detection - the QFN engine's intrinsics
   flags would be dead there until then.
5. **compile_vision_qfn stays soft** (cl fallback when clang-cl is absent): unreachable in practice (check_pc
   gates every CUDA family on clang-cl now). Making it hard is one line if the manager prefers D-021 read
   strictly for the reader too.
6. **CHANGELOG untouched**: the plan names none, and this tree's CHANGELOG has no 1.4 section (p11-os-prep's
   beta section lives on another branch); the manager may want a bullet when the branches meet.
7. **The second CUDA toolchain**: the plan's "both CUDA toolchains if the repo already builds two" - it does
   not (12.8 only, the only cuda-version in the workflows); noted in the workflow's header comment too.
8. **actionlint** is not on this host; the YAML was parsed and every bash block syntax-checked instead. The
   review's lint (v1.7.x, as the p1-windows-ci review ran) rides with the manager.
9. **The four worktree-name test failures** at step 1 were fixed by hardening the filters in step 2 - a
   test-only change (the `"clang-cl"` substring matches this branch's own directory name); no pin weakened
   (every assertion kept its meaning, the compiler-flag filters got strictly more precise).
10. **MAYA_BUILD_TESTS=ON was not configured** (tests/CMakeLists.txt is absent from this published tree, the
    suite's default OFF): the /fp:strict and test-target sites step 1 touched are inside test blocks that only
    a full-source tree configures; their changes are condition widenings of the same shape as the proven ones.

## Rules checked

No GPU / engine / nvidia-smi; worktree containment (relative paths only, the one `git check-ignore` resolution
for the exclude entry); scratch/p4/ for every temp file, log and probe; one commit per numbered step, named-path
adds (never `git add -A`); no `git stash`, no `cd`, no `pkill -f` / `pgrep -f`; the plan's test module run one
at a time; no sub-agents; no questions asked; serve/qfn_engine.py 0-line diff (the extract tool not owed); no
test weakened (the pins repinned to the new behaviour, the filters hardened, nothing removed); no
Co-Authored-By / Claude-Session / Assisted-by lines.