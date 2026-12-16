# REVIEW-RESULT.md - review of `git diff 03991d8aa7..HEAD` (p1-bld1-deps, steps 1-4)

**Verdict: MERGE-WITH-NITS**

Reviewed against PLAN-p1-bld1-deps.md and REPORT-p1-bld1-deps.md. Four commits, one per step
(`28b22268a7`, `442cf62c93`, `a78359c52f`, `9357024322`), 17 files, +742/-60. No required item is
missing or deferred by the coder; no test was weakened or flipped; the report's claims re-check out
where I could re-check them (below). Three nits and one disclosed observation follow.

## Plan conformance (binding list)

1. **Every generated file produced by `add_custom_command` carries full DEPENDS on its generator AND
   its inputs, each listed with file:line before/after - DONE (commit `28b22268a7`).** The sweep is
   complete: an independent grep over the tree (excluding `scratch/`, build folders, `third_party/`,
   `ref/`) finds exactly the five sites the report names - CMakeLists.txt:1088 (maya_build_id),
   CMakeLists.txt:2838 and :2869 (`saguaro-qfn` aliases, `DEPENDS qfn_engine`, no file produced),
   engines/qfn/CMakeLists.txt:2525 and :2600 (the two mmq_tab loops). All three file-producing sites
   now carry generator + inputs on DEPENDS (CMakeLists.txt:1092; engines/qfn/CMakeLists.txt:2535-2536,
   :2610-2611). Before/after file:line are in REPORT §1. I re-verified independently: the new generator
   `engines/qfn/cmake/mmq_tab_instance.cmake` produces byte-identical output to the `configure_file(... @ONLY)`
   it replaces (template checked: its only placeholders are `@_strata_tab_cuh@` and `@_strata_tab_T@`,
   exactly the generator's substitution set - scratch/review-gen), and it is idempotent
   (ONLY_IF_DIFFERENT leaves the mtime untouched on a re-run, so an unchanged template recompiles
   nothing). The configure-time copies the coder additionally watched are in place:
   engines/qfn/CMakeLists.txt:2403-2405, strata_ggml_tq_overlay.cmake:61-83 and :166-167,
   tools/vision/CMakeLists.txt:110-113 (the patched-copy write it feeds is at :121-123).
2. **Ninja the generator of every setup build, Windows included - DONE (commit `442cf62c93`).** All
   eight cmake build sites in saguaro.py go through the one helper `ninja_defs()` (saguaro.py:3261):
   :2068, :3411, :3707, :3791, :3823, :5489, :10895, :14040. The only other `pick_cmake` uses
   (:2138, :2657) are version checks, not builds. The Windows run itself is owed to the manager
   (REPORT §6 item 3, disclosed) - the code paths (`.venv\Scripts\ninja.exe` fallback, `as_posix`)
   exist but this host is Linux.
3. **`tools/build/touch_each_input.py` - DONE (commit `a78359c52f`).** The tool exists (359 lines,
   stdlib only), deterministic (sorted inputs), `--limit N`, exit 0/1/2 as documented. Force-added
   past the ignore rule, verified: `git check-ignore --no-index` matches `.gitignore:14:build*/` on
   the path while the file is tracked (commit `a78359c52f`). I re-ran it on the existing
   `scratch/qfn-cpu` folder (CPU-side, `ninja -n` only): 36 inputs, 36 wired, 0 dangling, PASS,
   rc=0 - identical to the REPORT §4 paste.
4. **Run on the QFN target, CPU-side dry runs only, result pasted - DONE (commit `9357024322`).**
   REPORT §4 carries the paste; I reproduced the run myself with the same result (above).

Nothing missing; nothing the coder marked "deferred". (The trellis overlay's build-time conversion was
never a plan item - item 1 is scoped to `add_custom_command` sites - so REPORT open question 1 is not
a deferred required item; the coder went beyond item 1 and watched the configure-time copies too.)

## Tests

I ran all eleven modules the REPORT names, one at a time, house pattern (TMPDIR=scratch, the
`scratch/bin/nvidia-smi` exit-1 stub on PATH, `/opt/llm/saguaro/.venv/bin/python`). Every result
matches the REPORT's table exactly:

| Module | My run | REPORT |
|--------|--------|--------|
| `tools.test_setup_qfn` | 219 OK (1 skipped) | same |
| `tools.test_setup_clangcl` | 29 OK | same |
| `tools.test_maya_refresh_targets` | 3 OK | same |
| `tools.test_maya_metal` | 28 OK | same |
| `tools.test_maya_hip` | 65 OK | same |
| `tools.test_setup_qwen4` | 110 OK | same |
| `tools.test_update_cli` | 53 OK | same |
| `tools.test_build_py` | 19 OK | same |
| `tools.test_qfn_cmake` | 11 OK | same |
| `tools.test_setup_ling` | 37/38 - `test_model_step_checks_the_sha256` (tools/test_setup_ling.py:310) | same |
| `tools.test_rename_upstream` | 34/37 - the three RealTree checks | same |

The two failing modules are pre-existing, as claimed: the ling failure's root cause reproduces on
this host (two quick writes to one file get mtime_ns delta 0 - I measured it), and the sha256 path is
untouched by the diff (the module's only change is the venv_tool patch at tools/test_setup_ling.py:653);
the rename failures flag nine files (bench/card-138/ports.py, docs/*, include/maya/spec/suffix_drafter.hpp,
src/ds4/ds4_arch_defaults.cpp, tools/qwen4/engram_check.py, engines/qfn/tests/prefill/tuning_header_arch_family_test.cpp)
none of which is in the diff's file set. No test changed from "answered" to "refused/fails"; the test
edits are additive fake-ninja patches, and the two existing `"-G", "Ninja"` assertions
(tools/test_maya_metal.py:232, tools/test_maya_hip.py:1007) still pin the success lines and pass.

## Other brief checks

- **Correctness.** One worry I resolved by measurement: whether `add_custom_target` with DEPENDS +
  BYPRODUCTS lets ninja skip the edge (which would stale the build id after a git commit, since a new
  commit is not a file the graph watches). It does not - a custom target's COMMAND runs at every build
  (mini-project scratch/review-maya-bid: the generator ran on both builds), and build_id.cmake /
  mmq_tab_instance.cmake's ONLY_IF_DIFFERENT keeps the header's mtime stable, so only the consumer
  recompiles when the content really moved. CMakeLists.txt:1081-1083's comment is accurate.
- **Feature OFF unchanged.** The mmq_tab loops sit inside the SAGUARO_MMQ_TAB guard
  (engines/qfn/CMakeLists.txt:2511+), the overlay copies inside SAGUARO_TQ_OVERLAY_OK (:2397+); the
  added lines are watch-only (CMAKE_CONFIGURE_DEPENDS) or DEPENDS on an always-running target. No
  runtime or server code is touched: `serve/qfn_engine.py` has zero diff against the branch point
  (verified), and tools/saguaro/extract_qfn_engine.py is untouched.
- **Locks / threads / stdout.** No concurrency in the diff; the tool is single-threaded, sequential,
  `flush=True` prints (tools/build/touch_each_input.py:302-349). N/A otherwise.
- **Tests really exercise the change.** Yes: the compile lines run with a fake ninja in every patched
  module, the generator output was re-verified byte-identical and idempotent, the tool's real-folder
  run reproduced, and the maya_build_id always-runs behaviour reproduced (above).
- **No paths outside the repo, no secrets.** The diff is 17 repo files. The tool touches only files
  under ROOT (tools/build/touch_each_input.py:286-289) and restores atime/mtime in a `finally`
  (:321-326). `ninja_defs` points at the repo's own `.venv` (saguaro.py:3269).
- **Commits.** Four, one per step, named paths only; no Co-Authored-By / Claude-Session / Assisted-by
  lines (verified over the range).

## Findings by severity

### Nits

1. **Ordering inconsistency around `fresh_qfn_build`** - saguaro.py:3791 calls `ninja_defs(out)`
   *before* `fresh_qfn_build(out)` (:3794), while compile_vision_qfn calls `fresh_qfn_build(QFN_VBUILD)`
   (:10892) *before* `ninja_defs(QFN_VBUILD)` (:10895). A build-metal/qfn folder carrying a stale
   pre-rename cache configured with a non-Ninja generator would be refused by `ninja_defs`
   (saguaro.py:3273-3276) before `fresh_qfn_build`'s auto-drop could fire. Both paths stop with a fix
   message, so this is safe, just inconsistent - the vision order is the friendlier one.
2. **The new refusal path is untested** - `ninja_defs`'s "folder configured with another generator"
   refusal (saguaro.py:3273-3276) has no test: every test that patches `cached_generator` pins it to
   `None` (e.g. tools/test_setup_clangcl.py:118, tools/test_setup_qfn.py:637). The success lines are
   pinned (the two `"-G", "Ninja"` assertions); the refusal message is not.
3. **Missing trailing newline** - engines/qfn/cmake/mmq_tab_instance.cmake ends without one
   (cosmetic).

### Observation (disclosed by the coder, not blocking)

4. **The blind-mode verdict is a membership tautology on glob folders** -
   tools/build/touch_each_input.py:335 (`verdict, how = f in test, ...`) can never be False: `names`
   is a subset of `test` by construction. On a folder carrying CMake's CONFIGURE_DEPENDS machinery -
   always for engines/qfn - the nightly therefore checks graph membership, not a per-input
   "touch it, ninja -n says rebuild"; the per-input dry-run verdict is only exercised on the four
   glob-free controls (REPORT §3). The report discloses this precisely (measured cmake 3.31.6 +
   ninja 1.12.1 behaviour; the verdict line says "wired", never overclaiming "rebuild"), the plan's
   item 4 was scoped to CPU-side dry runs and is pasted, and the parity-run alternative is left to
   the manager as open question 3. Item 3's contract is met where `ninja -n` can speak; on glob
   folders the limitation is structural, not a coder choice.

## GPU tests owed to the manager (not run here - none touched)

From REPORT §6, re-listed: (1) the real `strata` / `saguaro_kq` / `saguaro_kq_tab`
`touch_each_input.py` run on a machine with nvcc and the pinned llama.cpp - that is the run which
exercises the thirteen mmq-tab generator edges and the overlay's copied inputs; (2) a CUDA-on
configure of the edited engines/qfn/CMakeLists.txt; (3) a Windows run of the step-2 lines
(`.venv\Scripts\ninja.exe` fallback, `-DCMAKE_MAKE_PROGRAM` quoting). No CUDA/HIP test binary, no
engine, no real `nvidia-smi` was built or run in this review; every run above was CPU-side
(`ninja -n` dry runs, unit tests with the exit-1 stub on PATH).

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md and tools/review_lint.py are not present in this worktree).