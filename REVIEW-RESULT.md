VERDICT: FIX-FIRST

# REVIEW-RESULT - nc-n0-3 (NemoChonk N0.3: the GDP kernel library)

Read-only review of `git diff 16db01c3afc789de9333b71beee67760b140a1d2..HEAD` against PLAN-nc-n0-3.md,
REPORT-nc-n0-3.md and the refs the plan names (ref/PLAN-nemochonk.md section 7 row N0.3, sections 3-6, 9, 10;
ref/DECISIONS-ken-nemochonk.md). The range is 14 commits: the N0.1 dependency merge 1052a7ea0 (verified to add
nothing beyond the N0.1 tip 02cc38626 - `git diff 02cc38626 1052a7ea0` is empty; the N0.1 content itself was
reviewed MERGE-WITH-NITS and is not re-litigated here), the library cd37c298e (7 files, +1326/-1), the nit
d106cdf95 (the `floor` -> `lo` rename, verified a pure rename across gdp.hpp/gdp_cpu.cpp/gdp.cu), and the
report 0c3f487c6. Chain authorship Ken Sanislo throughout, no Co-Authored-By / Claude-Session / Assisted-by
trailers (checked on every commit in range), local branch only (no push).

## Verdict

FIX-FIRST on the one binding plan item the coder could not execute and deferred: the plan's compile rule
(PLAN-nc-n0-3.md:13, "CUDA/HIP sources must compile (nvcc sm_75 for CUDA; HIP -fsyntax-only for gfx1201 where
you can)") was not run - this box has no nvcc, no hipcc and no clang++ (re-verified first-hand: `which` finds
only g++, cmake, ninja, python3) - and REPORT-nc-n0-3.md:115-127 defers it to the manager's card/toolkit
checks ("1. Compile: gdp.cu through nvcc at sm_75 ... and through hipcc -fsyntax-only at gfx1201"). Per the
brief's binding clause a required item missing or deferred is FIX-FIRST whatever the reason given; this is the
same shape as the n0-1 review's F1 (a required item needing a box action outside the worktree), which was
routed FIX-FIRST -> manager (fix or Ken plan amendment) and closed that way. The fix needs NO code change in
the worktree: it is a box action (compile gdp.cu with nvcc sm_75, hipcc -fsyntax-only gfx1201, and a real HIP
build of the nemochonk_kernels target - exactly the report's card check #1, REPORT-nc-n0-3.md:125-127) or a
Ken plan amendment moving the compile rule to the card job. Everything else in the range is mergeable; the
nits and info below go with it.

What the coder could and did do on this box was done and verified: the portable computation body
(models/nemochonk/kernels/gdp_body.inc) IS compiled by g++ (gdp_cpu.cpp includes it; forced rebuild of all
three TUs at this HEAD under scratch/, rc 0, zero warnings) and every gdp.cu-specific CUDA name it uses is
covered by the repo's HIP compat layer (include/maya/hip_compat/cuda_runtime.h:76-199 defines
cudaError_t/cudaSuccess/cudaGetLastError/cudaGetErrorString/cudaDeviceSynchronize/cudaMemcpyAsync/
cudaMemcpyDeviceToDevice/cudaStream_t; the shuffle, dim3, __global__/__shared__/__syncthreads/__forceinline__
are hipcc natives - no toolkit needed to see that). The `<<< >>>` launch syntax is unparsable by g++, so no
in-worktree syntax check of the .cu wrappers was possible; that is the manager's check #1.

## Findings

### F1 - FIX-FIRST driver: the compile rule deferred (box action or plan amendment, no code change)

- Required: PLAN-nc-n0-3.md:13 - "CUDA/HIP sources must compile (nvcc sm_75 for CUDA; HIP -fsyntax-only for
  gfx1201 where you can)".
- State: not executed; deferred by the coder at REPORT-nc-n0-3.md:117-127 with the disclosure (no toolkit on
  the box, re-verified here) and the exact commands owed. The single source exists (models/nemochonk/kernels/
  gdp.cu) and is written to names the repo's HIP build already proves, but it has never been through a
  toolkit - the plan's rule is a property of the source that only a toolkit can demonstrate.
- Disposition: the manager's. Either run the report's card check #1 on a box with nvcc/hipcc (the compile is
  not card time - it needs no GPU, only the toolkits), or Ken amends the plan to move the compile rule to the
  card job (the plan's own "no GPU, no card time in this job" scoping at PLAN-nc-n0-3.md:12 reads as
  acknowledging the box). Until one of those happens the item stays open; per the brief it cannot pass as a
  merge verdict.

### N1 - latent OOB write at d_conv == 1 (models/nemochonk/kernels/gdp_body.inc:36-37)

`gdp_conv_elem` ends with `st[(d_conv - 2) * istride] = x`; for d_conv == 1 that is `st[-istride]`, and a
d_conv == 1 conv_state holds (d_conv - 1) * channels = 0 taps per row, so for row 0 the write lands before
the buffer. The guards (gdp_cpu.cpp:16, gdp.cu:137) reject only `d_conv < 1`, so d_conv == 1 passes and
corrupts memory. Unreachable in every shipped geometry (the plan pins conv kernel 4; the fixture test asserts
conv == 4 at gdp_fixture_test.cpp:98) and no test exercises it - but the API's own guard invites the value,
so the fix is a one-word guard change (`d_conv < 2`) or a documented `d_conv >= 2` contract. Not a merge
blocker (no real caller can hit it), owed at the next touch.

### N2 - the two test binaries are NOT GPU-build ready, and the report says otherwise (REPORT-nc-n0-3.md:128-133)

Card check #2 says "run both test suites against a GPU build of nemochonk_kernels (the CMake seats already
link the GPU runtime target ...)". Linking `${_maya_gpu_runtime_target}`
(models/nemochonk/CMakeLists.txt:29-31, 49-51) is necessary but not sufficient: gdp_test.cpp and
gdp_fixture_test.cpp allocate host `std::vector<float>` buffers everywhere and pass `.data()` straight into
the API (e.g. gdp_test.cpp:297-298, gdp_fixture_test.cpp:169-171). Under MAYA_ENABLE_CUDA/HIP the backend is
gdp.cu, whose kernels and cudaMemcpyAsync require device pointers - the first launch would fail
cudaErrorInvalidValue and gdp.cu:24-30's check() would exit(1). The card job must first write a device-memory
harness (device allocations + H2D/D2H copies, or managed memory) - new code, not a flag. Related: gdp.hpp
never states the pointer-space convention (host pointers for gdp_cpu.cpp, device pointers for gdp.cu); worth
one line in the header when N1's touch happens. Not an N0.3 defect (the plan requires CPU parity tests only,
PLAN-nc-n0-3.md:12), but the manager should not expect `ctest` to work as-is on a GPU build.

### N3 - cosmetic shadow in the fixture test (models/nemochonk/tests/gdp_fixture_test.cpp:91)

`double floor = 0.0;` shadows the libc `::floor` - the exact class d106cdf95 just fixed in the library
header. Test-only, no behaviour effect; rename `lo` at the next touch.

### I1 - gdp_step's silent whole-step no-op on a bad slot (gdp_cpu.cpp:65, gdp.cu:184)

With `ckpt != nullptr && slot0 < 0` the function returns without stepping the token at all - not merely
dropping the checkpoint. The header documents "with slot0 >= 0" (gdp.hpp:83-88), so this is a caller-error
path, but a silent full no-op is the failure mode that hides MTP bugs (the #35025 class this library exists
to prevent). Ignoring the ckpt or asserting would fail louder. Info - the contract is documented and no
caller exists yet (N0.9/N1.1 wire it).

### I2 - claims re-verified first-hand (all reproduced)

- `nemochonk_gdp_test`: 28 checks, 0 failed, worst f32-vs-f64 rel 6.27e-07 - identical to the report; run
  direct after a forced rebuild of all three TUs (rc 0, zero warnings) and via ctest, twice. Per-section
  figures match (conv 8.15e-08 + exact slide, silu/sigmoid 1.22e-07, l2 5.7e-08, decay 1.21e-07, out_norm
  bitwise, step core 6.27e-07 / state 1.1e-07, rows bitwise, NR2 slots 0..18 worst 1.23e-07).
- `nemochonk_gdp_fixture_test`: 212 checks, 0 failed, worst rel 6.63e-07; per-seam figures match the report
  to the digit (f32: conv 1.6e-07, qkv 1.8e-07, step 3.7e-07, state 1.2e-07, vs-llama.new_state 6.6e-07,
  norm+wo 8.3e-08; mx: 1.8e-07 / 1.7e-07 / 6.1e-07 / 1.2e-07 / 2.2e-07 / 0).
- ctest label `nemochonk`: 4/4 (nemochonk_gdp_test, nemochonk_fixtures, nemochonk_ref_test,
  nemochonk_gdp_fixture_test), CPU only, CUDA_VISIBLE_DEVICES= + TMPDIR=scratch/tmp, logs under scratch/
  (review-ctest-nemo.log, review-ctest-nemo2.log, review-gdp-test.log, review-gdpf-test.log,
  review-rebuild.log). The full 103/103 ctest, the 210/210 + 23/23 build counts, the tools suite and
  check_env_ban were NOT re-run (not plan-named for this review; the nemochonk label run covers the new
  modules and their fixture chain).
- The tests really exercise the change, checked line by line: the f64 references in gdp_test.cpp:54-98 are
  column-by-column transcriptions of ref.py's gdp() (decay-before-update order = ref.py:222-229's
  `S *= exp(gg)` before the update loop, fused into the u==0 contract pass at gdp_body.inc:58-64; the l2
  eps on the squared norm = ref.py:210-211; the out_norm double-sum-then-f32-scale-then-times-w order =
  ref.py:72-78; the conv tap order with the new input in the last tap and the slide = ref.py:205-208, pinned
  bitwise against the golden's last conv-1 qkv rows at gdp_fixture_test.cpp:116-125; the qkv channel order
  [q | k (r,h,d) | v (r,h,v)] = ref.py:209-211). The NR2 test (gdp_test.cpp:354-508) is the plan's NR2 guard
  (ref/PLAN-nemochonk.md:418) in full: depths 1-3 cycling, forced-wrong drafts (make_token's wrong branch),
  partial accepts 0-3, the draft run's final state AND every token's output bitwise equal to the no-draft
  run, a checkpointed run == the plain run bitwise, and every slot u in 0..18 checked against an f64
  update-count reference INCLUDING mid-token remainder updates (gdp_test.cpp:461-494) - an off-by-one update,
  or tokens counted where updates belong, lands far past the 1e-5 bar. The rollback slot semantics
  (gdp_body.inc:70-73 writing slot slot0+1+u after update u) match the header contract (gdp.hpp:83-88).
- The GPU launch mappings are sound on paper: one thread per (row, head, j), no barrier in the recurrence
  (gdp.cu:85-108), warp-uniform k/q/beta/decay broadcasts, state/v coalesced along j; the l2 and out_norm
  warp trees (gdp.cu:57-68, 112-131) use full-warp shuffles with no early return before the shuffle (the
  step kernel's `j >= v` return is safe - no shuffles there); the checkpoint column writes are per-thread
  disjoint. The HIP wiring is real: the root's .cu handling is explicit per-path set_source_files_properties
  (CMakeLists.txt:907-920 etc., no GLOB over models/), so models/nemochonk/CMakeLists.txt:17-22 naming its
  own LANGUAGE HIP + linking maya_hip_runtime is correct and necessary, as the report claims.
- Feature OFF unchanged by construction: 0-line diffs in serve/ include/ src/ engines/ (verified with
  git diff --stat over the range); the generated serve/qfn_engine.py is untouched and no generator source
  changed, so no generator run is owed. The diff is additive except .gitignore +1 (the models/nemochonk
  re-include) and root CMakeLists.txt +5 (`add_subdirectory(models/nemochonk)` at CMakeLists.txt:2909-2910,
  outside the MAYA_BUILD_TESTS guard - safe: maya_warnings and maya_artifact are defined unconditionally at
  CMakeLists.txt:256/276, before the subdirectory). No locks, no threads, no async in the library or tests
  (the `stream` parameter is the caller's; no stdout-interleaving surface - the tests are single-threaded).
- No SAGUARO_* env knobs (CFG-2): grep clean over models/nemochonk/ and tools/nemochonk/. No requantizing /
  no Saguaro-made quants: N/A - the library is FP32 state math, no quantization code (the fixture test's
  round_q8_0/round_bf16 are the N0.1 golden's activation-rounding readers, unchanged by this range).
- D-043 verified: the forbidden Maya paths (src/nemochonk, tests/nemochonk, src/qwen4moe) are absent from
  the tree (ls src/ shows no nemochonk/qwen4moe) and this branch's history never touched them (git log HEAD
  over those paths is empty; the --all hits are other refs' upstream lineage, not this branch). tools/
  nemochonk/ is this repo's own directory created in N0.1 (absent from the base). Provenance: the math is
  the repo's ref.py transcription of llama.cpp 3ea58b12 (MIT) plus the repo's own QFN/DS4 design precedent -
  the kernels cite QFN gdn.hpp's layout and #35025's bug class, both MIT/ours.
- No absolute paths outside the repo and no secrets in the new code (grep over kernels/ and the two new test
  files: no /opt, /data, /tmp, /home hits). Commit hygiene: named-path adds only (cd37c298e touches exactly
  the 7 models/nemochonk files; d106cdf95 the 3 kernel files; 0c3f487c6 only REPORT-nc-n0-3.md), plain
  messages, no attribution lines, no push.

### I3 - open questions accepted, with their routing

- decay_min absent from the tiny GGUF and NANO_PARAMS (REPORT open question 1): the kernel's floor +
  has_floor contract carries Flash's -20 (plan section 9) unchanged; N0.2 to confirm the real file. Accepted.
- r = 3 hardcoded in the fixture test (gdp_fixture_test.cpp:87, disclosed REPORT open question 2): same
  class as the n0-1 review's N2; N0.2 reads it from params.json. Accepted.
- The conv state's MTP rebuild is not in this library (checkpoint slots count the recurrent state's updates;
  the conv slide is per token) - flagged by the coder for N0.10/N1 (REPORT open question 3). Consistent with
  the plan's MTP-verify row (ref/PLAN-nemochonk.md: Basalt #3084 rebuilds the conv rows). Accepted.
- The tap-major conv layout vs QFN's channel-major (REPORT open question 4): the library is self-consistent
  (gdp.hpp:41-46 documents tap-major; the fixture test pins the golden's record bitwise) and N1.1 is flagged.
  Accepted.
- The NC BAR's real-weight seam is N0.2's business (it needs the slice goldens that live outside git per the
  plan's own NC BAR); N0.3's tiny-level comparison against llama.cpp 3ea58b12's new_state is done at the
  layouts' bars (6.6e-07 f32 / 2.2e-07 mx, gdp_fixture_test.cpp:177-178) and the report's card check #5
  scopes the real-weight one correctly. Noted, no action here.

## Plan conformance

| # | Item (source) | State |
|---|---|---|
| 1 | The N0.3 job: "GDP: conv4 + 3-update step + gated norm, rows dimension, FP32 state in QFN's (S, H_v, S) layout; MTP rollback by update count; CUDA/HIP one source" (ref/PLAN-nemochonk.md:314 via PLAN-nc-n0-3.md:3) | done (cd37c298e): gdp_conv_step (conv4, gdp.hpp:47), gdp_step (decay once + r=3 sequential rank-1 updates + readout, gdp.hpp:89), gdp_out_norm (gated norm, group 64, gdp.hpp:111), the rows dimension (test_rows bitwise), state (d, h, v) v fastest (gdp.hpp:11), rollback by update count (per-update checkpoint slots + gdp_rollback, gdp.hpp:99-103), ONE CUDA/HIP source (gdp.cu) |
| 2 | Build from: QFN gdn.hpp / gdn.cu; llama.cpp 3ea58b12 + #35025 (ref/PLAN-nemochonk.md:314) | done: the column/barrier-free layout mirrors QFN gdn.hpp (gdp.hpp:13-15), the update-count rollback is #35025's bug class pinned by the NR2 test; provenance MIT/ours (I2) |
| 3 | NR2 risk guard: "N0.3 test: drafts vs no drafts identical at depths 1-3 with forced-wrong drafts and partial accepts" (ref/PLAN-nemochonk.md:418) | done (gdp_test.cpp:354-508, re-run green: bitwise identity at depths 1-3, forced-wrong drafts, accepts 0-3, plus the slot-u update-count semantics vs f64) |
| 4 | LICENCE D-043: MIT sources only; never read/clone/copy/port Maya's src/nemochonk, tests/nemochonk, tools/nemochonk, src/qwen4moe (PLAN-nc-n0-3.md:7-9) | done: verified absent from tree and this branch's history (I2); the only nemochonk code in the diff is this job's and N0.1's |
| 5 | No Saguaro-made quants; published GGUFs as offered; no requantizing (PLAN-nc-n0-3.md:10-11) | done (N/A: no quantization code in this job - FP32 state math; the MANAGER NOTE's Q8_0-dense/BF16-dense shapes are N0.2's business) |
| 6 | N0 scope: libraries with CPU parity tests and the fake backend; no runtime dependency, no GPU, no card time (PLAN-nc-n0-3.md:12) | done: gdp_cpu.cpp is the CPU/fake backend the parity tests run; no runtime wiring (0-line diff in serve/ include/ src/ engines/); no GPU used (CUDA_VISIBLE_DEVICES= on every run) |
| 7 | "CUDA/HIP sources must compile (nvcc sm_75 for CUDA; HIP -fsyntax-only for gfx1201 where you can)" (PLAN-nc-n0-3.md:13) | MISSING - deferred by the coder to the manager (REPORT:115-127); no toolkit on this box (re-verified). The F1 driver; fix = box action (the report's card check #1) or a Ken plan amendment, no code change |
| 8 | Code under the family's library location (models/nemochonk or its kernels dir); one CMake target; tests in ctest (PLAN-nc-n0-3.md:14-15) | done: models/nemochonk/kernels/, one target nemochonk_kernels (models/nemochonk/CMakeLists.txt:14), both tests registered in ctest with the nemochonk label (CMakeLists.txt:27-54) |
| 9 | No SAGUARO_* env knobs (CFG-2) (PLAN-nc-n0-3.md:15) | done: grep clean (I2) |
| 10 | Minimal comments (PLAN-nc-n0-3.md:15) | done: contract comments only (layouts, the beta fraction, the slot semantics), the repo's style |
| 11 | REPORT-nc-n0-3.md: what was built, tests run with results, what the card checks later must prove (PLAN-nc-n0-3.md:16) | done (0c3f487c6; every figure re-verified - I2; the one overstatement is N2) |
| 12 | Commit named paths only, plain message, no attribution lines, no push (PLAN-nc-n0-3.md:17) | done (verified per commit - I2) |

## Rules checked

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md is absent from this worktree - there is no plans/
directory; the job adds no runtime/engine/spec surface; the plan's own CFG-2 rule and D-043 were verified
directly instead).

## GPU work owed to the manager (none run here - CPU only, no engine, no nvidia-smi)

1. The compile rule (F1): gdp.cu through nvcc at sm_75 and hipcc -fsyntax-only at gfx1201, plus a real HIP
   build of the nemochonk_kernels target (the CMake names its own LANGUAGE HIP and links maya_hip_runtime by
   hand - the root's explicit per-path .cu handling does not cover models/). No card time needed - toolkits
   only. Or a Ken plan amendment.
2. The GPU-vs-CPU parity runs (REPORT card checks #2-#4) need the device-memory test harness first (N2):
   both test binaries pass host pointers; on a GPU build they abort at the first launch. Device allocations +
   copies (or managed memory) are new code; expect tolerance (not bitwise) on the l2/out_norm warp trees and
   the rows/NR2 bitwise checks as the report itself notes.
3. The real-weight new_state seam (REPORT card check #5) with N0.2's slice goldens - later job, not this one.

## Process disclosure

REVIEW-RESULT.md is the only file written (replacing the n0-1 review's copy per the house pattern) and
committed by named path. No code edited; no GPU/engine/nvidia-smi; nothing outside the worktree read,
listed or written (the /opt/llm goldens were NOT touched - the tests use the committed tiny fixtures only);
relative paths only; no cd, no git stash, no pkill -f / pgrep -f; no sub-agents; no questions asked; tests
run one at a time (the ctest nemochonk label, then the two binaries direct), all under
CUDA_VISIBLE_DEVICES= and TMPDIR=scratch/tmp with logs under scratch/; temp build state stayed in the
pre-existing scratch/build; no Co-Authored-By / Claude-Session / Assisted-by lines.