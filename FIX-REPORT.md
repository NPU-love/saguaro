# FIX-REPORT.md - the REVIEW-RESULT.md findings fixed (p1-one-cmake), one commit per fix

What REVIEW-RESULT.md found, what each finding got: changed (with the commit), or why not. The FIX-FIRST trigger
(F-1) and the cheap nits (F-4, F-5, F-6, F-7) are settled; F-2, F-3, F-8 and F-9 are the manager's calls and are
unchanged, with the runs they need listed at the bottom. Nothing here touched a card: no CUDA/HIP test binary, no
engine built or run, no `nvidia-smi` - CPU-only work, and every check below is a direct text evaluation or a
syntax check, because **no test module was run: PLAN-p1-one-cmake.md names none** and the brief limits runs to
plan-named modules (the review itself ran none either, for the same reason). `tools/review_lint.py` is absent from
this worktree (the review verified), so there is no lint to run.

Commits, in order (each `git add` by named path, no `-A`, no attribution lines; `FIX-REPORT.md` itself goes in
with `git add -f` - the shared `info/exclude` names it, `git check-ignore` confirms, the house way):

| commit | finding | files |
| --- | --- | --- |
| `370771e066` | F-1 (FIX-FIRST) | `tools/test_qfn_cmake.py` |
| `f329281846` | F-5 (nit) | `tools/build.py`, `tools/qfn/build.sh`, `saguaro.py`, `tools/build_stamp.py`, `.github/workflows/windows.yml`, `engines/qfn/CMakeLists.txt` |
| `38f3f15d57` | F-6 (nit) | `REPORT-p1-one-cmake.md` |
| `33fc15fa99` | F-7 (nit) | `engines/qfn/CMakeLists.txt` |
| this commit | the report | `FIX-REPORT.md` |

F-4 needed no code change (it is resolved inside the F-1 commit's choice - see below). The whole range is
comments, docstrings, two retired test assertions and one variable spelling: no build behaviour changed by any of
these commits.

## Findings

### F-1 (high - the FIX-FIRST trigger): a pinned test now fails - FIXED, `370771e066`

`tools/test_qfn_cmake.py:28-29` pinned two ExternalProject-mechanism strings (`${_qfn_make_arg}` count == 1, the
HIP `CMAKE_ARGS -DCMAKE_BUILD_TYPE=Release ${_qfn_make} -DCMAKE_HIP_COMPILER` count == 1) that
`47ab908bcd` removed with the machinery: both count 0 at HEAD (re-verified with `grep -c`), so the test that
passed at `e92ac95a` failed after it, and `.github/workflows/tests.yml:109-110`
(`python -m unittest discover -s tools -p "test_*.py"`) would merge red.

What changed:

- **`:28-29` retired**, replaced by a comment recording where the two counts went (the review's fix owed: "retire
  `:28-29` ... in this change").
- **The stale module docstring swept** (`:1-2` described engines/qfn as "an ExternalProject ... always made with
  ninja"; F-5 also asked for the `:1-10` docstring in the same pass): it now says the sub-build joined the top
  build with `add_subdirectory` in P1.3 (one cmake process, one shared cache), and that the old ninja-finding
  block stays under `SAGUARO_QFN` - dead, pinned here until retired. The second paragraph's "qfn_engine rule"
  became "SAGUARO_QFN branch" (the ExternalProject's name is gone from CMakeLists.txt).
- **What was deliberately NOT swept** (the review's re-checked list says the fix must not sweep these away):
  `:25-27` (the make-program `assertNotIn` and the two ninja-finding `assertIn`s - their text still stands in
  `CMakeLists.txt:2725-2742`), the whole `QfnArchList` class and its slice, and the dead ninja block itself (F-4
  below). `test_the_host_compiler_goes_to_the_sub_build_on_every_arch_list` is untouched (its pins - the
  `_qfn_extra` forwarding - stand; the review re-checked them).

Verification (no test module run, per the brief): the file parses (`ast.parse`); the three remaining pins hold
against the current `CMakeLists.txt` (evaluated directly, exactly as the review evaluated the failing pair); the
two retired strings count 0. The manager can close the loop with the CI line above or
`python -m unittest tools.test_qfn_cmake -v` (CPU-only; the module's own probes write under `scratch/`).

### F-2 (high - disclosed and gated): the shared ggml-cpu loses the ISA floor in cross-built shapes - NOT CHANGED, the manager's call

Not a plan-item violation (the review says so explicitly, and the report disclosed the flag change with its
one-line fix shape), and the plan's own structure gates it: `ref/PLAN-migration.md:125-126` sets the gate at
**G1 + G3, not G0, because the flags change**, and PLAN item 4 defers the gate to the card/manager. Implementing
the disclosed guard (`if(TARGET ggml-base AND NOT SAGUARO_ISA_FLOOR)`, REPORT open question 2) now would change
build behaviour in a supported configuration without the gating runs and without the manager's decision - so it
stays owed to the manager, to decide **before or with** G1 (`tools/card_tests/p40_repeatability.py` on a
cross-built P40 engine), which is exactly the run that shows it. Listed first under "GPU work owed" below.

### F-3 (medium - disclosed): the ctest surface moved - NOT CHANGED, a maintainer call

16 qfn-only registrations left (guarded off by the `_own` flags), 20 target names now build from the top tree's
(differing) sources, no CI job loses coverage, nothing shipped is in the yielded closure - the review verified all
of it and found no hidden loss. Where the qfn-specific variants (`native_expert_parity_*`, `iq_parity_fixtures`,
the sampler parity tests) need a new home is a maintainer call (REPORT open question 1, section 4.3 / 8.4); the
G runs do not touch them. Listed under "GPU work owed" as item 4.

### F-4 (low - nit): the dead ninja-finding block - RESOLVED BY KEEPING, no code change

`CMakeLists.txt:2725-2742` (`_qfn_ninja` / `_qfn_make`) is computed and read by nothing now (re-verified: the
only occurrences are the block itself; the only other references in the tree are the two test pins). The review
offers both endings - "retire `:26-29` together, block and all, or keep the block harmless - either is fine once
the test is honest" (F-4), and F-1's fix owed: "the dead ninja block ... then goes with it or stays, harmless".

**Kept**, with `:25-27`, because F-1's re-checked list is explicit that the fix must not sweep `:25-27` away -
and `:26-27` pin the block's text, so removing the block would force retiring them, which F-1 forbids. Keeping is
also the smaller diff and the one F-4 names as fine. Note the one inconsistency in the review itself: its commit
message (`934ef00300`) and GPU-list item 5 say "sweep the dead ninja block", while the body (F-1's re-checked
list + F-4) allows keeping. If the manager prefers the sweep, it is one consistent follow-up: retire `:26-29`
(`:25` and the docstring with them) and delete `CMakeLists.txt:2725-2742` in one pass - CPU-only, no card.

### F-5 (low - nit): stale "ExternalProject" prose - FIXED, `f329281846`

All six spots on the review's list, comments only:

- `tools/build.py:7` - "engines/qfn is its ExternalProject" -> it joins the top build as its
  `add_subdirectory` sub-build since P1.3 (used to be an ExternalProject).
- `tools/qfn/build.sh:4` - same claim, same fix.
- `saguaro.py:3469-3470` (the Windows clang-cl comment) - "the top CMakeLists forwards the two compilers to
  engines/qfn's ExternalProject on Windows" -> since P1.3 the one shared cache carries them and the top
  re-applies them through `_qfn_extra` on Windows (the review's own wording of the new mechanism).
- `tools/build_stamp.py:46` - "the top CMakeLists.txt and cmake/ that wire its ExternalProject" -> that build it
  as their `add_subdirectory` sub-build.
- `.github/workflows/windows.yml:75` - "builds engines/qfn as its external project" -> as its sub-build (used to
  be an external project).
- `engines/qfn/CMakeLists.txt:385-386` - "This sub-build is its own cmake process, so the top level's default
  does not reach it" -> no longer true in-parent (the review: the in-parent block at `:23-30` carries the two
  values and the shared cache reaches the tree); now says the parent build shares one cache and standalone keeps
  its own process, as before.

Plus **two more spots of the same finding the review's list missed, in the same file** (`saguaro.py`):
`host_compiler_defs`' docstring (`:3366`, "engines/qfn's ExternalProject inherits these from the top project" ->
the sub-build shares one cmake process and cache since P1.3) and `bench_build_dir`'s docstring (`:7763`, "the
qfn_engine external project" -> the `add_subdirectory` sub-build, formerly the external project). Same file, same
class of error as the flagged spot, so they went in with F-5.

Verification: `saguaro.py` / `tools/build.py` / `tools/build_stamp.py` parse, `tools/qfn/build.sh` passes
`bash -n`, `windows.yml` parses as yaml; no text any test module pins was touched (checked before editing: the
pins in `test_setup_clangcl.py` / `test_setup_qfn.py` / `test_bench.py` stand against CMakeLists.txt blocks and
fixture text this diff does not touch).

**Left for a follow-up pass** (same class, found while sweeping, but outside F-5's explicit list - and several
sit inside test modules whose text the suite pins, which the review re-checked as intact, so a dedicated pass
should sweep them together): `tools/test_bench.py:985`, `tools/test_setup_clangcl.py:7/188/191/205`,
`tools/maya_bench.py:1313`, `tools/check_pre75.py:12/65`, and `tools/test_qfn_cmake.py`'s `QfnArchList` class
docstring ("qfn_engine rule"). The historical mentions inside the migration's own updated comments
(`engines/qfn/CMakeLists.txt:18-19, :2323, :2639, :2703`, and the "used to be" phrasings this pass added) are
accurate-as-history and stay.

### F-6 (low - nit): the report's Metal claim - FIXED, `38f3f15d57`

`REPORT-p1-one-cmake.md:54-55` justified the overlay path change with "the Metal project that includes the same
file" - false: `engines/qfn/metal/CMakeLists.txt` does not include `cmake/strata_ggml_tq_overlay.cmake` (it adds
ggml directly, `metal/CMakeLists.txt:101`; re-verified by grep: the only callers are
`engines/qfn/CMakeLists.txt:2515-2518` and `engines/qfn/cmake/ggml_tq_overlay_test.cmake:6-8`). The sentence now
names the two callers that exist and says the Metal project does not include the file. The change it describes
and its conclusion are untouched (the review: "only the report sentence overstates").

### F-7 (low - nit): one generated-path spelling left on `CMAKE_BINARY_DIR` - FIXED, `33fc15fa99`

The `ggml_tq_overlay` test's OUT is now `${CMAKE_CURRENT_BINARY_DIR}/ggml-tq-overlay-test`
(`engines/qfn/CMakeLists.txt:2528`), matching the report's "the generated file paths moved" (the overlay dir,
`mmq_tab/`, `mmq_tab_kq/` had already moved). Harmless either way - the test script `REMOVE_RECURSE`s and
regenerates the folder every run (`cmake/ggml_tq_overlay_test.cmake:7`) - but the spelling is now consistent.
The other two `${CMAKE_BINARY_DIR}` uses in the tree (`:2359` / `:2370`, the `add_subdirectory` ggml binary dirs)
are the standalone guard's else branch, where `CMAKE_BINARY_DIR` is this tree's own folder anyway; not flagged,
left as they are.

### F-8 (observation): the arch pass-through's divergent case - NOT CHANGED, nothing owed on this box

The mechanism is verified by the review's own probe (a normal variable set after `project()` and before
`enable_language(CUDA)` wins over the cache - `compute_90` beats `86`), the filter logic stays pinned by the
untouched `QfnArchList` block, and the divergent production shape (`61;86` -> the engine gets `86` only) cannot
be configured on this host: CUDA 13.1's nvcc refuses `compute_61` at the top-level compiler check
(`CMakeLists.txt:254`), before the QFN block is reached - the toolkit, not the change (the same reason
`saguaro.py` refuses CUDA 13 for Pascal/Volta). The residual failure mode is loud, not silent. If the manager
wants it exercised end to end, a CUDA 12.x box for the `61;86` configure is belt-and-braces - listed below.

### F-9 (observation): the shared cache's surface grew - NOT CHANGED, the manager's calls

- (a) `tools/maya_bench.py --compare` now also forwards `SAGUARO_PLE_FIXTURE_DIR` as this worktree's absolute
  path (wrong-commit fixtures when comparing against a different checkout). The alternative touches
  `maya_bench.py`'s pinned compare tests, which the review puts outside this plan's scope - a maintainer call,
  listed below.
- (b) A hand configure passing `SAGUARO_QFN_GGML_DIR` different from `MAYA_GGML_DIR` would silently link the
  top's ggml while the engine's include dirs come from `SAGUARO_GGML_DIR`. Not reachable in-tree (every scripted
  configure passes the same path to both: `saguaro.py:3457-3459`, `.github/workflows/windows.yml:83-84`), and
  the review files it as an observation, so the suggested one-line consistency FATAL was **not** added: it would
  change behaviour in a configuration no script produces, and the manager may want it worded alongside the F-2
  decision. Listed below.

The rest of F-9 needs no action (the review verified): the two inherited defines are inert (0 references across
`engines/qfn/src`, `include`, `tests`, `bench`), and `SAGUARO_BUILD_STAMP` reaches the tree's targets once.

## What was run, and what the manager should run

Run here: nothing executable beyond syntax checks (`ast.parse` on the edited Python files, `bash -n` on
`tools/qfn/build.sh`, `yaml.safe_load` on `windows.yml`) and direct text evaluation of every assertion and count
named above - the review's own method, since **the plan names no test module** and the brief limits runs to
plan-named modules. No GPU of any kind was touched; no engine was built; nothing outside the worktree was read,
listed or written (temp output would have gone under `scratch/`; none was needed).

For the manager:

1. The CI suite line that F-1 was reddening: `python -m unittest discover -s tools -p "test_*.py"`
   (`.github/workflows/tests.yml:109-110`) - CPU-only; `tools/test_qfn_cmake.py` should pass end to end now.
2. The GPU work below (nothing here ran on a card).
3. Note on the stamp: `engines/qfn/CMakeLists.txt` is a `saguaro-qfn` stamp input
   (`tools/build_stamp.py` `ENGINE_STAMP_INPUTS`), and the branch's own commit already changes it - so `--update`
   clean-rebuilds the engine once, by design (the review's BLD-2/BLD-3 note; these fix commits change the stamp
   too, on top of that one rebuild).

## GPU work owed to the manager (nothing in this fix pass ran on a card)

1. **G1 - `tools/card_tests/p40_repeatability.py` + report** (the plan's gate): on a cross-built P40 engine this
   is the run that answers **F-2** - and the manager should decide REPORT open question 2 (the
   `if(TARGET ggml-base AND NOT SAGUARO_ISA_FLOOR)` guard shape, or the F-9(b) consistency FATAL) before or with
   it.
2. **G3 - `tools/maya_bench.py` interleaved arms + `needle_bench.py`**: the speed row that would show the
   ggml-cpu flag change (REPORT 5.1) on the T4 side.
3. **A real `saguaro.py compile_engine` cycle** on a CUDA box (the full nvcc device-side build, link, `--help`
   smoke) and the **HIP half on a ROCm box** (no ROCm here; the HIP branch is verified by reading only - REPORT
   open question 5; the HIP CI job builds standalone and does not exercise the parent HIP branch, and the
   default-build nuance of REPORT 5.6 wants a HIP-CI decision when P1.5's Windows CI lands).
4. **The 16 qfn-only test registrations** (F-3): whether the qfn-specific `native_expert_parity_*` combinations
   and `iq_parity_fixtures` need a new home is a maintainer call; the G runs do not touch them.
5. **F-9(a)**: whether `maya_bench.py --compare` should stop forwarding `SAGUARO_PLE_FIXTURE_DIR` (the fix
   touches `maya_bench.py`'s pinned compare tests - outside this plan's scope).
6. **Belt-and-braces**: a CUDA 12.x box for the mixed-arch `61;86` configure (F-8 - the mechanism itself is
   verified, so this is optional).
7. Optional CPU-only cleanups: retire the dead ninja block with `:25-27` in one pass if the manager prefers the
   sweep over the keep (F-4), and the follow-up prose sweep listed under F-5.

## Rules checked

- No GPU: no CUDA/HIP test binary, no engine built or run, no `nvidia-smi`, no card touched - every check here is
  a text evaluation or a syntax check.
- Stayed inside the worktree: relative paths only, no `cd`, nothing read/listed/written outside it (the shared
  gitdir's exclude file was never opened directly - `git check-ignore` answered the one question it was needed
  for); no `/tmp`, no `/opt/llm` beyond the allowed interpreter, no other `/data/llm` folder.
- No sub-agents, no questions asked; unattended through to this report's commit.
- One commit per fix, `git add` by named path only (never `-A`), no `git stash`, no `pkill -f` / `pgrep -f`;
  no Co-Authored-By / Claude-Session / Assisted-by lines in any message.
- `serve/qfn_engine.py` not touched (the generator rule not engaged - no file under `engines/qfn/serve/`
  changed either); `saguaro.py` edited by hand as an ordinary source file (it is not the generated file).
- Only plan-conformant runs: none - the plan names no test module (see above).