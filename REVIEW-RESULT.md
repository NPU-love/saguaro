VERDICT: FIX-FIRST

# REVIEW-RESULT - nc-n0-5 re-review (after the F1 fix cycle): the margin fix is verified good; the plan's required CUDA/HIP compile (row 8) is still the sole missing item

Re-review of `git diff 16db01c3afc789de9333b71beee67760b140a1d2..HEAD` (HEAD `1a396532e`) against
PLAN-nc-n0-5.md, REPORT-nc-n0-5.md and FIX-REPORT.md, superseding the first review at `c3740184c`
(VERDICT: FIX-FIRST, findings F1-F4, I1-I3). The delta since that review is exactly four files -
models/nemochonk/kernels/dsa.cu and models/nemochonk/tests/device/dsa_device_test.cpp (the F1 fix,
`f6b575cd0`), REPORT-nc-n0-5.md (its step-2 section updated, same commit) and FIX-REPORT.md (the
disposition of every finding, `1a396532e`); `git diff --name-only c3740184c..HEAD` confirms nothing
else moved. The first review's line-by-line audit of the N0.5 code (1289-check CPU test, the math's
faithfulness to ref.py / gguf.q8_0_act / goldens.py's pick rule, D-043, CFG-2, commit hygiene) stands;
this review verifies the fix cycle first-hand and re-runs the plan-named modules. Both fix commits:
author Ken Sanislo, trailers empty, named paths only (`f6b575cd0`: dsa.cu + dsa_device_test.cpp +
REPORT-nc-n0-5.md; `1a396532e`: FIX-REPORT.md). CPU only throughout - no GPU binary, no engine, no
nvidia-smi; nvcc/hipcc re-verified absent on this box (`command -v` both fail).

## Verdict

FIX-FIRST on the one binding-clause item that remains open: **the plan's "CUDA/HIP sources must
compile" row (PLAN-nc-n0-5.md:13) is still missing.** The coder did not skip it and did not weaken
anything - the previous review's F1 is fixed and verified below, the fix report dispositions every
finding, and the compile gap is disclosed again - but the brief's binding clause is explicit: a
required item missing or deferred is FIX-FIRST whatever the reason given, and tools/review_lint.py
fails any merge verdict while a conformance row says missing. This box has neither toolkit (re-verified
this run), no in-worktree change closes the row, and no plan amendment has landed (PLAN-nc-n0-5.md is
unchanged - it is orchestrator-provided and git-excluded via .git/info/exclude - and no PLAN-UPDATE /
RCA file exists in the tree; the plan names none as binding). The disposition is the manager's, exactly
as the first review said (REVIEW-RESULT.md at c3740184c, :23-38): run the nvcc sm_75 / HIP gfx1201
compile on the card box - at the current HEAD, since the F1 fix touches dsa.cu, as FIX-REPORT.md:57-59
correctly notes - or have Ken amend the plan. Once that row is dispositioned, this job is mergeable:
everything else is verified good this round.

## Findings by severity

**F1 (previous review's leg 2): FIXED and verified.** The device `topk_kernel`'s margin now follows the
CPU core's (k+1)-th-largest definition. models/nemochonk/kernels/dsa.cu:195-201: the margin moved into
the thread-0 scan block as `margin[t] = a + b > k ? 0.0f : un_ord_key(thr) - un_ord_key(mx ? mx : thr)`.
The logic is right: after the four radix passes `remaining` is exactly k - a (the final pass's `cum`
counts every key with ordered key strictly above `thr`, dsa.cu:148-159), `a` accumulates the strictly-
greater counts and `b` the at-cut counts (dsa.cu:186-194), and the radix guarantees a < k <= a + b, so
`a + b > k` is precisely "the ties at the cut reach past the k-th position", where the (k+1)-th largest
IS the cut (margin 0); otherwise the margin is the cut minus the largest ordered key strictly below it
(dsa.cu:165-175, 199-200), the 0-sentinel fallback still covering a row with nothing below. The dense
path (dsa.cu:129-133, margin HUGE_VALF) is untouched. Worked cases: {5,5,5,3} topk 2 -> a+b = 3 > 2 ->
margin 0 = the CPU core's; {5,1,5,5,2} topk 3 -> a+b = 3 = k -> 5 - 2 = 3, unchanged; all-tied ->
a+b > k -> 0 (the old NaN-on-all-tied defect stays fixed by the earlier fallback, now short-circuited).
The new test case (models/nemochonk/tests/device/dsa_device_test.cpp:161-173) is written core-relative
(picks AND margin against `select_picks`, not a hard-coded pair) - exactly the fix the first review
proposed - and the test-first claim checks out against the coder's logs: scratch/f1-prefix-run.log
shows the case failing pre-fix at dsa_device_test.cpp:172 with "the margin is 2, the CPU core's is 0"
(31 checks, 1 failed), matching the first review's table row for row; scratch/f1-postfix-run.log shows
31/0 after. Re-run first-hand at this HEAD, one module at a time, CPU only (CUDA_VISIBLE_DEVICES=,
TMPDIR=$PWD/scratch): `nemochonk_dsa_test` **1289 checks, 0 failed** (with its FIXTURES_REQUIRED
`nemochonk_fixtures` dependency passing - logs scratch/rereview-dsa-test.log), `nemochonk_dsa_device_test`
**31 checks, 0 failed** (scratch/rereview-device-test.log); a forced rebuild of the four nemochonk
targets after touching every changed source gave 0 warnings, 0 errors (scratch/rereview-build.log).
The CPU core is untouched - dsa.hpp and dsa.cpp are not in the fix commit - so the 1289-check parity
run still pins the same arithmetic it did before. No assertion weakened, no test inverted: the two test
files are additions-only across the whole range, and the fix turns a divergent output into a matching
one.

**F2 (previous review's leg 1, the conformance driver): STILL MISSING - the sole FIX-FIRST blocker.**
The plan row is "CUDA/HIP sources must compile (nvcc sm_75 for CUDA; HIP -fsyntax-only for gfx1201
where you can)" (PLAN-nc-n0-5.md:13). N0.5 adds exactly such
sources (models/nemochonk/kernels/dsa.cu, kernels/dsa_launch.cu); neither nvcc nor hipcc exists on this
box (re-verified this run), the required compile has not run, and REPORT-nc-n0-5.md:90-92 still lists
it as owed for the card box. FIX-REPORT.md:50-69 hands it back with the exact commands - I checked
them: `nvcc -std=c++17 -arch=sm_75 -I models -c models/nemochonk/kernels/dsa.cu` (and the same for
dsa_launch.cu) and the `hipcc -fsyntax-only --offload-arch=gfx1201` equivalents resolve the
`nemochonk/kernels/...` includes (dsa.cu:21-22, dsa_launch.cu:5) and cover both files, which the
family's CMake already wires into nemochonk_kernels under MAYA_ENABLE_CUDA / MAYA_ENABLE_HIP
(models/nemochonk/CMakeLists.txt:10-14). The in-worktree substitutes remain sound as far as they go
(stub C++ compile-and-run of dsa.cu - which is what caught and now verifies the F1 fix; g++
-fsyntax-only on both .cu with the launches stripped; hipcheck 0 findings), and the `<<<...>>>` launch
syntax at dsa_launch.cu:16, :26, :36 remains the part no check in this worktree covers. No in-worktree
code change closes the row; per the binding clause the verdict cannot be a merge verdict while the row
says missing. Card-box compile or Ken plan amendment; the manager dispositions.

**N1 (new nit, documentation only): the fix report's "one barrier fewer" claim is wrong - the barrier
count is unchanged.** FIX-REPORT.md:30-31 says the merged scan/margin block means "the kernel now runs
one barrier fewer (flagged for the manager under GPU item 2)", and the same claim is repeated in
FIX-REPORT.md:106-108 and the `1a396532e` commit message. It is not: the `__syncthreads()` removed
between the old scan block and the old margin block is replaced by one added after the merged block
(dsa.cu:203), so topk_kernel has 5 `__syncthreads()` in source before and after (3 per radix pass at
dsa.cu:142, :147, :161, plus :182 and :203) and 14 at runtime either way (3 x 4 passes + 2). The code
is correct with the count as it stands - the merged block reads `below_s` after the sync at :182 and
its `base_eq`/`base_sel` writes are visible to the placement loop after the sync at :203 - but the
manager's GPU checklist item 2 should not cite a barrier removal that did not happen. Fix is a
one-line correction to FIX-REPORT.md next touch, or simply reading this review; no code change.

**N2 (new INFO, process, disclosed by the coder): the fix run's out-of-bounds `ls /opt/llm`.**
FIX-REPORT.md:119-121 discloses that one `ls /opt/llm` slipped out of bounds while confirming the
toolkits' absence. Listing a path outside the worktree is barred by the run brief; it was disclosed
rather than hidden, no file contents were read from it, and it affects no technical finding - the
toolkit absence is independently true on this box (re-verified this run inside the brief's rules).
Noted for the manager's awareness; nothing to fix in the tree.

**F3, F4 (previous review's disclosed follow-ups): unchanged, no coder action.** The real-weight NC BAR
(F3) needs the goldens the plan places at /opt/llm/models/... - "not in git" (PLAN-nc-n0-5.md:28),
outside this worktree - and stays a card-box action; the in-git leg of the BAR stays green (the
1289-check run above reproduces every figure: tiny-fixture seams against llama.cpp 3ea58b12's own
records at the layout's bars, 0 unexplained flips, near-tie rule both directions). The int8 TC/WMMA
paths (F4) stay N0.11's, recorded at the point of use (dsa.cu:18-20); the first review accepted the
scoping and FIX-REPORT.md:78-82 does not disturb it.

**I1 (previous review's INFO): considered and declined by the coder - accepted.** The signed-zero
`ord_key` asymmetry (dsa.cu:28-32 vs select_picks' float compare) stays as it was; FIX-REPORT.md:84-92
weighs the one-line normalization against landing a second unverified device change on a box with no
toolkit and records the exact change for the manager if Ken wants device/CPU identity on signed
zeroes. That is the same disposition the first review's "not separately actionable" assessment
implies; measure-zero for the parity path either way.

## Verified first-hand at this HEAD

- Tests re-run, one at a time, CPU only (CUDA_VISIBLE_DEVICES=, TMPDIR=$PWD/scratch): `nemochonk_dsa_test`
  1289 checks 0 failed (report figures reproduce to the digit - score rel 0.00e+00 vs ref.py, 2.89e-07 /
  3.19e-07 f32 and 2.57e-07 / 8.82e-07 mx vs llama.cpp, int8 4.29e-03 / 3.80e-03 / 4.75e-03 / 4.25e-03
  and 0.0116 over 64 rows, top-2048 at n = 2047..1048576 in position order); `nemochonk_dsa_device_test`
  31 checks 0 failed including the new F1 case; forced clean rebuild of the nemochonk targets 0 warnings.
- The F1 fix's derivation checked line by line (above), its test-first claim checked against the coder's
  prefix/postfix logs, and the fix commit's file list checked (dsa.hpp / dsa.cpp / CMake untouched).
- Diff hygiene since the first review: four files only (listed above). Feature OFF unchanged by
  construction: serve/ include/ src/ engines/ are 0-line diffs over the whole range
  (16db01c3a..HEAD); the generated serve/qfn_engine.py is untouched and no generator run is owed; the
  only shared files in the range remain N0.1's .gitignore +1 and root CMakeLists.txt +5 (already
  reviewed). No locks/threads/async in the new code (single-threaded kernels and tests; no nested
  acquire, no stdout-interleaving surface). No SAGUARO_* env knobs (CFG-2 grep over models/nemochonk
  clean). No absolute paths outside the repo and no secrets in the code (the /opt/llm mention in
  FIX-REPORT.md:73 is the plan's own golden-location citation, quoted, not a path the code reads).
- D-043 re-checked: the forbidden Maya paths (src/nemochonk, tests/nemochonk, src/qwen4moe) are absent
  from the tree; no Maya path is cited in the N0.5 code or comments; provenance remains llama.cpp
  3ea58b12 (MIT, via ref.py's transcription) + the repo's own DS4 / gguf_reader.
- Commit hygiene: `f6b575cd0` and `1a396532e` named-path only, plain messages, no Co-Authored-By /
  Claude-Session / Assisted-by / Signed-off-by trailers, authorship Ken Sanislo; no upstream (not
  pushed); working tree clean at review time.
- Not re-run (not plan-named for N0.5, carried from the first review's I3): the full ctest suite and
  the 99 base tests; Feature OFF is unchanged by construction rather than by a base-suite run.

## Plan conformance

| # | Item (source) | Status |
|---|---|---|
| 1 | Build from N0.1 - the branch carries the tiny fixtures + llama.cpp seams the parity check reads (PLAN-nc-n0-5.md:3-4; ref/PLAN-nemochonk.md:316) | done - merge `526864621`, clean (empty diff vs the nc-n0-1 tip `02cc38626`), unchanged since |
| 2 | DSA indexer: scores over the causal end, the int8 (dp4a) path (ref/PLAN-nemochonk.md:316, :191) | done - score_f32 / score_i8 (dsa.hpp:182-211), checked vs ref.py exact + llama.cpp at the bar (dsa_index_test.cpp:105-145); F1 fix changes no score path |
| 3 | top-2048 to 1M + dense below 2048 (same row) | done - select_picks (dsa.hpp:218-241) + topk_kernel (dsa.cu:121-215); CPU tested to n = 1048576; device radix tested to 262144 (1M on the device is a card check) |
| 4 | int8 K/V + key store (same row) | done - quant/dequant key + kv (dsa.hpp:147-178); byte arithmetic matches section 3 (132 B key, 528 B K/V, 6.23 GB at 1M - dsa_index_test.cpp:232-240) |
| 5 | LICENCE D-043: MIT sources only, never the Maya paths (PLAN-nc-n0-5.md:7-9) | done - forbidden paths absent; tools/nemochonk is the repo's own; provenance llama.cpp MIT + repo DS4/gguf_reader |
| 6 | No Saguaro-made quants; published GGUFs as offered, no requantizing (PLAN-nc-n0-5.md:10-11) | done - the library quantizes activations/keys to int8 per the plan's own K/V rule, not a requantize of model weights; no GGUF load in this job |
| 7 | N0 = library + CPU parity tests + the fake backend; no runtime dep, no GPU, no card time (PLAN-nc-n0-5.md:12) | done - nemochonk_kernels, nemochonk_dsa_test (CPU parity), the stub device test as the fake backend; no runtime wiring; no GPU touched in this job or its fix |
| 8 | CUDA/HIP sources must compile (nvcc sm_75 / HIP -fsyntax-only gfx1201) (PLAN-nc-n0-5.md:13) | missing - dsa.cu + dsa_launch.cu added; no nvcc/hipcc on this box (re-verified); stub C++ compile-and-run + -fsyntax-only + hipcheck done and disclosed; the required toolkit compile is owed at the current HEAD (F2; card-box action or Ken plan amendment - the sole blocker) |
| 9 | Code under the family's library location, one CMake target, tests in ctest (PLAN-nc-n0-5.md:14) | done - models/nemochonk/kernels/, target nemochonk_kernels (models/nemochonk/CMakeLists.txt:15), ctest nemochonk_dsa_test + nemochonk_dsa_device_test |
| 10 | No SAGUARO_* env knobs (CFG-2); minimal comments (PLAN-nc-n0-5.md:15) | done - grep clean; comments short and load-bearing |
| 11 | REPORT: what was built, tests run with results, what the card checks later must prove (PLAN-nc-n0-5.md:16) | done - REPORT-nc-n0-5.md covers all three, its step-2 section updated by the fix to the 31-check count and both margin defects (REPORT:61-76); FIX-REPORT.md dispositions every finding |
| 12 | Commit named paths only, plain message, no attribution, no push (PLAN-nc-n0-5.md:17) | done - six N0.5 commits incl. the two fix-cycle commits, named-path, trailers empty, no upstream |
| 13 | MANAGER NOTE: Q8_0 dense is the primary real-weight path (PLAN-nc-n0-5.md:19-22) | done - acknowledged; N/A to a kernel library (no GGUF load), relevant only to the real-weight NC BAR (F3, a box action) |
| 14 | NC BAR: seams on llama.cpp's picks, rel <= ~1.5e-2, near-tie rule, 0 unexplained flips, q8_0_act SIMD rounding (PLAN-nc-n0-5.md:24-28) | done on the in-git tiny fixtures (reproduced above, fix-inclusive); the plan's real-weight goldens are outside the worktree ("not in git", :28), so the real-weight run is a card-box action (F3) |

Row 8 is the one open item; it is a card-box / plan-amendment action, not an in-worktree code change.
Rows 1-7 and 9-14 are done. No test was changed from answered to refused and no assertion weakened -
the fix cycle adds a check case and turns a divergent output green.

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md is absent from this worktree; the job adds
no runtime/engine/spec surface; the plan's own CFG-2 and D-043 rules were verified directly by grep and
tree inspection).

## GPU work owed to the manager

Listed, not run here (this review touched no GPU binary, the engine, or nvidia-smi; every command above
was CPU-only):

1. Compile kernels/dsa.cu and kernels/dsa_launch.cu AT THE CURRENT HEAD (the F1 fix touches dsa.cu)
   under nvcc sm_75 and under HIP -fsyntax-only gfx1201, and check the `<<<...>>>` launch syntax in
   dsa_launch.cu (F2 - the plan's required compile, the sole FIX-FIRST driver; the launch syntax is the
   part no in-worktree check covers). FIX-REPORT.md:65-69 has the commands.
2. Real device execution past blockDim 1: the radix histogram's atomicAdd across threads, the
   kTopkBlock = 1024 shared scan, the __syncthreads placement (N1: the F1 fix did NOT remove a barrier
   - the count is unchanged at 14 runtime barriers in topk_kernel), the dynamic shared-memory size
   index_scores_i8_device requests, and the launch configurations.
3. The NC BAR on real weights, against the goldens the plan places at /opt/llm/models/... (F3).
4. top-2048 over 1,048,576 keys on the device (the CPU core does it; the kernel's radix is exercised
   in-worktree only to 262144).
5. The int8 tensor-core / WMMA score paths, if N0.11 wants them (F4).

On proportionality: the code is mergeable - the previous review's one correctness finding is fixed,
verified test-first, and re-verified at this HEAD; the verdict is FIX-FIRST solely because row 8, the
plan's required "CUDA/HIP sources must compile", is missing and tools/review_lint.py fails any merge
verdict while a conformance row says missing. Dispositioning row 8 (card-box compile or Ken plan
amendment) is the only thing between this job and a merge verdict.

## Process

REVIEW-RESULT.md is the only file written and committed (named-path replace of the first review's copy
per the house pattern); no code edited; no GPU/engine/nvidia-smi; relative paths only (the one /opt/llm
path is the plan's own golden-location citation, not read); no cd, no git stash, no pkill -f / pgrep -f;
no sub-agents; no questions asked; no Co-Authored-By / Claude-Session / Assisted-by lines. Temp files
and logs under scratch/ only (scratch/rereview-build.log, scratch/rereview-dsa-test.log,
scratch/rereview-device-test.log). tools/review_lint.py: OK.