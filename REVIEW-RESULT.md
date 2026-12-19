# REVIEW-RESULT - nc-n0-9 (NemoChonk N0.9: dense + residual + head)

MERGE-WITH-NITS

Read-only review of `git diff 16db01c3afc789de9333b71beee67760b140a1d2..HEAD` (4 commits: the step-0
merge `ae5b11aaa`, the kernels `ea3df4e56`, the tests + CMake seat `9eb46f6db`, the report `b2c0b5b66`;
chain, authorship Ken Sanislo throughout, no trailers, no upstream, clean tree verified) against
PLAN-nc-n0-9.md and REPORT-nc-n0-9.md. The range's first half is the n0-1 job, whose tree at the merge
(`ae5b11aaa`) is byte-identical to `02cc38626` - the HEAD the previous review passed MERGE-WITH-NITS -
so the substantive range is `02cc38626..HEAD`: 13 files, +1693/-2 (9 kernel files, 2 test files,
models/nemochonk/CMakeLists.txt, REPORT-nc-n0-9.md).

## Verdict rationale

The library is correct as far as this review could check, the plan's binding rules all hold, and both
plan-relevant test modules pass at this HEAD with the report's exact figures. The nits below are
cosmetic; none blocks a merge.

## What was verified first-hand (not taken on trust)

- **Op orders vs the pinned reference.** hc_read_at (kernels/hc_body.inc:21-25) == ref.py's read
  (tools/nemochonk/ref.py:341-346: f32 stream sum in stream order); the RMSNorm (kernels/hc_cpu.cpp:21-33,
  kernels/hc.cu:49-63) == ref.py's rms_norm (ref.py:72-78: double sum of f32 squares, f32 mean, f32
  1/sqrt, (x*scale)*w); hc_write_elem (kernels/hc_body.inc:34-39) == ref.py's write (ref.py:348-352:
  f32 products, double sum, f32 once, + f32 write term, mix[s*S+sp]); mm's double-accumulate / f32-once
  dot (kernels/mm_body.inc:44-49) == ref.py's mm (ref.py:182-189, f64 dot rounded to f32 once);
  mm_relu2_clamp_f (kernels/mm_body.inc:53-57) == ref.py's relu2_clamp (ref.py:111-117, tanh clamp at
  16, relu, sqr); ffn_dense's two-mm composition (kernels/mm_cpu.cpp:56-61) == ref.py's dense
  (ref.py:287-292, the down mm re-rounding the activation per its weight type).
- **The NC BAR's activation rounding.** nc_q8_0_block (kernels/quant_body.inc:77-83) and mm_act_at
  (kernels/mm_body.inc:32-41) are byte-for-byte the rule fixture.hpp:94 pins against ggml
  (f16 scale of amax/127, id = 127/amax, ties to even via nearbyint, zero-scale block zeroed) - the
  same code the n0-1 review verified against llama.cpp 3ea58b12's quants.c. The weight-side encoder in
  the tests (tests/dense_test.cpp:133-154, tests/dense_fixture_test.cpp:56-99) is gguf.py's `_ref`
  q8_0_encode (ties away from zero), test-side only - no requantised file anywhere (the plan's
  no-requantize rule; REPORT:8-10 discloses this).
- **Conversions.** quant_body.inc's bf16 / f16 rules (kernels/quant_body.inc:21-72) match ref/fixture.hpp's
  (models/nemochonk/ref/fixture.hpp:30-58), which the n0-1 review verified bit-exact against llama.cpp
  3ea58b12; the test-side transcriptions (tests/dense_test.cpp:56-103) match the kernels.
- **Tests re-run at this HEAD, CPU only, one at a time, CUDA_VISIBLE_DEVICES= + TMPDIR=scratch/tmp,
  logs scratch/rv-dense.log, scratch/rv-dense-fixture.log.** `ninja` in the existing scratch/build:
  no work to do (binaries current). nemochonk_dense_test: **345 checks, 0 failed, worst rel 4.95e-08** -
  the report's figures exactly. nemochonk_dense_fixture_test: **195 checks, 0 failed** - f32 read
  3.98e-07 / write 4.38e-07 / ffn 1.43e-07 / head 4.98e-07 (bar 1e-5), mx read 1.78e-04 / write
  1.20e-03 / ffn 0.0 (bitwise) / head 1.93e-03 (bar 1e-2 = the manifest's own ref-vs-llama floors, all
  within the NC BAR's ~1.5e-2), the Q8_0 dense path 0.0 vs its dequant reference and 7.39e-03 bounded
  vs BF16 - the report's figures exactly. The tests really exercise the change: the fixture test walks
  the tiny trunk with the library's own kernels around the goldens' recorded seams, so a wrong op order
  or rounding mode lands past the bars; dense_test pins the ties-to-even, idempotence, the rows
  dimension, the mix convention with a full (non-diagonal) mix, and the documented no-op contracts.
- **CUDA compile rule re-run (build only, no device code, no card).** nvcc 13.1
  (`/usr/local/cuda/bin/nvcc`, the documented toolkit probe) `-std=c++20 -arch=sm_75 -Xcompiler -Wall
  -Xcompiler -Wextra -I models -c` on both kernels/mm.cu and kernels/hc.cu: rc 0, zero warnings
  (scratch/rv-nvcc-mm.log, scratch/rv-nvcc-hc.log, both 0 bytes).
- **hipcc absence re-verified** (`command -v hipcc` rc 1): the plan's HIP clause is conditional ("where
  you can"); the gfx1201 syntax check is the manager's, the N0.3 disposition the report cites.
- **Feature OFF unchanged.** serve/, include/, src/, engines/ and tools/saguaro/: 0-line diffs in the
  whole range; the generated serve/qfn_engine.py untouched (no generator run owed); the change is
  additive under models/nemochonk/ except CMakeLists.txt's +34/-2 (the new target + test seat + the
  WARNING text extended for the new fixture test). The 99 base ctest tests are untouched; the coder's
  full-suite log (scratch/ctest-all.log: "100% tests passed, 0 tests failed out of 103") was read, not
  re-run - the full suite is not plan-named and the two plan-relevant modules were run directly above.
- **No locks, no threads, no async, no stdout-interleaving surface** (single-threaded host code; the
  CUDA stream parameter is plumbed but nothing spawns a thread or takes a lock). **No SAGUARO_* env
  knobs** (grep over models/nemochonk/ clean; no getenv/environ in the new code). **D-043 clean**: no
  Maya path (src/nemochonk, tests/nemochonk, tools/nemochonk-of-Maya's, src/qwen4moe) read, cited or
  present in the new code; provenance is llama.cpp 3ea58b12 via the already-reviewed ref.py/fixture.hpp
  and the repo's own QFN/DS4 precedent. **No secrets, no absolute paths outside the repo** in the
  committed code (grep clean; the only outside path anywhere is the documented nvcc toolkit probe).
- **CMake seat follows the house pattern**: one target `nemochonk_kernels`, CPU sources by default,
  mm.cu + hc.cu under MAYA_ENABLE_CUDA/HIP with the HIP sources naming their own language and linking
  maya_hip_runtime (models/nemochonk/CMakeLists.txt:10-24), the `${_maya_gpu_runtime_target}` link on
  both tests under a GPU build (CMakeLists.txt:33,52 - the variable the root sets at CMakeLists.txt:237-244),
  and the fixture test inside the python3 branch with the configure-time WARNING the N1 review asked
  for, extended to the new test (CMakeLists.txt:58). Both tests are in ctest with the nemochonk label;
  the fixture one carries FIXTURES_REQUIRED nemochonk_fixtures.

## Findings by severity

### Nits (merge-blocking: no)

- **N1 - models/nemochonk/CMakeLists.txt:60 has no trailing newline** (the diff's
  "\ No newline at end of file"). Cosmetic; fix at the next touch.
- **N2 - kernels/mm.cu:90-109: mm_round_act never calls check()/sync()** after its three kernel
  launches, while mm (mm.cu:120-121) and ffn_relu2_clamp (mm.cu:128-129) do - a launch error in the
  rounding path would surface late or not at all. N0 posture (the GPU tests need the device-memory
  harness first, REPORT:104-107), so this is a consistency nit, not a live defect; worth folding into
  the card job's harness work.
- **N3 - comment density vs the plan's "Minimal comments"**: the new files carry heavy header blocks
  (e.g. kernels/mm.hpp:1-11, kernels/mm_body.inc:1-11). They document op-order provenance and
  contracts, which is the family's established style (the n0-1 files passed review the same way), so
  this is noted for awareness only, no action asked.

### INFO

- **I1 - the real-weight NC BAR run is the manager's box action, not a gap in this job.** The plan
  itself places the real-weight goldens outside git (PLAN-nc-n0-9.md:27-28: "Goldens (not in git)"),
  the GGUFs are not in the worktree, and neither the coder nor this review may read outside it. What
  the plan requires of this job - the library, the CPU parity tests at the bar, and the report's list
  of what the card checks later must prove - is met: the in-repo parity is at the NC BAR's tolerance
  (mx worst 1.93e-03 <= ~1.5e-2), and REPORT:98-128 lists the owed card/CPU checks (hipcc gfx1201 +
  HIP build, the device-memory harness, GPU-vs-CPU parity of both suites, the real-weight NC BAR with
  the near-tie pick rule and the ub1 floors, the Q8_0 dense path on the published files per Ken Q9,
  the sm_61 note) with the exact commands.
- **I2 - the full ctest suite (103/103) was not re-run by this review** (not plan-named; the diff is
  additive and the base 99 tests are untouched); the coder's log was read and the two plan-relevant
  modules were run directly at this HEAD (above).
- **I3 - the mix convention (mix[s*S+sp], out-of-place write) is numerically inert until a
  non-diagonal retention ships** (REPORT:132-137); the synthetic test pins it with a full mix
  (tests/dense_test.cpp:405-421), and N0.2's loader is the right place to confirm the converter's
  orientation. Accepted as the report frames it.
- **I4 - the GPU backends' double-sum reduction order (kernels/hc.cu:54) differs from the CPU's
  sequential sum by an ulp at most**; the report discloses exactly this (REPORT:110-111) and the bars
  absorb it. No action.

## Plan conformance

Every numbered item the PLAN requires (PLAN-nc-n0-9.md; it names no PLAN-UPDATE / RCA; its binding
refs are ref/PLAN-nemochonk.md section 7 row N0.9 (:320), sections 3-6, ref/DECISIONS-ken-nemochonk.md
D-043, the MANAGER NOTE (:19-22) and the NC BAR (:24-27)):

| # | Item | Status |
|---|------|--------|
| 1 | Built from the plan's named sources: ref/PLAN-nemochonk.md:320's N0.9 row (BF16/Q8_0 GEMV-GEMM per backend, wide-residual read/write fused with RMSNorm, squared-ReLU dense FFN, FP32 logits; build from QFN gemm.cu/gr.hpp + llama.cpp), depends N0.1 merged (step 0, `ae5b11aaa`) | done (`ea3df4e56`; merge tree verified identical to the reviewed n0-1 HEAD) |
| 2 | LICENCE D-043: MIT sources only (llama.cpp 3ea58b12 via the reviewed ref.py, jesdga95/basalt, Strata, PolyStrata, own DS4/QFN code + params); never read/clone/copy/port any Maya path | done (`ea3df4e56`; grep clean, provenance documented kernels/mm.hpp:4-8, REPORT:153-155) |
| 3 | No Saguaro-made quants: the published GGUFs' shapes (MXFP4/Q8_0-dense, BF16-dense) supported as offered; no requantizing | done (`ea3df4e56` supports F32/BF16/Q8_0 storage as offered; the only requant is the test-side in-memory one, REPORT:84-86, tests/dense_fixture_test.cpp:220-257, never a file) |
| 4 | N0 = libraries with CPU parity tests and the fake backend; no runtime dependency, no GPU, no card time in this job | done (`ea3df4e56`'s mm_cpu.cpp/hc_cpu.cpp are the parity backends; serve/include/src/engines 0-line diffs; no engine run, no nvidia-smi - the nvcc activity was compiling only) |
| 5 | CUDA sources must compile: nvcc sm_75 for CUDA; HIP -fsyntax-only gfx1201 where you can | done for the toolchains present (re-verified at this HEAD: both .cu files rc 0, zero warnings); hipcc is absent on this box (re-verified), so the plan's own conditional limits the HIP half - the manager's card list carries it (REPORT:100-103) |
| 6 | Code under the family's library location (models/nemochonk); one CMake target; tests in ctest | done (`ea3df4e56`/`9eb46f6db`: models/nemochonk/kernels/, the single `nemochonk_kernels` target, both tests add_test'd under the nemochonk label) |
| 7 | No SAGUARO_* env knobs (CFG-2) | done (grep over models/nemochonk/ clean, no getenv in the new code) |
| 8 | Minimal comments | done (family-style provenance headers; see N3 for the awareness note) |
| 9 | REPORT-nc-n0-9.md: what was built, tests run with results, what the card checks later must prove | done (`b2c0b5b66`; REPORT:20-54, 56-96, 98-128 - every figure this review re-ran matches) |
| 10 | Commit named paths only, plain message, no attribution lines, no push | done (verified: `ea3df4e56` 9 kernel files, `9eb46f6db` the 2 tests + CMakeLists, `b2c0b5b66` the report; no trailers anywhere in the range; no upstream on the branch) |
| 11 | MANAGER NOTE (12-18): Q8_0 dense is the primary real-weight path, BF16 dense from unsloth UD-Q8_K_XL - both shapes supported as offered | done (both MmWeight::BF16 and MmWeight::Q8_0 paths built and tested, the Q8_0 one on real-shaped values via the in-memory requant, tests/dense_fixture_test.cpp:223-288) |
| 12 | NC BAR: parity against llama.cpp 3ea58b12's seams, rel <= ~1.5e-2 per seam, near-tie pick rule, activations rounded the ggml-cpu SIMD way (id = 127/amax, ties to even) | done in-worktree (the kernel's rounding is the pinned gguf.q8_0_act rule verbatim, quant_body.inc:77-83; the in-repo parity is at the bar: mx worst 1.93e-03); the real-weight run needs the goldens the plan places outside git - the manager's box action, listed with its commands at REPORT:112-120 (see I1) |

No required item is absent, and no test was changed from "answered" to refused or weakened (the two
test files are pure additions; the n0-1 tests are untouched in the range).

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md absent from this worktree; the job adds no
runtime/engine/spec surface; the plan's own CFG-2 rule verified directly by grep).

## GPU work owed to the manager (listed, none run here)

From REPORT:98-128, re-confirmed as accurate: (1) hipcc -fsyntax-only gfx1201 of kernels/mm.cu +
kernels/hc.cu and a real HIP build of nemochonk_kernels (toolkits only); (2) the device-memory
harness before any GPU parity run (both test binaries pass host vectors and would abort under the GPU
backends); (3) GPU-vs-CPU parity of nemochonk_dense_test and nemochonk_dense_fixture_test under
MAYA_ENABLE_CUDA (T4/P40) and MAYA_ENABLE_HIP (mortar) at the same bars; (4) the NC BAR on the
real-weight goldens (rel <= ~1.5e-2 per seam, near-tie pick rule, ub1 floors 0.064/0.024 - goldens
outside the worktree); (5) the Q8_0 dense primary path on the published files via goldens.py run on
CPU (Ken Q9); (6) the P40 sm_61 build-arch note. No GPU test was run by this review; no engine, no
nvidia-smi; the nvcc activity was compiling (no device code run).

## Review hygiene

REVIEW-RESULT.md the only file written and committed (named-path add, replacing the prior review's
copy per the house pattern); no code edited; no GPU/engine/nvidia-smi; no path outside the worktree
read or written (the one /opt path is the documented venv python; the nvcc probe is the documented
toolkit path the plan's compile rule names); relative paths only; no cd, no git stash, no pkill -f /
pgrep -f; no sub-agents; no questions asked; temp files and logs under scratch/ (rv-*.log,
rv-*-sm75.o); tools/review_lint.py run on this file.