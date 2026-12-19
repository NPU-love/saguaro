VERDICT: FIX-FIRST

# REVIEW-RESULT - nc-n0-5 (NemoChonk N0.5: the DSA library - the indexer's scores, top-2048 to 1M, the int8 K/V + key store)

Read-only review of `git diff 16db01c3afc789de9333b71beee67760b140a1d2..HEAD` against PLAN-nc-n0-5.md,
REPORT-nc-n0-5.md and the refs the plan names (ref/PLAN-nemochonk.md sections 3-7 + row N0.5 at :316,
ref/DECISIONS-ken-nemochonk.md, ref/DECISIONS.md D-043 at :57). Chain: base `16db01c3af` (int-p3d) ->
the N0.1 work `396c16040b`..`321ac9aacb` (already reviewed to MERGE-WITH-NITS at `02cc38626`) -> merged
into this branch at `526864621` (parents `16db01c3af` + `02cc38626`; `git diff 02cc38626 526864621` is
empty, so the merge is clean - no evil merge, no N0.1 file re-touched) -> N0.5 step 1 `ec31c9c5e` (the
library + its CPU test) -> step 2 `201b9fed6` (the device kernels + their CPU run) -> report `6d8bffe60`
(HEAD). N0.5's own contribution against the merge is 10 code files, +1426/-1 (the report's own figure,
reproduced: `git diff 526864621 HEAD` = 11 files incl. the report). Author Ken Sanislo on all four N0.5
commits; no attribution/trailer lines in any of them (git trailers empty); no upstream (no push); working
tree clean at review time. The N0.1 content inside the range was spot-checked as unchanged rather than
re-audited (it carries its own review); this review audits N0.5's new code line by line and re-runs the
plan-named test modules. CPU only throughout - no GPU binary, no engine, no nvidia-smi.

## Verdict

FIX-FIRST, on two independent legs.

**Leg 1 (the binding-clause driver, disposition the manager's): the plan's "CUDA/HIP sources must
compile" item is not met.** PLAN-nc-n0-5.md:13 requires "CUDA/HIP sources must compile (nvcc sm_75 for
CUDA; HIP -fsyntax-only for gfx1201 where you can)", and N0.5 adds exactly such sources
(kernels/dsa.cu, kernels/dsa_launch.cu). This box has neither toolkit (re-verified: no nvcc, no hipcc on
PATH), so the coder could not run the required compile; they did the best in-worktree check available
(dsa.cu compiles and runs as C++ through the stub in the device test; g++ -fsyntax-only on dsa.cu and
dsa_launch.cu with the `<<<...>>>` launch expressions stripped; hipcheck.py 0 findings) and disclosed
the gap plainly - REPORT-nc-n0-5.md:86-88 calls the row "owed, not done" and flags the launch syntax as
"the part no check here covers". Per the brief's binding clause a required item missing or deferred is
FIX-FIRST whatever the reason given, and tools/review_lint.py fails any merge verdict while a conformance
row says missing - so this cannot pass as MERGE / MERGE-WITH-NITS. The reason is an environment limit,
not coder dereliction, and the family plan itself records it (ref/PLAN-nemochonk.md:229 "this box has
no CUDA 12", :430 leaves "the sm_61 build of any kernel" to later boxes); the disposition is the
manager's - run the nvcc sm_75 / HIP gfx1201 compile on the card box, or amend the plan - exactly as
nc-n0-1's F1 was handed back. Unlike nc-n0-1 row 11 (where the compile item was "done - this job adds
no CUDA/HIP sources"), N0.5 does add them, so the parallel does not hold.

**Leg 2 (a correctness bug, actionable in-worktree): F1 below - the device `topk_kernel`'s margin
diverges from the CPU core and from ref.py on a tie configuration the device test does not cover.**
Confirmed empirically, not by reading alone.

Everything else is mergeable and strong: the CPU library and its test are complete and correct (1289
checks reproduce the report's figures to the digit), the pick-seam rule is a faithful transcription of
goldens.py's, the stores' byte arithmetic matches section 3, D-043 / CFG-2 / feature-OFF / commit
hygiene are clean, and no test was weakened. The remaining disclosed items (F3 real-weight NC BAR, F4
TC/WMMA, device execution past blockDim 1) are card-box / N0.11 follow-ups the plan places outside this
job's in-worktree reach; they are listed for the manager, not held against the coder.

## Findings by severity

**F1 (correctness bug, actionable in-worktree): `topk_kernel`'s margin is "the k-th largest minus the
largest value strictly below the cut", but the CPU core and ref.py define it as "the k-th minus the
(k+1)-th largest". The two differ when the ties at the cut extend past the k-th position AND a value
sits below the cut; the device then over-reports the margin.** models/nemochonk/kernels/dsa.cu:201
computes `margin[t] = un_ord_key(thr) - un_ord_key(mx ? mx : thr)`, where `mx` is the largest ordered
key strictly below `thr` (dsa.cu:165-182; the comment at dsa.cu:178-180 states the intent and the
all-tied fallback). The reference is ref.py:267 `margin[t] = srt[top - 1] - srt[top]` (k-th minus
(k+1)-th largest), which the CPU core implements at models/nemochonk/kernels/dsa.hpp:230-233
(`nxt` = max over `scratch[topk..n)`, i.e. the (k+1)-th largest). When more than `topk` keys share the
cut value, the (k+1)-th largest IS `thr` (CPU margin 0), but the device still subtracts the largest
value strictly below `thr` (margin > 0). Reproduced on the CPU with the stub build
(scratch/margin_repro.cpp, g++ -x c++ against tests/device/cuda_runtime.h, blockDim 1). The picks agree
in every case - the device test asserts full pick equality against select_picks and is green (29/0) -
so the margin is the only thing at issue:

| row | topk | CPU margin | device margin | |
|---|---|---|---|---|
| {5,1,4,2,3} | 3 | 1 | 1 | match |
| {5,1,5,5,2} | 3 | 3 | 3 | match (ties == k) |
| **{5,5,5,3}** | **2** | **0** | **2** | **DIVERGE** |
| {7,7,7,7} | 2 | 0 | 0 | match (all tied) |

The device test does not reach the `{5,5,5,3}` configuration: its tie cases are the all-tied row
(dsa_device_test.cpp:128-142, nothing below the cut) and `{5,1,5,5,2}` topk 3
(dsa_device_test.cpp:143-151, exactly k elements at the cut), so both match
and the test is green (29/0) with the bug present. REPORT-nc-n0-5.md:66-68 describes the margin check
and the all-tied fix but does not note this case, so the report's "margin ... against select_picks"
claim is true yet incomplete. Reachability: measure-zero for the continuous f32 scores the parity path
uses, but the int8 path's scores are discrete and repeated/identical keys tie, so a row with more than
`topk` keys at one value plus keys below is possible on the card; the margin is the near-tie signal
N0.6 reads (REPORT-nc-n0-5.md:111-112), and an over-reported margin on a tied row would under-flag a
near-tie. It does not touch any parity claim in the report - the idx_margin golden is checked against
the (correct) CPU core, and the NC BAR's pick rule (pick_flips) reads scores, not the margin. Fix is
small and in-worktree: have the kernel return the (k+1)-th largest (the cut value itself when ties
reach past k, else the largest below it) and add the `{5,5,5,3}` topk-2 case to the device test.

**F2 (conformance, the binding-clause FIX-FIRST driver; disposition the manager's): "CUDA/HIP sources
must compile" (PLAN-nc-n0-5.md:13) is not met.** Detailed in the Verdict, leg 1. dsa.cu and
dsa_launch.cu are added; neither nvcc (sm_75) nor hipcc (-fsyntax-only, gfx1201) ran here (no toolkit on
the box); the `<<<...>>>` launch syntax in dsa_launch.cu is unchecked by anything in this worktree
(REPORT-nc-n0-5.md:82, :88). The coder's in-worktree substitutes are sound as far as they go (stub C++
compile + run of the kernel logic; -fsyntax-only on both .cu with the launches stripped; hipcheck 0
findings - REPORT-nc-n0-5.md:79-82) and the gap is disclosed, but a required item not done is FIX-FIRST
whatever the reason. Fix is a card-box action (compile both under nvcc sm_75 and hipcc gfx1201) or a Ken
plan amendment; no in-worktree code change closes it.

**F3 (disclosed follow-up, card-box action): the NC BAR on real weights was not run.** PLAN-nc-n0-5.md:24-28
binds the NC BAR and places its goldens outside the repo ("Goldens (not in git): /opt/llm/models/..."),
and this review's brief bars any path outside the worktree, so the real-weight comparison is not
reachable in-worktree. The coder met the BAR's methodology on the in-git tiny fixtures instead - the DSA
test checks the indexer seams against llama.cpp 3ea58b12's own records at the layout's bar with the
near-tie rule and 0 unexplained flips (dsa_index_test.cpp:107-145; reproduced below) - and disclosed the
real-weight leg as a card check (REPORT-nc-n0-5.md:93-97). No action for the coder; the manager runs the
real-weight goldens on the box if it wants the BAR exercised there.

**F4 (disclosed scoping decision, accepted): DS4's int8 tensor-core / WMMA score paths are not in N0.5.**
The N0.5 row (ref/PLAN-nemochonk.md:316) names "DS4's int8 TC / WMMA / dp4a"; the coder shipped the dp4a
path - the one whose arithmetic the CPU test pins bit for bit - and deferred the TC/WMMA variants to
N0.11's tuning pass (REPORT-nc-n0-5.md:107-110; the decision is recorded at the point of use,
dsa.cu:18-20). Accepted: N0 is "no GPU, no card time in this job" (PLAN-nc-n0-5.md:12), TC/WMMA cannot
be compiled or checked without a toolkit/card, ref/PLAN-nemochonk.md:322 assigns gfx1201 tuning to
N0.11, and DS4's own indexer (src/ds4/ds4_kernels.cu:219-224) keeps the TC path as a separate
compilation. The dp4a path delivered is the correct-math reference the others will be tuned against.

**INFO:**

- **I1. `ord_key` orders -0.0 below +0.0; the CPU core treats them equal.** dsa.cu:28-32 maps the two
  zeroes to distinct ordered keys (0x7FFFFFFF vs 0x80000000), while select_picks compares floats
  (dsa.hpp:236-238, where -0.0 == +0.0). A row carrying both signed zeroes at the cut could pick
  differently on the device than on the CPU. Measure-zero (needs a score of exactly -0.0 at the cut with
  +0.0 present); noted with F1 as the same ord_key-vs-float-comparison family, not separately actionable.
- **I2. The device test's premise is honest and its limits are disclosed.** tests/device/cuda_runtime.h
  is a keyword stub, not an emulation (atomicAdd a plain add, __syncthreads a memory clobber), and the
  test drives blockDim 1; REPORT-nc-n0-5.md:89-92 lists exactly what that does not prove (the warp-level
  atomicAdd, the kTopkBlock=1024 scan, the launch configs, dynamic shared-memory size). F1 is a logic
  bug the blockDim-1 run does reach, which is why it is reported as a finding rather than deferred to
  the card.
- **I3. Not re-run (not plan-named for N0.5).** The full ctest suite and the 99 base tests were not
  re-run here; the plan-named N0.5 modules were (below). Feature OFF is unchanged by construction rather
  than by a base-suite run - see the hygiene note.

## Verified first-hand at this HEAD

- **Tests re-run, one at a time, CPU only** (CUDA_VISIBLE_DEVICES= , TMPDIR=$PWD/scratch, logs under
  scratch/): the fixtures check (`goldens.py check` on the venv python, the `nemochonk_fixtures` module)
  exits 0 - sha256 and every seam within the layout's bar. `nemochonk_dsa_test`: **1289 checks, 0
  failed**, and every figure the report states reproduces exactly - score rel 0.00e+00 against ref.py's
  dsa() on all four (block, layout) seams; 2.89e-07 / 3.19e-07 (f32) and 2.57e-07 / 8.82e-07 (mx)
  against llama.cpp; the int8 path 4.29e-03 / 3.80e-03 / 4.75e-03 / 4.25e-03 off the f32 one (bar
  1.5e-2) and 0.0116 of the largest score over 64 synthetic rows; 0 unexplained pick flips on the f32
  path and the int8 path's 2-4 flips per seam all explained by the near-tie rule; top-2048 at n = 2047,
  2048, 2049, 4095, 4096, 4097, 65536, 262144, 1048576 all in position order. `nemochonk_dsa_device_test`:
  **29 checks, 0 failed**. A forced clean rebuild of the three nemochonk targets + the kernels library
  (ninja -t clean then rebuild) gave 0 warnings, 0 errors (scratch/build/scratch-rebuild-n05.log).
- **The math is a faithful transcription.** score_f32 (dsa.hpp:182-190) == ref.py:253-256 (f64 dot,
  relu, weighted sum, f32); layer_norm (dsa.hpp:62-80) == ref.py:81-94 (double-sum mean, SSE 4-lane
  variance in double, eps inside the sqrt); select_picks (dsa.hpp:218-241) == ref.py topk_set :120-123
  + margin :267 (ties by lower index, position order, k-th minus (k+1)-th); quant_act_q8
  (dsa.hpp:130-138) == gguf.q8_0_act (gguf.py:224-234) == fixture.hpp round_q8_0 :90-97 - id = 127/amax,
  ties to even, scale at f16 precision, the dsa test pins it block-for-block against round_q8_0
  (dsa_index_test.cpp:300-304) and f16_round against the fixture's f32_to_f16 over 2000 draws
  (:314-318). pick_flips (dsa.cpp:75-115) is a faithful transcription of goldens.py:129-142 (same ro/lo
  sets, err = 2 x max|s_own - s_want| over the swapped entries, gap = min s_own over ro - max s_own over
  lo), and the test exercises it in both directions - a near-tie explained and a real flip flagged bad
  (dsa_index_test.cpp:432-472) - so the rule is not weakened.
- **Diff hygiene.** Feature OFF unchanged by construction: serve/ include/ src/ engines/ are 0-line
  diffs; the generated serve/qfn_engine.py is untouched and no generator run is owed; the only shared
  files are .gitignore (+1) and root CMakeLists.txt (+5, the N0.1 add_subdirectory + the
  MAYA_BUILD_TESTS gating restructure, CMakeLists.txt:2906-2912), both additive and from the already-
  reviewed N0.1 merge. The new code is single-threaded - no locks, no threads, no async (grep clean), so
  no nested-acquire and no stdout-interleaving surface; the tests are separate ctest processes. No
  SAGUARO_* env knobs (CFG-2 grep clean over kernels/ and tests/). No absolute paths outside the repo and
  no secrets in the new code. No test weakened or inverted - the two N0.5 test files are pure additions.
- **D-043 clean.** The forbidden Maya paths (src/nemochonk, tests/nemochonk, src/qwen4moe) are absent
  from the tree; tools/nemochonk is this repo's own (absent from the base `16db01c3af`, created in N0.1);
  src/ds4 is the repo's own and the plan's named build source (ref/PLAN-nemochonk.md:316); the report's
  cited pick structure is real (DS4 topk_block at src/ds4/ds4_kernels.cu:1698, four 8-bit radix passes,
  scan-not-atomics). Provenance is llama.cpp 3ea58b12 (MIT, via ref.py's transcription) + the repo's own
  DS4 / gguf_reader. No Maya path is cited in the N0.5 code or comments.
- **Commit hygiene.** Four N0.5 commits, each named-path only (step 1: CMakeLists + dsa.cpp/hpp +
  dsa_index_test.cpp; step 2: CMakeLists + dsa.cu/dsa_device.hpp/dsa_launch.cu + the device test trio;
  report: REPORT-nc-n0-5.md); plain messages; no Co-Authored-By / Claude-Session / Assisted-by /
  Signed-off-by trailers; authorship Ken Sanislo throughout; no upstream (not pushed). The step-0 merge
  `526864621` is clean (empty diff against the nc-n0-1 tip).

## Plan conformance

| # | Item (source) | Status |
|---|---|---|
| 1 | Build from N0.1 - the branch carries the tiny fixtures + llama.cpp seams the parity check reads (ref/PLAN-nemochonk.md:316 via PLAN-nc-n0-5.md:3) | done - merge `526864621` (parents 16db01c3af + 02cc38626), clean, N0.1 content unchanged |
| 2 | DSA indexer: scores over the causal end, the int8 (dp4a) path (ref/PLAN-nemochonk.md:316, :191) | done - score_f32 / score_i8 (dsa.hpp:182-211), index_scores_f32/i8 (dsa.cpp:16-51), checked vs ref.py exact + llama.cpp at the bar (dsa_index_test.cpp:105-145) |
| 3 | top-2048 to 1M + dense below 2048 (same row) | done - select_picks (dsa.hpp:218-241) + topk_kernel (dsa.cu:121-214); tested to n = 1048576, dense path + ties at the cut |
| 4 | int8 K/V + key store (same row) | done - quant/dequant key + kv (dsa.hpp:147-178); byte arithmetic matches section 3 (132 B key, 528 B K/V, 6.23 GB at 1M - dsa_index_test.cpp:232-240) |
| 5 | LICENCE D-043: MIT sources only, never read the Maya paths (PLAN-nc-n0-5.md:7-9, ref/DECISIONS.md:57) | done - forbidden paths absent; tools/nemochonk is the repo's own; provenance llama.cpp MIT + repo DS4/gguf_reader |
| 6 | No Saguaro-made quants; published GGUFs as offered, no requantizing (PLAN-nc-n0-5.md:10-11) | done - the library quantizes activations/keys to int8 per the plan's own K/V rule (Q5), not a requantize of the model weights |
| 7 | N0 = library + CPU parity tests + the fake backend; no runtime dep, no GPU, no card time (PLAN-nc-n0-5.md:12) | done - nemochonk_kernels library, nemochonk_dsa_test (CPU parity), the stub device test as the fake backend; no runtime wiring, no GPU |
| 8 | CUDA/HIP sources must compile (nvcc sm_75 / HIP -fsyntax-only gfx1201) (PLAN-nc-n0-5.md:13) | missing - dsa.cu + dsa_launch.cu added; no nvcc/hipcc on this box; stub C++ compile + -fsyntax-only + hipcheck done and disclosed, but the required toolkit compile is owed (F2; card-box action or plan amendment) |
| 9 | Code under the family's library location, one CMake target, tests in ctest (PLAN-nc-n0-5.md:14) | done - models/nemochonk/kernels/, target nemochonk_kernels (models/nemochonk/CMakeLists.txt:15), ctest nemochonk_dsa_test + nemochonk_dsa_device_test |
| 10 | No SAGUARO_* env knobs (CFG-2); minimal comments (PLAN-nc-n0-5.md:15) | done - grep clean; comments short and load-bearing |
| 11 | REPORT: what was built, tests run with results, what the card checks later must prove (PLAN-nc-n0-5.md:16) | done - REPORT-nc-n0-5.md covers all three; the card-checks leg lists the compile, device execution, real-weight BAR and TC/WMMA (REPORT:84-100) |
| 12 | Commit named paths only, plain message, no attribution, no push (PLAN-nc-n0-5.md:17) | done - four commits, named-path, trailers empty, no upstream |
| 13 | MANAGER NOTE: Q8_0 dense is the primary real-weight path (PLAN-nc-n0-5.md:19-22) | done - acknowledged; N/A to a kernel library (no GGUF load), relevant only to the real-weight NC BAR (F3, a box action) |
| 14 | NC BAR: seams on llama.cpp's picks, rel <= ~1.5e-2, near-tie rule, 0 unexplained flips, q8_0_act SIMD rounding (PLAN-nc-n0-5.md:24-28) | done on the in-git tiny fixtures (the DSA test meets rel + 0 unexplained flips there, reproduced above); the plan's real-weight goldens are outside the worktree ("not in git", :28), so the real-weight run is a card-box action (F3) |

Row 8 is the one open item; it is a card-box / plan-amendment action, not an in-worktree code change.
Rows 1-7 and 9-14 are done (row 14's real-weight leg is the F3 box action). No test was changed from
answered to refused and no assertion weakened.

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md is absent from this worktree; the job adds
no runtime/engine/spec surface; the plan's own CFG-2 rule was verified directly by grep).

## GPU work owed to the manager

Listed, not run here (this review touched no GPU binary, the engine, or nvidia-smi; every command above
was CPU-only):

1. Compile kernels/dsa.cu and kernels/dsa_launch.cu under nvcc sm_75 and under HIP -fsyntax-only
   gfx1201, and check the `<<<...>>>` launch syntax in dsa_launch.cu (F2 - the plan's required compile,
   owed; the launch syntax is the part no in-worktree check covers).
2. Real device execution past blockDim 1: the radix histogram's atomicAdd across threads, the
   kTopkBlock = 1024 shared scan, the __syncthreads placement, the dynamic shared-memory size
   index_scores_i8_device requests, and the launch configurations (REPORT-nc-n0-5.md:89-92).
3. The NC BAR on real weights, against the goldens the plan places at /opt/llm/models/... (F3).
4. top-2048 over 1,048,576 keys on the device (the CPU core does it; the kernel's radix is exercised
   here only to 262144).
5. The int8 tensor-core / WMMA score paths, if N0.11 wants them (F4).

Plus, for the coder's next touch (in-worktree): F1's margin fix + the `{5,5,5,3}` topk-2 device-test
case. On proportionality: F1 is minor and latent (a secondary output, a rare tie configuration, and the
device kernel is already owed to the card box), but the verdict is FIX-FIRST regardless of F1 - row 8,
the plan's required "CUDA/HIP sources must compile", is unmet, and tools/review_lint.py fails any merge
verdict while a conformance row says missing. Dispositioning row 8 is a card-box action or a Ken plan
amendment; once it is dispositioned and F1 is fixed, the job is mergeable.

## Process

REVIEW-RESULT.md is the only file written and committed (named-path add, replacing the nc-n0-1 review's
copy per the house pattern); no code edited; relative paths only (the one /opt/llm path is the
documented venv python, used for the fixtures check); no cd, no git stash, no pkill -f/pgrep -f; no
sub-agents; no questions asked; no Co-Authored-By / Claude-Session / Assisted-by lines. Temp files and
logs under scratch/ only (scratch/margin_repro.cpp, scratch/*-n05.log). tools/review_lint.py: OK.