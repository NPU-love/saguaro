# REPORT-p1-bld1-deps - P1 item 12 (BLD-1 / S-17, ARCH 14.1)

PLAN-p1-bld1-deps.md, items 1-4, on branch `saguaro/q1-p1-bld1-deps`. One commit per step, named paths only:
step 1 `28b22268a7` (generated files carry their generator and inputs), step 2 `442cf62c93` (Ninja is the
generator of every setup build), step 3 `a78359c52f` (`tools/build/touch_each_input.py`), step 4 this report
(the QFN CPU-side run, pasted in section 4). No GPU was touched: no CUDA or HIP test binary, no engine, no real
`nvidia-smi` (the test modules ran against the `scratch/bin/nvidia-smi` exit-1 stub); the tool's runs are
`ninja -n` dry runs - no compiler runs at all.

## 1. Every generated file carries its generator AND its inputs (plan item 1)

The sweep: `add_custom_command` / `add_custom_target` over the tree (excluding `scratch/`, build folders,
`third_party/`, `ref/`) finds five sites - CMakeLists.txt:1088 (maya_build_id), CMakeLists.txt:2838 and :2869
(the `saguaro-qfn` aliases, `DEPENDS qfn_engine`, no file produced), engines/qfn/CMakeLists.txt:2525 and :2600
(the two mmq_tab loops). All three file-producing sites are fixed below; the configure-time copies that compile
into the engine - the same stale-object class, found by the same sweep - are tracked too. "Before" line numbers
are at the step-1 parent `03991d8aa7`; "after" at HEAD.

| # | Generated file | Before | After | Verified |
|---|----------------|--------|-------|----------|
| 1 | `generated/maya_build_id.h` (top project) | CMakeLists.txt:1076-1082: `add_custom_target(maya_build_id)` with COMMAND only - the graph recorded neither the generator nor the inputs it reads | CMakeLists.txt:1076-1095, `DEPENDS` at :1092: `cmake/build_id.cmake` (the generator) + `BUILD_ID` and `VERSION` when present - the two files the generator reads when no id is given. The target still runs at every build (a commit since the last build is seen without configuring again); `build_id.cmake`'s ONLY_IF_DIFFERENT keeps `ds4_main.cpp` recompiling only when the id really moved | mini-project: the header is written (the tree's commit + dirty, the release from VERSION), the stamp edge lists the generator and VERSION, touching VERSION re-runs it |
| 2-10 | `mmq_tab/mmq-tab-<t>.cu`, 9 native types | engines/qfn/CMakeLists.txt:2515: `configure_file(src/prefill/mmq_tab_instance.cu.in ... @ONLY)` - configure time, watching nothing: an edit to the template left the instances, and the objects compiled from them, stale until the next configure (12-15's class) | engines/qfn/CMakeLists.txt:2525-2538: `add_custom_command(OUTPUT ... DEPENDS)` on the template `src/prefill/mmq_tab_instance.cu.in` AND the generator `cmake/mmq_tab_instance.cmake` (new, 18 lines: substitutes `@_strata_tab_cuh@` / `@_strata_tab_T@`, ONLY_IF_DIFFERENT) - generated at build time | output byte-identical to the `configure_file` it replaces for all nine types; idempotent (re-running leaves the mtime, so an unchanged template recompiles nothing); a mini-project reproducing the loops: touching the template re-runs the generator edge |
| 11-13 | `mmq_tab_kq/mmq-tab-<t>.cu`, 4 K-quant types | engines/qfn/CMakeLists.txt:2578: same `configure_file` | engines/qfn/CMakeLists.txt:2600-2613: same `add_custom_command` with the same two DEPENDS | as above, for the four K-quant types |
| 14-15 | overlay copies `ggml-common-tq.h`, `tq_lut_i8.cuh` | engines/qfn/CMakeLists.txt:2398-2399: `configure_file(... COPYONLY)` - untracked | engines/qfn/CMakeLists.txt:2400-2405: both sources on `CMAKE_CONFIGURE_DEPENDS` (the overlay script's own `_tq_read` pattern) - an edit re-runs the configure that copies them | the QFN project configures with the entries on the directory property |
| 16 | trellis overlay's copied pinned tree (`ggml-cuda` headers, `quantize.cu`, `vendors/`, include headers, `tq.cuh`, `iq1m-mmq-tiles.cuh`) | engines/qfn/cmake/strata_ggml_tq_overlay.cmake:61,70: `file(GLOB)` without CONFIGURE_DEPENDS (files added to or removed from the pinned tree unnoticed), the copied files themselves unwatched | engines/qfn/cmake/strata_ggml_tq_overlay.cmake:61-83: CONFIGURE_DEPENDS globs (:64 `*.cuh`/`*.h`, :73 `vendors/*`, :79 include `*.h`) + per-file `CMAKE_CONFIGURE_DEPENDS` (:68, :71 `quantize.cu`, :76, :83), :158 `iq1m-mmq-tiles.cuh`, :167 `tq.cuh` | the function runs to completion over a fake pinned tree with all eleven copied inputs on the RERUN_CMAKE edge |
| 17 | vision tool's pinned `clip.cpp` copy | engines/qfn/tools/vision/CMakeLists.txt:109-118: `file(READ)` of `${LLAMA_DIR}/tools/mtmd/clip.cpp` + WRITE of the patched copy at configure time, watching nothing | engines/qfn/tools/vision/CMakeLists.txt:110-113: the pin's source on `CMAKE_CONFIGURE_DEPENDS` - a changed pin re-runs the copy that swaps into mtmd's sources | the CMakeLists configures over a fake LLAMA_DIR |

Already tracked, untouched: the top project's `.strata-stamp` block (CMakeLists.txt:2515-2537) reads the stamp
and re-copies when it does not match. The overlay itself stays configure-time - its on/off decision and the
signature probe drive `strata_mmq`'s target wiring, and a build-time rewrite owes a CUDA machine and the pinned
tree to verify (open question 1) - but every input it copies is now watched, so the stale copy cannot survive
an edit.

## 2. Ninja is the generator of every setup build, Windows included (plan item 2)

One helper: `saguaro.py:3261` `ninja_defs(bdir)` - the repo `.venv`'s ninja first (`venv_tool("ninja")`, the
setup's step 3 pip-installs it), else the PATH's; `fail()` naming the folder when neither is there; `fail()`
naming the folder when its cached generator is not Ninja (`cached_generator()`, saguaro.py:3254, now takes the
folder as its argument for this); returns `["-G", "Ninja", "-DCMAKE_MAKE_PROGRAM=<the ninja, forward slashes
as the Windows sites have always passed them>"]`. All eight cmake call sites go through it:

| Site | saguaro.py | Before |
|------|-----------|--------|
| `compile_engine_intel` | :2068 | already always Ninja - now through the same helper, one refusal message |
| `compile_engine` (the CUDA/QFN line) | :3411 | a PC without a ninja found silently fell back to the Visual Studio / Makefiles generator - and so did a Windows one |
| `compile_engine_hip` | :3707 | Windows has always been Ninja (`tools\hip\build_maya_windows.bat`, #54); the Linux HIP build was on the default Makefiles |
| `compile_engine_metal_qfn` | :3791 | conditional on a ninja being found |
| `compile_engine_metal` | :3823 | conditional on a ninja being found |
| `compile_vision` | :5489 | conditional on a ninja being found |
| `compile_vision_qfn` | :10895 | conditional on a ninja being found |
| `ik2_metal_build_step` | :14040 | conditional on a ninja being found |

A build folder configured with another generator cannot take the line (CMake refuses a second generator in one
folder): the folder is named and the run stops with the fix (delete it - the engine compiles from scratch); the
folder holds the engine the server starts, so it is never deleted by the tool. The top CMakeLists'
`qfn_engine` ExternalProject keeps its own generator logic (Ninja by default, this build's generator on the
all-pre-Turing list): with saguaro.py always passing `-G Ninja` the outer build is Ninja and the sub-build
inherits it; a hand-configured outer build is outside this step's scope.

The eight test modules that pin these lines follow (named paths in the step-2 commit): `tools/test_setup_qfn.py`
(4 tests), `tools/test_setup_clangcl.py` (3), `tools/test_maya_refresh_targets.py` (2), `tools/test_maya_metal.py`
(2), `tools/test_setup_qwen4.py` (the venv_tool patch + the metal-QFN test pinning `cached_generator` to None),
`tools/test_update_cli.py`, `tools/test_setup_ling.py`, `tools/test_maya_hip.py`, `tools/test_build_py.py`
(`common()` gives the fake ninja to every backend's line).

## 3. `tools/build/touch_each_input.py` (plan item 3)

The nightly of the stale-object class: for each input of the engine target, touch it, run `ninja -n <targets>`
(a dry run - no compiler runs, no GPU is touched), and fail when the target would not rebuild. Deterministic
(sorted inputs), `--limit N` for a quick run, `--quiet`, exit 0 pass / 1 an input would not rebuild / 2 the
folder, a target or the build state is wrong. Stdlib only. Every touched file's times are put back to the
nanosecond (`finally`, KeyboardInterrupt included) - measured: `ninja` says no work to do after a full run.

**What an input is** - the build graph's own record of them: the direct and implicit inputs of every edge
feeding the target (`ninja -t query`; OBJECT_DEPENDS lands in the implicit `|` section and, measured, does
trigger the rebuild; order-only `||` inputs are left out because ninja does not rebuild on those), plus the
headers the compiler's depfile recorded (`.ninja_deps`, via one `ninja -t deps` dump). A generated dep brings in
its generator edge's own DEPENDS - the template and the generator script - through a provenance pass, so item 1's
wiring is what the nightly checks when it touches `mmq-tab-*.cu`'s template or `cmake/build_id.cmake`. Out: the
target's own artifacts (COMPILER/LINKER outputs - touching one trivially "rebuilds"), the system and toolkit
headers (outside the repo), and the build system's own edges (phony, the re-run and verify-globs edges - CMake
watches those).

**The one caveat of this folder shape, measured** (cmake 3.31.6 + ninja 1.12.1): on a folder carrying CMake's
CONFIGURE_DEPENDS machinery - engines/qfn always does - `ninja -n` never gets past CMake's re-check / re-run
edge, whatever was touched. A clean glob folder shows only `[0/2] Re-checking globbed directories... [1/2]
Re-running CMake...` even though a real build would plan nothing; the stamp is older than build.ninja and `-n`
still plans the re-run (the always-dirty verify-globs phony keeps that edge planned, and `-n` reports it without
reaching the compile edges below); a pending re-configure on a plain folder masks the plan the same way. The
tool detects the blindness once, from the baseline dry run, and then answers from the recorded graph: an input of
the target's closure rebuilds under ninja's own mtime rule once touched, so membership is the answer - the
verdict line says *wired* instead of *rebuild* so the paste never overstates. A folder whose dry run speaks gets
the dry run's word per input.

**Two `ninja -t query` facts encoded**: a batch stops at the first string it does not know and silently drops
every section after it (rc=1) - so the provenance pass asks for each file on its own, both spellings (build.ninja
registers a generated node under the path CMake was given, the workdir-prefixed one, or both; the other spelling
answers "unknown target" at no cost) - and the walk's strings all come from the graph (a pure input is a known
node, measured), with a guard that dies loudly (exit 2) if a queried node ever answers no section, rather than
test a silently short set. A broken graph is caught too: a DEPENDS naming a file no rule produces makes
`ninja -n` fail (rc=1, the error on stderr) - the tool exits 2 with that error (verified with a control that
deletes a DEPENDS'd file after a successful build).

**What the tool catches and what it does not**: recorded inputs that do not rebuild (a DEPENDS that stops being
effective, a generator edge that stops firing), a broken graph (dangling inputs, exit 2), and - through the
provenance pass - item 1's generator/template wiring. It cannot catch an include the graph never records (12-15's
gap itself: the depfile missed it because the edge never saw it) - that is item 1's file:line review's job, and
on the GPU machine a clean-vs-incremental build parity run would be the net for it (open question 3).

**Verified on four scratch controls**, one per class (all in `scratch/`, all CPU-side):

| Control | Class | Result |
|---------|-------|--------|
| `scratch/ctl-objdep-b` | no glob + OBJECT_DEPENDS (implicit `|` input) | 2 inputs; touching the implicit source rebuilds (`ninja -n`: 2 edges) - PASS |
| `scratch/ctl-deplog-b` | depfile header | 3 inputs (2 sources + 1 header from `.ninja_deps`); touching the header rebuilds the object - PASS |
| `scratch/ctl-gen-b` | custom-command generator | 4 inputs - source, generated header, template, generator script; each touch re-runs the generating edge (`ninja -n`: 3 edges); 10 of 10 runs identical after the per-file query fix (the batched one flipped 2/4 with the set-iteration order) - PASS |
| `scratch/ctl-glob-b` | CONFIGURE_DEPENDS (blind) | 2 inputs; blindness detected from the baseline; graph verdict - PASS |
| error paths | - | unknown target exit 2 naming the target; unbuilt folder exit 2 naming the fix; `--limit 2` reports "2 inputs of 4"; a touched CMakeLists on a plain folder takes the blind fallback; dangling DEPENDS exit 2 with ninja's error |

`.gitignore`'s `build*/` rule (`.gitignore:14`) catches `tools/build/`, so the tool is force-added past it (the
house way, as with the review's REVIEW-RESULT.md); a `!tools/build/` negation is the cleaner fix and is left to
the manager (open question 2).

## 4. The QFN target, CPU-side (plan item 4)

This host has no nvcc and no pinned llama.cpp checkout, so the real `strata` (CUDA) target cannot be configured
here - the GPU-machine run is owed (section 6). CPU-side: `scratch/qfn-cpu`, a fresh Ninja configure of
`engines/qfn` (CUDA off, g++ 14.2.0), the five CPU targets built first (`strata_kernels_cpu`, `strata-plan`,
`strata-gguf`, `strata-dequant`, `strata_spec`; 18 edges, no GPU), then the tool - the full run, unedited:

```
touch_each_input: scratch/qfn-cpu - targets: strata_kernels_cpu, strata-plan, strata-gguf, strata-dequant, strata_spec
  36 inputs: 13 sources, 23 headers, 0 generated
  this folder's `ninja -n` is blind (it shows only CMake's re-check / re-run lines - the CONFIGURE_DEPENDS glob check, or a re-configure is pending): the verdict is the recorded graph - an input of the target's closure rebuilds under ninja's mtime rule once touched
  ok    engines/qfn/include/strata/artifact/dequant.hpp (graph: recorded input of the target's closure)
  ok    engines/qfn/include/strata/artifact/gguf_reader.hpp (graph: recorded input of the target's closure)
  ok    engines/qfn/include/strata/artifact/gguf_split.hpp (graph: recorded input of the target's closure)
  ok    engines/qfn/include/strata/artifact/model_family.hpp (graph: recorded input of the target's closure)
  ok    engines/qfn/include/strata/core/compiled_geo.hpp (graph: recorded input of the target's closure)
  ok    engines/qfn/include/strata/core/geometry.hpp (graph: recorded input of the target's closure)
  ok    engines/qfn/include/strata/core/progress.hpp (graph: recorded input of the target's closure)
  ok    engines/qfn/include/strata/kernels/cpu/expert.hpp (graph: recorded input of the target's closure)
  ok    engines/qfn/include/strata/kernels/cpu/expert_layout.hpp (graph: recorded input of the target's closure)
  ok    engines/qfn/include/strata/kernels/cpu/hadamard.hpp (graph: recorded input of the target's closure)
  ok    engines/qfn/include/strata/kernels/cpu/native_expert.hpp (graph: recorded input of the target's closure)
  ok    engines/qfn/include/strata/kernels/cpu/numa_pool.hpp (graph: recorded input of the target's closure)
  ok    engines/qfn/include/strata/kernels/cpu/pool.hpp (graph: recorded input of the target's closure)
  ok    engines/qfn/include/strata/kernels/cpu/pool_plan.hpp (graph: recorded input of the target's closure)
  ok    engines/qfn/include/strata/kernels/verify_kernels.hpp (graph: recorded input of the target's closure)
  ok    engines/qfn/include/strata/plan/plan.hpp (graph: recorded input of the target's closure)
  ok    engines/qfn/include/strata/platform/aux_cpus.hpp (graph: recorded input of the target's closure)
  ok    engines/qfn/include/strata/platform/thread_name.hpp (graph: recorded input of the target's closure)
  ok    engines/qfn/include/strata/spec/controller.hpp (graph: recorded input of the target's closure)
  ok    engines/qfn/include/strata/spec/draft_policy.hpp (graph: recorded input of the target's closure)
  ok    engines/qfn/include/strata/spec/draft_source.hpp (graph: recorded input of the target's closure)
  ok    engines/qfn/include/strata/spec/suffix_drafter.hpp (graph: recorded input of the target's closure)
  ok    engines/qfn/src/artifact/dequant.cpp (graph: recorded input of the target's closure)
  ok    engines/qfn/src/artifact/gguf_reader.cpp (graph: recorded input of the target's closure)
  ok    engines/qfn/src/kernels/cpu/expert.cpp (graph: recorded input of the target's closure)
  ok    engines/qfn/src/kernels/cpu/expert_layout.cpp (graph: recorded input of the target's closure)
  ok    engines/qfn/src/kernels/cpu/hadamard.cpp (graph: recorded input of the target's closure)
  ok    engines/qfn/src/kernels/cpu/pool.cpp (graph: recorded input of the target's closure)
  ok    engines/qfn/src/kernels/cpu/pool_affinity_linux.hpp (graph: recorded input of the target's closure)
  ok    engines/qfn/src/kernels/cpu/q2_avx2.cpp (graph: recorded input of the target's closure)
  ok    engines/qfn/src/kernels/cpu/q2_avx2_rows.inl (graph: recorded input of the target's closure)
  ok    engines/qfn/src/plan/plan_main.cpp (graph: recorded input of the target's closure)
  ok    engines/qfn/src/spec/controller.cpp (graph: recorded input of the target's closure)
  ok    engines/qfn/src/spec/draft_policy.cpp (graph: recorded input of the target's closure)
  ok    engines/qfn/src/spec/draft_source.cpp (graph: recorded input of the target's closure)
  ok    engines/qfn/src/spec/suffix_drafter.cpp (graph: recorded input of the target's closure)
touch_each_input: 36 input(s) tested, 36 wired to the target's closure, 0 dangling -> PASS
```

36 inputs - 13 sources, 23 headers (the depfile's record reaching the `.inl` and the platform headers, not just
the obvious ones), 0 generated (the CPU targets have no custom-command outputs; the mmq-tab generator edges and
the overlay inputs belong to the CUDA experts' closure, unexercisable on this host - they are what the GPU
machine's run will test). 0 dangling: every recorded input is wired to the closure. The folder is intact after
the run (`ninja`: no work to do). The `-n`-speaking verdict path is verified on the four controls (section 3);
this folder carries the glob machinery, so its verdict is the graph's - the measured property of `ninja -n` on
CONFIGURE_DEPENDS folders, not a tool choice.

## Rules checked

- No GPU: no CUDA or HIP test binary built or run, no engine started, no real `nvidia-smi` (the test modules ran
  with the `scratch/bin/nvidia-smi` exit-1 stub on PATH); the tool's runs are `ninja -n` dry runs - no compiler
  runs; the CPU target builds are g++ only.
- Stayed inside the worktree: every file read or written is under it (the one sanctioned exception:
  `/opt/llm/saguaro/.venv/bin/python`, the house interpreter); scratch only in `./scratch/`; nothing in `/tmp`,
  `/opt/llm`, or other `/data/llm` trees.
- Relative paths throughout (the sanctioned venv python excepted); no `cd` (one `cd` was refused by the guard and
  burned time - noted, not repeated); no `git stash`, no `pkill`/`pgrep -f`.
- No sub-agents; no questions asked (unattended run).
- Commits: one per step, `git add` with named paths only (never `-A`); step 3's file force-added past the shared
  exclude's `build*/` rule, the house way; no Co-Authored-By / Claude-Session / Assisted-by lines anywhere.
- Tests: only the plan's and the steps' relevant modules, one at a time, the house pattern
  (`TMPDIR=scratch`, the stub on PATH).
- `serve/qfn_engine.py` not edited by hand - zero diff against the branch point.

## Tests and results

House pattern, one module at a time, CPU-only with the stub (step 2's run; step 3 needed no test module - the
tool is verified on the controls and the real folder above):

| Module | Result |
|--------|--------|
| `tools.test_setup_qfn` | 219 OK (1 skipped) |
| `tools.test_setup_clangcl` | 29 OK |
| `tools.test_maya_refresh_targets` | 3 OK |
| `tools.test_maya_metal` | 28 OK |
| `tools.test_maya_hip` | 65 OK |
| `tools.test_setup_qwen4` | 110 OK |
| `tools.test_update_cli` | 53 OK |
| `tools.test_build_py` | 19 OK |
| `tools.test_qfn_cmake` | 11 OK |
| `tools.test_setup_ling` | 37 of 38 - `test_model_step_checks_the_sha256` fails, pre-existing and unrelated: `sha256_checked` remembers a file by size and mtime_ns, this host's filesystem gives two quick writes the same mtime_ns (delta 0 ns measured), so the remembered sha answers for the rewritten file; the code path is untouched by these steps, zero overlap in the diffs |
| `tools.test_rename_upstream` | 34 of 37 - the three RealTree checks fail, pre-existing: the identical `CHECK FAILED: 9 file(s) would change` + `MAYA_GLM_SPLIT` collision reproduces on a pristine HEAD checkout (`git archive HEAD | tar -x` into `scratch/pristine-head`); none of the findings is a file these steps touch |

## Owed to the manager (GPU machine / toolchain)

1. The real `strata` run: on a machine with nvcc and the pinned llama.cpp, configure `engines/qfn` with CUDA on,
   build `strata saguaro_kq saguaro_kq_tab`, then
   `python tools/build/touch_each_input.py --build-dir <the qfn build folder> --target strata --target saguaro_kq --target saguaro_kq_tab`
   and paste the result. That run is what exercises the mmq-tab generator edges (all thirteen instances), the
   overlay's copied inputs, and the K-quant wiring - none of which exists on this host.
2. A CUDA-on configure of the edited `engines/qfn/CMakeLists.txt`: the mmq_tab loops sit inside the
   SAGUARO_NATIVE_EXPERTS block that needs the pinned ggml; here the loops' generator was verified through a
   mini-project reproducing them and the file parses in a CPU configure, but the full CUDA-on configure owes the
   machine.
3. A Windows run of the step-2 lines: this host is Linux; the `.venv\Scripts\ninja.exe` fallback and the
   `-DCMAKE_MAKE_PROGRAM` quoting at the Windows sites are written but unexercised.

## Open questions

1. The trellis overlay stays configure-time (its on/off decision and the signature probe drive `strata_mmq`'s
   target wiring; a build-time rewrite owes a CUDA machine and the pinned tree to verify). Every input it copies
   is now watched, so the stale copy cannot survive an edit; the conversion is deferred, not dropped.
2. `.gitignore`'s `build*/` rule catches `tools/build/`; the tool is force-added past it. A `!tools/build/`
   negation would keep future files there visible - a repo-wide ignore rule is outside this step's scope.
3. On CONFIGURE_DEPENDS folders the nightly's per-input verdict is graph membership, not a per-input `ninja -n`
   run (the measured structural property above). If a per-input dry-run verdict is ever required on such folders,
   the alternative is a clean-vs-incremental build parity run (build, touch, rebuild, compare) - heavier, and it
   owes the GPU machine anyway; the graph verdict plus the parity run on the GPU machine would close the
   never-recorded-include gap (section 3) completely.