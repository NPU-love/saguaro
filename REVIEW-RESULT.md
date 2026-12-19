VERDICT: FIX-FIRST

# REVIEW-RESULT - nc-n0-5 third review (after the re-review's disposition run): the documentation cycle is clean and N1 is correctly fixed; the plan's required CUDA/HIP compile (row 8) is still the sole missing item

Third review of `git diff 16db01c3afc789de9333b71beee67760b140a1d2..HEAD` (HEAD `9ad892a72`) against
PLAN-nc-n0-5.md, REPORT-nc-n0-5.md and FIX-REPORT.md, superseding the re-review at `81cbca5f5`
(VERDICT: FIX-FIRST, findings F1 fixed / F2 open / N1 / N2 / I1) and the first review at `c3740184c`.
The delta since the re-review is exactly two commits, both FIX-REPORT.md only: `16712baae` (the N1
barrier-count correction, 8+/6-) and `9ad892a72` (the disposition of the re-review's findings, 131+/106-,
a named-path replace of the previous run's copy). No code changed: `git diff f6b575cd0..HEAD -- models
CMakeLists.txt .gitignore` is empty, and `ninja -C scratch/build` reports no work to do, so the card box
will compile exactly the sources the CPU runs below tested. Authorship Ken Sanislo, trailers empty,
named paths only, no upstream; working tree clean at review time. CPU only throughout - no GPU binary,
no engine, no nvidia-smi; nvcc/hipcc re-verified absent on this box (`command -v` both fail, rc 1).

## Verdict

FIX-FIRST on the one binding-clause item that remains open: **the plan's "CUDA/HIP sources must compile
(nvcc sm_75 for CUDA; HIP -fsyntax-only for gfx1201 where you can)" row (PLAN-nc-n0-5.md:13) is still
missing.** The coder did not skip it silently, did not weaken anything, and this run's disposition is
honest and complete - but the brief's binding clause is explicit: a required item missing or deferred is
FIX-FIRST whatever the reason given, and tools/review_lint.py fails any merge verdict while a
conformance row says missing. Neither toolkit exists on this box (re-verified this run), no in-worktree
change closes the row, no PLAN-UPDATE / RCA file exists or is named binding by the plan (verified:
`git ls-files | grep -iE "PLAN-UPDATE|RCA"` empty; the plan itself is orchestrator-provided and
git-excluded - `git check-ignore` resolves PLAN-nc-n0-5.md through the shared exclude file, and
`git ls-files` carries no copy), so none was written and none is owed. The disposition is the manager's,
as all three reviews agree: run the nvcc sm_75 / HIP gfx1201 compile on the card box - at the current
HEAD, which FIX-REPORT.md:116-119 correctly states - or have Ken amend the plan. Once that row is
dispositioned, this job is mergeable: everything else is verified good this round.

## Findings by severity

**F2 (the conformance driver, carried from both prior reviews): STILL MISSING - the sole FIX-FIRST
blocker.** The plan row is PLAN-nc-n0-5.md:13; N0.5 adds exactly such sources (models/nemochonk/kernels/
dsa.cu, kernels/dsa_launch.cu). FIX-REPORT.md:26-70 hands the row back with commands I re-checked:
`nvcc -std=c++17 -arch=sm_75 -I models -c models/nemochonk/kernels/dsa.cu` (and the same for
dsa_launch.cu) and the `hipcc -fsyntax-only --offload-arch=gfx1201` equivalents resolve the
`nemochonk/kernels/...` includes (dsa.cu:21-22, dsa_launch.cu:5) and cover both files, which the family's
CMake wires into nemochonk_kernels under MAYA_ENABLE_CUDA / MAYA_ENABLE_HIP
(models/nemochonk/CMakeLists.txt:11-14). The report's claim that the tree carries no toolkit compiler is
consistent with what is in the worktree (third_party/ holds beellama.cpp, exllamav3, ggml and wheels; no
nvcc/hipcc file). The in-worktree substitutes remain sound as far as they go (the stub C++
compile-and-run of dsa.cu that caught and verifies the F1 fix; g++ -fsyntax-only with the launches
stripped; hipcheck 0 findings) and the `<<<...>>>` launch syntax at dsa_launch.cu:15, :21, :28, :34 -
the coder's corrected citation, which I verified against the unchanged file; the prior reviews'
":16/:26/:36" was wrong - remains the part no check in this worktree covers. No in-worktree code change
closes the row; per the binding clause the verdict cannot be a merge verdict while the row says missing.

**N1 (the re-review's nit): FIXED and verified - the correction is accurate.** The re-review found the
"one barrier fewer" claim wrong; `16712baae` corrected FIX-REPORT.md and `9ad892a72` carries the corrected
fact (FIX-REPORT.md:72-83, :120-123). I verified the corrected count first-hand: topk_kernel carries
five `__syncthreads()` in source - three per radix pass at models/nemochonk/kernels/dsa.cu:142, :147,
:161 (x 4 passes = 12 at runtime) plus :182 and :203 - so 14 runtime barriers, unchanged before and after
the F1 fix (the sync removed between the old scan and margin blocks was replaced by the one added after
the merged block at dsa.cu:203). (The sixth textual occurrence, dsa.cu:89, is in index_score_i8_kernel,
a different kernel - the claim is about topk_kernel and says so.) The code is correct with the count as
it stands: the merged thread-0 block reads `below_s` after the sync at :182 and its `base_eq`/`base_sel`
writes are visible to the placement loop after the sync at :203. No code change; the manager's GPU item 2
below no longer cites a barrier removal.

**F1 (the first review's correctness finding): FIXED at `f6b575cd0`, unchanged since, re-verified.** The
device `topk_kernel`'s margin (dsa.cu:195-201) is the CPU core's (k+1)-th-largest definition
(dsa.hpp:233, `*margin = thr - nxt`): `margin[t] = a + b > k ? 0.0f : un_ord_key(thr) - un_ord_key(mx ?
mx : thr)` - `remaining` is k - a after the four radix passes, so `a + b > k` is precisely "the ties at
the cut reach past the k-th position", where the (k+1)-th largest IS the cut (margin 0); else the cut
minus the largest ordered key strictly below (dsa.cu:165-175, :199-200), the 0-sentinel fallback covering
a row with nothing below. The core-relative test case (tests/device/dsa_device_test.cpp:161-173,
{5,5,5,3} topk-2) is green at this HEAD (31/0 below). dsa.hpp / dsa.cpp are untouched by the fix, so the
1289-check parity run still pins the same CPU arithmetic.

**N2 (the re-review's INFO, the prior run's out-of-bounds `ls /opt/llm`): acknowledged, closed.**
FIX-REPORT.md:85-90 carries the coder's acknowledgment; this run stayed strictly inside the worktree (the
only commands leaving it are `command -v` PATH lookups and git's own resolution of .git/info/exclude).
Nothing to fix in the tree.

**F3, F4 (disclosed follow-ups): unchanged, no coder action.** The real-weight NC BAR (F3) needs the
goldens the plan places at /opt/llm/models/... - "not in git" (PLAN-nc-n0-5.md:28), outside this
worktree - and stays a card-box action; the in-git leg of the BAR stays green (the 1289-check run below
reproduces every figure). The int8 TC/WMMA paths (F4) stay N0.11's, recorded at the point of use
(dsa.cu:18-20); both prior reviews accepted the scoping and nothing disturbs it.

**I1 (the signed-zero `ord_key` asymmetry): declined by the coder, accepted by the re-review, unchanged.**
FIX-REPORT.md:105-110 records the one-line option for the manager; measure-zero for the parity path.

No new findings this round. No test was changed from answered to refused and no assertion weakened across
the whole range: every test file in `git diff 16db01c3a..HEAD -- models/nemochonk/tests tools/nemochonk`
is an addition (verified `--name-status`: all A), and the fix cycle added a check case and turned a
divergent output green.

## Verified first-hand at this HEAD

- Tests re-run, one at a time, CPU only (CUDA_VISIBLE_DEVICES=, TMPDIR=$PWD/scratch, logs under
  scratch/): `nemochonk_dsa_test` (via ctest, with its FIXTURES_REQUIRED `nemochonk_fixtures` dependency
  passing, then the binary directly) **1289 checks, 0 failed**, every report figure reproducing to the
  digit - score rel 0.00e+00 vs ref.py; 2.89e-07 / 3.19e-07 (f32 blk.2/blk.5) and 2.57e-07 / 8.82e-07
  (mx) vs llama.cpp 3ea58b12's own seams; int8 4.29e-03 / 3.80e-03 / 4.75e-03 / 4.25e-03 and 0.0116 over
  64 rows (bar 1.5e-2); 0 unexplained flips on both paths; top-2048 at n = 2047, 2048, 2049, 4095, 4096,
  4097, 65536, 262144, 1048576 in position order (scratch/rereview3-dsa-test.log,
  scratch/rereview3-dsa-test-stdout.log). `nemochonk_dsa_device_test` **31 checks, 0 failed**, including
  the {5,5,5,3} topk-2 F1 case and the all-tied row (scratch/rereview3-device-test.log).
- `ninja -C scratch/build`: no work to do - the binaries match the current sources, corroborating
  FIX-REPORT.md:51-54's "no code has changed since the review's run".
- The step-0 merge's cleanliness re-verified: `git diff 02cc38626 526864621` is empty - the merge took
  nc-n0-1's tip verbatim (that branch was reviewed to MERGE-WITH-NITS in its own job; its content is not
  re-reviewed here). N0.5's own contribution over the merge is the 10 code files the prior reviews
  audited line by line (dsa.hpp/dsa.cpp/dsa.cu/dsa_launch.cu/dsa_device.hpp, both test files, the stub,
  both CMake files) plus the three markdown reports; the F1 fix touched dsa.cu + the device test only.
- Feature OFF unchanged by construction: serve/ include/ src/ engines/ are 0-line diffs over the whole
  range (16db01c3a..HEAD, verified by diff --stat); the generated serve/qfn_engine.py is untouched and no
  generator run is owed; the only shared files in the range remain N0.1's .gitignore +1
  (!/models/nemochonk/) and root CMakeLists.txt +5 (add_subdirectory(models/nemochonk), correctly placed
  outside the MAYA_BUILD_TESTS guard so the library builds in either configuration). No locks/threads/
  async in the new code (single-threaded kernels and tests; no nested acquire of a non-reentrant lock, no
  stdout-interleaving surface). No SAGUARO_* env knobs (CFG-2 grep over models/nemochonk clean). No
  absolute paths outside the repo and no secrets in the code (grep over the .hpp/.cpp/.cu/.h/CMake files:
  no /opt, /data, /home or /tmp path; the only "token" hit is a byte-count comment, dsa.hpp:160; the
  /opt/llm mentions in the markdown are the plan's own golden-location citation, quoted, not a path the
  code reads). The untracked tools/nemochonk/__pycache__/*.pyc are git-ignored build artifacts, not in
  the range.
- D-043 re-checked: the forbidden Maya paths (src/nemochonk, tests/nemochonk, src/qwen4moe) are absent
  from the tree (verified by ls, all three "No such file or directory"); no Maya path is cited in the
  N0.5 code or comments; provenance remains llama.cpp 3ea58b12 (MIT, via ref.py's transcription) + the
  repo's own DS4 / gguf_reader. tools/nemochonk is the repo's own (absent from the base, added by the
  N0.1 merge).
- Commit hygiene over the whole range: nine commits (merge 526864621, steps ec31c9c5e / 201b9fed6, report
  6d8bffe60, reviews c3740184c / 81cbca5f5, fixes f6b575cd0 / 1a396532e / 16712baae / 9ad892a72) - all
  authorship Ken Sanislo, trailers empty, named paths only, no upstream (not pushed).
- Not re-run (not plan-named for N0.5, carried from the first review's I3): the full ctest suite and the
  base tests; Feature OFF is unchanged by construction rather than by a base-suite run.

## Plan conformance

| # | Item (source) | Status |
|---|---|---|
| 1 | Build from N0.1 - the branch carries the tiny fixtures + llama.cpp seams the parity check reads (PLAN-nc-n0-5.md:3-4; ref/PLAN-nemochonk.md:316) | done - merge `526864621`, clean (empty diff vs the nc-n0-1 tip `02cc38626`, re-verified this run) |
| 2 | DSA indexer: scores over the causal end, the int8 (dp4a) path (ref/PLAN-nemochonk.md:316, :191) | done - score_f32 / score_i8 (dsa.hpp:182-211), checked vs ref.py exact + llama.cpp at the bar (dsa_index_test.cpp:105-145); F1 fix changed no score path |
| 3 | top-2048 to 1M + dense below 2048 (same row) | done - select_picks (dsa.hpp:218-241) + topk_kernel (dsa.cu:121-215); CPU tested to n = 1048576; device radix tested to 262144 (1M on the device is a card check) |
| 4 | int8 K/V + key store (same row) | done - quant/dequant key + kv (dsa.hpp:147-178); byte arithmetic matches section 3 (132 B key, 528 B K/V, 6.23 GB at 1M - dsa_index_test.cpp:232-240) |
| 5 | LICENCE D-043: MIT sources only, never the Maya paths (PLAN-nc-n0-5.md:7-9) | done - forbidden paths absent (re-verified); tools/nemochonk is the repo's own; provenance llama.cpp MIT + repo DS4/gguf_reader |
| 6 | No Saguaro-made quants; published GGUFs as offered, no requantizing (PLAN-nc-n0-5.md:10-11) | done - the library quantizes activations/keys to int8 per the plan's own K/V rule, not a requantize of model weights; no GGUF load in this job |
| 7 | N0 = library + CPU parity tests + the fake backend; no runtime dep, no GPU, no card time (PLAN-nc-n0-5.md:12) | done - nemochonk_kernels, nemochonk_dsa_test (CPU parity), the stub device test as the fake backend; no runtime wiring; no GPU touched in this job or its fixes |
| 8 | CUDA/HIP sources must compile (nvcc sm_75 / HIP -fsyntax-only gfx1201) (PLAN-nc-n0-5.md:13) | missing - dsa.cu + dsa_launch.cu added; no nvcc/hipcc on this box (re-verified); stub C++ compile-and-run + -fsyntax-only + hipcheck done and disclosed; the required toolkit compile is owed at the current HEAD (F2; card-box action or Ken plan amendment - the sole blocker) |
| 9 | Code under the family's library location, one CMake target, tests in ctest (PLAN-nc-n0-5.md:14) | done - models/nemochonk/kernels/, target nemochonk_kernels (models/nemochonk/CMakeLists.txt:15), ctest nemochonk_dsa_test + nemochonk_dsa_device_test |
| 10 | No SAGUARO_* env knobs (CFG-2); minimal comments (PLAN-nc-n0-5.md:15) | done - grep clean; comments short and load-bearing |
| 11 | REPORT: what was built, tests run with results, what the card checks later must prove (PLAN-nc-n0-5.md:16) | done - REPORT-nc-n0-5.md covers all three, its step-2 section updated by the fix to the 31-check count and both margin defects (REPORT:61-76); FIX-REPORT.md dispositions every finding of both reviews |
| 12 | Commit named paths only, plain message, no attribution, no push (PLAN-nc-n0-5.md:17) | done - nine commits over the range incl. the four fix/review-cycle commits, named-path, trailers empty, no upstream |
| 13 | MANAGER NOTE: Q8_0 dense is the primary real-weight path (PLAN-nc-n0-5.md:19-22) | done - acknowledged; N/A to a kernel library (no GGUF load), relevant only to the real-weight NC BAR (F3, a box action) |
| 14 | NC BAR: seams on llama.cpp's picks, rel <= ~1.5e-2, near-tie rule, 0 unexplained flips, q8_0_act SIMD rounding (PLAN-nc-n0-5.md:24-28) | done on the in-git tiny fixtures (reproduced above, fix-inclusive); the plan's real-weight goldens are outside the worktree ("not in git", :28), so the real-weight run is a card-box action (F3) |

Row 8 is the one open item; it is a card-box / plan-amendment action, not an in-worktree code change.
Rows 1-7 and 9-14 are done. No test was changed from answered to refused and no assertion weakened.

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md is absent from this worktree - no plans/
directory exists; the job adds no runtime/engine/spec surface; the plan's own CFG-2 and D-043 rules were
verified directly by grep and tree inspection).

## GPU work owed to the manager

Listed, not run here (this review touched no GPU binary, the engine, or nvidia-smi; every command above
was CPU-only):

1. Compile kernels/dsa.cu and kernels/dsa_launch.cu AT THE CURRENT HEAD (no code has changed since
   f6b575cd0, so the compile covers exactly what the CPU runs tested) under nvcc sm_75 and under HIP
   -fsyntax-only gfx1201, and check the `<<<...>>>` launch syntax in dsa_launch.cu:15, :21, :28, :34
   (F2 - the plan's required compile, the sole FIX-FIRST driver; the launch syntax is the part no
   in-worktree check covers). FIX-REPORT.md:61-64 has the commands.
2. Real device execution past blockDim 1: the radix histogram's atomicAdd across threads, the
   kTopkBlock = 1024 shared scan (dsa_device.hpp:16), the __syncthreads placement (the F1 fix removed no
   barrier - 14 runtime barriers in topk_kernel, N1), the dynamic shared-memory size
   index_scores_i8_device requests (dsa_launch.cu:27-28), and the launch configurations.
3. The NC BAR on real weights, against the goldens the plan places at /opt/llm/models/... (F3).
4. top-2048 over 1,048,576 keys on the device (the CPU core does it; the kernel's radix is exercised
   in-worktree only to 262144).
5. The int8 tensor-core / WMMA score paths, if N0.11 wants them (F4).

On proportionality: the code is mergeable - both prior reviews' correctness findings are fixed and
verified, the documentation cycle is clean, and the verdict is FIX-FIRST solely because row 8, the plan's
required "CUDA/HIP sources must compile", is missing and tools/review_lint.py fails any merge verdict
while a conformance row says missing. Dispositioning row 8 (card-box compile or Ken plan amendment) is
the only thing between this job and a merge verdict.

## Process

REVIEW-RESULT.md is the only file written and committed (named-path replace per the house pattern); no
code edited; no GPU/engine/nvidia-smi; relative paths only (the /opt/llm mentions are the plan's own
golden-location citation, not read; the .git/info/exclude read is git's own resolution of the worktree's
gitfile); no cd, no git stash, no pkill -f / pgrep -f; no sub-agents; no questions asked; no
Co-Authored-By / Claude-Session / Assisted-by lines. Temp files and logs under scratch/ only
(scratch/rereview3-dsa-test.log, scratch/rereview3-dsa-test-stdout.log, scratch/rereview3-device-test.log).
tools/review_lint.py: OK.