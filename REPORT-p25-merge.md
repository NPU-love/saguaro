# REPORT-p25-merge.md - the P2.5 merge onto the 1.4 line, with the p3-binding-probe bench adoption

Base: int-14b tip `8136ddd990` (its own MERGE-WITH-NITS review). Plan: `PLAN-p25-merge.md`. This report
maps the plan to its commits, lists the tests run (all CPU) and their results, the GPU work owed to the
manager, and the open questions. No GPU, no engine, no nvidia-smi was run; nothing outside the worktree
was read or written.

## What the plan asked, and what happened

1. **Merge `saguaro/q1-p25-remap-bench`** (passed review; built on rel-1310) - done, `b7b620b18c`
   (`--no-ff`, clean: the branch adds `tools/bench/vmm_remap_bench.cu`, `tools/bench/README.md`,
   `tools/test_vmm_remap_bench.py`, `REPORT-p25-remap-bench.md`, `FIX-REPORT.md`; merge-base with this
   line `d252157ace`, a real diverged merge, no conflicts - none of int-14b's commits touch those paths).
2. **Merge `saguaro/q1-p3-binding-probe`** (passed review, pass 13 `8893c9ee48`, verdict MERGE) - done,
   `74d33e9b91` (`--no-ff`). Auto-merged clean: `CMakeLists.txt`, `engines/qfn/CMakeLists.txt`,
   `engines/qfn/metal/CMakeLists.txt`, `engines/qfn/src/program/generate.cpp` (int-14b's merges touched
   none of p3's hunks). Conflicts: `REVIEW-RESULT.md` + `FIX-REPORT.md` add/add - this line's int-14b
   review artifact and the p25 branch's fix report vs p3's branch-tip copies. Resolved keeping HEAD's
   (both already committed on this line); p3's branch artifacts (pass-13 `REVIEW-RESULT.md`, the
   fix-round `FIX-REPORT.md`) stay reachable in the merge's second-parent history - the house way of
   keeping branch agent working files out of the tree (precedent: the p1-one-cmake merge `465a52d875`).
   The merge brings the engine's load-time VMM binding probe: `runtime/mem/include/saguaro/mem/
   binding.hpp` (ARCH 5.5 / Q11 `choose()`, the all-Unknown verdict table per PLAN-UPDATE 1),
   `binding_selftest.hpp` + `binding_selftest_core.hpp` (the shared 10-iteration map/checksum/unmap core
   with the device pin + fail-fast), `runtime/mem/src/binding_selftest.cpp`, the two CPU tests
   (`binding_test.cpp` 79 checks, `binding_selftest_fake_test.cpp`), `generate.cpp`'s per-device
   `binding_probe` stderr line, the CUDA/HIP/Metal wiring, and the top-level `mem_binding_test` +
   `gpu_fake_binding_selftest_test` registrations.
3. **The adoption PLAN-UPDATE-2 moved here** - done, `692fec0ac6`. `tools/bench/vmm_remap_bench.cu`:
   - includes `saguaro/mem/binding_selftest_core.hpp` (the header that names this file as the adopter);
   - `selftest()` step 1 IS `saguaro::mem::binding_selftest_map_checksum_unmap(dev, SELFTEST_ITERS, &done,
     why)` - the engine's map/checksum/unmap core, inheriting its device pin + pin fail-fast;
   - the bench's richer on-card steps are kept as extra step 2 AROUND the core, not a second copy of it:
     the captured graph (partial + ordered reduce - the items' own capture; `fill_k` runs outside the
     graph, as in the items) replayed across a remap of the configurable `--selftest-n` window - both
     chunk sets filled once while mapped (the content stays in the held handles, item 3's shape), replay 1
     over set A, replay 2 over the fresh set B under the same VA with the SAME graph exec, the kernel-side
     checksum matching bitwise;
   - the old hand-rolled 10-iteration loop (the copy of the core) is gone; the N2 discipline (a
     create-refused releases its handles + the reservation before exit) carries into both sets; the N1/
     N3 fixes (item 6's step-rows, item 2's DONE word) are untouched - they are not self-test code;
   - the builds carry the core's implementation: `tools/bench/README.md` + the source-header commands add
     `-Iengines/qfn/include -Iruntime/mem/include` and `engines/qfn/src/core/vmm.cpp` (mortar's also
     `-DSAGUARO_USE_HIP=1` to select vmm.cpp's HIP branch and `-Iinclude/maya/hip_compat` so the core's
     and vmm.cpp's `<cuda_runtime.h>` includes land on the compat layer - every cuda* name the core uses
     is mapped there: cudaMemcpy/cudaMemcpyHostToDevice/cudaMemcpyDeviceToHost/cudaDeviceSynchronize/
     cudaSetDevice/cudaGetDevice/cudaSuccess/cudaError_t, checked against include/maya/hip_compat/
     cuda_runtime.h);
   - `tools/test_vmm_remap_bench.py` re-pinned for the adopted shape (the core call + include, step 2's
     graph replay / `vmm_map` / `vmm_unmap` / `--selftest-n` still present, the old per-iteration print
     gone; the README/source build-command pins extended to the new flags). No existing check was
     weakened - the one changed pin (`test_the_self_test_is_the_ten_iteration_shape` ->
     `test_the_self_test_adopted_the_shared_core`) pins the shape the plan now requires, and the old
     pin's three step names (`vmm_map`, `cudaGraphLaunch`, `vmm_unmap`) are kept in it.

## Files changed (vs the base `8136ddd990`)

Via the two merges: `CMakeLists.txt`, `engines/qfn/CMakeLists.txt`, `engines/qfn/metal/CMakeLists.txt`,
`engines/qfn/src/program/generate.cpp`, `runtime/mem/include/saguaro/mem/{binding,binding_selftest,
binding_selftest_core}.hpp`, `runtime/mem/src/binding_selftest.cpp`, `runtime/mem/tests/
{binding_test,binding_selftest_fake_test}.cpp`, `tools/bench/{README.md,vmm_remap_bench.cu}`,
`tools/test_vmm_remap_bench.py`, `REPORT-p25-remap-bench.md`, `REPORT-p3-binding-probe.md`,
`FIX-REPORT.md` (the p25 branch's, kept over p3's - see the conflict note).
Via the adoption commit: the three `tools/bench` + test files above (the same paths, further edited).
`serve/qfn_engine.py`, `engines/qfn/serve/server.py` and `tools/saguaro/extract_qfn_engine.py`: 0-line
diff (`git diff 8136ddd990..HEAD -- serve/ engines/qfn/serve/ tools/saguaro/extract_qfn_engine.py`
empty) - the generator route holds.

## Tests run (all CPU, one at a time; logs under scratch/p25m/)

Environment: `/opt/llm/saguaro/.venv/bin/python`, `TMPDIR=$PWD/scratch` (absolute - see the note below),
`CUDA_VISIBLE_DEVICES=` empty for every run. No GPU, no engine, no nvidia-smi.

- **cmake configure** (`-G Ninja -DCMAKE_BUILD_TYPE=Release -DMAYA_BUILD_TESTS=ON
  -DMAYA_NATIVE_EXPERTS=OFF`, the house flags): **rc 0**.
- **Full CPU build**: **rc 0** (187/187 targets; the engine's CUDA/HIP sources are not compiled here -
  no toolkit).
- **The 11 EXCLUDE_FROM_ALL test targets built by name** (house practice): **rc 0**.
- **ctest**: **89/89 pass** (`CUDA_VISIBLE_DEVICES= TMPDIR=$PWD/scratch ctest --test-dir scratch/build
  -j 8`) - int-14b's 87 plus the p3 merge's `mem_binding_test` and `gpu_fake_binding_selftest_test`.
  Note: the first ctest run failed 15 - 4 `Subprocess aborted` on
  `filesystem error: temp_directory_path ... [scratch]` (the tests call `std::filesystem::
  temp_directory_path()`, which resolves the RELATIVE `TMPDIR=scratch` against each test's build-dir
  working directory) and the 11 unbuilt EXCLUDE_FROM_ALL targets (`Not Run`). Both environmental:
  absolute `TMPDIR=$PWD/scratch` + the named-target build fixed all 15; no code changed for them.
- **mem_binding_test** (direct): **79 checks OK**, rc 0 - matches the p3 branch's review.
- **gpu_fake_binding_selftest_test** (direct): **ok** - self-test 10/10 on gpu::fake, unpinnable device
  fails fast, probe -> pointer_table, verdict Unknown - matches the p3 branch's review.
- **tools/test_vmm_remap_bench.py**: **23/23 OK** (22 of the p25 branch's, with the self-test shape pin
  replaced by the adoption pin and one new README build-flags pin added - hence 23).
- **tools/check_hip_compat.py**: **rc 0** (the SyntaxWarning is the pre-existing one the p3 review
  recorded; the tool is untouched).
- **Host-half syntax check** of the adopted bench (no toolkit on this box - the p25 branch's mechanism,
  rebuilt under `scratch/p25m/` because its copies were scratch-only and uncommitted):
  `scratch/p25m/transform.py` rewrites the 15 kernel launches (the p25 report counted 14; the adoption
  adds one `fill_k` launch - the second set's fill) to stub calls, over `scratch/p25m/stub/`'s CUDA
  stubs, `g++ -fsyntax-only -std=c++20 -Wall -x c++ -Iscratch/p25m/stub -Iengines/qfn/include
  -Iruntime/mem/include` - **rc 0**, 5 warnings (2 `-Wcomment` from the source header's backslash
  command continuations - the old header had one such line too; 3 unused-variable artifacts of the
  stubbed launch args: `ticks`, `total32`, `gran32_log2`).

## GPU work owed to the manager (none of it run here)

1. The merged tree's full **CUDA + HIP builds** (int-14b's owed list stands; the p3 merge adds
   `binding_selftest.cpp` to `strata_engine` + `strata_metal_host` and the Metal link fix).
2. The **bench's card builds with the new commands** (README's table: mangonel nvcc sm_75 + the 12.x
   sm_61 build, mortar hipcc gfx1201) - the adoption's include paths / `-DSAGUARO_USE_HIP=1` /
   `vmm.cpp` compile are verified here only as far as the host-half syntax check goes; the card hosts
   are the first real compile of `binding_selftest_core.hpp` + `vmm.cpp` under nvcc/hipcc.
3. **CB0's card runs**, now including `--selftest` on each backend (step 1's core over the engine's
   VmmRange + step 2's graph replay across the remap) feeding REPORT-vmm-remap.md.
4. The **on-card load-line smoke** (generate.cpp's per-device `binding_probe` stderr line) and the
   multi-device pin/fail-fast check once the verdicts land.
5. After CB0's verdicts: the `kRemapVerdictTable` fill + the `binding_selftest_fake_test.cpp` pin
   update in the same commit (p3 review O2) - not this job.

## Open questions / observations

- **O1 - the plan vs the instructions on the report's tracking**: `PLAN-p25-merge.md` says "REPORT-
  p25-merge.md untracked", the run's instructions say to commit it. The instructions governed: this
  file is committed, force-added past the shared `info/exclude` that names `REPORT-*.md` (line 1643 -
  the house way, `REPORT-int-14b.md` set the precedent). If the manager wants it untracked, `git rm
  --cached` it.
- **O2 - step 2's shape is a judgment call**: the plan says keep the richer steps "as extra steps
  AROUND the shared core, not a second copy of it". Step 2 keeps item 3's exact on-card property (the
  same graph exec replayed across a remap, kernel-side checksum bitwise, held-handle content) at the
  self-test's size (one flip per set instead of item 3's 1000), instead of looping the old 10-iteration
  map/replay/unmap body - looping that body would have re-created the core's cycle shape with a
  kernel-side checksum, which is the "second copy" the plan forbids. The configurable `--selftest-n`
  (default 64) now sizes step 2's window only; step 1's core cycles its fixed 4 chunks (the core's own
  constant) - the plan lists "configurable n" among the richer steps kept, and n is step 2's.
- **O3 - the mortar HIP build's vmm.cpp path is untested**: `-DSAGUARO_USE_HIP=1` selects vmm.cpp's HIP
  branch (needs ROCm >= 6, `HIP_VERSION_MAJOR >= 6`; older ROCm compiles the stubs, and the self-test
  then fails fast with vmm.cpp's "not available" reason rather than faulting). The names the core uses
  are all mapped in the compat layer (checked), but the first real hipcc compile is the manager's
  (GPU item 2).
- **O4 - the serve/tools Python suites were not re-run**: the merged tree's Python files are
  byte-identical to the base (the 0-line diff above; neither branch touched `serve/` or `tools/` python
  beyond `tools/test_vmm_remap_bench.py`, run above), and the plan scopes this job to "CPU build + unit
  tests". int-14b's serve 2065 OK / tools 3135 results stand for the base; a full re-run is cheap for
  the manager if wanted.

## Rules checked

No GPU, no engine, no nvidia-smi; no path outside the worktree read or listed (the sibling branches via
git object reads only); relative paths only; scratch/ for every temp file and log (`scratch/p25m/`);
`git add` named paths only, never `-A`; no `git stash`, no `cd ..`, no `pkill -f`/`pgrep -f`; no
sub-agents; no questions asked; the test modules run one at a time; `serve/qfn_engine.py` untouched (no
hand edit, no generator route needed - 0-line diff); no test weakened; no attribution lines in any
commit; `REVIEW-RESULT.md`/`FIX-REPORT.md` conflict resolution disclosed above; this report force-added
past the shared exclude, disclosed in O1.