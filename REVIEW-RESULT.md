VERDICT: FIX-FIRST

# REVIEW-RESULT - nc-n0-3 re-review (NemoChonk N0.3: the GDP kernel library, after the fix round)

Read-only review of `git diff 16db01c3afc789de9333b71beee67760b140a1d2..HEAD` against PLAN-nc-n0-3.md,
REPORT-nc-n0-3.md, FIX-REPORT.md and the refs the plan names (ref/PLAN-nemochonk.md section 7 row N0.3 at :314,
the NR2 guard at :418, sections 3-6, 9; ref/DECISIONS-ken-nemochonk.md). The range is now 19 commits: the N0.1
dependency merge 1052a7ea0 (verified empty against the N0.1 tip 02cc38626 - `git diff 02cc38626 1052a7ea0` is
empty; its content was reviewed MERGE-WITH-NITS at 02cc38626 and is not re-litigated here), the library
cd37c298e, the floor->lo nit d106cdf95, the report 0c3f487c6, the first review ef8e0ab4e (FIX-FIRST), and the
fix round since it: 7cce15ea0 (N1 the d_conv guard), a3303ba69 (N3 the fixture test's floor shadow), da6b95f3f
(N2 the pointer-space convention), 537afd587 (the FIX-REPORT). Chain authorship Ken Sanislo throughout, no
Co-Authored-By / Claude-Session / Assisted-by trailers (checked on every commit in range), local branch only
(no upstream configured - no push), clean tree at 537afd587.

## Verdict

FIX-FIRST - and no longer only on the deferral's letter. The plan's compile rule (PLAN-nc-n0-3.md:13, "CUDA/HIP
sources must compile (nvcc sm_75 for CUDA; HIP -fsyntax-only for gfx1201 where you can)") was deferred by the
coder (FIX-REPORT.md:10-17) on the stated ground that the box has no toolkit (REPORT-nc-n0-3.md:117,
FIX-REPORT.md:12). That ground is false, and the rule itself fails:

1. **nvcc 13.1 (V13.1.115) is installed on this box at /usr/local/cuda/bin/nvcc** - off PATH, which is why
   `which nvcc` (the only probe the report, the first review and the fix report ran) finds nothing. CMake's own
   finder locates it too: a probe project's `find_package(CUDAToolkit REQUIRED)` - the same call the root
   CMakeLists.txt:139 makes under -DMAYA_ENABLE_CUDA=ON - reports "CUDA toolkit: 13.1.115" and configures rc 0
   (logs scratch/review-nvcc-sm75.log context; the probe project was removed after the check). So the repo's
   own CUDA configure path would have compiled gdp.cu and failed.
2. **gdp.cu at HEAD does not compile.** `nvcc -std=c++20 -arch=sm_75 -Xcompiler -Wall -Xcompiler -Wextra -c
   models/nemochonk/kernels/gdp.cu` fails with 11 errors (scratch/review-nvcc-sm75.log). Root cause:
   `gdp_step_kernel` declares the value buffer as `const float* v` (models/nemochonk/kernels/gdp.cu:85) and the
   head dimension as `int64_t v` (models/nemochonk/kernels/gdp.cu:87) - a duplicate parameter name, ill-formed
   C++; nvcc flags it at gdp.cu:87 and the other 10 errors are all downstream uses of the ambiguous `v`
   (gdp.cu:92-106). The file has never been through any toolkit (the report says so honestly at
   REPORT-nc-n0-3.md:122-123), and this is exactly the bug class the plan's compile rule exists to catch.
3. **The fix is two tokens.** On a scratch copy with only the buffer parameter renamed (`const float* v` ->
   `vbuf` at gdp.cu:85 and its single use at gdp.cu:96), the whole file compiles rc 0 with zero warnings under
   the same nvcc sm_75 -Wall -Wextra invocation (scratch/review-gdp-fixdiag.cu, scratch/review-nvcc-sm75-fixdiag.log,
   scratch/review-gdp-fixdiag.o). So nothing else in the file is broken; renaming the dimension parameter (with
   its uses at gdp.cu:92-94,96,102,105-106) is the equivalent alternative.

Per the brief's binding clause a required item missing or deferred is FIX-FIRST whatever the reason given - and
here the reason is factually wrong and the rule's property demonstrably does not hold. The fix needs no manager
and no card: rename the duplicate parameter, recompile with /usr/local/cuda/bin/nvcc at sm_75, correct the
false "no nvcc" claims (REPORT-nc-n0-3.md:117, FIX-REPORT.md:12) and re-point card check #1 (REPORT-nc-n0-3.md:125-127)
so the CUDA compile is recorded as done in-repo; the HIP -fsyntax-only gfx1201 half stays with the manager's
card box ("where you can" - hipcc and clang++ are genuinely absent: PATH probes find nothing, no /opt/rocm).
The duplicate name is a language-level error, so hipcc would fail on it too - the fix must land before the
manager's gfx1201 check can pass. Everything else in the range is mergeable; the nits and info below go with it.

What the coder could and did do on this box was done and verified: the portable computation body
(models/nemochonk/kernels/gdp_body.inc) IS compiled by g++ and run (gdp_cpu.cpp includes it; ninja no-work at
HEAD over the three nemochonk TUs - the fix round's rebuild covers it - scratch/review2-rebuild.log), and both
parity suites reproduce the report to the digit (I2 below). The CPU backend is sound; the defect is confined to
the never-compiled .cu wrappers.

## Findings

### F1 - FIX-FIRST driver: the compile rule deferred on a false premise, and the source fails it (models/nemochonk/kernels/gdp.cu:85,87)

- Required: PLAN-nc-n0-3.md:13 - "CUDA/HIP sources must compile (nvcc sm_75 for CUDA; HIP -fsyntax-only for
  gfx1201 where you can)".
- State: deferred by the coder (FIX-REPORT.md:10-17) because "this box has no nvcc, no hipcc, no clang++"
  (REPORT-nc-n0-3.md:117, repeated FIX-REPORT.md:12). False as to nvcc: 13.1 is at /usr/local/cuda/bin/nvcc
  (off PATH; `which` misses it; CMake's CUDAToolkit finder - root CMakeLists.txt:139 - finds it). And when the
  rule is actually run, gdp.cu fails: duplicate parameter name `v` in gdp_step_kernel (gdp.cu:85 `const float* v`
  vs gdp.cu:87 `int64_t v`), 11 errors, all downstream of the one name (scratch/review-nvcc-sm75.log).
- Verified fix shape: the buffer-parameter rename (gdp.cu:85 + the use at gdp.cu:96) makes the whole file
  compile rc 0, zero warnings, under `nvcc -std=c++20 -arch=sm_75 -Xcompiler -Wall -Xcompiler -Wextra`
  (scratch/review-nvcc-sm75-fixdiag.log). No other error in the file.
- Consequences the fix must carry: REPORT-nc-n0-3.md:117's "no nvcc" claim and FIX-REPORT.md:12's repeat are
  wrong and must be corrected; card check #1 (REPORT-nc-n0-3.md:125-127) must stop treating the CUDA compile as
  owed to the manager's box - it is runnable here and owed now; the first review's reassurance that "every cuda
  name gdp.cu uses is covered by include/maya/hip_compat/cuda_runtime.h" (grep-verified) stands but is no
  comfort - name coverage cannot catch a duplicate parameter, which is why only the toolkit adjudicates.
- The HIP half (hipcc -fsyntax-only gfx1201 + a real HIP build of the target) stays with the manager: hipcc and
  clang++ are absent (PATH; no /opt/rocm), and the rule says "where you can". The fix must land first - the
  duplicate name fails hipcc identically.
- Not a CPU-side defect: gdp_cpu.cpp is a separate TU; the parity suites are green (I2). With MAYA_ENABLE_CUDA/HIP
  OFF (the default) gdp.cu is not built, so the feature-OFF behaviour is untouched - the defect is latent exactly
  until someone enables CUDA, which is when the plan's rule bites.

### N2/N3/N4 - the first review's carried findings, all fixed and verified

- Previous N1 (the latent OOB write at d_conv == 1, gdp_body.inc:36-37): FIXED at 7cce15ea0 - the guards now
  reject `d_conv < 2` in both backends (gdp_cpu.cpp:16, gdp.cu:137) and the header states the contract
  (gdp.hpp:40-41). Verified in the diff; the fixture test's geometry pin (gdp_fixture_test.cpp:98, conv == 4)
  is unchanged, so no shipped geometry is affected.
- Previous N2 (the test binaries are not GPU-build ready; the report implied otherwise): FIXED as far as
  worktree scope goes at da6b95f3f - gdp.hpp:20-21 now states the pointer-space convention (host pointers for
  gdp_cpu.cpp, device pointers for gdp.cu, the API copies nothing), and REPORT card check #2 is reworded with
  the device-memory-harness prerequisite stated up front. The harness itself remains card-job work (the plan
  requires CPU parity tests only, PLAN-nc-n0-3.md:12) - accepted, listed under GPU work owed.
- Previous N3 (the fixture test's local `floor` shadow): FIXED at a3303ba69 - gdp_fixture_test.cpp:91-95,154
  now use `lo`; grep shows no local `floor` left anywhere in models/nemochonk (only the `has_floor` parameter
  name and prose). Test-only, no behaviour change; the 212-check suite re-ran green at the fix round and here.
- Previous I1 (gdp_step's silent whole-step no-op on `ckpt != nullptr && slot0 < 0`, gdp_cpu.cpp:65, gdp.cu:184):
  left as-is by the coder with reasons (FIX-REPORT.md:52-57: documented caller-error contract at gdp.hpp:85-90,
  no caller yet, the failure-mode decision belongs to N0.9/N1.1's wiring). Accepted - still info.

### I2 - claims re-verified first-hand at this HEAD (all reproduced)

- `nemochonk_gdp_test`: 28 checks, 0 failed, worst f32-vs-f64 rel 6.27e-07 (scratch/review2-gdp-test.log) -
  identical to the report and the first review; per-section figures match (conv 8.15e-08 + exact slide,
  silu/sigmoid 1.22e-07, l2 5.7e-08, decay 1.21e-07, out_norm bitwise, step core 6.27e-07 / state 1.1e-07,
  rows bitwise, NR2 slots 0..18 worst 1.23e-07).
- `nemochonk_gdp_fixture_test`: 212 checks, 0 failed, worst rel 6.63e-07 (scratch/review2-gdpf-test.log);
  per-seam figures match to the digit (f32: conv 1.6e-07, qkv 1.8e-07, step 3.7e-07, state 1.2e-07,
  vs-llama.new_state 6.6e-07, norm+wo 8.3e-08; mx: 1.8e-07 / 1.7e-07 / 6.1e-07 / 1.2e-07 / 2.2e-07 / 0).
- Build state: ninja no-work at HEAD over nemochonk_kernels + both test binaries (scratch/review2-rebuild.log)
  - the fix round's rebuild covers the three changed files, so the binaries I ran are HEAD's. Both runs under
  CUDA_VISIBLE_DEVICES= and TMPDIR=scratch/tmp, one module at a time.
- The tests really exercise the change (re-checked line by line this round): the f64 references in
  gdp_test.cpp:54-98 are column-by-column transcriptions of ref.py's gdp() (verified against ref.py:222-229's
  decay-before-update fused into the u==0 contract pass at gdp_body.inc:58-64, ref.py:210-211's l2 eps on the
  squared norm, ref.py:72-78's rms_norm order, ref.py:205-208's conv tap order + slide, pinned bitwise against
  the golden at gdp_fixture_test.cpp:116-125); the NR2 test (gdp_test.cpp:354-508) is ref/PLAN-nemochonk.md:418's
  guard in full - depths 1-3 cycling, forced-wrong drafts (make_token's wrong branch, gdp_test.cpp:117-122),
  partial accepts 0-3, draft/no-draft final state AND every token's output bitwise, checkpointed == plain
  bitwise, and every slot u in 0..18 against an f64 update-count reference including mid-token remainder
  (gdp_test.cpp:461-494); the 28 + 212 CHECK counts reconcile with the code by hand. The launch mappings are
  sound on paper (one thread per (row, head, j), no barrier in the recurrence, full-warp shuffles with no early
  return before them - the step kernel's `j >= v` return is safe, checkpoint writes per-thread disjoint,
  gdp.cu:84-108; the out_norm warp tree gdp.cu:112-131 likewise) - sound on paper, but now also moot until F1's
  rename lands, since the file does not compile today.
- Feature OFF unchanged by construction: 0-line diffs in serve/ include/ src/ engines/ over the range (verified
  with git diff --stat); the generated serve/qfn_engine.py untouched and no generator source changed, so no
  generator run is owed. The diff is additive except .gitignore +1 (the models/nemochonk re-include) and root
  CMakeLists.txt +5 (`add_subdirectory(models/nemochonk)` at CMakeLists.txt:2908-2912, outside MAYA_BUILD_TESTS
  - safe: maya_warnings and maya_artifact are defined unconditionally at CMakeLists.txt:256/276, before the
  subdirectory, and the split if/endif pair is balanced; with MAYA_BUILD_TESTS OFF only the two INTERFACE/STATIC
  library targets build). No locks, no threads, no async in the library or tests; no stdout-interleaving
  surface (single-threaded tests, sequential prints).
- No SAGUARO_* env knobs (CFG-2): grep clean over models/nemochonk/ and tools/nemochonk/ (0 hits). No
  requantizing / no Saguaro-made quants: N/A - FP32 state math, no quantization code. No absolute paths outside
  the repo and no secrets in the new code (grep over kernels/, tests/ and tools/nemochonk/: no /opt, /data, /tmp,
  /home hits; the only "token" hits are the sequence-token prose).
- D-043 verified: the forbidden Maya paths (src/nemochonk, tests/nemochonk, src/qwen4moe) are absent from the
  tree and this branch's history never touched them (git log HEAD over those paths is empty). tools/nemochonk/
  is this repo's own directory created in N0.1. Provenance: the math is the repo's ref.py transcription of
  llama.cpp 3ea58b12 (MIT) plus the repo's own QFN/DS4 design precedent.
- Commit hygiene: named-path adds only - 7cce15ea0 the 3 kernel files, a3303ba69 the 1 test file, da6b95f3f
  gdp.hpp + REPORT, 537afd587 FIX-REPORT.md only, ef8e0ab4e REVIEW-RESULT.md only; plain messages, no
  attribution lines, no push (no upstream).
- The full 103/103 ctest, the 210/210 + 23/23 build counts, the tools suite and check_env_ban were NOT re-run
  (not plan-named for this review; the two binaries direct cover this job's modules - same disclosure as the
  first review's I2).

### I3 - open questions accepted, with their routing (unchanged from the first review)

decay_min absent from the tiny GGUF and NANO_PARAMS (REPORT open question 1) -> N0.2; r = 3 hardcoded in the
fixture test (gdp_fixture_test.cpp:87, REPORT open question 2) -> N0.2 reads params.json; the conv state's MTP
rebuild is not in this library (REPORT open question 3) -> N0.10/N1; the tap-major conv layout vs QFN's
channel-major (REPORT open question 4) -> N1.1; the NC BAR's real-weight seam -> N0.2's slice goldens (the
tiny-level llama.cpp new_state comparison is done: 6.6e-07 f32 / 2.2e-07 mx, gdp_fixture_test.cpp:177-178).

### I4 - process: the "no toolkit" probe was PATH-only, three times over

The report (REPORT-nc-n0-3.md:117), the first review (ef8e0ab4e) and the fix report (FIX-REPORT.md:12) all
verified "no nvcc/hipcc/clang++" with `which` alone, and all three missed an installed toolkit off PATH. This
review's probes went further: `which` (finds nothing), the /usr/local/cuda default root (nvcc 13.1 present),
and a scratch/ CMake probe of `find_package(CUDAToolkit REQUIRED)` (found). Any future "no toolkit on this box"
claim in a review should carry the default-root and CMake-finder probes, not `which` alone.

## Plan conformance

| # | Item (source) | State |
|---|---|---|
| 1 | The N0.3 job: "GDP: conv4 + 3-update step + gated norm, rows dimension, FP32 state in QFN's (S, H_v, S) layout; MTP rollback by update count; CUDA/HIP one source" (ref/PLAN-nemochonk.md:314 via PLAN-nc-n0-3.md:3) | done (cd37c298e): gdp_conv_step (gdp.hpp:49), gdp_step (decay once + r=3 sequential rank-1 updates + readout, gdp.hpp:91), gdp_out_norm (gated norm, group 64, gdp.hpp:113), the rows dimension (test_rows bitwise), state (d, h, v) v fastest (gdp.hpp:11), rollback by update count (per-update checkpoint slots + gdp_rollback, gdp.hpp:101-105), ONE CUDA/HIP source (gdp.cu) - the source exists but does not compile (F1, row 7) |
| 2 | Build from: QFN gdn.hpp / gdn.cu; llama.cpp 3ea58b12 + #35025 (ref/PLAN-nemochonk.md:314) | done: the column/barrier-free layout mirrors QFN gdn.hpp (gdp.hpp:13-15), the update-count rollback is #35025's bug class pinned by the NR2 test; provenance MIT/ours (I2) |
| 3 | NR2 risk guard: "N0.3 test: drafts vs no drafts identical at depths 1-3 with forced-wrong drafts and partial accepts" (ref/PLAN-nemochonk.md:418) | done (gdp_test.cpp:354-508, re-run green at this HEAD: bitwise identity at depths 1-3, forced-wrong drafts, accepts 0-3, plus the slot-u update-count semantics vs f64, worst 1.23e-07) |
| 4 | LICENCE D-043: MIT sources only; never read/clone/copy/port Maya's src/nemochonk, tests/nemochonk, tools/nemochonk, src/qwen4moe (PLAN-nc-n0-3.md:7-9) | done: verified absent from tree and this branch's history (I2); the only nemochonk code in the diff is this job's and N0.1's |
| 5 | No Saguaro-made quants; published GGUFs as offered; no requantizing (PLAN-nc-n0-3.md:10-11) | done (N/A: no quantization code in this job - FP32 state math; the MANAGER NOTE's Q8_0-dense/BF16-dense shapes are N0.2's business) |
| 6 | N0 scope: libraries with CPU parity tests and the fake backend; no runtime dependency, no GPU, no card time (PLAN-nc-n0-3.md:12) | done: gdp_cpu.cpp is the CPU/fake backend the parity tests run; no runtime wiring (0-line diff in serve/ include/ src/ engines/); no GPU used (CUDA_VISIBLE_DEVICES= on every run; the F1 compile is a compile, not a run) |
| 7 | "CUDA/HIP sources must compile (nvcc sm_75 for CUDA; HIP -fsyntax-only for gfx1201 where you can)" (PLAN-nc-n0-3.md:13) | MISSING - the F1 driver: deferred by the coder on the false "no toolkit" premise, and the rule fails when run (gdp.cu:85/87 duplicate parameter, 11 nvcc errors). Fix in worktree: the two-token rename + the nvcc sm_75 compile recorded; the HIP syntax check stays with the manager's card box |
| 8 | Code under the family's library location (models/nemochonk or its kernels dir); one CMake target; tests in ctest (PLAN-nc-n0-3.md:14-15) | done: models/nemochonk/kernels/, one target nemochonk_kernels (models/nemochonk/CMakeLists.txt:14), both tests registered in ctest with the nemochonk label (CMakeLists.txt:27-54) |
| 9 | No SAGUARO_* env knobs (CFG-2) (PLAN-nc-n0-3.md:15) | done: grep clean (I2) |
| 10 | Minimal comments (PLAN-nc-n0-3.md:15) | done: contract comments only (layouts, the beta fraction, the slot semantics), the repo's style |
| 11 | REPORT-nc-n0-3.md: what was built, tests run with results, what the card checks later must prove (PLAN-nc-n0-3.md:16) | done (0c3f487c6; every figure re-verified - I2) - but the "no nvcc" claim (REPORT:117) is false (F1/N-claims) and card check #1's framing must move with the fix |
| 12 | Commit named paths only, plain message, no attribution lines, no push (PLAN-nc-n0-3.md:17) | done (verified per commit, including the four since the first review - I2) |

## Rules checked

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md is absent from this worktree - there is no plans/
directory; the job adds no runtime/engine/spec surface; the plan's own CFG-2 rule and D-043 were verified
directly instead). tools/review_lint.py: run on this file before the commit.

## GPU work owed to the manager (none run here - CPU only, no engine, no nvidia-smi)

1. The F1 fix first (worktree, no manager, no card): the gdp.cu:85/87 rename + the nvcc sm_75 compile recorded
   in the report. Until it lands, nothing GPU-side can pass - the duplicate name fails hipcc identically.
2. The HIP half of the compile rule: hipcc -fsyntax-only at gfx1201 + a real HIP build of the nemochonk_kernels
   target (the CMake names its own LANGUAGE HIP and links maya_hip_runtime by hand - the root's GLOB does not
   cover models/). hipcc/clang++ absent here (PATH; no /opt/rocm); the rule's "where you can" puts this on the
   card box. Toolkits only - no card time.
3. The GPU-vs-CPU parity runs (REPORT card checks #2-#4) need the device-memory test harness first (previous
   N2, fixed in docs only): both test binaries pass host std::vector pointers; on a GPU build they abort at the
   first launch (gdp.hpp:20-21 now states the convention). Device allocations + copies (or managed memory) are
   new code; expect tolerance (not bitwise) on the l2/out_norm warp trees and the rows/NR2 bitwise checks, as
   the report notes.
4. The real-weight new_state seam (REPORT card check #5) with N0.2's slice goldens - later job, not this one.

## Process disclosure

REVIEW-RESULT.md is the only file written (replacing the first review's copy per the house pattern) and
committed by named path. No code edited (the F1 fix is the coder's/manager's); scratch/ holds this review's
logs, the diagnostic copy and its .o (scratch/review-nvcc-sm75.log, scratch/review-nvcc-sm75-fixdiag.log,
scratch/review-gdp-fixdiag.cu/.o, scratch/review2-rebuild.log, scratch/review2-gdp-test.log,
scratch/review2-gdpf-test.log). No GPU/engine/nvidia-smi: the only toolkit activity was compiling gdp.cu and a
throwaway CMake probe (compiles need no card; the probe project was removed). Worktree-rule extension,
disclosed: adjudicating the plan's compile rule required probing the toolkit beyond PATH - `ls` of the
/usr/local/cuda default root, `nvcc --version`, one `ls -d /opt/rocm*` (nothing), and the scratch/ CUDAToolkit
probe - the same category as the earlier reviews' `which` probes, justified by the "build GPU code" mandate;
no data outside the worktree was read (the /opt/llm goldens were NOT touched - the tests use the committed
tiny fixtures only). Relative paths only; no cd, no git stash, no pkill -f / pgrep -f; no sub-agents; no
questions asked; tests run one at a time under CUDA_VISIBLE_DEVICES= and TMPDIR=scratch/tmp; no
Co-Authored-By / Claude-Session / Assisted-by lines.