# REPORT-port-sampler-nan-temp

Strata #9485 (shortlist-138 item 6, PLAN's 1.3.8 entry): a NaN or subnormal temperature is greedy, not a
uniform draw.  Base: this worktree's HEAD cde67168cb (the plan names saguaro/q1-rel-137 / v1.3.7-rc7 - see
Open questions).  Two commits: c59bb948af (the fix, 7 files) and 4910983a63 (the tests, 3 files).  No GPU
touched; no sub-agents; relative paths only; scratch under scratch/.

## The bug

Two NaN-unsafe shapes, at every computation site (the review's NIT-2 list, verified site-by-site at this
tree before the edit):

- The greedy tests read `p.greedy || p.temperature <= 0.0f`.  NaN makes `<= 0.0f` false, so a NaN-temperature
  request takes the sampling branch; `inv_t = p.temperature > 0.0f ? 1/t : 0` is then 0, every kept logit
  scales to 0, and the draw is UNIFORM OVER TOP-K where greedy was intended.  The serve path's per-request
  flag (`generate.cpp:26765 req_sp.greedy = req_temperature <= 0.0f`) is where a NaN first takes effect:
  the flag stays false, and every downstream test repeats the mistake.
- A subnormal temperature (e.g. 1e-40, deliberately low or leaked) passes `> 0.0f`, so `1/t` overflows
  float: the scaled logits are +/-inf/NaN and the softmax is garbage.

## The fix (commit c59bb948af)

One floor and one test, read everywhere - no site can drift from the others:

- `include/strata/kernels/sampler.hpp`: `kSampleTempFloor = 1.17549435e-38f` (FLT_MIN, the smallest normal
  float) and `sampler_greedy_request(p) = p.greedy || !(p.temperature > kSampleTempFloor)`
  (`__host__ __device__` under `__CUDACC__`/`__HIPCC__`, the dp4a_mmq.hpp pattern).  The `temperature`
  field's comment updated.
- The greedy test at a site becomes the helper (or `!(t > kSampleTempFloor)` where the site sets the flag
  from a bare temperature); the three `inv_t` guards become `t > kSampleTempFloor ? 1/t : 0` - above the
  floor `1/t` is finite by construction (t > FLT_MIN -> 1/t < 8.51e37 < FLT_MAX), at or below it the request
  is greedy and the guard's 0 is unreachable defensive code.

**The 19-site list closed** (the plan's "17" is the report's 11 + the five added, which counts to 19; the
explicit list - 7 sampler.cu + 4 generate.cpp + 3 verify.cpp + 1 mtp.cpp + 4 sampler_parity.cpp - is what
was covered, and a whole-tree grep found no other temperature test in engines/qfn):

| file | sites | change |
|---|---|---|
| src/kernels/cuda/sampler.cu | :305 :486 :891 | the three `inv_t` guards -> the floor |
| | :868 :964 | the coupled/spec merges' defensive argmax -> the helper |
| | :1252 | `sample_tokens`' routing to the greedy kernels -> the helper (the core fix) |
| | :1350 | `sample_tokens_spec`'s refusal -> the helper (the caller's own `sample_tokens` then routes to greedy) |
| src/program/generate.cpp | :9607 | the CLI's "sampling greedy" line -> the helper (the print now matches the behaviour) |
| | :19994 | the batch-input parse's flag -> `!(temperature > kSampleTempFloor)` |
| | :26765 | the serve path's per-request flag -> the same (where a NaN first takes effect) |
| | :29845 | `df2_greedy_run` -> the helper (the DFlash2 copy-ahead skip stays a greedy-run speedup) |
| src/core/verify.cpp | :4002 :5744 | the two `sampled` decisions -> `!sampler_greedy_request(sampling_)` |
| | :4882 | `sample_rows`' skip -> the helper |
| src/core/mtp.cpp | :829 | the coupled-draft gate -> `!sampler_greedy_request(sp) && sp.temperature >= spec_min_temp()` (the `> 0.0f` term subsumed; `spec_min_temp()`'s own gate untouched) |
| src/kernels/sampler_parity.cpp | :38 :74 :221 :351 | the four host mirrors' `inv_t` guards -> the floor, so the harness models the fixed behaviour |

**Exact by construction.**  For every temperature the old code handled sanely the new code is byte-identical:
t > FLT_MIN keeps `t > 0.0f`'s truth value (sampling, the same `inv_t`, the same arithmetic - the plan's
"no rounding-class change"); t <= 0 was already greedy and stays greedy.  The behaviour changes are exactly
the bug's two cases: NaN -> greedy (was: sampling with inv_t = 0), and 0 < t <= FLT_MIN (every subnormal,
plus FLT_MIN itself at the boundary) -> greedy (was: sampling with an overflowing `1/t`).  No switch is owed
(the fix is unconditional; there is no old behaviour worth keeping at a NaN or a subnormal temperature).

NOTICE.md credits Strata PR #9485 as an idea port (the PR's diff was unreachable from this tree - see Open
questions - so no Strata code was copied; the floor, the helper and the call sites are this tree's own).

## Tests + results (off-card, CPU-only, one module at a time)

- `sampler_greedy_temp_test` (new, tests/core/, registered in the SAGUARO_BUILD_TESTS block beside
  nonfinite_scan_test): **24 checks, ok, rc 0** - g++ -std=c++20 -Wall -Wextra -Werror clean, and via
  cmake -DSAGUARO_BUILD_TESTS=ON + ninja + ctest in scratch/build-port-sampler: **ctest #69 Passed**.
  Pins the decision half of the plan's "temp 0, NaN, 1e-40 all argmax": T=0, -0.0, both NaNs, 1e-40,
  denorm_min, -1, -inf, FLT_MIN itself are greedy with the flag false; the flag wins at any temperature;
  nextafter(FLT_MIN), 1e-30, 0.5, 1.0, +inf still sample (the decision is exactly `t > 0` above the floor);
  every sampling temperature's `inv_t` is finite.  A regression to `<= 0.0f` fails it here.
- `sampler_parity` fixture 19 (new, GPU - rides the existing sampler_parity / sampler_parity_one_block /
  sampler_parity_old ctest entries): fixture 5's rows (token 0 the WORST in every row, so a uniform or
  garbage draw cannot pass) sampled under T=0, NaN and 1e-40 with greedy=false and a sampled request's
  parameters (top_k 20, top_p 0.95): all three must return the argmax; plus the boundary check that a hot
  T=2.5 draw is not the argmax on every row (the floor did not swallow the sampled path).  **Not run here -
  no GPU on this box**; the syntax check below covers its compilation, the card box runs it.
- `tools/check_non_linux.py`: **rc 0, 31 of 31** (the mtp.cpp skip gone - the configure's fetched llama.cpp
  under scratch/build-port-sampler/_deps supplied the ggml headers; verify.cpp and mtp.cpp both compile in
  the Linux and non-Linux worlds with identical strata:: symbols).
- g++ -fsyntax-only on the touched .cpp files, the check's own stub-header setup (scratch/check-non-linux/
  stubs + the fetched ggml): **generate.cpp clean** (also with -DSAGUARO_HAVE_DFLASH2=1, so the :29845 site
  is covered), **sampler_parity.cpp clean** (after one fix: fixture 19's `subnormal` had to be constexpr for
  its static_asserts), **verify.cpp / mtp.cpp** covered by check_non_linux's both-worlds compile.
- **sampler.cu could not be syntax-checked off-card**: no nvcc and no hipcc on this box (which: empty;
  /opt/rocm absent - the same disclosure the ckpt-capture and gfx12-q8-onecopy reports made).  The changes
  are one constexpr comparison and one `__host__ __device__` inline call per site (the dp4a_mmq.hpp pattern,
  proven in this tree); the engine build is the compile check (card list item 1).

## Open questions

- **The base.**  The plan names saguaro/q1-rel-137 (v1.3.7-rc7, fcea245180); this worktree's HEAD is
  cde67168cb (the slot-picture-saves merge, 1.3.7-rc1 lineage - rc7 is NOT an ancestor here).  All 19 cited
  sites verify at the cited lines on THIS tree, which is what the plan's numbers match; the same 19 sites
  exist in rc7 at the shifted lines the shortlist review noted (generate.cpp :9662/:20135/:26906/:29986,
  verified by grep against fcea245180 in the object store), with identical expressions - the fix ports to
  rc7 unchanged at merge time, whoever merges.  Nothing was rebased or merged here.
- **The upstream diff was unreachable.**  gh resolves no PR #9485 in the configured remotes (origin/fork
  project-maya, ksanislo/saguaro; also tried simplexai-labs/PolyStrata and a search), no pr-9485 ref exists
  in the object store, and the plan's /data/llm/ref is outside the worktree (forbidden here).  The port
  follows the plan's and the two intake surveys' (REPORT-up-strata-1213, shortlist-138) verified description
  of the PR's framing; NOTICE credits it as an idea port.  If the PR's head moves or becomes reachable,
  re-diff: the floor value (FLT_MIN) and the helper's shape are this tree's choices, the PR's may differ.
- **Two test files keep unguarded `inv_t`** - src/kernels/spec_verify_parity.cpp:102 and
  src/core/spec_prob_test.cpp:72 (`1.0f / p.temperature`, no guard).  They are test files outside the
  plan's list (the review's list carries the four sampler_parity.cpp copies because "the parity test models
  the old behaviour"; these two model the spec-probability chain at sane temperatures only, no fixture
  feeds them a NaN or subnormal).  Left alone; noted for completeness.
- **The root src/ (Maya) tree** carries the same shapes (src/kernels/cuda/sampler.cu:195/:527 etc.) but is
  outside the plan's list - its last touch predates the engines/qfn import's active line, and the shipped
  engine is qfn.  Left alone.
- **T = +inf still samples** (inv_t = 0, a uniform draw): pre-existing behaviour, above the floor, untouched
  by the fix and pinned as "unchanged" by the CPU test.  If +inf should be greedy, that is a new decision,
  not this port.

## Manager GPU list (the card test, <= 5 min)

1. **Engine build smoke** (the plan: "the manager's engine build smoke suffices"): the CUDA (sm_75) and HIP
   (gfx1201) engine builds compile `sampler.cu` - the one touched file no off-card check could compile -
   and link the touched generate.cpp / verify.cpp / mtp.cpp / sampler_parity.cpp.  Nothing else is owed:
   the fix is kernel math, CPU-testable (the CPU test above), and exact by construction.
2. Recommended when the engine is next tested on a card (not a gate): `ctest -R "^sampler_parity"` - the
   three entries (split / one-block / old) each run fixture 19, pinning the kernel's argmax at T=0, NaN and
   1e-40 and the "above the floor still samples" boundary.  And on any CPU host:
   `ctest -R "^sampler_greedy_temp_test$"` in a -DSAGUARO_BUILD_TESTS=ON build.

## Notes

- serve/ untouched (serve/qfn_engine.py and engines/qfn/serve/server.py: the generated-file rule moot -
  nothing under serve/ changed, and no extract tool ran).
- No CHANGELOG line and no VERSION move at port time (the house's: at the merge; the plan's "1.3.8" is
  recorded here and in the commit).
- Per-part commits touch exactly their named files (fix 1: the 6 code files + NOTICE; fix 2: the parity
  fixture + the new test + CMakeLists); no attribution trailers; the PLAN stays uncommitted.
- scratch/: the CPU test's direct g++ build, hdr_check.cpp (the header's first host check), the cmake
  configure logs and scratch/build-port-sampler (the CPU-only configure), the check_non_linux stubs -
  all git-ignored, nothing committed from them.