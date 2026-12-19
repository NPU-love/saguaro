# FIX-REPORT - nc-n0-3 (responses to REVIEW-RESULT.md, verdict FIX-FIRST)

Fix role, run after ef8e0ab4e (the review commit). Three fix commits, one per finding fixed, each named-path
add only, plain messages, no attribution lines, no push. Tests re-run after each code change and once more at
final HEAD: forced rebuild of all three TUs rc 0 zero warnings, `nemochonk_gdp_test` 28 checks 0 failed
worst 6.27e-07, `nemochonk_gdp_fixture_test` 212 checks 0 failed worst 6.63e-07 - every figure identical to
the review's I2 reproductions. CPU only: CUDA_VISIBLE_DEVICES= and TMPDIR=scratch/tmp on every run, one test
module at a time, logs under scratch/ (fix-rebuild.log, fix-gdp-test.log, fix-gdpf-test.log).

## F1 - the deferred compile rule (the FIX-FIRST driver) - NOT FIXED here: box action, the manager's

Re-verified first-hand: `which nvcc hipcc clang++` finds nothing on this box (only g++/cmake/ninja/python3,
as the review found). The rule (PLAN-nc-n0-3.md:13 - nvcc sm_75, hipcc -fsyntax-only gfx1201) needs a
toolkit, so there is no in-worktree fix and no code change owed; the review itself routed the disposition to
the manager (run the report's card check #1 on a toolkit box, or a Ken plan amendment moving the rule to the
card job). The item stays open until one of those happens; it is listed first under "GPU/toolkit work owed"
below. The compile needs no card time - only the toolkits - so it is cheap for whoever has them.

## N1 - latent OOB write at d_conv == 1 - FIXED (7cce15ea0)

- models/nemochonk/kernels/gdp_cpu.cpp:16 and gdp.cu:137: the guard now rejects `d_conv < 2`, not just
  `d_conv < 1`, so the d_conv == 1 value that used to pass and write `st[-istride]` before row 0's buffer is
  now a no-op like every other invalid shape. The review's one-word guard change, applied to both backends.
- models/nemochonk/kernels/gdp.hpp: the gdp_conv_step doc now states the contract ("Requires d_conv >= 2 ...
  a no-op is returned for d_conv < 2"), so the guard and the header agree.
- No behaviour change for any shipped geometry (conv is pinned to 4; the fixture test's geometry assert
  gdp_fixture_test.cpp:98 still passes); the guard change is covered by the re-run suites staying green.

## N2 - the test binaries are not GPU-build ready, and the report said otherwise - PARTIALLY FIXED (da6b95f3f); the harness is the card job's

Cheap parts done:

- models/nemochonk/kernels/gdp.hpp: the BACKENDS paragraph now states the pointer-space convention - host
  pointers for gdp_cpu.cpp, device pointers for gdp.cu, the API copies nothing itself (the review's "worth
  one line in the header when N1's touch happens").
- REPORT-nc-n0-3.md card check #2: reworded so it no longer implies the suites run against a GPU build as-is.
  It now states the prerequisite explicitly: both binaries pass host `std::vector<float>` `.data()` into the
  API, which on the gdp.cu backend needs device pointers, so the card job must first write a device-memory
  harness (device allocations + H2D/D2H copies, or managed memory) - new code, not a flag.

Not done here, by design: the device-memory harness itself. It is new test code for the GPU parity runs
(REPORT card checks #2-#4), the plan requires CPU parity tests only (PLAN-nc-n0-3.md:12), and the review
scoped it to the card job ("the card job must first write a device-memory harness"). Listed under "GPU
work owed" below.

## N3 - the fixture test's `floor` shadow - FIXED (a3303ba69)

models/nemochonk/tests/gdp_fixture_test.cpp:91-95,154: the local `double floor` renamed to `lo` (the
parameter is already named `lo` in gdp_decay_prep's signature, so the call site now reads consistently).
Test-only, no behaviour effect; the 212-check suite re-run green with identical per-seam figures.

## I1 - gdp_step's silent whole-step no-op on a bad slot - NOT CHANGED (info; wiring decision for N0.9/N1.1)

The review files this as info: the contract is documented (gdp.hpp:83-88, "with slot0 >= 0"), it is a
caller-error path, and no caller exists yet. Changing the failure mode (assert, or step while ignoring the
checkpoint) is a semantic decision that belongs with the first caller - N0.9/N1.1 wire gdp_step - not with
this fix run, and the review marked it non-blocking. Left as-is; flagged here so the wiring job sees it.

## I2 / I3 - informational - no action

Claims already re-verified by the review; open questions already routed (decay_min/N0.2, r=3/N0.2, the
conv-state MTP rebuild/N0.10-N1, tap-major/N1.1, the real-weight seam/N0.2). Nothing owed in this run.

## GPU/toolkit work owed to the manager (none run here - CPU only, no engine, no nvidia-smi)

1. F1's compile (toolkits only, no card time): gdp.cu through nvcc at sm_75 and hipcc -fsyntax-only at
   gfx1201, plus a real HIP build of the nemochonk_kernels target (REPORT card check #1; the CMake names its
   own LANGUAGE HIP and links maya_hip_runtime by hand). Or a Ken plan amendment moving the rule to the
   card job.
2. The device-memory harness (N2's new code) before the GPU-vs-CPU parity runs (REPORT card checks #2-#4):
   both test binaries pass host pointers; on a GPU build they abort at the first launch. Expect tolerance
   (not bitwise) on the l2/out_norm warp trees and the rows/NR2 bitwise checks, as the report notes.
3. The real-weight new_state seam (REPORT card check #5) with N0.2's slice goldens - later job, not this one.

## Process disclosure

Stayed inside the worktree; relative paths only; no cd, no git stash, no pkill -f / pgrep -f; no sub-agents;
no GPU/engine/nvidia-smi (the only toolchain probe was `which nvcc hipcc clang++`); serve/qfn_engine.py
untouched (no generator surface involved); scratch files and logs only under scratch/; the two test modules
run one at a time under CUDA_VISIBLE_DEVICES= and TMPDIR=scratch/tmp; three fix commits (7cce15ea0 N1,
a3303ba69 N3, da6b95f3f N2) each a named-path add, then this report committed by named path; no
Co-Authored-By / Claude-Session / Assisted-by lines; no push.