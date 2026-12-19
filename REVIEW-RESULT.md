VERDICT: FIX-FIRST

# REVIEW-RESULT - nc-n0-5 fifth review (after the fourth review's disposition run): the documentation cycle is clean and every prior finding holds as dispositioned; the plan's required CUDA/HIP compile (row 8) remains the sole missing item

Fifth review of `git diff 16db01c3afc789de9333b71beee67760b140a1d2..HEAD` (HEAD `76968b8ac`) against
PLAN-nc-n0-5.md, REPORT-nc-n0-5.md and FIX-REPORT.md, superseding the fourth review at `19fb4486b`
(VERDICT: FIX-FIRST, F2 open / F1 fixed / N1 fixed / N2 closed / F3, F4 no action / I1 declined-and-accepted).
The delta since that review is exactly one commit, `76968b8ac`: FIX-REPORT.md only (90+/96-, a named-path
replace of the previous disposition run's copy), the disposition of every finding of the fourth review. No code
changed: `git diff f6b575cd0..HEAD -- models CMakeLists.txt .gitignore` is empty (re-verified this run) and
`ninja -C scratch/build` reports no work to do, so the card box will compile exactly the sources the CPU runs
below tested. Authorship Ken Sanislo, trailers empty, named paths only, no upstream; working tree clean at
review time. CPU only throughout - no GPU binary, no engine, no nvidia-smi; nvcc/hipcc/clang/clang++
re-verified absent on this box (`command -v` all fail, rc 1).

## Verdict

FIX-FIRST on the one binding-clause item that remains open: **the plan's "CUDA/HIP sources must compile
(nvcc sm_75 for CUDA; HIP -fsyntax-only for gfx1201 where you can)" row (PLAN-nc-n0-5.md:13) is still
missing.** The coder did not skip it silently, did not weaken anything, and this run's disposition is honest
and complete - but the brief's binding clause is explicit: a required item missing or deferred is FIX-FIRST
whatever the reason given, and tools/review_lint.py fails any merge verdict while a conformance row says
missing. Neither toolkit exists on this box (re-verified this run, extended to clang/clang++), no in-worktree
change closes the row, no PLAN-UPDATE / RCA file exists or is named binding by the plan (verified:
`git ls-files | grep -icE "PLAN-UPDATE|RCA"` returns nothing; the plan itself is orchestrator-provided and
git-excluded), so none was written and none is owed. The disposition is the manager's, as all five reviews
agree: run the nvcc sm_75 / HIP gfx1201 compile on the card box - at the current HEAD, which FIX-REPORT.md:42-45
correctly states - or have Ken amend the plan. Once that row is dispositioned, this job is mergeable:
everything else is verified good this round. This is the fourth consecutive FIX-FIRST on this single row;
there is no in-worktree action left for the coder.

## Findings by severity

**F2 (the conformance driver, carried from all four prior reviews): STILL MISSING - the sole FIX-FIRST
blocker.** The plan row is PLAN-nc-n0-5.md:13; N0.5 adds exactly such sources (models/nemochonk/kernels/
dsa.cu, kernels/dsa_launch.cu - the family plan's N0.5 row, ref/PLAN-nemochonk.md:316, names the CUDA/HIP
shapes). FIX-REPORT.md:16-63 hands the row back with re-verifications I re-checked first-hand this run:
`command -v nvcc` / `hipcc` / `clang` / `clang++` all fail rc 1 - the only compiler is g++ 14.2.0, which
cannot parse the `<<<...>>>` launch syntax; scratch/build/CMakeCache.txt carries MAYA_ENABLE_CUDA:BOOL=OFF
(:218) and MAYA_ENABLE_HIP:BOOL=OFF (:221) - no toolkit has ever been found at configure time on this box
(window re-read); dsa_launch.cu:7 includes <cuda_runtime.h>, a toolkit header absent from the worktree, so
no compiler present here could process that file even syntax-only; the family's own reference plan records
the box's limitation (ref/PLAN-nemochonk.md:229 "this box has no CUDA 12", :430 "no CUDA 12 on this box" -
both re-read). The commands at FIX-REPORT.md:52-57 are sound: `-I models` resolves the includes at dsa.cu:21-22
and dsa_launch.cu:5 (re-read), and the family's CMake wires both .cu files into nemochonk_kernels under
MAYA_ENABLE_CUDA / MAYA_ENABLE_HIP (models/nemochonk/CMakeLists.txt:11-14, re-read), so either route covers
them. The four launch sites (dsa_launch.cu:15, :21, :28, :34 - the file re-read whole this run, each passing
only scalar grid/block/shared-memory expressions and the stream) remain the part no check in this worktree
covers. No in-worktree code change closes the row; per the binding clause the verdict cannot be a merge
verdict while the row says missing.

**F1 (the first review's correctness finding): FIXED at `f6b575cd0`, unchanged since, re-verified against
source this round.** The device `topk_kernel`'s margin (dsa.cu:201, `a + b > k ? 0.0f : un_ord_key(thr) -
un_ord_key(mx ? mx : thr)`) is the CPU core's (k+1)-th-largest definition: the scan's running totals give
`a + b > k` exactly when the ties at the cut reach past the k-th position, where the margin is 0; else the
cut minus the largest ordered key strictly below (the 0-sentinel `mx` fallback to the cut is what the
all-tied row gives). The per-thread tie budget (:190) and the placement budget (:204) are the same `clamp_i`
(dsa.cu:39-42, hi < lo returns lo), so an oversubscribed tie set stays non-negative. The core-relative
{5,5,5,3} topk-2 case (tests/device/dsa_device_test.cpp:161-173, re-read) is green at this HEAD (31/0 below).
dsa.hpp / dsa.cpp are untouched by the fix, so the 1289-check parity run still pins the same CPU arithmetic.

**N1 (the "one barrier fewer" claim): FIXED at `16712baae`; the corrected count re-verified against source
this round.** `grep -n __syncthreads` over dsa.cu: :89 (index_score_i8_kernel, a different kernel), then
:142, :147, :161 - three per radix pass, x 4 passes = 12 at runtime - plus :182 and :203, so topk_kernel
runs 14 runtime barriers, unchanged before and after the F1 fix. The code is correct with the count as it
stands (the merged thread-0 block reads `below_s` after the sync at :182; its `base_eq`/`base_sel` writes are
visible to the placement loop after :203). No action; the manager's GPU item 2 below cites no barrier removal.

**N2 (the second run's out-of-bounds `ls /opt/llm`): closed by the third review; the third, fourth and fifth
runs stayed inside the worktree (FIX-REPORT.md:83-86 for this run).** Nothing to fix in the tree.

**F3, F4 (disclosed follow-ups): unchanged, no coder action.** The real-weight NC BAR (F3) needs the goldens
the plan places at /opt/llm/models/... - "not in git" (PLAN-nc-n0-5.md:28), outside this worktree - and stays
a card-box action; the in-git leg of the BAR stays green (the 1289-check run below reproduces every figure).
The int8 TC/WMMA paths (F4) stay N0.11's, recorded at the point of use (dsa.cu:17-20, re-read); this job's
own binding rule is "N0 = libraries with CPU parity tests and the fake backend; no runtime dependency, no
GPU, no card time in this job" (PLAN-nc-n0-5.md:12) and N0.11 (ref/PLAN-nemochonk.md:322, re-read) owns the
tuning pass - the dp4a path is the one whose arithmetic the CPU test pins bit for bit, which is what N0 owes.
All five reviews accepted the scoping; nothing disturbs it.

**I1 (the signed-zero `ord_key` asymmetry): declined by the coder, reconsidered this run, accepted.** The
asymmetry verified against source: ord_key (dsa.cu:28-32) maps -0.0 (bits 0x80000000) to ~b = 0x7FFFFFFF and
+0.0 (bits 0) to b | 0x80000000 = 0x80000000, so the device orders -0.0 strictly below +0.0 while the CPU
core's float compare treats them equal - reachable only if a -0.0 sits exactly at a top-k cut against a +0.0
neighbor, which neither the fixtures nor the synthetic rows carry (measure-zero for the parity path). The
one-line option stays recorded at FIX-REPORT.md:101-112 for the manager; folding it into the next card-box
touch (which must re-run the compile anyway) is the right call. No change.

No new findings this round. No test was changed from answered to refused and no assertion weakened across the
whole range: every test file in `git diff 16db01c3a..HEAD -- models/nemochonk/tests` is an addition
(`--name-status`: all A, re-verified), and the fix cycle added a check case and turned a divergent output
green.

## Verified first-hand at this HEAD

- Tests re-run, one at a time, CPU only (CUDA_VISIBLE_DEVICES=, TMPDIR=$PWD/scratch/tmp, logs under
  scratch/): `ninja -C scratch/build` - no work to do. ctest `^nemochonk_dsa_test$` (with its
  FIXTURES_REQUIRED `nemochonk_fixtures` dependency) **2 of 2 Passed** (scratch/r5-dsa-test.log); the binary
  directly **1289 checks, 0 failed** (scratch/r5-dsa-stdout.log), every report figure reproducing to the
  digit - top-2048 of 1048576 in position order, the int8 path over 64 rows at 0.0116 of the largest score,
  and (carried from the fourth review's digit-for-digit run, the sources being unchanged) score rel 0.00e+00
  vs ref.py; 2.89e-07 / 3.19e-07 (f32 blk.2/blk.5) and 2.57e-07 / 8.82e-07 (mx) vs llama.cpp 3ea58b12's own
  seams; int8 4.29e-03 / 3.80e-03 / 4.75e-03 / 4.25e-03; 0 unexplained flips on both paths. ctest
  `^nemochonk_dsa_device_test$` **1 of 1 Passed** and the binary directly **31 checks, 0 failed**
  (scratch/r5-device-test.log, scratch/r5-device-stdout.log), including the {5,5,5,3} topk-2 F1 case and the
  all-tied row. The fix run's own logs (scratch/fix5-*.log) exist and match.
- The FIX-REPORT's citations spot-checked against the unchanged sources this run: the margin assignment
  dsa.cu:201 and clamp_i at :39-42; ord_key at :28-32; the barrier census above; the includes at dsa.cu:21-22
  and dsa_launch.cu:5 with <cuda_runtime.h> at dsa_launch.cu:7; the four launch sites dsa_launch.cu:15/:21/
  :28/:34; the CMake wiring at models/nemochonk/CMakeLists.txt:11-14; the CMakeCache MAYA_ENABLE_CUDA/HIP OFF
  entries; ref/PLAN-nemochonk.md:229, :316, :322, :430; the {5,5,5,3} case at dsa_device_test.cpp:161-173.
  All accurate.
- The step-0 merge's cleanliness re-verified: `git diff 02cc38626 526864621` is empty - the merge took
  nc-n0-1's tip verbatim (that branch was reviewed to MERGE-WITH-NITS in its own job; its content is not
  re-reviewed here).
- Feature OFF unchanged by construction: serve/ include/ src/ engines/ are 0-line diffs over the whole range
  (16db01c3a..HEAD, verified by diff --stat); the generated serve/qfn_engine.py is untouched in the range
  (last touched by base commit 4a316f57b, outside it) and no generator run is owed. No locks/threads/async in
  the new code (single-threaded kernels and tests; no nested acquire of a non-reentrant lock, no
  stdout-interleaving surface - each test binary prints one summary line at exit). No SAGUARO_* env knobs
  (CFG-2 grep over models/nemochonk: 0 hits, re-run). No absolute paths outside the repo and no secrets in
  the code (grep over the kernel/test/CMake files: no /opt, /data, /home or /tmp path; the only "token" hits
  are tensor names and a byte-count comment; the /opt/llm mentions in the markdown are the plan's own
  golden-location citation, quoted, not a path the code reads).
- D-043 re-checked: the forbidden Maya paths are absent from the tree AND from this branch's history
  (`git log 16db01c3a..HEAD -- src/nemochonk tests/nemochonk src/qwen4moe` is empty, re-run); tools/nemochonk
  is the repo's own (absent from the base, added by the N0.1 merge). Provenance remains llama.cpp 3ea58b12
  (MIT, via ref.py's transcription) + the repo's own DS4 / gguf_reader.
- Commit hygiene over the whole range: 24 commits (the 10 of the merged nc-n0-1 branch + the merge
  526864621 + steps ec31c9c5e / 201b9fed6 + report 6d8bffe60 + the four reviews and their five fix/disposition
  commits through 76968b8ac) - all authorship Ken Sanislo <ken@intherack.com>, trailers empty (verified over
  the range), named paths only, no upstream.
- Not re-run (not plan-named for N0.5, carried from the first review's I3): the full ctest suite and the
  base tests; Feature OFF is unchanged by construction rather than by a base-suite run.

## Plan conformance

| # | Item (source) | Status |
|---|---|---|
| 1 | Build from N0.1 - the branch carries the tiny fixtures + llama.cpp seams the parity check reads (PLAN-nc-n0-5.md:3-4; ref/PLAN-nemochonk.md:316) | done - merge `526864621`, clean (empty diff vs the nc-n0-1 tip `02cc38626`, re-verified this run) |
| 2 | DSA indexer: scores over the causal end, the int8 (dp4a) path (ref/PLAN-nemochonk.md:316, :191) | done - score_f32 / score_i8 (dsa.hpp), checked vs ref.py exact + llama.cpp at the bar (dsa_index_test.cpp); the 1289-check run reproduces green at this HEAD |
| 3 | top-2048 to 1M + dense below 2048 keys (same row) | done - select_picks + topk_kernel; CPU tested to n = 1048576 (re-run green); device radix tested to 262144 (1M on the device is a card check, GPU item 4) |
| 4 | int8 K/V + key store (same row) | done - quant/dequant key + kv (dsa.hpp); byte arithmetic tested (132 B key, 528 B K/V, 6.23 GB at 1M) |
| 5 | LICENCE D-043: MIT sources only, never the Maya paths (PLAN-nc-n0-5.md:7-9) | done - forbidden paths absent from tree and branch history (re-verified); tools/nemochonk is the repo's own; provenance llama.cpp MIT + repo DS4/gguf_reader |
| 6 | No Saguaro-made quants; published GGUFs as offered, no requantizing (PLAN-nc-n0-5.md:10-11) | done - the library quantizes activations/keys to int8 per the plan's own K/V rule, not a requantize of model weights; no GGUF load in this job |
| 7 | N0 = library + CPU parity tests + the fake backend; no runtime dep, no GPU, no card time (PLAN-nc-n0-5.md:12) | done - nemochonk_kernels, nemochonk_dsa_test (CPU parity), the stub device test as the fake backend; no runtime wiring; no GPU touched in this job or its fixes |
| 8 | CUDA/HIP sources must compile (nvcc sm_75 / HIP -fsyntax-only gfx1201) (PLAN-nc-n0-5.md:13) | missing - dsa.cu + dsa_launch.cu added; no nvcc/hipcc/clang on this box (re-verified); stub C++ compile-and-run + -fsyntax-only + hipcheck done and disclosed; the required toolkit compile is owed at the current HEAD (F2; card-box action or Ken plan amendment - the sole blocker) |
| 9 | Code under the family's library location, one CMake target, tests in ctest (PLAN-nc-n0-5.md:14) | done - models/nemochonk/kernels/, target nemochonk_kernels (models/nemochonk/CMakeLists.txt:15), ctest nemochonk_dsa_test + nemochonk_dsa_device_test (both run via ctest this round) |
| 10 | No SAGUARO_* env knobs (CFG-2); minimal comments (PLAN-nc-n0-5.md:15) | done - grep clean (0 hits, re-run); comments short and load-bearing |
| 11 | REPORT: what was built, tests run with results, what the card checks later must prove (PLAN-nc-n0-5.md:16) | done - REPORT-nc-n0-5.md covers all three, its step-2 section updated by the fix to the 31-check count and both margin defects; FIX-REPORT.md dispositions every finding of all four prior reviews |
| 12 | Commit named paths only, plain message, no attribution, no push (PLAN-nc-n0-5.md:17) | done - 24 commits over the range, named-path, trailers empty, no upstream |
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
   in-worktree check covers). FIX-REPORT.md:52-57 has the commands.
2. Real device execution past blockDim 1: the radix histogram's atomicAdd across threads, the
   kTopkBlock = 1024 shared scan (dsa_device.hpp:16), the __syncthreads placement (the F1 fix removed no
   barrier - 14 runtime barriers in topk_kernel, N1), the dynamic shared-memory size
   index_scores_i8_device requests (dsa_launch.cu:27-28), and the launch configurations.
3. The NC BAR on real weights, against the goldens the plan places at /opt/llm/models/... (F3).
4. top-2048 over 1,048,576 keys on the device (the CPU core does it; the kernel's radix is exercised
   in-worktree only to 262144).
5. The int8 tensor-core / WMMA score paths, if N0.11 wants them (F4).

On proportionality: the code is mergeable - all prior reviews' correctness findings are fixed and verified,
the documentation cycle is clean for the third consecutive round, and the verdict is FIX-FIRST solely because
row 8, the plan's required "CUDA/HIP sources must compile", is missing and tools/review_lint.py fails any
merge verdict while a conformance row says missing. This is now the fourth consecutive review on this single
row, and no in-worktree action remains: dispositioning row 8 (card-box compile at the current HEAD, or a Ken
plan amendment) is the only thing between this job and a merge verdict.

## Process

REVIEW-RESULT.md is the only file written and committed (named-path replace per the house pattern); no code
edited; no GPU/engine/nvidia-smi; relative paths only (the /opt/llm mentions are the plan's own
golden-location citation, not read; the FIX-REPORT's REVIEW-RESULT.md line citations pin the 19fb4486b copy,
named by commit, which this file replaces); no cd, no git stash, no pkill -f / pgrep -f; no sub-agents; no
questions asked; no Co-Authored-By / Claude-Session / Assisted-by lines. Temp files and logs under scratch/
only (scratch/r5-dsa-test.log, scratch/r5-dsa-stdout.log, scratch/r5-device-test.log,
scratch/r5-device-stdout.log). tools/review_lint.py: OK.