# REVIEW-RESULT.md - review of `git diff e92ac95a97af5355bd5fc1f65e724b099a14895a..HEAD` (p1-one-cmake) against PLAN-p1-one-cmake.md / REPORT-p1-one-cmake.md

FIX-FIRST

The migration itself is careful and the report is accurate - I re-verified its headline claims independently and
found no correctness bug in the three changed files. The review is FIX-FIRST on one binding clause of the brief:
the change turns a passing pinned test into a failing one (`tools/test_qfn_cmake.py:28-29`) and the coder deferred
the fix instead of retiring the two ExternalProject-mechanism assertions with the change that removes the
machinery ("A test changed from 'answered' to 'refused/fails' ... is FIX-FIRST and goes to the manager"). Merging
as-is makes the repo's own CI red: `.github/workflows/tests.yml:109-110` runs
`python -m unittest discover -s tools -p "test_*.py"`. The fix is small and belongs in this change (F-1). The
second finding (F-2, the shared ggml-cpu losing the ISA floor in cross-built P40 configurations) is a real
behaviour change in a supported configuration - but it is disclosed to the letter in the report and gated by the
plan's own structure (`ref/PLAN-migration.md:125-126`: "Gate: **G1 + G3**, not G0, because the flags change"),
so it is not a plan-item violation; it is the top risk the manager's G1/G3 runs must carry.

Range reviewed: 3 commits (`47ab908bcd` step 1, `715edea2bc` the HIP comment fix, `cb8e64a7bc` the report),
4 files, +785/-324: `CMakeLists.txt`, `engines/qfn/CMakeLists.txt`,
`engines/qfn/cmake/strata_ggml_tq_overlay.cmake`, `REPORT-p1-one-cmake.md`. Nothing else;
`serve/qfn_engine.py`, `saguaro.py`, `tools/` untouched by the diff.

## Findings by severity

### F-1 (high - the FIX-FIRST trigger): a pinned test now fails - `tools/test_qfn_cmake.py:28-29`

`QfnSubBuild.test_the_sub_build_gets_a_ninja` pins
`text.count("${_qfn_make_arg}") == 1` (`tools/test_qfn_cmake.py:28`) and the HIP
`CMAKE_ARGS -DCMAKE_BUILD_TYPE=Release ${_qfn_make} -DCMAKE_HIP_COMPILER` string `== 1`
(`tools/test_qfn_cmake.py:29`). Both strings are ExternalProject machinery this plan removes: at `e92ac95a` each
counted exactly 1 (verified: `git show e92ac95a:CMakeLists.txt | grep -c` -> 1 / 1); at HEAD each counts 0
(verified: `grep -c` -> 0 / 0). The test passed before the change and fails after it; the coder neither updated
the test nor ran it, deferring with "whoever owns the suite should retire `:28-29` with this change" (REPORT
open question 1, `REPORT-p1-one-cmake.md:301-310`) - deferral is FIX-FIRST whatever the reason. Note the module
docstring (`tools/test_qfn_cmake.py:1-2`) still describes engines/qfn as "an ExternalProject ... always made with
ninja", stale after the change.

What stands and was re-checked (the fix must not sweep these away): `:25-27` (the ninja-finding text - kept at
`CMakeLists.txt:2725-2742`), the whole `QfnArchList` class (its slice - `CMakeLists.txt` from `  set(_qfn_gen
Ninja)` (`:2748`) to `  if(_qfn_gen MATCHES "Makefiles")` (`:2817`) - is byte-identical to the base's; the diff
touches nothing between `:2743` and `:2817`), `tools/test_setup_clangcl.py:188-264` (the forwarding block at
`CMakeLists.txt:2784-2795`, its position before the Pascal branch at `:2797`, the `-DCMAKE_C_COMPILER=...`
counts of 1, and the `${_qfn_extra}` literal now at `CMakeLists.txt:2841` - all intact), and
`tools/test_setup_qfn.py:660-671` (`if(_qfn_old AND NOT _qfn_new)` `:2797`, `set(SAGUARO_QFN_ISA_FLOOR` `:2724`,
`if(SAGUARO_QFN_ISA_FLOOR)` `:2804`, `set(_qfn_isa -DSAGUARO_ISA_FLOOR=${SAGUARO_QFN_ISA_FLOOR})` `:2805`,
`SAGUARO_PRE75_BUILD` still in `engines/qfn/CMakeLists.txt:414,677`). No other test module pins the changed text
(all 21 `tools/test_*.py` mentioning `_qfn_`/`SAGUARO_QFN`/`qfn_engine` checked; the rest are fixture-based or
pin untouched files). I ran no test module - the plan names none and the brief limits runs to plan-named modules;
the pass/fail calls above are the assertions' own text counts, which I evaluated directly.

Fix owed: retire `:28-29` (and the stale `:1-2` docstring) in this change; the dead ninja block
(`CMakeLists.txt:2725-2742`, F-4) then goes with it or stays, harmless.

### F-2 (high - disclosed and gated; the manager's G1/G3 must carry it): the shared ggml-cpu loses the ISA floor in cross-built configurations

In the parent build engines/qfn links the top project's ggml - the `if(TARGET ggml-base)` guard at
`engines/qfn/CMakeLists.txt:2318`, the top's block at `CMakeLists.txt:2341-2381` with `GGML_NATIVE=ON` on this
x86 host (`CMakeLists.txt:2361`; verified in `scratch/p1-one-cmake/cfg-new/build.ninja:11000`: `strata` links
`ggml/src/libggml-cpu.a`). The old sub-build's ggml carried this tree's floor flags (`GGML_NATIVE=OFF` +
SSE42 + AVX for `avx`, now the guard's else branch at `engines/qfn/CMakeLists.txt:2338-2353`). Consequence in
the P40 cross-build shape the setup exists for (`CMakeLists.txt:2801-2803`: a floor named on an AVX1-only PC "so
ggml and the engine stay correct even when the build happens on a newer PC"): the engine's own kernels keep the
floor (`SAGUARO_ISA_FLOOR` still reaches `strata_kernels_cpu`, `engines/qfn/CMakeLists.txt:2419-2422` - verified),
but the shared ggml-cpu is compiled for the build host and may carry instructions the P40 box's CPU lacks. This
is the "one real flag change" of REPORT section 4.1/5.1, disclosed with its one-line fix shape (open question 2,
`REPORT-p1-one-cmake.md:311-317`: `if(TARGET ggml-base AND NOT SAGUARO_ISA_FLOOR)`), and gated:
`ref/PLAN-migration.md:125-126` sets the gate at G1 + G3 because the flags change, and
`PLAN-p1-one-cmake.md` item 4 defers the gate to the card/manager. Not a plan-item violation - but G1
(`tools/card_tests/p40_repeatability.py`) on a cross-built P40 engine is exactly the run that would show it, and
the manager should decide open question 2 before or with that run.

### F-3 (medium - disclosed; a maintainer call, listed for the manager): the ctest surface moved - 16 qfn-only registrations left, 20 target names now build from the top tree's sources

Verified from the coder's own configure artifacts: the top build's ctest now descends into `qfn/`
(`scratch/p1-one-cmake/cfg-new/CTestTestfile.cmake:137-138`: `subdirs("ggml")`, `subdirs("qfn")`; 258 `add_test`
in `qfn/CTestTestfile.cmake`, 65 at the top, zero name collisions between the two sets - I recounted both files),
where the old world's top ctest never saw the sub-build's tests (`cfg-old-parent`: 65 tests, no `qfn` subdir -
and the 65-test set is identical between the two configures, so "the old top's 65-test list is unchanged" holds).
The 16 registrations with no top counterpart (`iq_parity`, `iq_parity_fixtures`, the 12 `native_expert_parity_*`,
`sampler_parity_one_block`, `sampler_parity_old`) are guarded off by the `_own` flags
(`engines/qfn/CMakeLists.txt:1665-1679`, `:2933`, `:2961`), and the 20 yielded binaries
(`strata-device` + 15 `*_parity` + `platform_memory_test` + the three expert-profile/file-expert tests) are now
built from the top tree's own sources - which differ from engines/qfn's (checked: `src/core/device_main.cpp`,
`src/kernels/bf16_gemv_parity.cpp`, `src/platform/memory_test.cpp`, `tests/core/expert_profile_save_test.cpp`
all differ between the trees; all 20 top counterparts present in `cfg-new/compile_commands.json`). The shipped
artifacts are untouched by the yield (none of the 20 is in `strata`/`saguaro_kq`/`saguaro_kq_tab`'s link closure -
the `saguaro-qfn` link line in `cfg-new/build.ninja:11000` carries only `qfn/libstrata_*.a` + `ggml/src/libggml-*.a`
+ cudart/cublas). No CI job loses coverage: `tests.yml`'s cpu-ctest configures without `SAGUARO_QFN`
(`.github/workflows/tests.yml:131-134`), the HIP job builds standalone via `tools/qfn/build_hip.sh`
(`.github/workflows/tests.yml:162`), `macos.yml` filters ctest with `-R` and builds the separate Metal project,
`windows.yml:87-89` names the targets. The old world reached the 16 only through the sub-build's own ctest
(`<build>/qfn`), which nothing in CI ran. Disclosed at REPORT section 4.3 / 8.4 / open question 1 - the manager
decides whether the qfn-specific variants need a new home; nothing here is a hidden loss.

### F-4 (low - nit): the dead ninja-finding block stays "for the pinned text", but the pinned test fails anyway

`CMakeLists.txt:2725-2742` (`_qfn_ninja` / `_qfn_make`) is computed and read by nothing now (verified: the only
occurrences are the block itself; the ExternalProject arguments that consumed it are gone). It is kept because
`tools/test_qfn_cmake.py:26-27` pins its text - but `:28-29` fail regardless (F-1), so the rationale does not
keep the suite green. It goes with the F-1 test fix (retire `:26-29` together, block and all, or keep the block
harmless - either is fine once the test is honest).

### F-5 (low - nit): stale "ExternalProject" prose outside the three changed files

The diff updated the comments in `CMakeLists.txt` and `engines/qfn/CMakeLists.txt` but left these describing the
removed machinery: `tools/build.py:7` ("engines/qfn is its ExternalProject"), `tools/qfn/build.sh:3` (same),
`saguaro.py:3467-3470` ("the top CMakeLists forwards the two compilers to engines/qfn's ExternalProject on
Windows" - the forwarding now happens through the shared cache plus the `_qfn_extra` re-application),
`tools/build_stamp.py:46` ("the top CMakeLists.txt and cmake/ that wire its ExternalProject"),
`.github/workflows/windows.yml:75` ("engines/qfn as its external project"), and
`engines/qfn/CMakeLists.txt:385-386` ("This sub-build is its own cmake process, so the top level's default does
not reach it" - no longer true: the in-parent block at `:23-30` carries the two values and the shared cache
reaches the tree). Cosmetic; the F-1 fix should sweep the test module's docstring (`tools/test_qfn_cmake.py:1-10`)
in the same pass.

### F-6 (low - nit): the report's Metal claim is inaccurate; the conclusion stands

`REPORT-p1-one-cmake.md:54-55` justifies the overlay path change with "the function's own directory is this
tree's `cmake/` in every build shape - standalone, in-parent, and the Metal project that includes the same
file". Verified: `engines/qfn/metal/CMakeLists.txt` does not include `cmake/strata_ggml_tq_overlay.cmake` (it
adds ggml directly, `engines/qfn/metal/CMakeLists.txt:101`). The only callers are `engines/qfn/CMakeLists.txt:2515-2518`
and `engines/qfn/cmake/ggml_tq_overlay_test.cmake:6-8`. The change itself is correct in every shape that calls
the function - I verified the semantics empirically rather than by reading: `CMAKE_CURRENT_FUNCTION_LIST_DIR` is
the directory of the file the function is defined in, not the caller's (probe: a function defined in
`scratch/review-funcdir/a/inc.cmake` and called from `b/main.cmake` reports `a/`), so `_tq`
(`engines/qfn/cmake/strata_ggml_tq_overlay.cmake:22`) resolves to `engines/qfn/third_party/ggml-tq` from every
caller - the same folder the standalone build's old `${CMAKE_SOURCE_DIR}/third_party/ggml-tq` named - and the
three overlay sources exist there; `cfg-new/qfn/ggml-tq-overlay/` generated in full. Only the report sentence
overstates.

### F-7 (low - nit): one generated-path spelling left on `CMAKE_BINARY_DIR`

The report moved three generated paths to `${CMAKE_CURRENT_BINARY_DIR}` (`ggml-tq-overlay`
`engines/qfn/CMakeLists.txt:2516`, `mmq_tab/` `:2637-2639`, `mmq_tab_kq/` `:2702-2704` - the first two verified
in `cfg-new/qfn/`: `mmq_tab_kq/` holds exactly the five configured instances q4_k q5_k q5_1 q6_k q8_0). The
`ggml_tq_overlay` test's OUT is still `${CMAKE_BINARY_DIR}/ggml-tq-overlay-test`
(`engines/qfn/CMakeLists.txt:2527`, unchanged by the diff): in the parent build that is now `<build>/` where the
ExternalProject world had `<build>/qfn/`. Harmless (a test scratch folder, regenerated every configure) but
inconsistent with the report's "the generated file paths moved" statement; fold it into the F-1 fix pass or
leave it.

### F-8 (observation - for the manager; residual risk low): the arch pass-through's divergent case is unexercised on this host; the mechanism itself is verified

The CPU check configured with a single arch (`-DCMAKE_CUDA_ARCHITECTURES=75`), where the top cache and the
in-parent normal variable carry the same value - the per-TU diff cannot tell the `SAGUARO_QFN_CUDA_ARCHS`
override (`CMakeLists.txt:2833-2834`, `engines/qfn/CMakeLists.txt:27-29`) apart from plain cache inheritance.
The divergent production case is a mixed list (`61;86` -> the engine gets `86` only, the filtered
`_qfn_new_archs`). I could not configure it on this box: CUDA 13.1's nvcc refuses compute_61 at the top-level
compiler check, before the QFN block is reached (my probe: `scratch/review-funcdir/cfg-mixed.log` - failure at
`CMakeLists.txt:254` `enable_language(CUDA)`; that is the toolkit, not the change - the same reason
`saguaro.py` refuses CUDA 13 for Pascal/Volta). So I verified the mechanism directly with a minimal probe mirroring
the in-parent block (`scratch/review-funcdir/probe-arch/`): cache `CMAKE_CUDA_ARCHITECTURES=86`, a subdirectory
setting the normal variable to `90` after `project()` and before `enable_language(CUDA)` - the subdirectory's
target compiles with `arch=compute_90` (the normal variable wins) while the control subdirectory gets
`compute_86`. That is exactly the shape of `engines/qfn/CMakeLists.txt:23-30`, and the filter logic itself stays
pinned by the untouched `QfnArchList` block (F-1). Residual failure mode if the override were broken: a loud
build error on CUDA 13 (compute_61 unsupported) or harmless extra archs on CUDA 12 - not a silent trap. The
card box's real build exercises the production shape end to end anyway.

### F-9 (observation - for the manager): the shared cache's surface grew; two narrow consequences

engines/qfn's `option()`/`set(... CACHE ...)` entries now land in the top cache (REPORT section 5.5, accurate).
Two consequences, both narrow and both disclosed or unreachable in-tree: (a) `tools/maya_bench.py`'s `--compare`
forwards every non-bookkeeping cache entry (`tools/maya_bench.py:1401-1420`), so it now also forwards
`SAGUARO_PLE_FIXTURE_DIR` as this worktree's absolute path - wrong-commit fixtures when comparing against a
different checkout (REPORT open question 3; the alternative touches `maya_bench.py`'s pinned compare tests,
outside this plan's scope); (b) a hand configure passing `SAGUARO_QFN_GGML_DIR` different from `MAYA_GGML_DIR`
would silently link the top's ggml while the engine's include dirs come from `SAGUARO_GGML_DIR`
(`engines/qfn/CMakeLists.txt:2540`) - every scripted configure passes the same path to both
(`saguaro.py:3457-3459`, `.github/workflows/windows.yml:83-84`), so it is not reachable in-tree; a one-line
consistency FATAL in the QFN block would close it. Also noted, no action owed: the two inherited defines are
inert as claimed (`DS4_CUDA_PEER_AR` / `MAYA_VERSION` - 0 references across `engines/qfn/src`, `include`,
`tests`, `bench`; verified by grep; they are the top's directory-level defines at `CMakeLists.txt:23` and
`:236-238`), and `SAGUARO_BUILD_STAMP` reaches the tree's targets once (the per-TU diff shows no stamp
difference; `CMakeLists.txt:36` and `engines/qfn/CMakeLists.txt:59` define the same value from the same cache
entry).

## Plan conformance (PLAN-p1-one-cmake.md - every numbered item; no PLAN-UPDATE or RCA is named as binding)

| item | state | where |
| --- | --- | --- |
| 1. Replace the ExternalProject include (CMakeLists.txt ~2811, ~2845) with add_subdirectory | done - `47ab908bcd`; both branches: `CMakeLists.txt:2846` (CUDA) / `:2867` (HIP), `saguaro-qfn` targets `:2847` / `:2868` | REPORT section 3's per-argument table re-derived against `47ab908bcd^`'s blocks: every CMAKE_ARGS entry accounted for (the two `CMAKE_` ones as `SAGUARO_QFN_*` markers read at `engines/qfn/CMakeLists.txt:23-30`; the compiler/make-program/generator/stamp ones by the shared cache; `${_qfn_tests}`/`${_qfn_isa}`/`${_qfn_extra}` split by the `foreach` at `CMakeLists.txt:2841-2845`); the per-TU diff's "416/416 identical but the two inert defines" claim re-verified from `scratch/p1-one-cmake/ccdiff-final.txt` (added `-DDS4_CUDA_PEER_AR=1 -DMAYA_VERSION="0.1.27"`, removed none) |
| 1. List old vs new per target | done - REPORT section 3: the same three targets (`strata` -> `saguaro-qfn`, `saguaro_kq`, `saguaro_kq_tab`), the same output paths `<build>/qfn/` (verified `cfg-new/build.ninja:11000`; `qfn_exe()` `saguaro.py:947-950` and `tools/release_gate.py:101` unchanged and still resolving) |
| 2. No behaviour change: same targets, outputs, install paths; saguaro.sh --setup/--update build paths keep working | done - nothing installed in either world (`INSTALL_COMMAND ""` -> `EXCLUDE_FROM_ALL`); `compile_engine`/`compile_engine_hip` (`saguaro.py:3421`, `:3752`) configure and build `--target saguaro-qfn` unchanged; `fresh_qfn_build` (`:3280`) and `stamp_clean_rebuild` (`:4108`, moves `BUILD/qfn` aside) still fit the one-CMake layout (the folder is still the engine's output folder); the deviations that remain are the disclosed ones - F-2 (ggml flags, gated), F-3 (ctest surface), the HIP default-build nuance (REPORT 5.6: the new HIP branch is `EXCLUDE_FROM_ALL` where the old ExternalProject was not; comment corrected in `715edea2bc`; production names the target, and the HIP CI job builds standalone - `.github/workflows/tests.yml:162`) |
| 3. CPU check: configure both ways in a scratch build dir, dump compile_commands.json, diff the flags per TU | done - no commit needed (verification only); three configures under `scratch/p1-one-cmake/` (cfg-old-parent at `47ab908bcd^` - its `build.ninja` still carries the 38 `qfn_engine` references, counted; cfg-old-qfn standalone with the ExternalProject's exact arguments; cfg-new the migrated tree), none built, none run on a device; headline numbers re-verified from the artifacts (436 old TUs / 416 new / 20 old-only - each with its top counterpart present in cfg-new's compile_commands, which I checked - / 0 new-only / 416 differing by the two defines only) |
| 4. REPORT maps 1-3 + "Plan conformance" + "Rules checked" | done - `cb8e64a7bc`; REPORT sections 6 and 7 present and accurate (F-6 is the one inaccurate sentence I found, and it does not change any conclusion) |
| 4. Gate later G1 + G3 (card, manager). No GPU. | deferred by the plan itself ("later", "card, manager") - honoured: REPORT section 8 lists the owed GPU work; nothing in the range ran on a card (all configures compile-free) |

No required item is missing; the only coder deferral inside the plan's own scope is F-1's test retirement, which
the brief makes FIX-FIRST. The G1+G3 deferral is the plan's, not the coder's.

## The brief's checks

- **Correctness bugs**: none found in the three changed files beyond the disclosed F-2/F-3. Checked: the
  42 collision names all guarded (`if(NOT TARGET ...)` - the list in `scratch/p1-one-cmake/collisions.txt`
  re-checked against the current file; every name is an executable, none is in any shipped target's link
  closure); the three `_own` flags gate exactly the registrations that would run a yielded binary under this
  tree's test names (`engines/qfn/CMakeLists.txt:687`/`:1943`, `:1665-1679`, `:2933`/`:2961`); standalone and
  Metal builds unaffected (markers unset -> the in-parent block is a no-op; `if(TARGET ggml-base)` false -> this
  tree's ggml with its flags, `engines/qfn/CMakeLists.txt:2325-2371`; the guards are no-ops with no parent
  targets); the `CMAKE_BUILD_TYPE`/`CMAKE_CUDA_ARCHITECTURES` normal variables do not fight the tree's own
  defaults (`engines/qfn/CMakeLists.txt:101-103` and `:358-360` are both `if(NOT ...)`-guarded and the variables
  are defined by then); `MAYA_NATIVE_EXPERTS=OFF` + `SAGUARO_QFN=ON` still builds this tree's own ggml (the
  guard's else branch); the HIP branch's arguments match the old ones one by one (incl. `SAGUARO_BUILD_TESTS`
  from `MAYA_BUILD_TESTS` as the old HIP `CMAKE_ARGS` did, and the unset-until-now options matching engines/qfn's
  defaults: `SAGUARO_BUILD_CONVERSATION_TESTS` OFF `engines/qfn/CMakeLists.txt:185`, `SAGUARO_ISA_FLOOR` empty
  `:75-76` - so the explicit empties change nothing).
- **Feature OFF unchanged**: every top-level change sits inside `if(SAGUARO_QFN AND MAYA_ENABLE_CUDA)` /
  `elseif(SAGUARO_QFN AND MAYA_ENABLE_HIP)` (`CMakeLists.txt:2743`, `:2848`) plus comments above the
  `option(SAGUARO_QFN ... OFF)` at `:2722`; `engines/qfn/CMakeLists.txt` is only read through the
  `add_subdirectory` under that switch or by the standalone/Metal projects, whose behaviour is unchanged (above).
  The `tests.yml` cpu-ctest job (no `SAGUARO_QFN`) is byte-identical in behaviour.
- **Locks / threads / stdout interleaving**: n/a - the diff is build-system only; no runtime code changed.
- **Generated file**: `serve/qfn_engine.py` is not in the diff (4 files, none under `serve/`); the generator
  rule is not engaged.
- **Tests that really exercise the change**: the plan names no test module and the coder ran none (correct); the
  change nonetheless breaks `tools/test_qfn_cmake.py:28-29` (F-1 - the one test-suite consequence, and the
  FIX-FIRST trigger). The plan's item-3 CPU check exercises the change at configure level and I re-verified its
  numbers from the artifacts; my probes add the two things it could not show (F-6's semantics, F-8's override).
- **No paths outside the repo, no secrets**: the diff introduces no absolute path (all `${CMAKE_*}`-relative or
  repo-relative); the only URLs are the pre-existing FetchContent git URLs (re-indented inside the guard's else
  branch, unchanged); no secrets. The report's `scratch/` references are inside the worktree.
- **Commit hygiene**: three commits, named paths only (`git add` by name for the code files; the report via
  `git add -f` past the shared `info/exclude` that names `REPORT-*.md` - the house way, and the exclude file
  confirms it); no attribution lines (checked all three messages); steps 2-3 changed no tracked file, so they
  carry no commit of their own, as the report states.

## GPU work owed to the manager (nothing in this review or the change ran on a card)

1. **G1 - `tools/card_tests/p40_repeatability.py` + report** (the plan's gate): on a cross-built P40 engine this
   is the run that answers F-2 - and the manager should decide REPORT open question 2 (the
   `if(TARGET ggml-base AND NOT SAGUARO_ISA_FLOOR)` guard shape) before or with it.
2. **G3 - `tools/maya_bench.py` interleaved arms + `needle_bench.py`**: the speed row that would show the
   ggml-cpu flag change (REPORT 5.1) on the T4 side.
3. **A real `saguaro.py compile_engine` cycle** on a CUDA box (the full nvcc device-side build, link, `--help`
   smoke) and the **HIP half on a ROCm box** (no ROCm here; the HIP branch is verified by reading only - REPORT
   open question 5; the HIP CI job builds standalone and does not exercise the parent HIP branch, and the
   default-build nuance of REPORT 5.6 wants a HIP-CI decision when P1.5's Windows CI lands).
4. **The 16 qfn-only test registrations** (F-3): whether the qfn-specific `native_expert_parity_*` combinations
   and `iq_parity_fixtures` need a new home is a maintainer call; the G runs do not touch them.
5. From this review: the F-1 test fix (retire `tools/test_qfn_cmake.py:28-29` + docstring, sweep the dead block
   and the F-5 stale prose in the same pass) - CPU-only work, no card needed; and, if the manager wants the
   mixed-arch pass-through exercised end to end, a CUDA 12.x box for the `61;86` configure (F-8 - the mechanism
   itself is verified here, so this is belt-and-braces).

Rules checked: BLD-2, BLD-3 (ref/SPEC-saguaro.md:268-274 - re-verified by reading: the tree-stamp and clean-rebuild
machinery (`tools/build_stamp.py`, `saguaro.py:4108+`) is untouched and still fits the one-CMake layout - the
stamp still hashes the changed CMake files, so this commit changes the stamp and `--update` will clean-rebuild
once, by design; `BUILD/qfn` is still the engine's output folder, so the move-aside still works). No SPEC rule's
behaviour is altered by the diff; VER-1/VER-3 not engaged (no DECIDED-rule test changed - the broken test is a
source-text pin, F-1). `tools/review_lint.py` is absent from this worktree (verified by search; a prior review
noted the same), so the lint could not be run - the line above is the required field.

## How this review was run

Read-only on the product tree: the only file written is this one (plus scratch probes under
`scratch/review-funcdir/` - gitignored). CPU-only throughout: no CUDA/HIP test binary, no engine built or run, no
`nvidia-smi`, no card touched; the two configures I ran (`scratch/review-funcdir/cfg-mixed` - failed at the
toolkit's arch check as described in F-8 - and `probe-arch-build`) are compiler-identification configures whose
probes are trivial host programs. No test module was run (the plan names none; the brief limits runs to
plan-named modules) - every pass/fail call above is a text assertion I evaluated directly. No sub-agents, no
questions asked, relative paths only, no `cd`, no `git stash`, no `git add -A`, no attribution lines.