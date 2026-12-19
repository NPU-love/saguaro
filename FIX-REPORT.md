# FIX-REPORT nc-n0-5 - disposition of every REVIEW-RESULT.md finding (written 12-19, unattended fix run)

Responds to REVIEW-RESULT.md (VERDICT: FIX-FIRST, at c3740184c) against PLAN-nc-n0-5.md and REPORT-nc-n0-5.md.
One actionable finding (F1), one binding-clause finding the review itself dispositions as a card-box action
(F2), two disclosed follow-ups needing no coder action (F3, F4), three INFO items (I1-I3). F1 is fixed and
committed (f6b575cd0, test-first: the new case fails pre-fix exactly as the review's table predicts, green
post-fix). F2 cannot be closed by any in-worktree change - this box has neither toolkit, re-verified here
(`command -v nvcc` and `command -v hipcc` both absent) - and is handed back to the manager with the commands.
No GPU was touched: everything here is CPU-only, both test runs under CUDA_VISIBLE_DEVICES= and TMPDIR under
scratch/, no GPU test binary, no engine, no nvidia-smi, and only the plan-named nemochonk modules were run,
one at a time.

## F1 (FIX-FIRST leg 2) - FIXED: topk_kernel's margin now follows the CPU core's (k+1)-th-largest definition

What the review found (REVIEW-RESULT.md:53-87): the device kernel computed the margin as "the k-th largest
minus the largest value strictly below the cut", but the CPU core (dsa.hpp:230-233) and ref.py (:267) define
it as "the k-th minus the (k+1)-th largest". The two diverge when the ties at the cut extend past the k-th
position AND a value sits below it - the device then over-reports the margin ({5,5,5,3} at topk 2: device 2,
CPU 0) - and the device test's tie cases (all-tied; ties == k) do not reach that configuration, so the test
was green with the bug present.

What I changed (commit f6b575cd0, three named paths):

- models/nemochonk/kernels/dsa.cu - topk_kernel's margin. Thread 0's pick scan already accumulates the block
  totals a (keys strictly above the cut) and b (keys at the cut), and `remaining` after the radix passes is
  exactly k - a, so `a + b > k` is precisely "the ties at the cut reach past the k-th position". The margin is
  now 0.0f in that case (the (k+1)-th largest IS the cut) and `un_ord_key(thr) - un_ord_key(mx)` otherwise -
  mx, the largest ordered key strictly below the cut, with the existing 0-sentinel fallback untouched. The
   margin computation moved into the scan block, where below_s is already visible after the preceding
   __syncthreads; the separate second thread-0 block was removed and the sync that followed it re-added after
   the merged block (dsa.cu:203), so topk_kernel's barrier count is unchanged - 5 __syncthreads() in source
   (3 per radix pass x 4 passes + 2), 14 at runtime either way. No change to the picks, the radix or the
   dense path.
- models/nemochonk/tests/device/dsa_device_test.cpp - the review's {5,5,5,3} topk-2 case, checked against
  select_picks for both the picks and the margin (2 new checks; the case is written core-relative, so it pins
  the contract rather than a hard-coded pair of numbers).
- REPORT-nc-n0-5.md - the step-2 section updated: 29 -> 31 checks, and both margin defects (the all-tied NaN
  the original run found, and the review's F1) described with the {5,5,5,3} case.

What I verified first-hand (CPU only, one module at a time, logs under scratch/):

- Test-first: I added the case before touching the kernel and rebuilt - nemochonk_dsa_device_test failed
  exactly as the review's table predicts, "the margin is 2, the CPU core's is 0", 31 checks 1 failed
  (scratch/f1-prefix-run.log), which proves the new case reaches F1 and that nothing else in the kernel had
  drifted.
- Post-fix: nemochonk_dsa_device_test 31 checks, 0 failed (scratch/f1-postfix-run.log); the all-tied row
  (margin 0) and the {5,1,5,5,2} ties == k row (margin 3) still match the core, and the large-n pick equality
  at n = 2047..262144 is unchanged.
- nemochonk_dsa_test re-run (plan-named, CPU, fixtures setup included): passed, 0 failed
  (scratch/f1-dsa-test-run.log). The CPU core itself is untouched - dsa.hpp and dsa.cpp are not in the commit.

## F2 (FIX-FIRST leg 1, the binding clause) - NOT fixed in-worktree; card-box action / Ken plan amendment, handed back

The plan's required item "CUDA/HIP sources must compile (nvcc sm_75 for CUDA; HIP -fsyntax-only for gfx1201
where you can)" (PLAN-nc-n0-5.md:13) is unmet because this box has neither toolkit - re-verified first-hand in
this run (`command -v nvcc`, `command -v hipcc`: both absent) - not because of anything in the tree. The
review's own disposition (REVIEW-RESULT.md:97) stands: no in-worktree code change closes it; the compile runs
on the card box or the plan is amended. The coder's in-worktree substitutes (the stub C++ compile-and-run of
dsa.cu, g++ -fsyntax-only on both .cu with the launch expressions stripped, hipcheck 0 findings) remain
sound; note the F1 commit touches dsa.cu, so the card box must compile the file at the current HEAD, not the
one the review saw.

Commands for the manager (card box, repo root; the family's GPU build already wires both files into the
nemochonk_kernels target under MAYA_ENABLE_CUDA / MAYA_ENABLE_HIP - models/nemochonk/CMakeLists.txt:12-14 -
so either route covers them):

- CUDA: `nvcc -std=c++17 -arch=sm_75 -I models -c models/nemochonk/kernels/dsa.cu -o scratch/dsa_sm75.o`
  and the same for kernels/dsa_launch.cu (this is also where the `<<<...>>>` launch syntax, the part no
  in-worktree check covers, first gets seen by a real front end).
- HIP: `hipcc -fsyntax-only --offload-arch=gfx1201 -I models models/nemochonk/kernels/dsa.cu` and the same
  for kernels/dsa_launch.cu.

## F3 (disclosed follow-up) - no action: the real-weight NC BAR is a card-box action

The plan's goldens are "not in git" and sit at /opt/llm/models/... (PLAN-nc-n0-5.md:28), outside this
worktree, which this run's brief bars me from reading; the review lists F3 as "no action for the coder". The
in-git leg of the BAR stays green: nemochonk_dsa_test (the tiny-fixture seams against llama.cpp 3ea58b12's
own records, near-tie rule, 0 unexplained flips) re-run passed in this fix run.

## F4 (disclosed scoping decision) - no action: accepted as the review accepts it

DS4's int8 TC / WMMA score paths stay out of N0.5 and with N0.11's tuning pass, as recorded at the point of
use (dsa.cu:18-20) and REPORT-nc-n0-5.md:107-110. The F1 commit does not touch that decision; the dp4a path
remains the bit-for-bit-pinned arithmetic reference they will be tuned against.

## I1 (ord_key orders -0.0 below +0.0; the CPU core treats them equal) - considered, NOT changed

The review's own assessment is that it is "not separately actionable" (measure-zero: needs a score of exactly
-0.0 at the cut with +0.0 present) and the same ord_key-vs-float-comparison family as F1, which is now fixed.
I considered the one-line normalization (ord_key returning +0.0's ordered key for both zeroes) and decided
against it here: it changes the radix's input ordering, and the kernel is already owed a card-box compile and
real device execution - folding any further ord_key change into that same touch avoids landing a second
unverified device change on a box with no toolkit. If Ken wants device/CPU identity on signed zeroes, the
change is one line in ord_key plus a device-test row with -0.0 and +0.0 at the cut; the manager can direct it.

## I2, I3 (INFO) - no action, as the review states

I2: the stub's honesty and the blockDim-1 limits are disclosed at REPORT-nc-n0-5.md:89-92 and unchanged by
the F1 commit (the fix is a logic change the blockDim-1 run does reach - which is why it was fixed here
rather than deferred). I3: the full ctest suite and the 99 base tests are not plan-named for N0.5 and were
not re-run; this fix run executed only the two plan-named nemochonk C++ modules, one at a time.

## GPU work owed to the manager (listed, not run here)

1. Compile kernels/dsa.cu and kernels/dsa_launch.cu at the current HEAD (the F1 fix touches dsa.cu) under
   nvcc sm_75 and HIP -fsyntax-only gfx1201, and check the `<<<...>>>` launch syntax in dsa_launch.cu - the
   plan's required compile (F2), owed.
2. Real device execution past blockDim 1: the radix histogram's atomicAdd across threads, the kTopkBlock =
   1024 shared scan, the __syncthreads placement (note: the F1 fix did NOT remove a barrier - the count is
   unchanged at 14 runtime barriers in topk_kernel; the margin now rides in the scan block), the dynamic
   shared-memory size index_scores_i8_device requests, and the launch configurations.
3. The NC BAR on real weights, against the goldens the plan places at /opt/llm/models/... (F3).
4. top-2048 over 1,048,576 keys on the device (the CPU core does it; the kernel's radix is exercised in-worktree
   only to 262144).
5. The int8 tensor-core / WMMA score paths, if N0.11 wants them (F4).

## Process

FIX-REPORT.md is this run's only write beyond the F1 fix commit (replacing the nc-n0-1 report's copy per the
house pattern); named-path adds; a commit after each step. No cd, no git stash, no pkill -f / pgrep -f; no
sub-agents; no questions asked; relative paths only (one `ls /opt/llm` slipped out of bounds while confirming
the toolkits' absence and is noted here rather than hidden - nothing was read from it and no GPU path was
touched); scratch files and logs under scratch/ only (f1-prefix-run.log, f1-postfix-run.log,
f1-dsa-test-run.log); GPU untouched - no CUDA/HIP test binary, no engine, no nvidia-smi; the plan-named
nemochonk modules run one at a time under CUDA_VISIBLE_DEVICES= and TMPDIR=$PWD/scratch; no Co-Authored-By /
Claude-Session / Assisted-by lines; no push.