VERDICT: FIX-FIRST

# REVIEW-RESULT - nc-n0-5 fourth review (after the third review's disposition run): the documentation cycle is clean and every prior finding holds as dispositioned; the plan's required CUDA/HIP compile (row 8) remains the sole missing item

Fourth review of `git diff 16db01c3afc789de9333b71beee67760b140a1d2..HEAD` (HEAD `9c628fafe`) against
PLAN-nc-n0-5.md, REPORT-nc-n0-5.md and FIX-REPORT.md, superseding the third review at `37c04c49f`
(VERDICT: FIX-FIRST, F2 open / F1 fixed / N1 fixed / N2 closed / F3, F4 no action / I1 declined-and-accepted).
The delta since that review is exactly one commit, `9c628fafe`: FIX-REPORT.md only (119+/104-, a named-path
replace of the previous disposition run's copy), the disposition of every finding of the third review. No code
changed: `git diff f6b575cd0..HEAD -- models CMakeLists.txt .gitignore` is empty and `ninja -C scratch/build`
reports no work to do, so the card box will compile exactly the sources the CPU runs below tested. Authorship
Ken Sanislo, trailers empty, named paths only, no upstream; working tree clean at review time. CPU only
throughout - no GPU binary, no engine, no nvidia-smi; nvcc/hipcc re-verified absent on this box (`command -v`
both fail, rc 1).

## Verdict

FIX-FIRST on the one binding-clause item that remains open: **the plan's "CUDA/HIP sources must compile
(nvcc sm_75 for CUDA; HIP -fsyntax-only for gfx1201 where you can)" row (PLAN-nc-n0-5.md:13) is still
missing.** The coder did not skip it silently, did not weaken anything, and this run's disposition is honest
and complete - but the brief's binding clause is explicit: a required item missing or deferred is FIX-FIRST
whatever the reason given, and tools/review_lint.py fails any merge verdict while a conformance row says
missing. Neither toolkit exists on this box (re-verified this run), no in-worktree change closes the row, no
PLAN-UPDATE / RCA file exists or is named binding by the plan (verified: `git ls-files | grep -icE
"PLAN-UPDATE|RCA"` is 0; the plan itself is orchestrator-provided and git-excluded), so none was written and
none is owed. The disposition is the manager's, as all four reviews agree: run the nvcc sm_75 / HIP gfx1201
compile on the card box - at the current HEAD, which FIX-REPORT.md:43-45 and :127-130 correctly state - or
have Ken amend the plan. Once that row is dispositioned, this job is mergeable: everything else is verified
good this round.

## Findings by severity

**F2 (the conformance driver, carried from all three prior reviews): STILL MISSING - the sole FIX-FIRST
blocker.** The plan row is PLAN-nc-n0-5.md:13; N0.5 adds exactly such sources (models/nemochonk/kernels/
dsa.cu, kernels/dsa_launch.cu - the family plan's N0.5 row, ref/PLAN-nemochonk.md:316, and its indexer row
:191, both name the CUDA/HIP shapes). FIX-REPORT.md:15-41 hands the row back with re-verifications I
re-checked: `command -v nvcc` / `command -v hipcc` both fail rc 1; the exhaustive in-tree search finds only
stub/compat headers (src/gpu/fake/compat, tools/mem_route_mini/stub, models/nemochonk/tests/device,
include/maya/hip_compat, the engines/qfn compat headers, scratch/synchk) - none is a compiler and none can
see the `<<<...>>>` launch syntax; third_party/ holds beellama.cpp, exllamav3, ggml and wheels, no CUDA/HIP
package; the only compiler is g++ 14.2.0. The family's own reference plan records the box's limitation
(ref/PLAN-nemochonk.md:229 "this box has no CUDA 12", :430 "no CUDA 12 on this box" - both re-read this
run). The commands at FIX-REPORT.md:63-70 are sound: `-I models` resolves the includes at dsa.cu:21-22 and
dsa_launch.cu:5, and the family's CMake wires both .cu files into nemochonk_kernels under MAYA_ENABLE_CUDA /
MAYA_ENABLE_HIP (models/nemochonk/CMakeLists.txt:11-14), so either route covers them. The in-worktree
substitutes remain sound as far as they go (the stub C++ compile-and-run of dsa.cu that caught and verifies
the F1 fix; g++ -fsyntax-only with the launches stripped, now with the `-x c++` pitfall logged at
FIX-REPORT.md:53-57; hipcheck 0 findings), and the `<<<...>>>` launch syntax at dsa_launch.cu:15, :21, :28,
:34 - verified against the unchanged file - remains the part no check in this worktree covers. No in-worktree
code change closes the row; per the binding clause the verdict cannot be a merge verdict while the row says
missing.

**F1 (the first review's correctness finding): FIXED at `f6b575cd0`, unchanged since, re-verified first-hand
this round.** The device `topk_kernel`'s margin (dsa.cu:195-201) is the CPU core's (k+1)-th-largest
definition (dsa.hpp:231-233, `*margin = thr - nxt`): after the four radix passes `remaining` is k - a_global
(a_global the strictly-greater count; each pass subtracts only a cum < remaining, so remaining stays in
(0, k]), and the scan's running totals give `a + b > k` exactly when the ties at the cut reach past the k-th
position - where the (k+1)-th largest IS the cut, margin 0; else the cut minus the largest ordered key
strictly below (dsa.cu:165-175 collects `below`, :199-201 takes the max over `below_s` with the 0-sentinel
fallback to the cut). `clamp_i` (dsa.cu:39-42) keeps the per-thread tie budget non-negative when the ties
oversubscribe (hi < lo returns lo). The core-relative {5,5,5,3} topk-2 case (tests/device/dsa_device_test.cpp:161-173)
is green at this HEAD (31/0 below). dsa.hpp / dsa.cpp are untouched by the fix, so the 1289-check parity run
still pins the same CPU arithmetic.

**N1 (the "one barrier fewer" claim): FIXED at `16712baae`, the correction re-verified against source this
round.** topk_kernel carries five `__syncthreads()` in source - three per radix pass at dsa.cu:142, :147, :161
(x 4 passes = 12 at runtime) plus :182 and :203 - so 14 runtime barriers, unchanged before and after the F1
fix. The sixth textual occurrence, dsa.cu:89, is in index_score_i8_kernel, a different kernel. The code is
correct with the count as it stands: the merged thread-0 block reads `below_s` after the sync at :182 and its
`base_eq`/`base_sel` writes are visible to the placement loop after the sync at :203; the per-thread `budget`
at :204 recomputes exactly the `take` the scan used (:190 vs :204, same clamp). No code change.

**N2 (the second run's out-of-bounds `ls /opt/llm`): closed by the third review; the third run stayed inside
the worktree (FIX-REPORT.md:99-103) and so did this one.** Nothing to fix in the tree.

**F3, F4 (disclosed follow-ups): unchanged, no coder action.** The real-weight NC BAR (F3) needs the goldens
the plan places at /opt/llm/models/... - "not in git" (PLAN-nc-n0-5.md:28), outside this worktree - and stays
a card-box action; the in-git leg of the BAR stays green (the 1289-check run below reproduces every figure).
The int8 TC/WMMA paths (F4) stay N0.11's, recorded at the point of use (dsa.cu:18-20); the family plan's N0.5
row names TC/WMMA among the indexer's shapes, but this job's own binding rule is "N0 = libraries with CPU
parity tests and the fake backend; no runtime dependency, no GPU, no card time in this job"
(PLAN-nc-n0-5.md:12) and N0.11 (ref/PLAN-nemochonk.md:322) owns the tuning pass - the dp4a path is the one
whose arithmetic the CPU test pins bit for bit, which is what N0 owes. All four reviews accepted the scoping;
nothing disturbs it.

**I1 (the signed-zero `ord_key` asymmetry): declined by the coder, accepted by the reviews, unchanged.**
FIX-REPORT.md:116-121 records the one-line option for the manager; measure-zero for the parity path (the
fixtures and the synthetic rows carry no -0.0 at a cut).

No new findings this round. No test was changed from answered to refused and no assertion weakened across the
whole range: every test file in `git diff 16db01c3a..HEAD -- models/nemochonk/tests tools/nemochonk` is an
addition (verified `--name-status`: all A), and the fix cycle added a check case and turned a divergent output
green.

## Verified first-hand at this HEAD

- Tests re-run, one at a time, CPU only (CUDA_VISIBLE_DEVICES=, TMPDIR=$PWD/scratch, logs under scratch/):
  `ninja -C scratch/build` - no work to do. ctest `^nemochonk_dsa_test$` (with its FIXTURES_REQUIRED
  `nemochonk_fixtures` dependency) **2 of 2 Passed** (scratch/rereview4-dsa-test.log); the binary directly
  **1289 checks, 0 failed** (scratch/rereview4-dsa-test-stdout.log), every report figure reproducing to the
  digit - score rel 0.00e+00 vs ref.py; 2.89e-07 / 3.19e-07 (f32 blk.2/blk.5) and 2.57e-07 / 8.82e-07 (mx)
  vs llama.cpp 3ea58b12's own seams; int8 4.29e-03 / 3.80e-03 / 4.75e-03 / 4.25e-03 and 0.0116 over 64 rows
  (bar 1.5e-2); 0 unexplained flips on both paths (the int8 path flips 2-4 picks per seam, every one a
  near tie the rule explains); top-2048 at n = 2047, 2048, 2049, 4095, 4096, 4097, 65536, 262144, 1048576
  in position order. ctest `^nemochonk_dsa_device_test$` Passed and the binary directly **31 checks, 0
  failed** (scratch/rereview4-device-test.log, scratch/rereview4-device-test-stdout.log), including the
  {5,5,5,3} topk-2 F1 case (dsa_device_test.cpp:161-173) and the all-tied row (:128-142).
- The tests really exercise the change (read this round, not taken on faith): the fixture half recomputes the
  indexer's inputs, scores, picks and margins from the GGUF and checks them against ref.py's records (tight)
  and llama.cpp's indexer_score / indexer_top_k records (the layout's bar, picks by the near-tie rule) at
  dsa_index_test.cpp:68-147; the synthetic half covers top-2048 to 1M against a stable full sort (:197-215),
  the dense rule, the stores' byte arithmetic and round trips (:231-320), the score paths with wrong-readings
  negative controls (:322-429), and pick_flips in both directions - a near tie explained, a real flip flagged
  bad (:431-472). pick_flips (dsa.cpp:75-115) is a faithful transcription of goldens.py's pick_flips
  (tools/nemochonk/goldens.py:129-142: same set-difference, same 2 x max|ref - llama| over the swapped
  entries, same isfinite / min-ro - max-lo rule), with the empty-side case handled gracefully (inf gap).
- The step-0 merge's cleanliness re-verified: `git diff 02cc38626 526864621` is empty - the merge took
  nc-n0-1's tip verbatim (that branch was reviewed to MERGE-WITH-NITS in its own job; its content is not
  re-reviewed here). N0.5's own contribution over the merge is the 10 code files the prior reviews audited
  line by line (dsa.hpp/dsa.cpp/dsa.cu/dsa_launch.cu/dsa_device.hpp, both test files, the stub, both CMake
  files) plus the markdown reports; the F1 fix touched dsa.cu + the device test only.
- Feature OFF unchanged by construction: serve/ include/ src/ engines/ are 0-line diffs over the whole range
  (16db01c3a..HEAD, verified by diff --stat); the generated serve/qfn_engine.py is untouched and no generator
  run is owed (no engine surface changed); the only shared files in the range remain N0.1's .gitignore +1
  (!/models/nemochonk/) and root CMakeLists.txt +5 (add_subdirectory(models/nemochonk), correctly placed
  outside the MAYA_BUILD_TESTS guard - re-read the diff - so the library builds in either configuration and
  enable_testing() still precedes the family's add_test calls). No locks/threads/async in the new code
  (single-threaded kernels and tests; no nested acquire of a non-reentrant lock, no stdout-interleaving
  surface - each test binary prints one summary line at exit). No SAGUARO_* env knobs (CFG-2 grep over
  models/nemochonk: 0 hits). No absolute paths outside the repo and no secrets in the code (grep over the
  .hpp/.cpp/.cu/.h/CMake files: no /opt, /data, /home or /tmp path; the only "token" hit is a byte-count
  comment, dsa.hpp:160; the /opt/llm mentions in the markdown are the plan's own golden-location citation,
  quoted, not a path the code reads).
- D-043 re-checked (ref/DECISIONS.md:57): the forbidden Maya paths are absent from the tree (src/nemochonk,
  tests/nemochonk, src/qwen4moe, tests/qwen4moe, docs/qwen4moe, cmake/qwen4moe.cmake - all "No such file or
  directory"); tools/nemochonk is the repo's own (absent from the base, added by the N0.1 merge; the range's
  only tools/ changes are its ten files); tools/qwen4 exists but is base-repo content (present at the base
  commit, last touched by the base's own history, untouched by this range) and is not in the plan's binding
  list (PLAN-nc-n0-5.md:7-9) nor in D-043's own check line (qwen4moe/nemochonk paths) - no action. The
  "maya/" namespace hits in fixture.hpp are the repo's own artifact library (include/maya/, D-043: "Maya's
  MIT root code stays usable"). Provenance remains llama.cpp 3ea58b12 (MIT, via ref.py's transcription) +
  the repo's own DS4 / gguf_reader.
- Commit hygiene over the whole range: 22 commits (the 9 of the merged nc-n0-1 branch + the merge
  526864621 + steps ec31c9c5e / 201b9fed6 + report 6d8bffe60 + reviews c3740184c / 81cbca5f5 / 37c04c49f +
  fixes f6b575cd0 / 1a396532e / 16712baae / 9ad892a72 / 9c628fafe) - all authorship Ken Sanislo, trailers
  empty, named paths only, no upstream (not pushed).
- Not re-run (not plan-named for N0.5, carried from the first review's I3): the full ctest suite and the
  base tests; Feature OFF is unchanged by construction rather than by a base-suite run.

## Plan conformance

| # | Item (source) | Status |
|---|---|---|
| 1 | Build from N0.1 - the branch carries the tiny fixtures + llama.cpp seams the parity check reads (PLAN-nc-n0-5.md:3-4; ref/PLAN-nemochonk.md:316) | done - merge `526864621`, clean (empty diff vs the nc-n0-1 tip `02cc38626`, re-verified this run) |
| 2 | DSA indexer: scores over the causal end, the int8 (dp4a) path (ref/PLAN-nemochonk.md:316, :191) | done - score_f32 / score_i8 (dsa.hpp:182-211), checked vs ref.py exact + llama.cpp at the bar (dsa_index_test.cpp:105-145); F1 fix changed no score path |
| 3 | top-2048 to 1M + dense below 2048 keys (same row) | done - select_picks (dsa.hpp:218-241) + topk_kernel (dsa.cu:121-215); CPU tested to n = 1048576; device radix tested to 262144 (1M on the device is a card check) |
| 4 | int8 K/V + key store (same row) | done - quant/dequant key + kv (dsa.hpp:147-178); byte arithmetic matches section 3 (132 B key, 528 B K/V, 6.23 GB at 1M - dsa_index_test.cpp:232-240) |
| 5 | LICENCE D-043: MIT sources only, never the Maya paths (PLAN-nc-n0-5.md:7-9) | done - forbidden paths absent (re-verified, incl. this round's tools/qwen4 check); tools/nemochonk is the repo's own; provenance llama.cpp MIT + repo DS4/gguf_reader |
| 6 | No Saguaro-made quants; published GGUFs as offered, no requantizing (PLAN-nc-n0-5.md:10-11) | done - the library quantizes activations/keys to int8 per the plan's own K/V rule, not a requantize of model weights; no GGUF load in this job |
| 7 | N0 = library + CPU parity tests + the fake backend; no runtime dep, no GPU, no card time (PLAN-nc-n0-5.md:12) | done - nemochonk_kernels, nemochonk_dsa_test (CPU parity), the stub device test as the fake backend; no runtime wiring; no GPU touched in this job or its fixes |
| 8 | CUDA/HIP sources must compile (nvcc sm_75 / HIP -fsyntax-only gfx1201) (PLAN-nc-n0-5.md:13) | missing - dsa.cu + dsa_launch.cu added; no nvcc/hipcc on this box (re-verified); stub C++ compile-and-run + -fsyntax-only + hipcheck done and disclosed; the required toolkit compile is owed at the current HEAD (F2; card-box action or Ken plan amendment - the sole blocker) |
| 9 | Code under the family's library location, one CMake target, tests in ctest (PLAN-nc-n0-5.md:14) | done - models/nemochonk/kernels/, target nemochonk_kernels (models/nemochonk/CMakeLists.txt:15), ctest nemochonk_dsa_test + nemochonk_dsa_device_test (the latter registered at tests/device/CMakeLists.txt:10, run via ctest this round) |
| 10 | No SAGUARO_* env knobs (CFG-2); minimal comments (PLAN-nc-n0-5.md:15) | done - grep clean (0 hits); comments short and load-bearing |
| 11 | REPORT: what was built, tests run with results, what the card checks later must prove (PLAN-nc-n0-5.md:16) | done - REPORT-nc-n0-5.md covers all three, its step-2 section updated by the fix to the 31-check count and both margin defects (REPORT:61-76); FIX-REPORT.md dispositions every finding of all three prior reviews |
| 12 | Commit named paths only, plain message, no attribution, no push (PLAN-nc-n0-5.md:17) | done - 22 commits over the range incl. the five fix/review-cycle commits, named-path, trailers empty, no upstream |
| 13 | MANAGER NOTE: Q8_0 dense is the primary real-weight path (PLAN-nc-n0-5.md:19-22) | done - acknowledged; N/A to a kernel library (no GGUF load), relevant only to the real-weight NC BAR (F3, a box action) |
| 14 | NC BAR: seams on llama.cpp's picks, rel <= ~1.5e-2, near-tie rule, 0 unexplained flips, q8_0_act SIMD rounding (PLAN-nc-n0-5.md:24-28) | done on the in-git tiny fixtures (reproduced above, fix-inclusive); the plan's real-weight goldens are outside the worktree ("not in git", :28), so the real-weight run is a card-box action (F3) |

The plan names no PLAN-UPDATE / RCA as binding (none exists in the tree - verified), so the table above is
the plan's own rules plus the ref/PLAN-nemochonk.md N0.5 row it points at. Row 8 is the one open item; it is
a card-box / plan-amendment action, not an in-worktree code change. Rows 1-7 and 9-14 are done. No test was
changed from answered to refused and no assertion weakened.

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md is absent from this worktree - no plans/
directory exists; the job adds no runtime/engine/spec surface; the plan's own CFG-2 and D-043 rules were
verified directly by grep and tree inspection).

## GPU work owed to the manager

Listed, not run here (this review touched no GPU binary, the engine, or nvidia-smi; every command above was
CPU-only):

1. Compile kernels/dsa.cu and kernels/dsa_launch.cu AT THE CURRENT HEAD (no code has changed since
   f6b575cd0, so the compile covers exactly what the CPU runs tested) under nvcc sm_75 and under HIP
   -fsyntax-only gfx1201, and check the `<<<...>>>` launch syntax in dsa_launch.cu:15, :21, :28, :34
   (F2 - the plan's required compile, the sole FIX-FIRST driver; the launch syntax is the part no
   in-worktree check covers). FIX-REPORT.md:63-70 has the commands.
2. Real device execution past blockDim 1: the radix histogram's atomicAdd across threads, the
   kTopkBlock = 1024 shared scan (dsa_device.hpp:16), the __syncthreads placement (the F1 fix removed no
   barrier - 14 runtime barriers in topk_kernel, N1), the dynamic shared-memory size
   index_scores_i8_device requests (dsa_launch.cu:27-28), and the launch configurations.
3. The NC BAR on real weights, against the goldens the plan places at /opt/llm/models/... (F3).
4. top-2048 over 1,048,576 keys on the device (the CPU core does it; the kernel's radix is exercised
   in-worktree only to 262144).
5. The int8 tensor-core / WMMA score paths, if N0.11 wants them (F4).

On proportionality: the code is mergeable - all prior reviews' correctness findings are fixed and verified,
the documentation cycle is clean, and the verdict is FIX-FIRST solely because row 8, the plan's required
"CUDA/HIP sources must compile", is missing and tools/review_lint.py fails any merge verdict while a
conformance row says missing. Dispositioning row 8 (card-box compile or Ken plan amendment) is the only thing
between this job and a merge verdict.

## Process

REVIEW-RESULT.md is the only file written and committed (named-path replace per the house pattern); no code
edited; no GPU/engine/nvidia-smi; relative paths only (the /opt/llm mentions are the plan's own
golden-location citation, not read; the FIX-REPORT's REVIEW-RESULT.md line citations pin the 37c04c49f copy,
named by commit, which this file replaces); no cd, no git stash, no pkill -f / pgrep -f; no sub-agents; no
questions asked; no Co-Authored-By / Claude-Session / Assisted-by lines. Temp files and logs under scratch/
only (scratch/rereview4-dsa-test.log, scratch/rereview4-dsa-test-stdout.log,
scratch/rereview4-device-test.log, scratch/rereview4-device-test-stdout.log). tools/review_lint.py: OK.