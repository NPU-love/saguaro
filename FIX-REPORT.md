# FIX-REPORT nc-n0-5 - disposition of every finding of the third review's REVIEW-RESULT.md (written 12-19, unattended fix run)

Responds to REVIEW-RESULT.md (VERDICT: FIX-FIRST, at 37c04c49f) against PLAN-nc-n0-5.md, REPORT-nc-n0-5.md and the
previous run's FIX-REPORT.md (9ad892a72, whose copy this file replaces per the house pattern). The third review's
findings: the one binding-clause item no in-worktree change can close (F2, the plan's required nvcc/HIP compile -
re-verified here at every angle this box offers and handed back with the commands re-checked), one nit the review
confirms FIXED (N1), one correctness finding the review confirms FIXED (F1), one INFO the review closes (N2), two
follow-ups needing no coder action (F3, F4), and one considered-and-declined INFO the review accepts (I1). This run
edited no code: the review states no in-worktree change closes the open row (REVIEW-RESULT.md:47-48, :151), and I
re-verified that conclusion first-hand rather than taking it on faith - so the only commit this run is this report.
Every re-verification below is CPU-only: no GPU test binary, no engine, no nvidia-smi; nvcc/hipcc re-verified absent
(`command -v` both fail, rc 1); the two plan-named modules were run one at a time under CUDA_VISIBLE_DEVICES= and
TMPDIR under scratch/; logs under scratch/ only.

## F2 (the binding compile, conformance row 8) - re-verified as NOT closeable in-worktree; handed back to the manager

The plan's required item "CUDA/HIP sources must compile (nvcc sm_75 for CUDA; HIP -fsyntax-only for gfx1201 where
you can)" (PLAN-nc-n0-5.md:13) is the sole FIX-FIRST driver (REVIEW-RESULT.md:18-30), and every angle available on
this box re-confirms the review's conclusion this run:

- No toolkit on PATH: `command -v nvcc` and `command -v hipcc` both fail, rc 1 - the review's own re-verification
  method (REVIEW-RESULT.md:13-14); PATH lookups only, nothing read or listed outside the worktree.
- No toolkit in the tree either, by an exhaustive search this run (find over every worktree path but .git for
  *nvcc*, *hipcc*, cuda_runtime* and *hip*.h): the only hits are stub/compat headers - src/gpu/fake/compat/,
  tools/mem_route_mini/stub/, models/nemochonk/tests/device/ (the device test's own stub, how dsa.cu is compiled
  as C++ in the CPU runs), include/maya/hip_compat/, the engines/qfn strata/metal compat headers, and
  scratch/synchk/. None is a compiler; the stubs let g++ parse the kernels as ordinary C++, but none can see the
  `<<<...>>>` launch syntax.
- third_party/ confirmed name-by-name: beellama.cpp and exllamav3 hold LICENSE files only, ggml is headers and
  patches, and wheels/ carries nine text-related Python wheels (linkify_it, markdown_it, mdit_py_plugins, mdurl,
  platformdirs, pygments, rich, textual, typing_extensions) - no CUDA or HIP package (REVIEW-RESULT.md:41-43).
- No clang on the box; the only compiler is g++ 14.2.0 (Debian), which cannot parse `<<<...>>>`.
- The repo's own reference plan records the box's limitation: ref/PLAN-nemochonk.md:229 ("this box has no CUDA 12")
  and :430 ("no CUDA 12 on this box").

No in-worktree code change closes the row (REVIEW-RESULT.md:47-48, :151): the row requires the compile to actually
succeed, and there is no front end on this box that can see the launch syntax. The plan file is orchestrator-provided
and git-excluded (git check-ignore resolves PLAN-nc-n0-5.md through the shared exclude file; git ls-files carries no
copy), so it stays untouched, and no PLAN-UPDATE / RCA file exists or is named binding by the plan (git ls-files
grep: zero hits) - so I wrote none. The disposition is the manager's, exactly as all three reviews say: run the
compile on the card box, or have Ken amend the plan.

The compile is owed AT THE CURRENT HEAD: `git diff f6b575cd0..HEAD -- models CMakeLists.txt .gitignore` is empty
(re-verified this run) and `ninja -C scratch/build` reports no work to do - no code has changed since the F1 fix,
so the card box compiles exactly the sources the CPU runs below tested.

Fresh in-worktree evidence this run (CPU only, logs under scratch/):

- synchk re-run (scratch/fix3-synchk.log): g++ -fsyntax-only rc 0 on both dsa.cu and dsa_launch.cu with the 4
  launch expressions stripped from dsa_launch.cu (0 in dsa.cu, which spells none); the -Wunused warnings are in the
  stripped scratch copies only, never in the tree's sources - the argument lists stay type-checked against the
  kernel declarations.
- The C++17 pass is now logged and done correctly this run: `g++ -x c++ -std=c++17 -fsyntax-only` rc 0 on both
  stripped sources (scratch/fix3-synchk.log), so the handoff's `nvcc -std=c++17` flag needs no bump - the kernel
  sources use no C++20-only syntax. One caution recorded here for anyone re-running: without `-x c++` g++ does not
  recognize the .cu extension, ignores the file as a linker input and returns a vacuous rc 0 - the previous run's
  c++17 claim (its FIX-REPORT.md:48-49) left no log entry, and this run's logged `-x c++` pass is the one to rely on.
- hipcheck re-run (scratch/fix3-hipcheck.log): 0 findings over 10 files.
- The review's citations re-verified against the unchanged sources this run: the includes at dsa.cu:21-22 and
  dsa_launch.cu:5 (which `-I models` resolves), the CMake wiring at models/nemochonk/CMakeLists.txt:11-14, the four
  launch sites at dsa_launch.cu:15, :21, :28, :34, and the barrier count (N1 below).

Commands for the manager (card box, repo root; re-checked this run: `-I models` resolves the `nemochonk/kernels/...`
includes at dsa.cu:21-22 and dsa_launch.cu:5, and the family's CMake wires both files into nemochonk_kernels under
MAYA_ENABLE_CUDA / MAYA_ENABLE_HIP - models/nemochonk/CMakeLists.txt:11-14 - so either route covers them):

- CUDA: `nvcc -std=c++17 -arch=sm_75 -I models -c models/nemochonk/kernels/dsa.cu -o scratch/dsa_sm75.o`
  and the same for kernels/dsa_launch.cu.
- HIP: `hipcc -fsyntax-only --offload-arch=gfx1201 -I models models/nemochonk/kernels/dsa.cu` and the same for
  kernels/dsa_launch.cu.

On the launch syntax specifically: there are four launch sites (dsa_launch.cu:15, :21, :28, :34, re-verified against
the file this run, which has not changed since 201b9fed6), each passing only scalar grid/block/shared-memory
expressions (blocks/T, 256, kTopkBlock, 0/shm) and the stream parameter. synchk type-checks the argument lists
through the stripped call; the bracket syntax itself first meets a real front end in the card-box compile - the part
no check in this worktree covers, as all three reviews state.

## N1 (the "one barrier fewer" claim) - FIXED at 16712baae; the review confirms the correction; re-verified against source this run; no action

The review verifies the correction (REVIEW-RESULT.md:50-60), and I re-checked the count first-hand against the
current source before relying on it: topk_kernel carries 5 `__syncthreads()` in source - three per radix pass at
dsa.cu:142, :147, :161 (x 4 passes = 12 at runtime) plus :182 and :203 - so 14 runtime barriers, unchanged before
and after the F1 fix. The sixth textual occurrence (dsa.cu:89) is in index_score_i8_kernel, a different kernel, as
the review notes. The code is correct with the count as it stands: the merged thread-0 block reads below_s after the
sync at :182 and its base_eq/base_sel writes are visible to the placement loop after the sync at :203. No action;
the manager's GPU checklist item 2 below no longer cites a barrier removal.

## F1 (the first review's correctness finding) - FIXED at f6b575cd0; the review re-verifies it; re-checked against source this run; no action

The review re-verifies the fix line by line (REVIEW-RESULT.md:62-70). I re-confirmed the derivation against the
current source: topk_kernel's margin (dsa.cu:195-201) is the CPU core's (k+1)-th-largest definition (dsa.hpp:233,
`*margin = thr - nxt`) - after the four radix passes `remaining` is k - a, `a` the strictly-greater counts and `b`
the at-cut counts, so `a + b > k` is precisely "the ties at the cut reach past the k-th position", where the
(k+1)-th largest IS the cut (margin 0); else the margin is the cut minus the largest ordered key strictly below it
(dsa.cu:165-175, :199-200), the 0-sentinel fallback covering a row with nothing below. dsa.hpp / dsa.cpp are
untouched since, so the 1289-check parity run still pins the same CPU arithmetic, and the device test's core-relative
{5,5,5,3} topk-2 case is green at this HEAD (31/0 below). Nothing left to do.

## N2 (the prior run's out-of-bounds `ls /opt/llm`) - closed by the review; this run stayed strictly inside the worktree

The review acknowledges and closes it (REVIEW-RESULT.md:72-74). This run's only commands that leave the worktree are
`command -v` PATH lookups and git's own resolution of .git/info/exclude (the worktree's gitfile); no path outside
the worktree was read, listed or written. Nothing to fix in the tree.

## F3 (the real-weight NC BAR) - no action: card-box action, as the review states

The plan's goldens are "not in git" and sit at /opt/llm/models/... (PLAN-nc-n0-5.md:28), outside this worktree,
which this run's brief bars me from reading. The in-git leg of the BAR stays green - re-run first-hand this run:
nemochonk_dsa_test 1289 checks 0 failed, with every report figure reproducing to the digit (below).

## F4 (the int8 TC / WMMA paths) - no action: N0.11's, as the review accepts

The scoping stands, recorded at the point of use (dsa.cu:18-20); the dp4a path remains the bit-for-bit-pinned
arithmetic reference the TC/WMMA variants will be tuned against. The F1 fix does not touch the decision.

## I1 (ord_key orders -0.0 below +0.0; the CPU core treats them equal) - declined, accepted by the review; no change

The review accepts the decline (REVIEW-RESULT.md:83-84). The one-line option (ord_key returning +0.0's ordered key
for both zeroes, plus a device-test row with -0.0 and +0.0 at the cut) stays recorded for the manager; folding any
further ord_key change into the card-box compile touch remains the right call on a box with no toolkit. Measure-zero
for the parity path either way.

## GPU work owed to the manager (listed, not run here)

This run touched no GPU binary, the engine or nvidia-smi; everything above was CPU-only.

1. Compile kernels/dsa.cu and kernels/dsa_launch.cu AT THE CURRENT HEAD (no code has changed since f6b575cd0, so
   the compile covers exactly what the CPU runs tested) under nvcc sm_75 and under HIP -fsyntax-only gfx1201, and
   check the `<<<...>>>` launch syntax at dsa_launch.cu:15, :21, :28, :34 - the plan's required compile (F2), the
   sole FIX-FIRST driver. Commands above.
2. Real device execution past blockDim 1: the radix histogram's atomicAdd across threads, the kTopkBlock = 1024
   shared scan (dsa_device.hpp:16), the __syncthreads placement (the F1 fix removed no barrier - the count is
   unchanged at 14 runtime barriers in topk_kernel, N1), the dynamic shared-memory size index_scores_i8_device
   requests (dsa_launch.cu:27-28), and the launch configurations.
3. The NC BAR on real weights, against the goldens the plan places at /opt/llm/models/... (F3).
4. top-2048 over 1,048,576 keys on the device (the CPU core does it; the kernel's radix is exercised in-worktree
   only to 262144).
5. The int8 tensor-core / WMMA score paths, if N0.11 wants them (F4).

## Tests re-run first-hand this run (plan-named modules, one at a time, CPU only)

- `ninja -C scratch/build`: no work to do - the binaries match the current sources (no code has changed since the
  F1 fix).
- ctest --test-dir scratch/build -R "^nemochonk_dsa_test$" (scratch/fix3-dsa-test.log): nemochonk_fixtures +
  nemochonk_dsa_test, 2 of 2 Passed.
- The binary's own stdout (scratch/fix3-dsa-test-stdout.log): "nemochonk_dsa_test: 1289 checks, 0 failed", every
  report figure reproducing to the digit - score rel 0.00e+00 vs ref.py; 2.89e-07 / 3.19e-07 (f32 blk.2/blk.5) and
  2.57e-07 / 8.82e-07 (mx) vs llama.cpp 3ea58b12's own seams; int8 4.29e-03 / 3.80e-03 / 4.75e-03 / 4.25e-03 and
  0.0116 over 64 rows; 0 unexplained flips on both paths; top-2048 at n = 2047, 2048, 2049, 4095, 4096, 4097,
  65536, 262144, 1048576 in position order.
- nemochonk_dsa_device_test run directly (scratch/fix3-device-test.log): "31 checks, 0 failed" - including the
  review's {5,5,5,3} topk-2 case and the all-tied row. (It is registered in ctest at
  models/nemochonk/tests/device/CMakeLists.txt:10; run directly, as the review and the prior fix runs did.)
- All under CUDA_VISIBLE_DEVICES= and TMPDIR=$PWD/scratch; no other test module run (the full ctest suite and the
  base tests are not plan-named for N0.5, as every prior run records).

## Process

One commit, named-path only: this report (a named-path replace of the previous run's copy per the house pattern).
No code edited - dsa.hpp, dsa.cpp, dsa.cu, dsa_launch.cu, the CMake files, serve/, include/, src/ and engines/ are
untouched by this run; the working tree's only change is this file. No GPU: no CUDA/HIP test binary, no engine, no
nvidia-smi; nvcc/hipcc verified absent by `command -v` PATH lookups only. Relative paths only. No cd, no git stash,
no pkill -f / pgrep -f; no sub-agents; no questions asked. The plan-named modules ran one at a time under
CUDA_VISIBLE_DEVICES= and TMPDIR=$PWD/scratch; scratch files and logs under scratch/ only (fix3-synchk.log,
fix3-hipcheck.log, fix3-dsa-test.log, fix3-dsa-test-stdout.log, fix3-device-test.log). Plain commit message,
authorship Ken Sanislo, no Co-Authored-By / Claude-Session / Assisted-by / Signed-off-by trailers; no push.