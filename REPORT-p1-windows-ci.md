# REPORT-p1-windows-ci.md - PLAN-migration P1 item 5 (D-015, D-021): Windows CI, compile-only for what builds today

The plan (`PLAN-p1-windows-ci.md`, four steps) asked for `.github/workflows/windows.yml` that compiles the five
engines the Windows setup builds - `saguaro-qfn`, its picture reader `vision-qfn`, `saguaro-glm`, `saguaro-ds4`,
`saguaro-mm3` - the way the setup itself builds them (D-021 r2-Q4's compiler split), compile-only with no GPU on the
runner, CUDA + HIP where the toolchains install; then the hy4 / ik2 / ling Windows blockers listed; then the workflow
linted and the build commands' shape dry-run; then this report. The file already existed (the `win2-ci` task's,
`14fc99035e`): it configured one build with **no compiler named**, so CMake auto-detected MSVC cl and forwarded it to
engines/qfn's ExternalProject - but cl alone does not compile `engines/qfn`'s `generate.cpp` (its nested generic
lambdas; `docs/WINDOWS.md:29-31`, `saguaro.py:3467-3476`). This task brought it into conformance with the setup's
12-08 split and added the HIP half.

## 1. What changed (commits, one per numbered step)

### Step 1 - `8f46055c3c` - `.github/workflows/windows.yml` (plan item 1)

The workflow now mirrors the setup's two compiler picks (`saguaro.py`'s `compile_engine` / `compile_vision_qfn`,
commit `755456021b`), as **two configure groups** because the compiler is fixed at configure time:

- `build/` - the top project with `-DSAGUARO_QFN=ON` and `-DCMAKE_C_COMPILER` / `-DCMAKE_CXX_COMPILER` = clang-cl,
  building `saguaro-qfn` only. The top CMakeLists forwards the two clang-cl compilers to engines/qfn's ExternalProject
  on Windows (`CMakeLists.txt:2791` `if(WIN32 OR (_qfn_old AND NOT _qfn_new))` - it does not pass them down by
  itself). No `CMAKE_CUDA_HOST_COMPILER` is set, so nvcc's host stays the msvc-dev-cmd cl: the 12-08 split (the
  engine's C++ by clang-cl, CUDA's host by cl).
- `build-vision-qfn/` - `engines/qfn/tools/vision` with the same clang-cl for its C++, building `strata-vision`
  (output `bin/vision-qfn.exe`), as `compile_vision_qfn`'s Windows branch does (`saguaro.py:11144-11147`).
- `build-maya/` - the top project with the **default** compiler (Visual Studio's cl), no `-DSAGUARO_QFN`, building
  `maya maya-ds4 maya-mm3` (outputs `saguaro-glm.exe` / `saguaro-ds4.exe` / `saguaro-mm3.exe`).

The split is necessary, not stylistic: `saguaro-glm` / `ds4` / `mm3` must stay on cl. Their CPU expert kernels use
AVX512-VNNI / VBMI intrinsics (`src/kernels/cpu/expert.cpp:35-36` `_mm256_dpbusd_epi32` / `_mm512_dpbusd_epi32`,
`iq_avx512_one.cpp:136` `_mm512_multishift_epi64_epi8`), and the top CMakeLists's MSVC branch (`CMakeLists.txt:2296`)
names only `/arch:AVX512` with **no clang-cl feature-flag block** the way `engines/qfn/CMakeLists.txt:2166` has -
clang-cl checks intrinsics against the enabled features, so `/arch:AVX512` alone leaves VNNI / VBMI off and those
files would not compile under clang-cl. `saguaro-qfn` does not depend on `maya_kernels_cpu`, so the clang-cl `build/`
never compiles them; the setup keeps these three on cl for the same reason (`755456021b`: "The other Windows targets
(maya / ds4 / mm3 / hy4) keep cl as before").

clang-cl is located as the setup's `find_clang_cl` does (`saguaro.py:3349`: Program Files LLVM first, then PATH) with
a `choco install llvm` fallback if the runner lacks it, and passed as a Windows path. A HIP group joins: a detect
step (ROCM_PATH / HIP_PATH / the newest `C:\Program Files\AMD\ROCm\<ver>`, as `saguaro.py`'s `windows_rocm:1642`
finds it) plus a conditional `saguaro-qfn` HIP build (ROCm's clang as C / C++ / HIP compiler, `compile_engine_hip`'s
Windows branch `saguaro.py:3759-3777`). The hosted runner has no HIP SDK, so that group skips there with a notice -
the plan's "CUDA + HIP where the toolchains install on the runner". CUDA 12.8 comes from Jimver's action as before.
The five targets stay compile-only (the `--help` / `--version` smoke exits before any device call); the hy4 / ik2 /
ling stubs remain commented; the tools suite still runs behind `continue-on-error`. Timeout 120 -> 150 (a second
configure).

### Step 2 - `c462d30106` - the hy4 / ik2 / ling stubs carry their blockers (plan item 2)

No tracked source changed; the stub comments in `windows.yml` now carry each engine's CMake target / guard and
Windows-readiness with file:line (section 4 below). The finding: **all three are already defined on Windows and
source-clean** - there is no unguarded POSIX left in any of them - so the open item for ik2 and ling is a Windows
build (the nvcc device side, the real cl and the link, which `tools/win_syntax_check.py` does not cover), and for hy4
a run on a Windows PC (this job already compiled it once, `ea1e81fc0`). The fixes stay separate jobs
(`saguaro/q1-win2-hy4`, `-ik2`, `-ling`).

### Step 3 - no commit (no tracked file changed)

The lint and the dry-run both passed with nothing to fix (section 5), so step 3 changed no file and has no commit.
Its results are recorded here.

### Step 4 - this report (committed with `git add -f`, past the shared `info/exclude` that names it, the house way)

## 2. Files

| file | state | commit |
| --- | --- | --- |
| `.github/workflows/windows.yml` | rewritten (step 1), stub comments extended (step 2) | `8f46055c3c`, `c462d30106` |
| `REPORT-p1-windows-ci.md` | this file | this commit |

Nothing else. `serve/qfn_engine.py`, `engines/`, `src/`, `CMakeLists.txt`, `saguaro.py` and the docs are untouched -
the plan is the workflow plus the report. `PLAN-p1-windows-ci.md` and `ref/` stay untracked (the shared
`info/exclude` names them); `scratch/` stays out (gitignored).

## 3. The compiler split, and what ships (plan item 1's why)

| target | build dir | C / C++ | nvcc's host | why |
| --- | --- | --- | --- | --- |
| `saguaro-qfn` | `build/` | **clang-cl** | cl (msvc-dev-cmd) | `generate.cpp`'s nested generic lambdas need clang-cl (`docs/WINDOWS.md:29-31`); the setup's QFN line (`saguaro.py:3466-3476`) |
| `vision-qfn` (`strata-vision`) | `build-vision-qfn/` | **clang-cl** | cl | `compile_vision_qfn`'s Windows branch names clang-cl too (`saguaro.py:11144-11147`) |
| `saguaro-glm` (`maya`) | `build-maya/` | cl | cl | the setup keeps them on cl (`755456021b`); their CPU kernels' VNNI / VBMI intrinsics need cl's `/arch:` (section 1) |
| `saguaro-ds4` (`maya-ds4`) | `build-maya/` | cl | cl | same |
| `saguaro-mm3` (`maya-mm3`) | `build-maya/` | cl | cl | same |

"MSVC only as nvcc's host compiler" (D-021) is honoured by **not** setting `CMAKE_CUDA_HOST_COMPILER` anywhere: the
ilammy/msvc-dev-cmd step puts cl on PATH and nvcc takes it, exactly as the setup's `build-saguaro.bat` gets it from
`vcvars64.bat`. clang-cl does the engine C++; cl does only the CUDA host.

## 4. hy4 / ik2 / ling: what they need to compile on Windows (plan item 2)

All three link `maya_kernels_cpu` (the VNNI / VBMI CPU expert kernels), so each belongs to the **cl** group
(`build-maya/`), not the clang-cl group - the stub build lines already say `build-maya`. None has a source-level
Windows blocker: every POSIX surface is guarded or has a Windows stand-in.

- **hy4 - `saguaro-hy4` (target `maya-hy4`).** Defined on Windows: `CMakeLists.txt:1317`
  `if(MAYA_ENABLE_CUDA OR MAYA_ENABLE_HIP)`, `add_executable` at `1320`. Written for Windows: the POSIX includes are
  guarded (`src/hy4/hy4_lane.cpp:20-28` `#if defined(__linux__)`), `ram_alloc` has VirtualAlloc / mmap / calloc
  branches (`hy4_lane.cpp:697-710`), `self_exe` uses `_get_pgmptr` on Windows (`hy4_main.cpp:2114-2121`), over the
  `maya/platform/` layer (`hy4_lane.cpp:43-44`). **This job already compiled it on Windows** - `ea1e81fc0` added
  `--target saguaro-qfn maya-hy4` and the `--help` smoke - so the compile was exercised on a runner; it left the
  active build when the hy4 item took it over. What hy4 needs: a run on a Windows PC (docs/HY4-FLASH.md:208: "written
  for Windows, not yet built or run on a Windows PC"), and re-adding the target to the cl group. No compile fix known.
- **ik2 - `saguaro-ik2`.** Defined on Windows: `CMakeLists.txt:1577`
  `if((MAYA_ENABLE_CUDA AND (_ik2_archs OR NOT _ik2_filter)) OR _ik2_hip)`, `add_executable` at `1594`; the
  `NOT WIN32` gate is gone since win2-ik2. Written for Windows: a compat-shim block (`src/ik2/ik2_main.cu:77-102` -
  `open` / `close` / `pread` / `posix_fadvise` / `madvise` / `munmap` / `SIGUSR1`), the `::mmap` sites under `_WIN32`
  guards with VirtualAlloc stand-ins (`ik2_main.cu:1412`, `13635`, `13664`), the NUMA lane degrading to one node
  (`ik2_lane.cpp:642-661`). Its host C++ and the `.cu` host sides pass `tools/win_syntax_check.py` (`TOP_TARGETS`,
  `win_syntax_check.py:56`). What ik2 needs: **a Windows build** - no runner has compiled it, so the nvcc device
  side, the real cl and the link are unproven. No known source fix.
- **ling - `saguaro-ling`.** Defined on Windows: `SAGUARO_LING_WINDOWS=ON` (the default, `CMakeLists.txt:1748`), the
  guard at `1762-1764`, `add_executable` at `1798`. Written for Windows: the `_WIN32` branches through
  `src/ling/ling_sys.hpp` (the includes at `26-36`, the VirtualAlloc-backed `anon_alloc` / `anon_free` at `45-60`).
  What ling needs: **a Windows build**, as ik2's - not yet proven by a runner. No known source fix.

## 5. Lint and dry-run (plan item 3)

**Lint.** `actionlint` was not installed, so per the plan the fallback ran, and then actionlint itself was fetched
for a real lint: **actionlint v1.7.12** (downloaded to `scratch/`, the worktree's temp folder) reports
`Found 0 parse errors` / `Found total 0 errors` for `.github/workflows/windows.yml`. `pyyaml` `safe_load` parses it
(19 steps, one job). actionlint's `shellcheck` rule is disabled (shellcheck absent), so every `run:` block was
syntax-checked with `bash -n` instead: **14 / 14 OK**. The two non-trivial bash blocks (the clang-cl and HIP SDK
detection) were additionally exercised under `bash -eo pipefail` for the `set -e` pitfalls a runner would hit
(`&&`-short-circuit in a loop, glob-no-match, `${!var:-}` indirect expansion, a function returning 1 under
`command substitution || true`): all survive.

**Dry-run of the build commands' shape, on Linux.** clang / clang-cl are not installed on this box and cannot be
(the install would write outside the worktree), so **gcc / g++ 14.2 stood in** for the compilers - the flag and
target shape is compiler-agnostic. nvcc is CUDA 13.1 (`/usr/local/cuda/bin/nvcc`; the workflow uses 12.8 via Jimver's
action, which also puts nvcc on PATH - here it is not on PATH by default, so `-DCMAKE_CUDA_COMPILER` was passed
explicitly for the dry-run; an environment difference, not a workflow one). `llama.cpp` at the installer's pin
(`3cf03257f`) was fetched to `scratch/` exactly as the workflow fetches it. Three real `cmake` configures ran -
configure only, **no build, no GPU** - each with the workflow's own flags:

| dry-run | flags | result |
| --- | --- | --- |
| the cl group (`build-maya`) | `-DMAYA_ENABLE_CUDA=ON -DCMAKE_CUDA_ARCHITECTURES=75 -DMAYA_NATIVE_EXPERTS=ON -DMAYA_BUILD_TESTS=OFF -DMAYA_GGML_DIR=...` | exit 0; `maya`, `maya-ds4`, `maya-mm3` targets present; `saguaro-qfn` correctly absent without `-DSAGUARO_QFN` |
| the clang-cl group (`build`) | the above `+ -DSAGUARO_QFN=ON -DSAGUARO_QFN_GGML_DIR=... -DCMAKE_C_COMPILER -DCMAKE_CXX_COMPILER` (gcc / g++ as the clang-cl stand-in) | exit 0; `saguaro-qfn` target present; "Saguaro: saguaro-qfn for sm_75" |
| vision (`build-vision-qfn`) | `-DLLAMA_DIR=... -DSAGUARO_VISION_CUDA=ON -DCMAKE_CUDA_ARCHITECTURES=75 -DSAGUARO_PORTABLE=OFF` + the compiler stand-in | exit 0; `strata-vision` target present |

Every target name and every `-D` option the workflow references was also confirmed to exist in the CMake files
(`saguaro-qfn` / `maya` / `maya-ds4` / `maya-mm3` / `strata-vision`; `MAYA_ENABLE_CUDA`, `MAYA_NATIVE_EXPERTS`,
`MAYA_BUILD_TESTS`, `MAYA_GGML_DIR`, `SAGUARO_QFN`, `SAGUARO_QFN_GGML_DIR`, `SAGUARO_VISION_CUDA`,
`SAGUARO_PORTABLE`, `LLAMA_DIR`). What the Linux dry-run cannot reach: the clang-cl / cl specifics (Windows), the
HIP configure (no HIP SDK here), and the `--help` smoke (Windows binaries) - those are the manager's (section 9).

## 6. Tests run and their results

**No test module was run: the plan names none** (the operating rules say to run only the ones it names). What ran
instead, all CPU-only, is in section 5: actionlint (0 errors), the pyyaml parse, the 14 `bash -n` checks, the
`set -e` bash probes, and the three cmake configure dry-runs (all exit 0, all targets present). The repo's own
Windows-compiler tests (`tools/test_setup_clangcl.py`, which pins the setup's clang-cl pick and the CMakeLists
forwarding) were **not** run - they test `saguaro.py` / `CMakeLists.txt`, which this change does not touch; a
manager run of `python -m unittest tools.test_setup_clangcl` would confirm the forwarding block the workflow relies
on (`CMakeLists.txt:2791`) is still present.

## 7. Plan conformance

| plan requirement | state | where |
| --- | --- | --- |
| Read `docs/WINDOWS.md` + the 12-08 clang-cl + MSVC/nvcc build notes | done | `docs/WINDOWS.md:5-13, 29-31`; `saguaro.py:3466-3476` (the 12-08 note); `CMakeLists.txt:2786-2794`; commit `755456021b` |
| Write `.github/workflows/windows.yml` | done | step 1, `8f46055c3c` |
| clang-cl for engine C++ | done for `saguaro-qfn` + `vision-qfn`; glm / ds4 / mm3 keep cl as the setup builds them - see open question 2 | section 3 |
| MSVC only as nvcc's host compiler | done - no `CMAKE_CUDA_HOST_COMPILER`; nvcc takes the msvc-dev-cmd cl | section 3 |
| CUDA where the toolchain installs | done - CUDA 12.8 via Jimver's action | step 1 |
| HIP where the toolchain installs | done - detect + conditional `saguaro-qfn` HIP build; skips on the hosted runner (no SDK) | step 1, section 1 |
| targets qfn, vision-qfn, glm, ds4, mm3 (compile-only) | done - all five, no GPU touched | step 1, section 5 |
| List hy4 / ik2 / ling Windows blockers (file:line) | done - section 4 + the stub comments | step 2, `c462d30106` |
| Fixes are separate jobs | honoured - nothing fixed here; the stubs name the task branches | section 4 |
| Lint (actionlint if present, else YAML parse) | done - actionlint v1.7.12 (0 errors) + pyyaml + `bash -n` | section 5 |
| Dry-run the build commands' shape on Linux with clang where possible | done - three configures; clang absent, gcc stood in | section 5 |
| Do NOT push to any branch other than yours | honoured - commits on `saguaro/q1-p1-windows-ci` only; nothing pushed | - |
| No GPU | honoured - no CUDA / HIP binary run, no engine, no `nvidia-smi`; configure-only dry-runs | sections 5, 9 |

## 8. Rules checked

- **D-021 (PLAT-7, r2-Q4, signed)** - "clang-cl for ALL engine C++ on Windows; MSVC only as nvcc's host compiler;
  hipcc clang for HIP; CI builds exactly what ships; setup checks VS's clang component." Implemented as the setup
  itself does it: clang-cl for the QFN engine's and the picture reader's C++, MSVC cl only as nvcc's host (no
  `CMAKE_CUDA_HOST_COMPILER`), ROCm's clang for the HIP build, and "CI builds exactly what ships" honoured by
  matching the setup's per-target compiler picks (section 3). The "ALL engine C++" wording vs the setup's actual
  split (glm / ds4 / mm3 on cl) is open question 2 - this change follows what ships and the technical constraint
  (the top CMakeLists's CPU kernels cannot take clang-cl without a flag block it does not have). The "setup checks
  VS's clang component" half is `saguaro.py`'s (`find_clang_cl` / `check_tools`), already in place and untouched
  here; the workflow's clang-cl detection mirrors `find_clang_cl`.
- **D-015 (PLAT-7, signed)** - "Every family builds on Windows ... in CI from 1.4's first phase; platform layer for
  Linux-only calls; support levels documented." Its compiler wording is superseded by D-021 (DECISIONS.md's D-015
  row says so). The platform layer is what makes hy4 / ik2 / ling source-clean on Windows (section 4); the support
  levels are `docs/WINDOWS.md`'s, untouched here (open question 5 notes its one stale line).
- **D-028 (BLD-1..3, PERF-8, signed)** - numbers from clean build dirs: every configure dry-run here ran in a fresh
  `scratch/p1-win-ci-dryrun/` dir, never a reused cache; no card number is produced by this change, so none is stale.
- **Operating rules of this run** - no GPU run of any kind (no CUDA / HIP test binary, no engine, no `nvidia-smi`
  load; the nvcc on this box was used only by `cmake`'s compiler *identification*, which runs no device code, and
  the dry-runs configured without building); the worktree only - every path relative, temp files and the fetched
  `llama.cpp` / actionlint under `scratch/`, nothing read, listed or written outside it; commits after each numbered
  step with named paths only (`git add .github/workflows/windows.yml`, `git add -f REPORT-p1-windows-ci.md`), no
  `git add -A`, no `git stash`, no attribution lines; no sub-agents; no questions asked; only the plan's own scope
  (the workflow + the report), `serve/qfn_engine.py` never touched.

## 9. GPU work owed to the manager (nothing here ran on a card)

1. **The real Windows runner build** - the whole `windows.yml` on a `windows-latest` runner: the clang-cl compile of
   `saguaro-qfn` + `vision-qfn`, the cl compile of `saguaro-glm` / `ds4` / `mm3`, and the `--help` / `--version`
   smoke. None of it can run here (no Windows, no clang-cl); the Linux dry-run validated the flag / target shape only.
2. **The HIP compile** - the conditional HIP group on a runner that has the AMD HIP SDK (none on the hosted runner):
   the `saguaro-qfn` HIP build with ROCm's clang. The configure here mirrors `compile_engine_hip` but was not run.
3. **The engines' GPU parity tests** - as for every workflow here, they stay on the maintainers' cards
   (`CONTRIBUTING.md`); this file is compile-only by design.
4. **The tools suite on Windows** - the `continue-on-error` `unittest discover -s tools` step has never run on
   Windows; it gates once a green run here proves it does.
5. **hy4 / ik2 / ling** - a Windows build of ik2 and ling and a Windows run of hy4, each its own task
   (`saguaro/q1-win2-hy4`, `-ik2`, `-ling`); section 4 is what they start from.

## 10. Open questions

1. **The plan's "(D-028 r2-Q4)" reference.** The clang-cl + MSVC-as-nvcc-host rule is **D-021**'s r2-Q4
   (`ref/DECISIONS.md:35`); D-028 is the clean-build / stamp rule (`ref/DECISIONS.md:42`). The plan's title already
   cites "(D-015, D-021)", so the step-1 "(D-028 r2-Q4)" reads as a typo for D-021. This change implements D-021's
   r2-Q4; flagging it so the plan's citation is not read as importing D-028's clean-build rule into the workflow.
2. **D-021's "clang-cl for ALL engine C++" vs what ships.** The setup clang-cl's only `saguaro-qfn` + `vision-qfn`;
   `saguaro-glm` / `ds4` / `mm3` (and hy4) stay on cl, and cannot move to clang-cl without a clang-cl feature-flag
   block in the top CMakeLists for the VNNI / VBMI CPU kernels (the one `engines/qfn/CMakeLists.txt:2166` has). This
   change follows the setup - "CI builds exactly what ships" (D-021's own clause) - so glm / ds4 / mm3 are on cl. If
   the manager wants D-021's "ALL" taken literally, the follow-up is a clang-cl block in the top CMakeLists (a
   separate job, like hy4 / ik2 / ling), not a workflow change.
3. **The HIP group is unexercised.** No HIP SDK exists on this box or on the hosted runner, so the detect + build
   steps ran nowhere; the build's configure mirrors `compile_engine_hip`'s Windows branch but is unverified. The
   arch list (`gfx1100;gfx1201`) is a guess at a sensible compile-only pair - a manager with a HIP SDK box can settle
   it (and whether the HIP build belongs in this file at all, vs a manual-dispatch job like tests.yml's
   `qfn-hip-compile`, "until Ken decides").
4. **The clang-cl `choco install llvm` fallback is untested.** `windows-latest` is expected to carry LLVM already
   (the detection finds it before the fallback); if it does not, the fallback's post-install location
   (`C:\Program Files\LLVM\bin`) is assumed. A first green run settles whether the fallback is ever needed.
5. **`docs/WINDOWS.md:8-11` is now slightly stale.** It describes the workflow as "VS 2022, CUDA 12.8, sm_75 -
   compile only"; the file is now a clang-cl / cl split plus a conditional HIP group. The plan did not ask for the
   doc, so it is untouched here; a one-line follow-up would align it.
6. **PART2-ALL.md is unreadable from a worktree** (the stub comments say so), so the hy4 / ik2 / ling item letters
   are not quoted; the stubs name the engine and its task branch instead, as the prior version did.
7. **Whether the two configure groups could be one.** They cannot while the compiler is fixed at configure time and
   glm / ds4 / mm3 must stay on cl (section 1); if the top CMakeLists ever gains the clang-cl CPU-kernel block
   (open question 2), the groups could merge and the extra configure (and the 150-minute timeout) would go away.

## 11. Scratch artifacts (untracked, gitignored - `scratch/p1-win-ci-dryrun/`)

The fetched `llama.cpp` (`3cf03257f`) and its tarball, the three configure dry-run build dirs
(`build-maya/`, `build-qfn/`, `build-vision/`), the actionlint binary + tarball, and the configure logs
(`configure-maya.log`, `configure-qfn.log`, `configure-vision.log`). ~152 MB, all under `scratch/`, none of it
tracked; a manager can re-run the dry-runs from the logs' commands or delete the folder.