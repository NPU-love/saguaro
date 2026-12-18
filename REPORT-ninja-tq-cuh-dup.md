# REPORT-ninja-tq-cuh-dup — the Ninja generator's tq.cuh duplicate output: found, fixed, verified

Plan: PLAN-ninja-tq-cuh-dup.md (base int-p5b, HEAD 0befbe9e0d). Fix commit: d9f4b8c986.

## The failure

With `-G Ninja` the QFN build configured fine and ninja stopped at once:

```
ninja: error: build.ninja:6472: .../engines/qfn/third_party/ggml-tq/tq.cuh is defined as an output multiple times
```

Unix Makefiles built the same tree fine (production) — reproduced below: the Makefiles
generator carries the same duplicate and make tolerates it.

## The two "rules" that list tq.cuh as an output — and the real mechanism

The plan guessed two generation rules (an add_custom_command OUTPUT run per target or per
arch). There is no custom command for tq.cuh anywhere in the tree: the only rule that ever
produces it is the overlay's one `configure_file("${_tq}/tq.cuh" "${OUT}/tq.cuh" COPYONLY)`
(engines/qfn/cmake/strata_ggml_tq_overlay.cmake:168), and COPYONLY copies happen at
configure time — they emit no build edge at all. The duplicate is in the *rerun* dependency
list, and it comes from two watch entries of one file under two spellings:

1. **configure_file() watches its own input.** CMake 3.31 puts the input of a
   `configure_file()` on the directory's rerun list by itself, under the path with `..`
   collapsed: `engines/qfn/third_party/ggml-tq/tq.cuh` (verified in isolation,
   scratch/repro2: a configure_file alone puts its input on the RERUN_CMAKE edge; a
   file(READ) alone does not).
2. **BLD-1's explicit watch kept the spelling as given.** The function builds
   `_tq = "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../third_party/ggml-tq"` (the `..`-spelled
   path, old line 22), and BLD-1 (28b22268a7) added
   `set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_tq}/tq.cuh")`
   (line 169) — `engines/qfn/cmake/../third_party/ggml-tq/tq.cuh`. CMake dedupes rerun
   entries only on identical strings, so both survived into the generated build system.

At generate time the Ninja generator writes, for every rerun input, the
"A missing CMake input file is not an error" edge — one `build ...: phony` statement
listing **every rerun input as an output of that one statement**. Ninja normalizes
`cmake/../third_party` to `third_party` while loading, so within that single statement
tq.cuh is an output twice — ninja 1.12.1's exact error for that case is "is defined as an
output multiple times" (a second statement generating the same output would instead say
"multiple rules generate"; both wordings were pinned in isolation, scratch/repro/dup2,
dup3, dup14). The RERUN_CMAKE edge itself lists the pair as *inputs* — legal, and why the
error lands on the phony edge (build.ninja:6471, reported by ninja as :6472).

Every other copied overlay input escapes the collision by spelling luck: the glob-loop
copies, quantize.cu, ggml-common-tq.h and tq_lut_i8.cuh are watched under one (already
collapsed, absolute) spelling by both mechanisms, so the two entries are identical strings
and CMake keeps one. tq.cuh was the only file whose explicit entry carried a `..`.
(iq1m-mmq-tiles.cuh / tq-mmq-tiles.cuh are file(READ), not configure_file: watched only by
their explicit `..`-spelled entries — one spelling each, no collision, they never broke.)

## The fix

engines/qfn/cmake/strata_ggml_tq_overlay.cmake, one definition site (the only change):

```cmake
get_filename_component(_tq "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../third_party/ggml-tq" ABSOLUTE)
```

(the old `set(_tq ".../cmake/../third_party/ggml-tq")`, with a comment carrying the
mechanism). Collapsed at the definition, tq.cuh's two watch entries become one string,
CMake keeps a single one, and the file is listed exactly once in the generated build
system — produced by exactly one watch, which the rerun and phony edges depend on. The
other two third_party/ggml-tq files move to the collapsed spelling with it (no behaviour
change: same files watched). `get_filename_component(... ABSOLUTE)` collapses `..`
textually and leaves symlinks alone — the same normalization CMake's own auto-watch
applies (verified with a symlinked source path, scratch/repro2), so the two entries match
byte for byte on any checkout layout. The fix is robust under either watch behaviour: if
a CMake ever dropped configure_file's auto-watch, the explicit entry still watches tq.cuh
(the BLD-1 guarantee survives); with the auto-watch present — this CMake 3.31.6 and the
manager's, which produced the duplicate — the pair dedupes.

## Files changed

- engines/qfn/cmake/strata_ggml_tq_overlay.cmake (the fix; committed in d9f4b8c986)
- nothing else in the tree. scratch/ (gitignored): the repro builds and captures —
  scratch/fakellama (the overlay function alone, both tree shapes), scratch/fullrepro
  (engines/qfn standalone + fakeggml, the full configure that reproduces), scratch/repro,
  scratch/repro2, scratch/repro3 (the ninja/CMake mechanism probes), scratch/mkbefore /
  scratch/mkafter (the Makefiles before/after), the file lists and md5s.

## Tests run and their results (all CPU-only; no GPU, no engine run, no nvidia-smi)

The plan names no test modules; the verification is the plan's own (a Ninja configure +
`ninja -n saguaro-qfn`, and the Makefiles file-list diff). The CUDA compiler used for the
configures is /usr/local/cuda-13.1/bin/nvcc — compiler identification and CMake's
compiler tests only (compiles, no device, nothing run on a card); the plan allows it for
the configure, and it is said here which configure was used: **engines/qfn standalone,
`-G Ninja`, `-DSAGUARO_ENABLE_CUDA=ON -DCMAKE_CUDA_ARCHITECTURES=75`, over a fake pinned
ggml tree** (scratch/fullrepro/fakeggml: the overlay's anchor files, the nine native +
four K-quant template-instance stubs, no tq.cuh in ggml-cuda — the upstream shape the
overlay exists for; a static ggml-base/ggml-cpu stub stands in for the real ggml, which
the tree does not carry in this worktree). The top-level build was not configured: its
saguaro-qfn target needs the real third_party/llama.cpp checkout, absent here — owed to
the manager below.

1. **Reproduction (pre-fix)** — the standalone configure above, then `ninja -n`: fails at
   load with the manager's exact error, `build.ninja:6472: .../engines/qfn/third_party/
   ggml-tq/tq.cuh is defined as an output multiple times`. Observed before the fix; the
   scratch build dir was reconfigured in place afterwards, so the pre-fix build.ninja
   itself is gone (the error is carried in the run log and the fix commit's message). The
   pre-fix duplicate survives on disk in the Makefiles shape:
   scratch/mkbefore/CMakeFiles/Makefile.cmake lists tq.cuh under both spellings (make
   tolerates the pair). The same tree with `-G "Unix Makefiles"` configures and generates
   clean (scratch/mkbefore) — the Makefiles side of the plan's report.
2. **Mechanism probes** (scratch/repro, scratch/repro2, scratch/repro3): ninja's two
   duplicate-output wordings and when each fires; a single statement listing `dir/../dir/x`
   and `dir/x` reproduces the exact error; CMake's configure_file auto-watches its input
   under the collapsed spelling; an explicit CMAKE_CONFIGURE_DEPENDS entry keeps the given
   spelling; identical strings dedupe; a symlinked source path is collapsed textually, not
   resolved (which is why ABSOLUTE, not REAL_PATH, is the right collapse).
3. **After the fix (Ninja)** — the same configure regenerates clean; build.ninja carries
   tq.cuh under one spelling (the collapsed one, twice in the file: once as a RERUN_CMAKE
   input, once as the phony edge's output — one listing per statement); `ninja -n
   saguaro-qfn` parses and plans the full graph, 174 edges up to `Linking CXX executable
   saguaro-qfn` (after touching the fresh build dir's generator-edge chain clean; on a
   never-built dir `ninja -n` plans only the "Re-checking globbed directories" +
   "Re-running CMake" generator edges — ninja cannot plan past a pending regeneration in
   dry-run mode; that bookkeeping, not an error, was confirmed identical in a minimal
   project, scratch/repro3).
4. **After the fix (Makefiles, the plan's no-change check)** — the same tree configured
   with `-G "Unix Makefiles"` (scratch/mkafter): the generated file list is identical to
   the pre-fix baseline (1345 files, diff clean) and the overlay's contents are byte
   identical (15 files, md5 diff clean). The only change in the generated output is the
   intended one: CMakeFiles/Makefile.cmake's rerun list drops the `cmake/../` spellings
   (tq.cuh once, the other two ggml-tq files collapsed). `make -n` shows one pre-existing
   quirk in this simplified config ("No rule to make target 'libstrata_core.a'" under -n
   in the strata-device sub-make) — byte-identical before and after the fix
   (scratch/mk-n-before.log vs scratch/mk-n.log), so not a regression; it does not appear
   in the ninja build and the real-tree production Makefiles builds are the manager's.
5. Transparency: after the fix one `ninja` was run where a dry run was meant; it began a
   full build and was stopped (targeted `kill` of that PID) after 82 objects into
   scratch/fullrepro/build. Scratch only — no tree effect, none of the results above
   depend on it.

## Left to the manager (GPU / real-tree)

- The top-level build's own check with the real pinned tree: cmake -G Ninja
  -DSAGUARO_QFN=ON -DMAYA_ENABLE_CUDA=ON (the setup's recipe, tools/build.py /
  tools/qfn/build.sh), then `ninja -n saguaro-qfn` — the parse is generator-global and
  proven here on the tree that produces the rule, but the real third_party/llama.cpp
  checkout is not in this worktree.
- The CUDA build of saguaro-qfn itself (strata, saguaro_kq, saguaro_kq_tab) and the
  trellis MMQ runtime checks on a card (mmq_qwen4_parity, the native_expert_parity tqk6/
  tq2_t pairs, the ggml_tq_overlay ctest at engines/qfn/CMakeLists.txt:2609 — CPU-side but
  needs the real llama.cpp tree).
- The HIP gfx906 build: the overlay branch is shared (`SAGUARO_ENABLE_CUDA OR
  SAGUARO_ENABLE_HIP`, engines/qfn/CMakeLists.txt:2584), so the fix reaches it unchanged;
  its configure + build owe a ROCm machine.

## Open questions

- **The same pattern one caller away.** The collision needs a `..`-spelled path in a
  watched configure_file input. `_tq` was the only one built that way; the glob-loop
  copies, quantize.cu, vendors/ and the include copies take their spelling from the LLAMA
  argument, and a caller passing SAGUARO_GGML_DIR with a `..` in it would put every copied
  ggml-cuda header on the collision course (the top level passes a clean absolute path —
  SAGUARO_QFN_GGML_DIR = CMAKE_CURRENT_SOURCE_DIR/third_party/llama.cpp — so this never
  bites today). Left alone as out of the plan's scope; collapsing `_cu`/`_inc` the same way
  would harden it if the manager wants.
- configure_file's input auto-watch is what the glob-loop copies' dedupe relies on too
  (their explicit entries match the auto-added spelling); it is CMake 3.31 behaviour here
  and in the manager's CMake (the duplicate it produced requires it). It is not
  documented as guaranteed across versions — but the fix does not depend on it for tq.cuh
  (above): a CMake without the auto-watch would leave the explicit entry as the single
  watch, a CMake with it dedupes. No action owed; noted for completeness.
- The `make -n` strata-device quirk above (pre-existing, identical before/after,
  ninja-clean): not investigated further — it lives in the simplified standalone config
  (stub ggml, no real tree) and the plan's Makefiles check is the file-list diff, which is
  clean.

## Rules checked

No SPEC/decision file touched; the change is one CMake definition line + comment. The
overlay's on/off decision, the signature probe and every generated file are unchanged
(proven by the md5-identical overlay and the identical file list). No test weakened; no
test module named by the plan exists to run (the plan names none). House rules kept: no
GPU, no engine, no nvidia-smi; no path outside the worktree; scratch/ only for temp files
and outputs; relative paths only; no cd, no stash, no pkill/pgrep -f, no sub-agents, no
questions asked; named-path commits only (never git add -A); no attribution lines.

One disclosed deviation, the house pattern (precedents 876f6f678a REPORT-p5-conv-identity,
ce750f29c2 REPORT-int-1312b): this plan's last line says "REPORT-ninja-tq-cuh-dup.md
untracked" and the shared info/exclude names the file (git check-ignore confirms), but the
run instruction says "write ./REPORT-ninja-tq-cuh-dup.md ... and commit it" — committed
per the run instruction, force-added by named path past the exclude; the deviation is the
tracking status only. If the manager prefers the plan's note (the int-p8a review's B1
precedent: test_repo_tidy.test_no_task_files_tracked fails on a tracked task report),
`git rm --cached REPORT-ninja-tq-cuh-dup.md` leaves the file on disk and the status clean.