# FIX-REPORT nc-n0-5 - disposition of every finding of the fourth review's REVIEW-RESULT.md (written 12-19, unattended fix run)

Responds to REVIEW-RESULT.md (VERDICT: FIX-FIRST, at 19fb4486b) against PLAN-nc-n0-5.md, REPORT-nc-n0-5.md and the
previous run's FIX-REPORT.md (9c628fafe, whose copy this file replaces per the house pattern). The fourth review's
findings: the one binding-clause item no in-worktree change can close (F2, the plan's required nvcc/HIP compile -
re-verified here from scratch and handed back with the commands re-checked), one correctness finding the review
confirms FIXED (F1), one nit the review confirms FIXED (N1), one INFO the review closes (N2), two follow-ups
needing no coder action (F3, F4), and one considered-and-declined INFO the review accepts (I1). No new findings
and no open nits this round (REVIEW-RESULT.md:90-93). This run edited no code: the review states no in-worktree
change closes the open row (REVIEW-RESULT.md:47-48, :151), and I re-verified that conclusion first-hand rather
than taking it on faith - so the only commit this run is this report. Every re-verification below is CPU-only: no
GPU test binary, no engine, no nvidia-smi; nvcc/hipcc/clang re-verified absent (`command -v` all fail, rc 1); the
two plan-named modules were run one at a time under CUDA_VISIBLE_DEVICES= and TMPDIR under scratch/; logs under
scratch/ only (fix5-*).

## F2 (the binding compile, conformance row 8) - re-verified as NOT closeable in-worktree; handed back to the manager

The plan's required item "CUDA/HIP sources must compile (nvcc sm_75 for CUDA; HIP -fsyntax-only for gfx1201 where
you can)" (PLAN-nc-n0-5.md:13) is the sole FIX-FIRST driver (REVIEW-RESULT.md:18-29), and every angle available on
this box re-confirms the review's conclusion from scratch this run:

- No toolkit on PATH: `command -v nvcc`, `command -v hipcc`, `command -v clang` and `command -v clang++` all fail,
  rc 1 - the review's own re-verification method (REVIEW-RESULT.md:13-14), extended to clang; PATH lookups only,
  nothing read or listed outside the worktree. The only compiler is g++ 14.2.0 (Debian), which cannot parse the
  `<<<...>>>` launch syntax.
- No toolkit in the build either: scratch/build/CMakeCache.txt carries MAYA_ENABLE_CUDA:BOOL=OFF (:218) and
  MAYA_ENABLE_HIP:BOOL=OFF (:221) - no CUDA/HIP compiler has ever been found at configure time on this box.
- The blocker is not only the front end: dsa_launch.cu includes <cuda_runtime.h> (dsa_launch.cu:7), a toolkit
  header that exists nowhere in the worktree, so no compiler present here could process that file even in
  syntax-only mode; the prior runs' exhaustive in-tree search (third review's disposition, carried) found only
  stub/compat headers, and third_party/ again reads name-by-name: beellama.cpp, exllamav3, ggml, wheels - no
  CUDA/HIP package.
- The repo's own reference plan records the box's limitation: ref/PLAN-nemochonk.md:229 ("this box has no CUDA 12")
  and :430 ("no CUDA 12 on this box") - both re-read this run.
- The plan file is orchestrator-provided and git-excluded, left untouched, and no PLAN-UPDATE / RCA file exists or
  is named binding by the plan (git ls-files grep: zero hits, re-verified this run) - so I wrote none.

No in-worktree code change closes the row (REVIEW-RESULT.md:47-48, :151): the row requires the compile to actually
succeed, and there is no front end and no toolkit header on this box. The disposition is the manager's, exactly as
all four reviews say: run the compile on the card box, or have Ken amend the plan.

The compile is owed AT THE CURRENT HEAD: `git diff f6b575cd0..HEAD -- models CMakeLists.txt .gitignore` is empty
(re-verified this run) and `ninja -C scratch/build` reports no work to do - no code has changed since the F1 fix,
so the card box compiles exactly the sources the CPU runs below tested.

The review's citations re-verified against the unchanged sources this run: the four launch sites at
dsa_launch.cu:15, :21, :28, :34 (each passing only scalar grid/block/shared-memory expressions and the stream),
the includes at dsa.cu:21-22 and dsa_launch.cu:5 (which `-I models` resolves), the CMake wiring at
models/nemochonk/CMakeLists.txt:11-14 (both .cu files join nemochonk_kernels under MAYA_ENABLE_CUDA /
MAYA_ENABLE_HIP, so either route covers them), and the barrier count (N1 below).

Commands for the manager (card box, repo root):

- CUDA: `nvcc -std=c++17 -arch=sm_75 -I models -c models/nemochonk/kernels/dsa.cu -o scratch/dsa_sm75.o`
  and the same for kernels/dsa_launch.cu.
- HIP: `hipcc -fsyntax-only --offload-arch=gfx1201 -I models models/nemochonk/kernels/dsa.cu` and the same for
  kernels/dsa_launch.cu.

On the launch syntax specifically: it is the part no check in this worktree covers (REVIEW-RESULT.md:48-50,
:185-187) - the in-tree substitutes (the stub C++ compile-and-run of dsa.cu that the device test exercises,
g++ -fsyntax-only with the launches stripped) cannot see the `<<<...>>>` brackets; the bracket syntax first meets
a real front end in the card-box compile. The prior C++17 pass (previous FIX-REPORT.md:53-57, run with `-x c++`
and logged) stands: the kernel sources use no C++20-only syntax, so the `nvcc -std=c++17` flag needs no bump.

## F1 (the first review's correctness finding) - FIXED at f6b575cd0; the review re-verifies it; re-checked against source this run; no action

The review re-verifies the fix line by line (REVIEW-RESULT.md:53-63). I re-confirmed the key lines against the
current source: the margin assignment is dsa.cu:201 (`a + b > k ? 0.0f : un_ord_key(thr) - un_ord_key(mx ? mx :
thr)`), the per-thread tie budget at :190 and the placement budget at :204 are the same `clamp_i` (dsa.cu:39-42,
hi < lo returns lo), and the CPU core's (k+1)-th-largest definition (dsa.hpp, `*margin = thr - nxt`) is what the
device now reproduces. dsa.hpp / dsa.cpp are untouched since the fix, so the 1289-check parity run below still
pins the same CPU arithmetic, and the core-relative {5,5,5,3} topk-2 device case is green at this HEAD (31/0).
Nothing left to do.

## N1 (the "one barrier fewer" claim) - FIXED at 16712baae; the review confirms the correction; re-verified against source this run; no action

The review verifies the correction (REVIEW-RESULT.md:65-71), and I re-checked the count first-hand against the
current source before relying on it: `grep -n __syncthreads` over dsa.cu gives :89 (index_score_i8_kernel, a
different kernel), then :142, :147, :161 (three per radix pass, x 4 passes = 12 at runtime) plus :182 and :203 -
so topk_kernel runs 14 runtime barriers, unchanged before and after the F1 fix. No action; the manager's GPU
checklist item 2 below cites no barrier removal.

## N2 (the second run's out-of-bounds `ls /opt/llm`) - closed by the review; this run stayed strictly inside the worktree

The review closes it (REVIEW-RESULT.md:73-74). This run's only commands that leave the worktree are `command -v`
PATH lookups; no path outside the worktree was read, listed or written. Nothing to fix in the tree.

## F3 (the real-weight NC BAR) - no action: card-box action, as the review states

The plan's goldens are "not in git" and sit at /opt/llm/models/... (PLAN-nc-n0-5.md:28), outside this worktree,
which this run's brief bars me from reading. The in-git leg of the BAR stays green - re-run first-hand this run:
nemochonk_dsa_test 1289 checks 0 failed, with every report figure reproducing to the digit (below).

## F4 (the int8 TC / WMMA paths) - no action: N0.11's, as the review accepts

The scoping stands, recorded at the point of use (dsa.cu:17-20: "This tree has no nvcc and no hipcc, so what lands
is the one path whose arithmetic the CPU test pins"); the dp4a path remains the bit-for-bit-pinned arithmetic
reference the TC/WMMA variants will be tuned against. The review re-argues the scoping against PLAN-nc-n0-5.md:12
and ref/PLAN-nemochonk.md:322 (REVIEW-RESULT.md:76-84); nothing disturbs it.

## I1 (ord_key orders -0.0 below +0.0; the CPU core treats them equal) - declined again, reconsidered this run; no change

The review accepts the standing decline (REVIEW-RESULT.md:86-88), and I reconsidered the one-line option this run
before confirming it stays declined. The asymmetry, verified against source: ord_key (dsa.cu:28-32) maps -0.0
(bits 0x80000000, sign set) to ~b = 0x7FFFFFFF and +0.0 to b | 0x80000000 = 0x80000000, so the device's unsigned
key orders -0.0 strictly below +0.0 while the CPU core's float compare treats them equal - a divergence that can
only surface if a -0.0 sits exactly at a top-k cut against a +0.0 neighbor, which neither the fixtures nor the
synthetic rows carry (measure-zero for the parity path, as the review states). The one-line option (ord_key
returning +0.0's ordered key for both zeroes, plus a device-test row with -0.0 and +0.0 at the cut) stays recorded
for the manager; on a box with no toolkit, landing it now would break the property the manager's compile relies on
- that the card box compiles exactly the sources the CPU runs tested - for zero measurable gain, so folding it
into the next card-box touch remains the right call. No change this run.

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
- ctest --test-dir scratch/build -R "^nemochonk_dsa_test$" (scratch/fix5-dsa-test.log): nemochonk_fixtures +
  nemochonk_dsa_test, 2 of 2 Passed, with its FIXTURES_REQUIRED dependency.
- The binary's own stdout (scratch/fix5-dsa-test-stdout.log): "nemochonk_dsa_test: 1289 checks, 0 failed", every
  report figure reproducing to the digit - score rel 0.00e+00 vs ref.py; 2.89e-07 / 3.19e-07 (f32 blk.2/blk.5) and
  2.57e-07 / 8.82e-07 (mx) vs llama.cpp 3ea58b12's own seams; int8 4.29e-03 / 3.80e-03 / 4.75e-03 / 4.25e-03 and
  0.0116 over 64 rows; 0 unexplained flips on both paths (the int8 path flips 2-4 picks per seam, every one a
  near tie the rule explains); top-2048 at n = 2047, 2048, 2049, 4095, 4096, 4097, 65536, 262144, 1048576 in
  position order.
- ctest -R "^nemochonk_dsa_device_test$" (scratch/fix5-device-test.log): 1 of 1 Passed; the binary directly
  (scratch/fix5-device-test-stdout.log): "31 checks, 0 failed" - including the {5,5,5,3} topk-2 F1 case
  (dsa_device_test.cpp:161-173) and the all-tied row (:128-142).
- All under CUDA_VISIBLE_DEVICES= and TMPDIR=$PWD/scratch; no other test module run (the full ctest suite and the
  base tests are not plan-named for N0.5, as every prior run records).
- tools/review_lint.py over REVIEW-RESULT.md: OK (re-run this run; the lint is the review's own gate, cited for
  the record).

## Process

One commit, named-path only: this report (a named-path replace of the previous run's copy per the house pattern).
No code edited - dsa.hpp, dsa.cpp, dsa.cu, dsa_launch.cu, the CMake files, serve/, include/, src/ and engines/ are
untouched by this run; the working tree's only change is this file. No GPU: no CUDA/HIP test binary, no engine, no
nvidia-smi; nvcc/hipcc/clang verified absent by `command -v` PATH lookups only. Relative paths only. No cd, no git
stash, no pkill -f / pgrep -f; no sub-agents; no questions asked. The plan-named modules ran one at a time under
CUDA_VISIBLE_DEVICES= and TMPDIR=$PWD/scratch; scratch files and logs under scratch/ only (fix5-dsa-test.log,
fix5-dsa-test-stdout.log, fix5-device-test.log, fix5-device-test-stdout.log). Plain commit message, authorship Ken
Sanislo, no Co-Authored-By / Claude-Session / Assisted-by / Signed-off-by trailers; no push.