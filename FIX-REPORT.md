# FIX-REPORT nc-n0-5 - disposition of every finding of the re-review's REVIEW-RESULT.md (written 12-19, unattended fix run)

Responds to REVIEW-RESULT.md (VERDICT: FIX-FIRST, at 81cbca5f5) against PLAN-nc-n0-5.md, REPORT-nc-n0-5.md and the
previous run's FIX-REPORT.md (1a396532e, whose copy this file replaces per the house pattern). The findings: one
already-fixed correctness item (F1, fixed at f6b575cd0 and verified by the review), one binding-clause item no
in-worktree change can close (F2, the plan's required nvcc/HIP compile - re-verified here and handed back with the
commands re-checked), one documentation nit (N1 - fixed and committed this run, 16712baae), one disclosed INFO
(N2, acknowledged), two follow-ups needing no coder action (F3, F4), and one considered-and-declined INFO (I1,
which the review accepts). This run edited no code: the only commit before this report is the N1 correction, and
the re-verifications below are all CPU-only - no GPU test binary, no engine, no nvidia-smi; the two plan-named
modules were run one at a time under CUDA_VISIBLE_DEVICES= and TMPDIR under scratch/; logs under scratch/ only.

## F1 (previous review's leg 2, the margin divergence) - already FIXED at f6b575cd0; re-verified here; no action

The re-review verifies the fix line by line (REVIEW-RESULT.md:36-61); I re-checked the derivation first-hand
against the f6b575cd0 diff and the current source. topk_kernel's margin (dsa.cu:195-201) is now the CPU core's
(k+1)-th-largest definition (dsa.hpp:233, `*margin = thr - nxt`): after the four radix passes `remaining` is
exactly k - a, `a` accumulates the strictly-greater counts and `b` the at-cut counts, so `a + b > k` is precisely
"the ties at the cut reach past the k-th position", where the (k+1)-th largest IS the cut (margin 0); otherwise
the margin is the cut minus the largest ordered key strictly below it (dsa.cu:165-175, :199-200), with the
0-sentinel fallback covering a row with nothing below. The dense path (dsa.cu:129-133) is untouched and dsa.hpp /
dsa.cpp are not in the fix commit, so the parity run still pins the same CPU arithmetic. Re-run first-hand at
this HEAD (below): nemochonk_dsa_test 1289 checks 0 failed, nemochonk_dsa_device_test 31 checks 0 failed
including the review's {5,5,5,3} topk-2 case. Nothing left to do.

## F2 (the binding compile, conformance row 8) - re-verified as NOT closeable in-worktree; handed back to the manager

The plan's required item "CUDA/HIP sources must compile (nvcc sm_75 for CUDA; HIP -fsyntax-only for gfx1201 where
you can)" (PLAN-nc-n0-5.md:13) is the sole FIX-FIRST driver, and the re-review's conclusion stands after my own
first-hand re-verification this run:

- No toolkit on this box: `command -v nvcc` and `command -v hipcc` both fail (the review's own re-verification
  method; PATH lookups only, nothing read or listed outside the worktree).
- No toolkit in the tree either: a search of the whole worktree finds no nvcc or hipcc file, and third_party/
  carries beellama.cpp, exllamav3, ggml and wheels only. There is no in-tree compiler that can see the
  `<<<...>>>` syntax.
- No in-worktree code change closes the row (the review's conclusion, REVIEW-RESULT.md:77-78), the plan file is
  orchestrator-provided and git-excluded and stays untouched, and no PLAN-UPDATE / RCA file exists or is named
  binding by the plan - so I wrote none. The disposition is the manager's, exactly as both reviews say: run the
  compile on the card box, or have Ken amend the plan.

Fresh in-worktree evidence this run (CPU only, logs under scratch/):

- synchk re-run (scratch/rereview2-synchk.log): g++ -fsyntax-only rc 0 on both dsa.cu and dsa_launch.cu with the
  4 launch expressions stripped from dsa_launch.cu (0 in dsa.cu, which spells none); the -Wunused warnings are in
  the stripped scratch copies only, never in the tree's sources - the argument lists stay type-checked against the
  kernel declarations.
- New this run: the stripped sources also pass g++ -std=c++17 -fsyntax-only (rc 0 on both), so the handoff's
  `nvcc -std=c++17` flag needs no bump - the kernel sources use no C++20-only syntax.
- hipcheck re-run (scratch/rereview2-hipcheck.log): 0 findings over 10 files.
- Both plan-named modules re-run green at this HEAD (below), and `ninja -C scratch/build` reports no work to do -
  no code has changed since the review's run (81cbca5f5, 16712baae and this report touch markdown only), so the
  card box compiles exactly the sources these runs tested. The compile is owed AT THE CURRENT HEAD because the F1
  fix touches dsa.cu (dsa.cu's code is f6b575cd0's, unchanged since).

Commands for the manager (card box, repo root; re-checked this run: `-I models` resolves the
`nemochonk/kernels/...` includes at dsa.cu:21-22 and dsa_launch.cu:5, and the family's CMake wires both files
into nemochonk_kernels under MAYA_ENABLE_CUDA / MAYA_ENABLE_HIP - models/nemochonk/CMakeLists.txt:12-14 - so
either route covers them):

- CUDA: `nvcc -std=c++17 -arch=sm_75 -I models -c models/nemochonk/kernels/dsa.cu -o scratch/dsa_sm75.o`
  and the same for kernels/dsa_launch.cu.
- HIP: `hipcc -fsyntax-only --offload-arch=gfx1201 -I models models/nemochonk/kernels/dsa.cu` and the same for
  kernels/dsa_launch.cu.

On the launch syntax specifically: there are four launch sites (dsa_launch.cu:15, :21, :28, :34, verified against
the file, which has not changed since 201b9fed6 - the reviews' ":16, :26, :36" citation does not match it), each
passing only scalar grid/block/shared-memory expressions (blocks/T, 256, kTopkBlock, 0/shm) and the stream
parameter. synchk type-checks the argument lists through the stripped call; the bracket syntax itself first meets
a real front end in the card-box compile - the part no check in this worktree covers, as both reviews state.

## N1 (the "one barrier fewer" claim) - FIXED this run, commit 16712baae

The review is right and I verified it against the f6b575cd0 diff and the current source before correcting
anything: the `__syncthreads()` the fix removed between the old scan block and the old margin block is replaced
by one added after the merged block (dsa.cu:203), so topk_kernel has 5 `__syncthreads()` in source before and
after (3 per radix pass at dsa.cu:142, :147, :161, x 4 passes, plus :182 and :203) and 14 at runtime either way.
The code is correct with the count as it stands - the merged block reads below_s after the sync at :182 and its
base_eq/base_sel writes are visible to the placement loop after the sync at :203. Commit 16712baae corrects both
wrong claims in the previous FIX-REPORT.md (its :30-31 "one barrier fewer" and its :106-108 "removed one
barrier"); this report replaces that file and carries the corrected fact. The same claim in the 1a396532e commit
message stays as history - not rewritten. No code change; the manager's GPU checklist item 2 below no longer
cites a barrier removal.

## N2 (INFO, the prior run's out-of-bounds `ls /opt/llm`) - acknowledged; nothing to fix in the tree

The prior fix run disclosed it rather than hiding it, read no file contents from it, and it affects no technical
finding - the toolkit absence is independently true on this box (re-verified first-hand this run, above). This
run stayed strictly inside the worktree: the only commands that leave it are `command -v` lookups against PATH
(the review's own re-verification method); no path outside the worktree was read, listed or written.

## F3 (the real-weight NC BAR) - no action: card-box action, as the review states

The plan's goldens are "not in git" and sit at /opt/llm/models/... (PLAN-nc-n0-5.md:28), outside this worktree,
which this run's brief bars me from reading. The in-git leg of the BAR stays green - re-run first-hand this run:
nemochonk_dsa_test 1289 checks 0 failed, with every report figure reproducing (score rel 0.00e+00 vs ref.py;
2.89e-07 / 3.19e-07 f32 and 2.57e-07 / 8.82e-07 mx vs llama.cpp; int8 4.29e-03 / 3.80e-03 / 4.75e-03 / 4.25e-03
and 0.0116 over 64 rows; 0 unexplained flips; top-2048 at n = 2047..1048576 in position order).

## F4 (the int8 TC / WMMA paths) - no action: N0.11's, as the review accepts

The scoping stands, recorded at the point of use (dsa.cu:18-20); the dp4a path remains the bit-for-bit-pinned
arithmetic reference the TC/WMMA variants will be tuned against. The F1 fix does not touch the decision.

## I1 (ord_key orders -0.0 below +0.0; the CPU core treats them equal) - declined, accepted by the review; no change

The review accepts the decline. The one-line option (ord_key returning +0.0's ordered key for both zeroes, plus a
device-test row with -0.0 and +0.0 at the cut) stays recorded for the manager; folding any further ord_key change
into the card-box compile touch remains the right call on a box with no toolkit. Measure-zero for the parity path
either way.

## GPU work owed to the manager (listed, not run here)

This run touched no GPU binary, the engine or nvidia-smi; everything above was CPU-only.

1. Compile kernels/dsa.cu and kernels/dsa_launch.cu AT THE CURRENT HEAD (the F1 fix touches dsa.cu; no code has
   changed since f6b575cd0) under nvcc sm_75 and under HIP -fsyntax-only gfx1201, and check the `<<<...>>>`
   launch syntax at dsa_launch.cu:15, :21, :28, :34 - the plan's required compile (F2), the sole FIX-FIRST
   driver. Commands above.
2. Real device execution past blockDim 1: the radix histogram's atomicAdd across threads, the kTopkBlock = 1024
   shared scan (dsa_device.hpp:16), the __syncthreads placement (the F1 fix did NOT remove a barrier - the count
   is unchanged at 14 runtime barriers in topk_kernel, N1), the dynamic shared-memory size
   index_scores_i8_device requests, and the launch configurations.
3. The NC BAR on real weights, against the goldens the plan places at /opt/llm/models/... (F3).
4. top-2048 over 1,048,576 keys on the device (the CPU core does it; the kernel's radix is exercised in-worktree
   only to 262144).
5. The int8 tensor-core / WMMA score paths, if N0.11 wants them (F4).

## Tests re-run first-hand this run (plan-named modules, one at a time, CPU only)

- `ninja -C scratch/build`: no work to do - the binaries match the current sources (no code changed since the
  review's run).
- ctest -R "^nemochonk_dsa_test$" (scratch/rereview2-dsa-test.log): nemochonk_fixtures + nemochonk_dsa_test, both
  Passed; the binary's own stdout (scratch/rereview2-dsa-test-stdout.log): "nemochonk_dsa_test: 1289 checks,
  0 failed".
- nemochonk_dsa_device_test run directly (scratch/rereview2-device-test-stdout.log): "31 checks, 0 failed" -
  including the review's {5,5,5,3} topk-2 case and the all-tied row.
- Both under CUDA_VISIBLE_DEVICES= and TMPDIR=$PWD/scratch; no other test module run (the full ctest suite and
  the base tests are not plan-named for N0.5, as the prior run records).

## Process

Two commits, named-path only: 16712baae (the N1 correction to FIX-REPORT.md) and this report (a named-path
replace of the previous run's copy per the house pattern). No code edited - dsa.hpp, dsa.cpp, dsa.cu,
dsa_launch.cu, the CMake files, serve/, include/, src/ and engines/ are untouched by this run. No GPU: no
CUDA/HIP test binary, no engine, no nvidia-smi. Relative paths only; the only commands leaving the worktree are
`command -v` PATH lookups. No cd, no git stash, no pkill -f / pgrep -f; no sub-agents; no questions asked. The
plan-named modules run one at a time under CUDA_VISIBLE_DEVICES= and TMPDIR=$PWD/scratch; scratch files and logs
under scratch/ only (rereview2-synchk.log, rereview2-hipcheck.log, rereview2-dsa-test.log,
rereview2-dsa-test-stdout.log, rereview2-device-test-stdout.log). Plain commit messages, authorship Ken Sanislo,
no Co-Authored-By / Claude-Session / Assisted-by / Signed-off-by trailers; no push.