# REVIEW-RESULT.md - p1-windows-ci: review of git diff e92ac95a97af5355bd5fc1f65e724b099a14895a..HEAD

**Verdict: MERGE-WITH-NITS** - all four plan items delivered (commits `8f46055c3c`, `c462d30106`, no-file-change step 3, `861bdecbd9`); one flagged deviation from the plan's literal compiler wording carried for the manager's sign-off (M-1, the repo's own pinned tests and D-021's "CI builds exactly what ships" clause resolve it the way the coder did), plus nits. No correctness bug found in the workflow; the product tree is untouched (0-line diff for serve/, engines/, src/, CMakeLists.txt, saguaro.py, docs/ - re-checked).

The diff is two files: `.github/workflows/windows.yml` (rewritten step 1, stub comments step 2) and `REPORT-p1-windows-ci.md` (step 4). `serve/qfn_engine.py` untouched (the generated-file rule never engaged). PLAN and ref/ stay untracked per the shared info/exclude; REPORT committed with `git add -f` past it, the house way. Commits: one file each, named paths, no attribution lines (grepped), one per numbered step.

## Findings by severity

### M-1 (flagged deviation, manager sign-off) - glm / ds4 / mm3 build on cl, not clang-cl

Plan item 1 says "clang-cl for engine C++, MSVC only as nvcc's host compiler (D-028 r2-Q4)" for the workflow's five
targets. The coder put `saguaro-qfn` and `vision-qfn` on clang-cl (`.github/workflows/windows.yml:129,145`) but kept
`saguaro-glm` / `saguaro-ds4` / `saguaro-mm3` on MSVC cl (`windows.yml:155-163`), so in `build-maya/` cl compiles
more than nvcc's host. The report flags this openly (REPORT section 7 row 3, open question 2) with the reasoning; I
verified every leg of it and concur the deviation is the right reading, but it is a deviation from the plan's literal
wording and the manager should record the sign-off:

- **Technical constraint, verified.** clang-cl checks intrinsics against the enabled features, so `/arch:AVX512`
  alone leaves VNNI / VBMI off (`engines/qfn/CMakeLists.txt:2166-2171`'s own comment and `/clang:` flag block are the
  proof). The top CMakeLists' MSVC branch names only `/arch:AVX512` for the CPU expert kernels
  (`CMakeLists.txt:2296-2298`, `src/kernels/cpu/expert.cpp:35-36` `_mm256_dpbusd_epi32` / `_mm512_dpbusd_epi32`,
  `src/kernels/cpu/iq_avx512_one.cpp:136` `_mm512_multishift_epi64_epi8`) and has no clang-cl sub-branch, so
  clang-cl cannot compile `maya_kernels_cpu` without a CMakeLists change - a source edit outside this plan's scope
  (its deliverable is the workflow file; item 2's own pattern sends source fixes to separate jobs).
- **"CI builds exactly what ships" (D-021's own clause, `ref/DECISIONS.md:35`, `ref/SPEC-saguaro.md:248`).** The
  setup names clang-cl for the QFN target alone (`saguaro.py:3466-3476`, commit `755456021b`, whose message says "The
  other Windows targets (maya / ds4 / mm3 / hy4) keep cl as before"), and the repo's own test pins it:
  `tools/test_setup_clangcl.py:147-150` `test_the_other_windows_targets_keep_visual_studio`. A workflow that put the
  three on clang-cl would build something the setup does not ship - and could not compile.
- **The plan's citation is a typo anyway.** "(D-028 r2-Q4)" is D-021's r2-Q4 (`ref/DECISIONS.md:35`; D-028 at `:42`
  is the clean-build/stamp rule) - the report's open question 1, verified. The plan's title already cites D-021.

Not FIX-FIRST under the brief's clause: nothing is missing or deferred (all five targets compile, CUDA + HIP present),
and the "fix" for the literal reading is a separate CMakeLists job the report names (open question 2), not a workflow
edit. Precedent in this repo for a constraint-forced, flagged deviation: `b9284a7341`.

### NIT-1 (pre-existing, unchanged by this diff) - stale line citation in the workflow's comment

`windows.yml:49` cites "engines/qfn/CMakeLists.txt:1909" for the FetchContent pin; the pin is at
`engines/qfn/CMakeLists.txt:2263` (`GIT_TAG 3cf03257f...`). The line predates this diff (base `windows.yml:37`; the
diff only reflows it) and the commit hash in the workflow is correct, so nothing breaks - a one-line touch-up whenever
the file is next edited.

### NIT-2 - docs/WINDOWS.md:9-11 is now slightly stale

It describes the workflow as "VS 2022, CUDA 12.8, sm_75 - compile only"; the file is now a clang-cl / cl split plus a
conditional HIP group. The report flags it itself (open question 5) and the plan did not ask for the doc, so this is
correctly left alone - a one-line follow-up aligns it.

### NIT-3 - HIP SDK "newest" is lexicographic, and the HIP build omits the setup's CMAKE_HIP_FLAGS

`windows.yml:193-197` takes the glob's last `C:\Program Files\AMD\ROCm\*` entry as "the newest"; glob order is
lexicographic, so e.g. 6.9.0 would win over 6.10.0, where the setup sorts numerically (`saguaro.py:1667`). The HIP
build step (`windows.yml:206-222`) also omits `-DCMAKE_HIP_FLAGS=--rocm-path=... --rocm-device-lib-path=...`
(`saguaro.py:3770-3771`, which the setup adds only when the paths have no spaces) and `-DCMAKE_MAKE_PROGRAM`, passing
`-DCMAKE_HIP_COMPILER_ROCM_ROOT` + `-DCMAKE_PREFIX_PATH` instead. The whole HIP group is unexercised (no HIP SDK on
this box or the hosted runner - REPORT open question 3, which owns the arch-list guess `gfx1100;gfx1201` too), so
these are observations for the first HIP-SDK runner, not defects demonstrable here. I re-ran the detect block's bash
under `set -eo pipefail` (unset vars, bad path, fake SDK found): survives, `hip=no` / `hip=yes` correct
(`scratch/review-p1/`).

### Observations (no action owed to the coder)

- The `choco install llvm` fallback (`windows.yml:104-108`) is untested - windows-latest is expected to carry LLVM;
  the report's open question 4 owns it. The clang-cl detection otherwise mirrors `find_clang_cl`
  (`saguaro.py:3349-3360`: 64-bit Program Files first, then PATH), with an added (x86) fallback.
- The workflow is stricter than the setup in one place, correctly: it fails when clang-cl is absent
  (`windows.yml:109-112`) where `compile_vision_qfn` would fall back to cl (`saguaro.py:11143-11147`) - D-021 wants
  the engine C++ on clang-cl, and the plan says so.
- The forwarding block the clang-cl group relies on (`CMakeLists.txt:2791-2794`, `if(WIN32 OR (_qfn_old AND NOT
  _qfn_new))`) is pre-existing and pinned by `tools/test_setup_clangcl.py:192-236`; the HIP side has its own WIN32
  forwarding (`CMakeLists.txt:2849-2858`). The Linux dry-runs could not exercise the WIN32 leg (arch 75 is
  Turing-or-newer, WIN32 false) - the report says so (section 5).
- `tools/review_lint.py` and `plans/arch-next/SPEC-saguaro.md` (the brief's paths) are absent from this worktree; the
  spec is `ref/SPEC-saguaro.md` and VER-6's conformance duty is carried out below (same as prior reviews in this
  repo's history).

## Plan conformance (binding per REVIEW-BRIEF / VER-6)

PLAN: `PLAN-p1-windows-ci.md`, four numbered items. No PLAN-UPDATE or RCA exists for this task (glob + `git log
--grep`, zero matches); the plan names `ref/PLAN-migration.md` P1.5 as its origin, which I list as context below, not
as a separate binding document.

| plan item | state | evidence |
| --- | --- | --- |
| 1. Read docs/WINDOWS.md + the 12-08 clang-cl/MSVC-nvcc notes; write `.github/workflows/windows.yml`: clang-cl for engine C++, MSVC only as nvcc's host (the "(D-028 r2-Q4)" typo = D-021 r2-Q4), CUDA + HIP where the toolchains install on the runner; targets qfn, vision-qfn, glm, ds4, mm3 compile-only | **done** - `8f46055c3c` | the workflow exists with all five targets compile-only, CUDA 12.8 (Jimver), a HIP detect + conditional build group (`windows.yml:181-222`), no `CMAKE_CUDA_HOST_COMPILER` anywhere (verified by grep of the file); clang-cl for qfn + vision-qfn. The glm/ds4/mm3-on-cl part is the flagged deviation M-1 above |
| 2. List what hy4 / ik2 / ling need to compile on Windows (file:line of each blocker); fixes are separate jobs | **done** - `c462d30106` | stub comments `windows.yml:229-261` + REPORT section 4. Every citation re-verified in-tree: hy4 guard `CMakeLists.txt:1317`, `add_executable` `:1320`, `src/hy4/hy4_lane.cpp:20-28` + `:697-710`, `src/hy4/hy4_main.cpp:2114-2121`; ik2 guard `CMakeLists.txt:1577`, `add_executable` `:1594`, `src/ik2/ik2_main.cu:77-102` (the compat shims) + `:1412` / `:13635` / `:13664` (the `_WIN32`-guarded mapping sites), `src/ik2/ik2_lane.cpp:642-661` (NUMA degrade), `tools/win_syntax_check.py:56` (TOP_TARGETS); ling `CMakeLists.txt:1748` (option), `:1762-1764` (guard), `:1798` (add_executable), `src/ling/ling_sys.hpp:26-36` + `:45-60`. All three defined on Windows and source-clean - the report's finding stands. Nothing fixed here, as the plan directs |
| 3. Lint the workflow (actionlint if present, else YAML parse); dry-run the build commands' shape on Linux with clang where possible | **done** - no file changed, results in REPORT section 5 | re-verified here: actionlint v1.7.12 (the coder's `scratch/p1-win-ci-dryrun/actionlint`) exits 0 on the file; pyyaml parses it (1 job, 19 steps); all 14 `run:` blocks pass `bash -n`; the two non-trivial bash blocks re-probed under `set -eo pipefail` (NIT-3's run). The three configure dry-runs are real: `scratch/p1-win-ci-dryrun/configure-{maya,qfn,vision}.log` each end "Build files have been written", and `build.ninja` carries `maya`/`maya-ds4`/`maya-mm3` (+`saguaro-glm`/`-ds4`/`-mm3` outputs), `saguaro-qfn`, `strata-vision`. clang is not installable here, so gcc/g++ stood in - the plan's "where possible" is honoured and the report says so |
| 4. REPORT mapping 1-3 + "Plan conformance" + "Rules checked"; do NOT push to any branch other than yours; no GPU | **done** - `861bdecbd9` | REPORT sections 1-11 exist and I re-verified its factual claims (below); commits are on this worktree's branch only, nothing pushed; no GPU touched by the coder (configure-only dry-runs) or by me |

Context, not a missing item: `ref/PLAN-migration.md` P1.5 (the migration item this plan slices) also says "hy4, ik2,
ling are made to compile here" - the local plan item 2 explicitly scopes those fixes to separate jobs
(`saguaro/q1-win2-hy4`, `-ik2`, `-ling`), and the report's section 4 is what they start from. This task is the
compile-only half of P1.5 ("It starts compile-only for what builds today (qfn, vision-qfn, glm, ds4, mm3)"), which it
delivers; the remaining half is other tasks' work, not a deferral by this coder. "CI builds exactly what ships"
holds: the workflow builds exactly the five targets the setup builds (plus the conditional HIP qfn).

## What I verified beyond the report

- Diff scope: `git diff --stat e92ac95..HEAD` = 2 files (windows.yml, REPORT). 0-line diff against serve/, engines/,
  src/, CMakeLists.txt, saguaro.py, docs/. Working tree clean. No secrets, no out-of-repo paths in the diff (the
  `C:\Program Files\...` strings are runner-side paths inside a CI workflow; the only URL is the pre-existing public
  codeload one).
- Every file:line the report and the stub comments cite (the long list in the item-2 row above, plus
  `saguaro.py:3466-3476` / `:3752-3785` / `:11138-11148` / `:3349-3360` / `:1642-1671`, `docs/WINDOWS.md:5-13` +
  `:29-31`, `docs/HY4-FLASH.md:208`, `ref/DECISIONS.md:35` (D-021) + `:42` (D-028), `ref/SPEC-saguaro.md:248`
  (PLAT-7)). Commits `755456021b` and `ea1e81fc0` (`ea1e81fc0e`) exist with the messages quoted.
- Workflow logic: `GITHUB_ENV` / `GITHUB_OUTPUT` wiring between the detect and build steps is correct (CLANG_CL,
  HIP_ROOT, `if: steps.hip.outputs.hip == 'yes'`); the smoke step's paths match the new layout (`build/qfn/`,
  `build-maya/`, `build-vision-qfn/bin/`) and the target OUTPUT_NAMEs (`CMakeLists.txt:1064`, `:1084`, `:1302`,
  `:1322`); the mm3 `|| [ $? -eq 2 ]` pattern is the pre-existing one, unchanged; the HIP configure matches
  `compile_engine_hip`'s Windows branch (`saguaro.py:3759-3777`) and feeds the top project's `SAGUARO_QFN AND
  MAYA_ENABLE_HIP` ExternalProject branch (`CMakeLists.txt:2841+`), whose WIN32 leg forwards the compilers;
  the two-configure split is genuinely necessary (compiler fixed at configure time; M-1's constraint).
- Feature OFF / behaviour-unchanged: trivially satisfied - the diff touches no runtime code, only a CI workflow and
  two docs-named files; nothing in the product tree can change. No locks, threads or stdout interleaving introduced
  (no code). No generated file touched, so no extract run due.
- Tests: the plan names no test module, so none was run (the operating rules); the change is a workflow, exercised
  only by a real runner. `tools/test_setup_clangcl.py` exists and pins the forwarding block + the setup's compiler
  split the workflow mirrors - the report's suggestion that a manager run of `python -m unittest
  tools.test_setup_clangcl` (CPU-only) confirms it stands; it is not among the plan's named modules, so I did not run
  it. No test was changed from answered to refused; no assertion weakened (the diff touches no test).

## Rules checked

Rules checked: PLAT-7 (`ref/SPEC-saguaro.md:248` - the Windows/compiler/CI rule; its "CI builds exactly what ships"
clause verified for the five targets, its "clang-cl for ALL engine C++" wording is the tension in M-1, flagged for
sign-off; the "setup checks VS's clang component" half is `saguaro.py`'s, untouched here). VER-3 checked - no test
changed, none weakened (the diff touches no test). VER-6 carried out by this file (conformance table above). BLD-1..3
/ PERF-8 (D-028) not touched - this change produces no engine binary and no card number; the report's D-028 note is
that the dry-runs ran in fresh `scratch/p1-win-ci-dryrun/` dirs, which the logs confirm. `tools/review_lint.py` and
`plans/arch-next/SPEC-saguaro.md` are absent from this worktree (the spec is `ref/SPEC-saguaro.md`).

## GPU work owed to the manager (nothing in this review or the change ran on a card)

1. The real `windows.yml` run on a `windows-latest` runner: the clang-cl compiles (qfn, vision-qfn), the cl compiles
   (glm, ds4, mm3), the `--help` / `--version` smoke, and the WIN32 forwarding leg the Linux dry-runs could not reach.
2. The HIP group on a runner with the AMD HIP SDK (detect + build + smoke); settles NIT-3's two points and the
   report's open question 3 (arch list, and whether the HIP build belongs in this file vs a dispatch job).
3. `python -m unittest tools.test_setup_clangcl` (CPU-only) - confirms the CMakeLists forwarding block
   (`CMakeLists.txt:2791`) and the setup's compiler split the workflow mirrors.
4. The engines' GPU parity tests on the maintainers' cards (`CONTRIBUTING.md`) - unchanged by this file, compile-only
   by design.
5. The Windows tools-suite step (`continue-on-error`) gating once a green run proves it.
6. hy4 (a run on a Windows PC), ik2 and ling (a Windows build each) - the separate `saguaro/q1-win2-*` jobs; section
   4 of the report is their starting point.

## Run notes

No GPU of any kind: no CUDA/HIP test binary, no engine, no `nvidia-smi`; the only tools run were actionlint, pyyaml,
`bash -n` and the two bash probes above (all CPU-only, outputs under `scratch/review-p1/`). No test module run (the
plan names none). Stayed in the worktree; relative paths only; no cd .., no git stash, no git add -A; no sub-agents;
no questions asked. REVIEW-RESULT.md is the only file written and committed (force-added past the shared
info/exclude that names it, the house way); no code edited; no attribution lines.