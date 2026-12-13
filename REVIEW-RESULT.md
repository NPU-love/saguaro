# REVIEW-RESULT - port-sampler-nan-temp

VERDICT: MERGE-WITH-NITS

Reviewed `git diff cde67168cba1de508992100b75664a22f5af2f84..HEAD` (3 commits: c59bb948af the fix,
4910983a63 the tests, f35a6d8188 the report) against PLAN-port-sampler-nan-temp.md and
REPORT-port-sampler-nan-temp.md.  No correctness bugs found; the findings below are nits.

## What was verified (independently re-run, not taken on report)

- **All 19 sites real and changed as described.**  Each diff hunk's line arithmetic lands exactly on the
  report's cited lines: sampler.cu :305/:486/:868/:891/:964/:1252/:1350, generate.cpp
  :9607/:19994/:26765/:29845, verify.cpp :4002/:4882/:5744, mtp.cpp :829, sampler_parity.cpp
  :38/:74/:221/:351.  The report's coverage is a strict superset of the plan's list (the plan names
  verify.cpp:5744 only; the diff also fixes :4002 and :4882).
- **Exact by construction holds.**  Truth-table check of the new test `!(t > kSampleTempFloor)` vs the old
  `t <= 0.0f`: for t <= 0 (incl. -0.0, -inf) both greedy; for t > FLT_MIN both sample with the identical
  `1/t` expression (the floor is strictly positive, so `t > floor` keeps `t > 0`'s truth value there); the
  only changed inputs are NaN and 0 < t <= FLT_MIN - exactly the bug's two cases (see OBS-1 for the
  t == FLT_MIN boundary).  The three `inv_t` guards' changed branch (0 < t <= floor -> 0) is unreachable
  after the routing fix at every caller (sampler.cu:1252, sample_tokens_spec's refusal, the merge kernels'
  defensive branches, verify.cpp:4882's skip, mtp.cpp:829's gate) - defensive only, as the report says.
- **mtp.cpp:829's dropped `> 0.0f` term is genuinely subsumed.**  `spec_min_temp()` (spec_prob.hpp:67)
  defaults to 0.0f, and the helper's `!(t > floor)` is strictly stronger than `t > 0.0f`; a negative
  SAGUARO_SPEC_MIN_TEMP now cannot activate coupled drafting on a 0 < t <= floor temperature that would
  have produced overflowed logits - a correctness improvement, consistent with the rest of the fix.
- **No locks, threads or stdout interleaving touched.**  No lock acquire appears anywhere in the diff;
  fixture 19 runs single-threaded in sampler_parity's main() with the file's existing printf-per-fixture
  pattern.
- **Tests exercise the change.**  A regression of `sampler_greedy_request` to `p.temperature <= 0.0f`
  fails sampler_greedy_temp_test at the qnan/snan/1e-40/denorm_min checks (tests/core/
  sampler_greedy_temp_test.cpp:47-52).  Fixture 19's rows put token 0 worst in every row under a sampled
  request's parameters, so the pre-fix uniform-over-top-k draw cannot pass; the T=2.5 boundary loop
  (sampler_parity.cpp:1461-1472) would catch a floor that swallowed the sampled path.  Fixture 19 rides
  all three ctest entries because SAGUARO_OLD_SAMPLER/SAGUARO_SAMPLER_ONE_BLOCK (sampler.cu:1117) select
  only the sampled kernel variant - the greedy routing it pins is the shared host-side sample_tokens.
- **Re-ran here, all green:** `sampler_greedy_temp_test` direct g++ -std=c++20 -Wall -Wextra -Werror
  (24 checks, rc 0) and via the coder's scratch/build-port-sampler cmake/ninja build - ctest #69 Passed;
  `tools/check_non_linux.py --ggml-dir scratch/build-port-sampler/_deps/strata_llamacpp-src` - 31 of 31,
  rc 0 (this compile-checks verify.cpp and mtp.cpp in both worlds, matching the report's claim);
  `g++ -fsyntax-only` on generate.cpp clean both plain and -DSAGUARO_HAVE_DFLASH2=1 (covering the
  :29845 site), reproducing the report's check with the check_non_linux stubs plus the fetched ggml and
  the STRATA_VERSION/CUDART_VERSION defines the toolchain normally supplies; `g++ -fsyntax-only` on
  sampler_parity.cpp clean (fixture 19 included).  Confirmed no nvcc/hipcc and no /opt/rocm on this box:
  sampler.cu is genuinely not compile-checkable here, and the report's disclosure is accurate - the
  engine build smoke is the right card gate for it.
- **Generated-file rule:** serve/qfn_engine.py and engines/qfn/serve/server.py are untouched (not in the
  diff); nothing to regenerate.
- **No stray coverage:** a tree grep of engines/qfn (src, include, tests, metal, bench, tools,
  strata_control) finds no other temperature test besides the two the report discloses and leaves alone:
  spec_verify_parity.cpp:102 (its fixtures only ever feed tt[] = {0.3, 0.7, 1.0, 1.5}, spec_verify_parity.
  cpp:146) and src/core/spec_prob_test.cpp:72 - both sane-temperature test mirrors, outside the plan's
  list, correctly noted rather than silently missed.  The root Maya src/ tree is likewise disclosed.
- **Hygiene:** no secrets, no out-of-repo paths in any code or build file (the only absolute paths in the
  diff are the report's prose disclosures); commits touch exactly their named files, no attribution
  trailers; the new test is registered in CMakeLists.txt beside nonfinite_scan_test following the same
  pattern; NOTICE.md's credit is honest about the PR diff being unreachable (idea port, no copied code).

## Findings

### Correctness bugs

None.

### Nits

- **NIT-1** tests/core/sampler_greedy_temp_test.cpp:77 - no newline at end of file (the diff's
  `\ No newline at end of file`).  Cosmetic; fix at merge or leave.
- **NIT-2** tests/core/sampler_greedy_temp_test.cpp:41-42 - `check(kSampleTempFloor == flt_min, ...)`
  compares the header's literal against the same literal `1.17549435e-38f` written out in the test.  It
  pins the number against an edit to the header, but it does not verify the literal actually IS FLT_MIN;
  `#include <cfloat>` and comparing against `FLT_MIN` would make the check say what its message claims.
- **NIT-3** src/kernels/sampler_parity.cpp:1447-1448 - fixture 19's static_asserts hardcode
  `1.17549435e-38f` instead of `strata::kernels::kSampleTempFloor`; if the floor ever moved, the
  asserts' messages would go stale silently (the run() checks would still catch the behaviour).
- **NIT-4** REPORT-port-sampler-nan-temp.md:34 - the parenthetical "(the plan's '17' is the report's 11 +
  the five added, which counts to 19 ...)" is muddled arithmetic (11 + 5 = 16; the plan's own enumeration
  of 11 + 2 + 1 + 1 + 4 already counts to 19, and this diff adds verify.cpp:4002/:4882 on top of the
  plan's list).  The coverage itself is a verified superset - only the explanation is off.

### Observations (no action owed)

- **OBS-1** t == FLT_MIN exactly changes behaviour: it used to sample with a finite, sane inv_t
  (2^126 ~ 8.5e37 < FLT_MAX - only strictly-below-FLT_MIN subnormals overflowed 1/t) and is now greedy,
  because the test is `!(t > floor)`.  A one-ULP widening of the fix's domain beyond the strict bug
  class, explicitly documented (REPORT:56-57) and pinned by the CPU test (:53 "T=FLT_MIN itself ... is
  greedy").  Defensible as the boundary of "subnormal-ish temperatures are not usefully positive"; noted
  so the merge knows it is a deliberate choice, not an oversight.
- **OBS-2** T = +inf still samples with inv_t = 0 (uniform-ish): pre-existing, above the floor, untouched,
  and pinned as unchanged by the CPU test (:60).  The report flags it correctly as a new decision if ever
  wanted; out of scope here.

## GPU tests left to the manager (none run here, per the no-GPU rule)

1. Engine build smoke, CUDA (sm_75) and HIP (gfx1201): compiles src/kernels/cuda/sampler.cu - the one
   touched file no off-card check here could compile - and links the rest (the plan names this as
   sufficient).
2. Recommended (not a gate) when the engine is next on a card: `ctest -R "^sampler_parity"` - the three
   entries (sampler_parity / sampler_parity_one_block / sampler_parity_old) each run fixture 19, pinning
   the kernel's argmax at T=0, NaN and 1e-40 and the above-the-floor-still-samples boundary.