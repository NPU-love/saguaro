# FIX-REPORT - nc-n0-4: the REVIEW-RESULT.md findings fixed

Scope: every finding of REVIEW-RESULT.md (verdict FIX-FIRST at 976fac88d) - the one FIX-FIRST driver F1 and the
two cheap nits N1 / N2 - fixed and committed one per finding, then this report. I1-I3 are the review's own
informational rows (routed / accepted / not re-litigated); nothing is owed on them here. All three fixes are
committed on this branch: F1 f69183773, N2 7a05f1c42, N1 9db9e3c9b. No GPU was run - the only toolkit activity
was the nvcc sm_75 compiles below, builds not runs; every test ran CPU-only.

## Findings -> what changed

### F1 (FIX-FIRST): the sm_75 prep read uninitialized shared memory on tail chunks - FIXED

- The bug (the review's): `gdp_chunk_sm75_prep_kernel` stages the k rows, computes the Grams and folds A in
  place under `tid < M` only, so on a tail chunk (any T % 16 != 0, M = r*n < 48) the `skk` rows >= M are never
  written - but the T solve runs for all 48 columns and reads `skk[t * at + kk]` for every t < 48. The
  indeterminate bits flow through the scan's D^T (every lower tile row), the hi/lo split and the state GEMM,
  where zero-padded K rows save only finite garbage - NaN/Inf bits give NaN x 0 = NaN, an indeterminate state
  on any cc >= 75 card.
- The fix (f69183773, models/nemochonk/kernels/gdp_chunk.cu:676-680): after the A-fold's `__syncthreads()`,
  zero skk's dead rows - the flat range [M*48, 48*48), strided across the kernel's 128 threads
  (`for (e = tid; e < dead; e += 128)`) - under a second `__syncthreads()` before the solve. This is the
  review's verified fix shape (scratch/review-sm75-fixdiag.cu) with the zeroing parallelised across the 128
  threads as the review permits (its diagnostic's 48-threads-write-the-same-zeros shape was correct but
  redundant); the extra syncthreads is the review's own shape and is required - the solve reads rows zeroed by
  other threads. With the dead rows zeroed the solve is clean for every column: dead columns i >= M get the
  harmless identity T (tc[i] = 1, tc[t] = 0 - s with s = 0), live columns' rows >= M get 0. The zeroing writes
  only dead rows, disjoint from the fold's live-row writes, so no race with it.
- Verification: the plan's compile rule re-run at the edit -
  `/usr/local/cuda/bin/nvcc -std=c++20 -arch=sm_75 -Xcompiler -Wall -Xcompiler -Wextra
  -D NEMOCHONK_BACKEND_CUDA=1 -I models -c models/nemochonk/kernels/gdp_chunk.cu` -> rc 0, zero output
  (scratch/fix-nvcc/sm75.log). Compile only, no card - the device path cannot run here; the review's
  line-by-line analysis (the other tiers clean on the same point) is unchanged by this edit, which touches
  only the sm_75 prep. The CPU tests re-run green (below) - they exercise the CPU backend, which the edit does
  not touch, and confirm no collateral damage.
- Not verified on a card (cannot be here): the fix's effect on device memory. The manager's card run must
  include a tail-chunk case (T % 16 != 0 - the F1 shape; the fixture test's own T = 40 = 16+16+8 is the same
  geometry) in the parity set, as the review's GPU list requires.

### N1 (nit): CMakeLists.txt lost its trailing newline - FIXED

- 9db9e3c9b: models/nemochonk/CMakeLists.txt now ends `endif()` + 0x0a (verified with
  od). Cosmetic; no semantic change; the ctest re-run below confirms registration is undisturbed.

### N2 (nit): gdp_chunk_path()'s per-device cache was unprotected - FIXED

- 7a05f1c42 (models/nemochonk/kernels/gdp_chunk.cu:1369-1396): the `static known[]/cached[]` flags now sit
  under the same mutex shape as `wmma_optin` right above - one `std::mutex`, a single `lock_guard` acquire per
  call, the check inside the lock, no nesting. Two threads making the first call on a device no longer race on
  the flags (the review: benign in practice, formally a data race). `<mutex>` was already included; the cache
  is consulted once per `gdp_chunk_prefill` dispatch, so the lock's cost is immaterial.
- Verification: the compile rule re-run at the edit - same nvcc invocation, rc 0, zero output
  (scratch/fix-nvcc/sm75-n2.log). Build only, no card.

### I1 / I2 / I3 - no action owed

- I1: the review's open questions, accepted as routed (r = 3 hardcoded for N0.2; the TC tiers refusing
  non-family geometry; the device kernels compile-verified only - the card parity set must include a
  tail-chunk case, per F1; the ~604 MB workspace at rows = 64 for N0.11; the MANAGER NOTE N/A). Unchanged by
  these fixes; the tail-chunk requirement is carried into the GPU list below.
- I2: the full-tree ctest was not run by the review (not plan-named). Not run here either; the plan-named
  scope is the nemochonk label, re-run below (7/7).
- I3: the N0.1/N0.3 merge content, not re-litigated. Unchanged.

## Tests and builds re-run at the fixed HEAD (CPU only, one module at a time, CUDA_VISIBLE_DEVICES= +
## TMPDIR=scratch/tmp)

- Build: the five chunk TUs force-rebuilt (touch + ninja -C scratch/build), rc 0, zero warnings
  (scratch/fix-build.log).
- nemochonk_gdp_chunk_gate_test: **ok** (scratch/fix-gate.log).
- nemochonk_gdp_chunk_test: **21 checks, 0 failed, worst rel 9.48e-07** (scratch/fix-chunk.log) - every figure
  reproducing the review's to the digit (explicit-T == serial solve 6.03e-16; col_scan state == T-form
  rebuild 2.49e-07; edges no-op, Fma tile max 16).
- nemochonk_gdp_chunk_fixture_test: **74 checks, 0 failed, worst rel 7.58e-07** (scratch/fix-chunkfix.log) -
  f32 core 3.8e-07 / state 3.8e-07 / vs-llama 7.6e-07; mx 4.9e-07 / 4.2e-07 / 4.2e-07, the review's figures
  exactly.
- ctest -L nemochonk: **7/7 passed** (scratch/fix-ctest.log) - also confirming the N1 CMakeLists edit left
  registration intact.
- The plan's compile rule (PLAN-nc-n0-4.md:13): the CUDA half re-run twice at the fixed HEAD (after F1, after
  N2), rc 0 zero output both times; sm_61 remains uncompilable on nvcc 13.1 (--list-gpu-arch starts at
  compute_75, as the review re-verified); the HIP half's where-you-can clause is void on this box (hipcc /
  clang++ absent, no /opt/rocm - the review's probe, not repeated) and stays routed to the manager below.

## GPU work owed to the manager (none run here - no CUDA/HIP test binaries, no engine, no nvidia-smi; the
## only toolkit activity was the two nvcc sm_75 compiles, builds not runs)

1. **F1's fix has landed** (f69183773) - the card run may proceed; it must include a tail-chunk case
   (T % 16 != 0) in the parity set, the F1 shape, since the fix is device-only and compile-verified here.
2. The HIP half of the compile rule: `hipcc -fsyntax-only gfx1201` + a real HIP build of nemochonk_kernels
   (toolkits only; absent on this box).
3. The device-memory harness before any GPU parity run (the tests pass host std::vector pointers;
   gdp_chunk.hpp:198-200 states the convention).
4. The per-tier device-vs-CPU parity - with the tail-chunk case in the set - and the tile/fragment
   correctness runs (REPORT-nc-n0-4.md's card checks #2-#4).
5. The real-weight new_state seam with N0.2's slice goldens (card check #5).

N0.11 (gfx1201 tuning) is separate work, as the review records.

## Process disclosure

Stayed inside the worktree; relative paths only; no cd, no git stash, no pkill -f / pgrep -f; no sub-agents;
no questions asked. No GPU: no CUDA/HIP test binary, no engine, no nvidia-smi - the only toolkit activity was
the two nvcc sm_75 compiles (the plan's compile rule and the "build GPU code" mandate; builds, not runs), and
the nvcc binary /usr/local/cuda/bin/nvcc (off PATH) is the same worktree-rule extension the N0.3 reviews
disclosed. serve/qfn_engine.py untouched (gdp_chunk.cu is not a generator input; no generator run owed).
Tests: the three plan-named modules one at a time under CUDA_VISIBLE_DEVICES= and TMPDIR=scratch/tmp, plus
ctest -L nemochonk once; logs under scratch/ (fix-build.log, fix-gate.log, fix-chunk.log, fix-chunkfix.log,
fix-ctest.log, fix-nvcc/). Commits: one per finding (f69183773 F1, 7a05f1c42 N2, 9db9e3c9b N1) plus this
report, named-path adds only, plain messages, no Co-Authored-By / Claude-Session / Assisted-by lines, no push.