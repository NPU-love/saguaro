# REVIEW-RESULT.md - second-pass review of `git diff e92ac95a97af5355bd5fc1f65e724b099a14895a..HEAD` (p1-one-cmake) against PLAN-p1-one-cmake.md / REPORT-p1-one-cmake.md

MERGE-WITH-NITS

The first pass of this review (`934ef00300`) was FIX-FIRST on one binding clause: the migration turned
`tools/test_qfn_cmake.py:28-29` from passing to failing and the coder deferred the fix (REPORT open question 1).
That deferral is now fixed as that review prescribed - `370771e066` retires the two ExternalProject-mechanism pins
and sweeps the stale docstring, keeping every assertion the re-checked list said must stay (all re-verified below).
The remaining fix commits are comments/docs/one spelling (`f329281846` F-5, `38f3f15d57` F-6, `33fc15fa99` F-7) and
`fccfb5f663` maps every finding in FIX-REPORT.md. I re-verified the migration's headline claims independently (this
pass, not on the first pass's word alone) and found no correctness bug beyond the disclosed, gated F-2/F-3. No plan
item is missing or coder-deferred; what remains is the manager's: the retired pins (flagged below per the brief's
clause), the F-2 decision with G1, the 16 registrations' home, and the GPU runs. Two new nits, neither blocking.

Range reviewed: 9 commits (`47ab908bcd` step 1, `715edea2bc` the HIP comment, `cb8e64a7bc` the report,
`934ef00300` the first review, `370771e066`/`f329281846`/`38f3f15d57`/`33fc15fa99` the fixes, `fccfb5f663` the
FIX-REPORT), 12 files, +1313/-356. Code/config files: `CMakeLists.txt`, `engines/qfn/CMakeLists.txt`,
`engines/qfn/cmake/strata_ggml_tq_overlay.cmake`, `.github/workflows/windows.yml`, `saguaro.py`, `tools/build.py`,
`tools/build_stamp.py`, `tools/qfn/build.sh`, `tools/test_qfn_cmake.py`; process files: `REPORT-p1-one-cmake.md`,
`REVIEW-RESULT.md`, `FIX-REPORT.md`. `serve/qfn_engine.py` and everything under `serve/` untouched (the generator
rule is not engaged). Working tree clean at review time.

## Disposition of the first review's findings (re-verified, not taken on report)

- **F-1 (the FIX-FIRST trigger) - FIXED, `370771e066`.** `tools/test_qfn_cmake.py:28-29` retired, replaced by a
  comment recording where the two counts went (`:32-34`); the module docstring swept (`:1-17`). Re-verified by
  direct text evaluation: the two retired strings count 0 in `CMakeLists.txt`; the three remaining pins of
  `test_the_sub_build_gets_a_ninja` hold (`:29` assertNotIn 0, `:30`/`:31` assertIn 1 each); the whole
  `test_the_host_compiler_goes_to_the_sub_build_on_every_arch_list` holds (counts 1/0/1, order `:2785` < `:2807`);
  the `QfnArchList` slice (`  set(_qfn_gen Ninja)` `:2748` to `  if(_qfn_gen MATCHES "Makefiles")` `:2817`) is
  **byte-identical to the base** (diffed both extractions) - the arch-filter behaviour the class exercises under
  `cmake -P` cannot have drifted; the file parses. `test_setup_qfn.py:660-671` and
  `test_setup_clangcl.py:186-241`'s pins are text-based (whole-file `read_text` + assertIn/count - line shifts
  cannot break them) and all hold against the current files (re-counted: `if(_qfn_old AND NOT _qfn_new)` 1,
  `SAGUARO_PRE75_BUILD` >=1, the three `SAGUARO_QFN_ISA_FLOOR` pins 1 each, the branch slice's
  `-DCMAKE_C(_XX)_COMPILER` counts 1/1, forwarding order 50 < 55, `${_qfn_extra}` present).
- **F-2 (the shared ggml-cpu loses the ISA floor in cross-built P40 shapes) - unchanged, the manager's call, as
  the first review ruled.** Not a plan-item violation: disclosed to the letter (REPORT 4.1/5.1, open question 2)
  and gated by the plan's own structure - `ref/PLAN-migration.md:125-126`: "Gate: **G1 + G3**, not G0, because the
  flags change". Re-verified the mechanism: the `if(TARGET ggml-base)` guard at `engines/qfn/CMakeLists.txt:2319`
  serves the top's ggml in-parent; the floor still reaches this tree's own kernels. G1 on a cross-built P40 engine
  is the run that shows it; the `if(TARGET ggml-base AND NOT SAGUARO_ISA_FLOOR)` guard shape is the manager's
  decision before or with that run.
- **F-3 (the ctest surface moved: 16 qfn-only registrations left, 20 yielded names) - unchanged, a maintainer
  call.** Re-verified from the configure artifacts: top ctest 65 tests, **identical set** before/after (diffed
  both `CTestTestfile.cmake` extractions); `qfn/` descends with 258; the yield guards are `if(NOT TARGET ...)` +
  the `_own` flags (sampled `engines/qfn/CMakeLists.txt:1660-1683` and the guard list); the old world's
  `cfg-old-parent/build.ninja` still carries 38 `qfn_engine` references (the ExternalProject world is real).
  No CI job loses coverage (`tests.yml`'s cpu-ctest configures without `SAGUARO_QFN`, the HIP job builds
  standalone via `tools/qfn/build_hip.sh`).
- **F-4 (the dead ninja-finding block) - resolved by keeping, within the first review's offered endings.**
  `CMakeLists.txt:2725-2742` is computed and read by nothing (re-verified: `_qfn_make`'s only occurrences are the
  block's own sets), kept because `tools/test_qfn_cmake.py:30-31` pin its text and F-1's re-checked list forbade
  sweeping `:25-27` (now `:29-31`). The FIX-REPORT notes the one inconsistency in the first review (its commit
  message said "sweep", its body allowed either) and offers the sweep as one consistent follow-up - correct, and
  see N-1 below for what that sweep should also take.
- **F-5 (stale ExternalProject prose) - FIXED, `f329281846`.** All six listed spots plus the two extra `saguaro.py`
  docstrings. Re-verified comments-only: every changed line in the commit is a `#` comment or a docstring
  continuation (checked hunk by hunk, including the three `saguaro.py` hunks at `:3363`/`:3466`/`:7760`);
  `saguaro.py`/`tools/build.py`/`tools/build_stamp.py` parse, `tools/qfn/build.sh` passes `bash -n`,
  `windows.yml` parses as yaml (re-run myself). The follow-up sweep list (test modules' own prose) is honest -
  those sit inside files whose pins the suite holds, so a dedicated pass is right.
- **F-6 (the report's Metal claim) - FIXED, `38f3f15d57`.** The sentence now names the two callers that exist and
  says the Metal project adds ggml directly. Re-verified: `engines/qfn/metal/CMakeLists.txt` does not include
  `cmake/strata_ggml_tq_overlay.cmake`; the callers are `engines/qfn/CMakeLists.txt:2516` and
  `engines/qfn/cmake/ggml_tq_overlay_test.cmake:7`. I also re-proved the semantics myself (my own probe, not the
  first review's): a function defined in `scratch/review2/probe/a/inc.cmake` and called from `b/main.cmake`
  reports `a/` as `CMAKE_CURRENT_FUNCTION_LIST_DIR`, so `_tq` (`strata_ggml_tq_overlay.cmake:22`) resolves to
  `engines/qfn/third_party/ggml-tq` from every caller - and the three overlay sources exist there
  (`iq1m-mmq-tiles.cuh`, `tq.cuh`, `tq-mmq-tiles.cuh`).
- **F-7 (the test OUT spelling) - FIXED, `33fc15fa99`.** Now `${CMAKE_CURRENT_BINARY_DIR}/ggml-tq-overlay-test`
  (`engines/qfn/CMakeLists.txt:2528`). Re-verified harmless: nothing else in the tree references
  `ggml-tq-overlay-test` (grepped all test modules, cmake, sh, yml), the test script
  `file(REMOVE_RECURSE "${OUT}")`s and regenerates it every run (`ggml_tq_overlay_test.cmake:7`), and the two
  remaining `${CMAKE_BINARY_DIR}` uses (`:2359`/`:2370`) are the standalone guard's else branch, where
  `CMAKE_BINARY_DIR` is this tree's own folder (verified by reading the block at `:2326-2372`).
- **F-8 (the arch pass-through's divergent case) / F-9 (the shared cache's surface) - unchanged, observations for
  the manager, as filed.** The mechanism stays verified (first review's probe + my re-proof of F-6's semantics +
  the byte-identical `QfnArchList` slice pinning the filter logic); F-9(a)'s fixture-dir forwarding and F-9(b)'s
  unreachable-in-tree inconsistency are listed in the FIX-REPORT for the manager. No action owed in this change.

## The retired pins, for the manager (the brief's clause, discharged here)

The brief: "A test changed from 'answered' to 'refused/fails', or any weakened assertion, is FIX-FIRST and goes to
the manager." The migration did turn `test_qfn_cmake.py:28-29` from passing to failing - that was the first
review's FIX-FIRST trigger - and the fix retired those two assertions. I judge the retirement **not** a weakening
in the clause's sense, and flag it here so the manager sees it: the two pins asserted the *existence* of
ExternalProject machinery (`${_qfn_make_arg}`, the HIP `CMAKE_ARGS` string) that plan item 1 ordered removed -
they count 0 by design and can never pass again after this plan; keeping them would redden CI forever, against
plan item 2. What the migration must not do - and did not do - is silence coverage of behaviour that survives:
every other assertion in the module and in the two neighbouring modules stands and was re-verified to hold above,
the arch-filter slice is byte-identical, and the fix is exactly the one the first review prescribed ("retire
`:28-29` ... in this change"). VER-3 (ref/SPEC-saguaro.md:290, the spec lock) is not engaged: the module carries
no `@rule` marker (grepped) and is no DECIDED rule's test; ref/DECISIONS.md carries no P1.3 entry, nor does one
exist for a source-text pin retirement. The manager closes the loop with the CI line:
`python -m unittest discover -s tools -p "test_*.py"` (`.github/workflows/tests.yml:109-110`, CPU-only).

## New findings

### N-1 (nit): the migration left `_qfn_build` dangling - dead, and unpinned

`CMakeLists.txt:2796` and `:2818` still `set(_qfn_build ...)` - at the base those were read as the ExternalProject's
`BUILD_COMMAND` (`47ab908bcd^`'s `:2835`; the HIP branch had its own at `:2868`), and the add_subdirectory
replacement removed both reads, so the two sets (and the `if(_qfn_gen MATCHES "Makefiles")` branch at `:2817-2819`
that only recomputes it) are dead: `_qfn_build`'s only occurrences in the tree are the two sets (verified by
grep; no test module references it). Same class as F-4's kept ninja block, but unlike that one it pins nothing -
it could go today, or ride along with the F-4 sweep if the manager prefers the sweep (then: delete `:2725-2742`,
retire the test's `:30-31` ninja-finding pins with it - `:29` may stay - and delete `:2796`, `:2817-2819`, one
consistent pass, CPU-only). Cosmetic; not a plan violation - the plan requires no dead-code sweep, and the first
review's F-4 established that keeping dead-but-pinned blocks is acceptable.

### N-2 (observation): nothing pins the new in-parent mechanism itself

The migration's new machinery - the `add_subdirectory(engines/qfn ...)` calls (`CMakeLists.txt:2846`/`:2867`), the
marker sets (`:2831-2840`, `:2859-2866`), the `foreach` that splits `_qfn_tests`/`_qfn_isa`/`_qfn_extra` into
variables (`:2841-2845`), the `saguaro-qfn` targets (`:2847`/`:2868`) - fails no test module if a later edit drops
or breaks it; the surviving pins cover the arch filter and the compiler forwarding, not the join itself. The
plan's item-3 CPU check exercised it at configure level (I re-verified its numbers from the artifacts: 436 old TUs
/ 416 new / 20 old-only each with its top counterpart / 0 new-only / 416 differing by the two inert defines only,
`scratch/p1-one-cmake/ccdiff-final.txt`), and the plan names no test module, so nothing is owed here - but P1
item 7's "the ~45 source-text tests become behaviour tests" (ref/PLAN-migration.md:135) is the natural home for a
join-level pin. Listed for the manager's follow-up, not for this change.

## Plan conformance (PLAN-p1-one-cmake.md - every numbered item; no PLAN-UPDATE or RCA is named as binding)

| item | state | where |
| --- | --- | --- |
| 1. Replace the ExternalProject include (CMakeLists.txt ~2811, ~2845) with add_subdirectory, replicating every flag, define and arch list exactly | done - `47ab908bcd`; both branches: `CMakeLists.txt:2846` (CUDA) / `:2867` (HIP), `EXCLUDE_FROM_ALL`, `saguaro-qfn` targets `:2847`/`:2868`; the per-argument old-vs-new table (REPORT section 3) re-derived against `47ab908bcd^` by the first review and its conclusion re-verified here from the CPU-check artifacts (416/416 shared TUs differ only by the two inert defines) | this pass: branch reads + `ccdiff-final.txt` recount |
| 1. List old vs new per target | done - REPORT section 3: the same three targets (`strata` -> `saguaro-qfn`, `saguaro_kq`, `saguaro_kq_tab`), the same output paths `<build>/qfn/` | first review verified `cfg-new/build.ninja`; `qfn_exe()`/`tools/release_gate.py` resolution unchanged |
| 2. No behaviour change: same targets, outputs, install paths; saguaro.sh --setup/--update build paths keep working | done - nothing installed in either world; `compile_engine`/`compile_engine_hip`/`fresh_qfn_build`/`stamp_clean_rebuild` unchanged and still fitting the one-CMake layout (first review read them; the F-5 commit touched only a comment in `saguaro.py`, re-verified hunk by hunk); the deviations that remain are the disclosed, gated ones - F-2, F-3, the HIP default-build nuance (REPORT 5.6, comment corrected in `715edea2bc`) | this pass: F-5 hunks + REPORT sections 3/5 |
| 3. CPU check: configure both ways in a scratch build dir, dump compile_commands.json, diff the flags per TU | done - no commit needed (verification only); three configures under `scratch/p1-one-cmake/`, none built, none run on a device; headline numbers re-verified from the artifacts this pass (436/416/20/0, the one difference class, top 65-test set identical, `qfn/` 258) | `scratch/p1-one-cmake/ccdiff-final.txt` + both CTestTestfiles (recounted) |
| 4. REPORT maps 1-3 + "Plan conformance" + "Rules checked" | done - `cb8e64a7bc`; sections 6/7 present; the one inaccurate sentence (F-6) corrected in `38f3f15d57` and re-verified | REPORT sections 6/7 read this pass |
| 4. Gate later G1 + G3 (card, manager). No GPU. | the plan's own deferral ("later", "card, manager"), honoured: REPORT section 8 + FIX-REPORT list the owed runs; nothing in the whole range ran on a card (all configures compile-free; this review ran none either) | REPORT 8, FIX-REPORT "GPU work owed" |

No required item is missing; the coder's only deferral inside the plan's scope (F-1's test retirement) is fixed
(`370771e066`). The G1+G3 deferral is the plan's, not the coder's - every row above says done or the plan's own
deferral; none says missing.

## The brief's checks

- **Correctness bugs**: none found beyond the disclosed, gated F-2/F-3 and the two new nits. Re-verified this
  pass: the top-level diff's three hunks all sit inside or above the QFN region (the first is comments above
  `option(SAGUARO_QFN ... OFF)` at `:2722`); the yield guards are `if(NOT TARGET ...)` + `_own` flags
  (sampled); the in-parent marker block (`engines/qfn/CMakeLists.txt:23-30`) is scoped to the subdirectory and a
  no-op standalone (markers unset); the overlay path resolves from every caller (my probe); the F-7 OUT is a
  regenerated scratch folder. The first review's deeper checks (collision names, install absence, Metal/standalone
  no-ops) stand - the diff has not moved since.
- **Feature OFF unchanged**: every behavioural change sits inside `if(SAGUARO_QFN)` (`CMakeLists.txt:2725`),
  `if(SAGUARO_QFN AND MAYA_ENABLE_CUDA)` (`:2743`) / `elseif(SAGUARO_QFN AND MAYA_ENABLE_HIP)` (`:2848`); the
  option defaults OFF (`:2722`); `engines/qfn/CMakeLists.txt` is reached in-parent only through the guarded
  `add_subdirectory`, and standalone/Metal builds see the markers unset and the `if(TARGET ggml-base)` guard
  false (this tree's own ggml with its flags, `:2326-2372`). `tests.yml`'s cpu-ctest job configures without
  `SAGUARO_QFN` and is byte-identical in behaviour. The fix commits change no build behaviour at all (comments,
  docstrings, two retired test assertions, one scratch-path spelling - verified hunk by hunk).
- **Locks / threads / stdout interleaving**: n/a - the diff is build-system, comments, docs and one test module;
  no runtime code changed (`saguaro.py`'s hunks are comments/docstrings, verified).
- **Generated file**: `serve/qfn_engine.py` is not in the diff; nothing under `serve/` or `engines/qfn/serve/`
  changed. The generator rule is not engaged.
- **Tests that really exercise the change**: the plan names no test module and none was run (correct, and this
  review ran none either). The change's exercise is the item-3 CPU check (numbers re-verified above) plus the
  surviving pins, all re-verified to hold; the two retired pins are flagged for the manager above; the
  join-level gap is N-2.
- **No paths outside the repo, no secrets**: the diff introduces no absolute path in code (all `${CMAKE_*}`- or
  repo-relative); scanned every added line for `/data`, `/tmp`, `/opt`, `/home`, `C:\`, secret-like words - the
  only hits are prose in the two report files (and the pre-existing FetchContent git URLs, unchanged). The
  artifacts' absolute paths live under `scratch/` (gitignored, inside the worktree). No secrets.
- **Commit hygiene**: nine commits, named paths only (each fix commit's stat re-checked: one file or a small
  named set; the report files via `git add -f` past the shared exclude - the house way, and all three are tracked
  at HEAD); no attribution lines (all nine messages checked); one commit per finding in the fix pass, as
  FIX-REPORT.md states.

## GPU work owed to the manager (nothing in this review or the change ran on a card)

1. **G1 - `tools/card_tests/p40_repeatability.py` + report** (the plan's gate): on a cross-built P40 engine this
   is the run that answers F-2 - and the manager should decide REPORT open question 2 (the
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
6. The CI suite line that F-1 was reddening: `python -m unittest discover -s tools -p "test_*.py"`
   (`.github/workflows/tests.yml:109-110`) - CPU-only; `tools/test_qfn_cmake.py` should pass end to end now (its
   text pins all verified by hand above).
7. Belt-and-braces: a CUDA 12.x box for the mixed-arch `61;86` configure (F-8 - the mechanism itself is verified,
   so this is optional).
8. Optional CPU-only cleanups: the F-4 sweep (dead ninja block + `:30-31` pins + N-1's `_qfn_build`, one pass)
   and the F-5 follow-up prose sweep listed in FIX-REPORT.md.

## Rules checked

Rules checked: BLD-2, BLD-3 (ref/SPEC-saguaro.md:271-272 - re-verified by reading: the tree-stamp and
clean-rebuild machinery (`tools/build_stamp.py`, `saguaro.py:4108+`) is untouched and still fits the one-CMake
layout; the fix commits change `engines/qfn/CMakeLists.txt`, a stamp input, so `--update` clean-rebuilds the
engine once more, by design - FIX-REPORT's note on this is accurate). VER-3 considered and not engaged (the
retired pins are no DECIDED rule's test - no `@rule` marker, reasoned above). PERF-8 not engaged (no gate number
produced). `tools/review_lint.py` and the brief's `plans/arch-next/SPEC-saguaro.md` are absent from this worktree
(re-verified; the SPEC lives at `ref/SPEC-saguaro.md`, cited above), so the lint could not be run - the line
above is the required field.

## How this review was run

Read-only on the product tree: the only file written is this one (plus probes under `scratch/review2/` -
gitignored). CPU-only throughout: no CUDA/HIP test binary, no engine built or run, no `nvidia-smi`, no card
touched; the only executable ran was `cmake -P` on a trivial host-script probe (the `CMAKE_CURRENT_FUNCTION_LIST_DIR`
re-proof) plus `ast.parse`/`bash -n`/`yaml.safe_load` syntax checks. No test module was run (the plan names none;
the brief limits runs to plan-named modules) - every pass/fail call above is a text assertion I evaluated
directly. No sub-agents, no questions asked, relative paths only, no `cd`, no `git stash`, no `git add -A`, no
attribution lines; REVIEW-RESULT.md the only file written and committed.