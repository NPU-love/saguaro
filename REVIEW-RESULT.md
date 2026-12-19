VERDICT: FIX-FIRST

# REVIEW-RESULT - nc-n0-4 (NemoChonk N0.4: the GDP chunked WY prefill)

Read-only review of `git diff 16db01c3afc789de9333b71beee67760b140a1d2..HEAD` at b1d8f9635 against
PLAN-nc-n0-4.md, REPORT-nc-n0-4.md and the refs the plan names (ref/PLAN-nemochonk.md section 7 row N0.4
at :315; ref/DECISIONS-ken-nemochonk.md). The range is 25 commits: the N0.3 dependency merge 243a392b2
(merges 5aa72d324, the N0.3 tip reviewed MERGE - its 28-file content not re-litigated), the CPU library
seat 762f197a4, the CUDA/HIP device source e5384f62c, the report b1d8f9635, and the N0.1/N0.3 history the
merge carries. The N0.4 delta proper (243a392b2..HEAD) is 9 files, +2821/-7. Chain, authorship Ken Sanislo
throughout, `%(trailers)` empty on every commit, no upstream configured (no push), clean tree.

Verdict FIX-FIRST on one correctness bug (F1) - a read of uninitialized shared memory in the sm_75 tier's
prep kernel, reachable on every tail chunk (any T not a multiple of 16, which is almost every prefill) on
any cc >= 75 card, with a verified in-worktree fix shape. Everything else is mergeable: the CPU backend,
the tests and the plan's compile rule all re-verify at this HEAD, and the report's figures reproduce to the
digit.

## F1 (FIX-FIRST driver): the sm_75 prep reads uninitialized shared memory on tail chunks - NaN risk in the state

- The read. `gdp_chunk_sm75_prep_kernel` stages the chunk's k rows and computes the Grams under
  `if (tid < M)` only (gdp_chunk.cu:650-654, :661-667) and folds A in place under the same guard
  (:669-674), so on a tail chunk (n < 16, M = r*n < 48) the A tile's rows M..47 in the dynamic shared
  `skk` are **never written**. The T solve that follows runs for all 48 columns and reads
  `skk[t * at + kk]` for every t < 48 (gdp_chunk.cu:678-687, the read at :683) - an uninitialized-memory
  read (UB) for every column, both for live columns' rows >= M and for all dead columns i >= M.
- The consumption. The solve's results are written to the T tiles for the whole 48x48 block (:710-719),
  and the scan reads them back: D^T = Y^T T^T loads every lower tile row including the dead ones
  (gdp_chunk.cu:915-925, `for (nt = ki; nt < kGdpChunkM / 8; ++nt)`), the dead rows' `d` then takes
  dec = exp(glast - sgam[m]) = 1 (the prep pads gamma[t >= n] = gamma[n-1], :655-659, so dead decays are
  1, not 0), is split to hi/lo (:951-956) and accumulated into the state GEMM (:999-1002). The zero-padded
  K rows past M (gdp_chunk.cu:781-791) and the zero-padded P columns (prep :690-697) save *finite*
  garbage (garbage x 0 = 0), but garbage bits that are NaN/Inf give NaN x 0 = NaN - an indeterminate
  state. Dynamic shared memory at CTA launch holds whatever the previous CTA left: arbitrary bits.
- Reachability. Any T % 16 != 0 on any device the gate routes to Sm75 - the gate test's own "the T4" row
  (gdp_chunk_gate_test.cpp:57) and every newer card; the fixture test's own T = 40 (16+16+8) is exactly
  this shape. The device tiers are compile-verified only in this job (the plan's N0), so this is latent
  until the manager's card run - but it is provable from the code now, the first card run with a tail
  chunk hits it, and a NaN state there would read as a fragment-choreography bug and burn card time.
- The fix shape is verified, no card needed: a scratch copy of gdp_chunk.cu with the minimal fix - zero
  skk's dead rows (t >= M) before the T solve, under the existing syncthreads pair (scratch/review-sm75-
  fixdiag.cu) - compiles rc 0, zero output, under the plan's own invocation
  (`nvcc 13.1 -std=c++20 -arch=sm_75 -Xcompiler -Wall -Xcompiler -Wextra -D NEMOCHONK_BACKEND_CUDA=1`;
  scratch/review-nvcc/fixdiag.log empty). With the dead rows zeroed the solve is clean for every column
  (dead columns get the harmless identity T, live columns' rows >= M get 0). The coder may parallelise the
  zeroing across the 128 threads; the diagnostic's shape (48 threads writing the same zeros) is correct
  but redundant.
- The other tiers are clean on the same point, checked: the Wmma/HipWmma folds write the whole As / Ps
  tile every chunk (gdp_chunk.cu:200-221, "the whole tile written every chunk"), the U GEMM writes all
  64 rows it or the solve read (:451-469 / :1188-1202), and dlt16 zeroes the dead updates explicitly
  (:249-253); the Fma kkt copies garbage out of the workspace but the scan reads only the live region
  (:140-142 + col_scan's m < M / t < n reads, gdp_chunk_body.inc:100-124); the CPU backend likewise
  (gdp_chunk_cpu.cpp:36-40, stack scratch, live-region reads only). The bug is specific to the sm_75
  prep's T solve.

## Tests re-run at this HEAD (CPU only, one module at a time, CUDA_VISIBLE_DEVICES= + TMPDIR=scratch/tmp)

- Build: the five chunk TUs force-rebuilt (touch + ninja), rc 0, zero warnings.
- nemochonk_gdp_chunk_gate_test: **ok** (scratch/review-gate.log).
- nemochonk_gdp_chunk_test: **21 checks, 0 failed, worst rel 9.48e-07** (scratch/review-chunk.log) -
  every per-case figure reproducing the report's to the digit (vs step worst o 9.48e-07 / state 4.81e-07;
  vs f64 worst 6.32e-07; rows grouped == per-row bitwise over 37 tokens; explicit-T == serial solve
  6.03e-16; col_scan state == T-form rebuild 2.49e-07; edges no-op, Fma tile max 16).
- nemochonk_gdp_chunk_fixture_test: **74 checks, 0 failed, worst rel 7.58e-07** (scratch/review-chunkfix.log)
  - f32 core 3.8e-07 / state 3.8e-07 / vs-llama 7.6e-07; mx 4.9e-07 / 4.2e-07 / 4.2e-07 - the report's
  figures exactly.
- ctest -L nemochonk: **7/7 passed** (scratch/review-ctest.log).
- The tests really exercise the change (checked line by line): the parity test drives the real
  `gdp_chunk_prefill` against the real `gdp_step` over 8 geometries/lengths including every chunk boundary
  shape (16+16+8 tail, 2 full, 16+1, single token, sub-chunk, grouped rows, 4 full) and an f64
  transcription of ref.py's gdp(); the fixture test drives the goldens' recorded GDP-block inputs through
  ONE call per layout (T = 40 = the same tail shape F1 triggers on device) against ref.gdp_core /
  ref.gdp_state and llama.cpp 3ea58b12's new_state at the layouts' bars. The bars are the plan's FP32
  ones; no assertion weakened, no test inverted - the three test files are pure additions (the only M
  entries in the N0.4 delta are CMakeLists.txt and the report/review files).

## The plan's compile rule (PLAN-nc-n0-4.md:13) - re-run at this HEAD

- CUDA half: `/usr/local/cuda/bin/nvcc -std=c++20 -arch=sm_75 -Xcompiler -Wall -Xcompiler -Wextra
  -D NEMOCHONK_BACKEND_CUDA=1 -I models -c models/nemochonk/kernels/gdp_chunk.cu` -> rc 0, zero output
  (scratch/review-nvcc/sm75.log empty). The report's stronger claim also holds: scratch/build-cuda carries
  the real CMake CUDA build (cmake-cuda-build.log, rc 0, no error/warning lines), and `nm` on its
  libnemochonk_kernels.a confirms all six device kernels (cumsum, kkt, wmma, sm75_prep, fma_scan,
  sm75_scan). Compile only - nothing run on a card.
- sm_61: the report's claim re-verified - nvcc 13.1's `--list-gpu-arch` starts at compute_75, so the P40
  arch cannot be compiled on this toolkit; the Fma tier's code carries no arch-specific feature (the
  report discloses this, as N0.3's review accepted).
- HIP half: hipcc / clang++ re-probed absent (`command -v` empty, no /opt/rocm) - the rule's "where you
  can" clause routes `hipcc -fsyntax-only gfx1201` and a real HIP build to the manager, the N0.3 precedent
  this review accepted. The HIP source is guarded (`MAYA_USE_HIP && MAYA_HAS_WMMA`, gdp_chunk.cu:1023)
  and its amdgcn fragment semantics are, as the report states, reasoned from DS4 but unverified.

## Standing checks

- Feature OFF unchanged by construction: 0-line diff in serve/ include/ src/ engines/ (and tools/ tests/)
  over the N0.4 delta; additive except models/nemochonk/CMakeLists.txt (+47/-7: the chunk sources on the
  existing switch, the PUBLIC backend macros, the three test seats - the N0.3 seats untouched) and the
  report/review files. No runtime/engine/spec surface.
- Generated file: serve/qfn_engine.py untouched (empty diff over the range), no generator run owed -
  gdp_chunk.cu is not a generator input; it was changed only as a new hand-written source, never via
  serve/qfn_engine.py.
- Locks/threads/stdout: the new host code has one mutex (wmma_optin, gdp_chunk.cu:1337-1352 - single
  acquire, lock_guard, no nesting) and one thread_local workspace (ws(), :1321-1330); the tests are
  single-threaded; the library prints only on the error path (stderr, then exit). See N2 for the one
  unprotected cache.
- D-043: the forbidden Maya paths are absent from the tree and this branch's history (src/nemochonk,
  tests/nemochonk, src/qwen4moe: no hits; tools/nemochonk and models/nemochonk do not exist at the base
  16db01c3 - verified with git cat-file -e - they are the repo's own from N0.1/N0.3). Provenance: QFN's
  gdn_chunk.cu / gdn_chunk_sm75.cuh and DS4's ds4_gguf.cu (our own code) + llama.cpp 3ea58b12 MIT
  numerics as reference + the repo's own ref.py transcription - as the plan's build-from line names.
- CFG-2: no SAGUARO_* env knob (grep clean over all eight new/changed code files; the tier is a parameter).
- No requantizing: N/A (FP32/FP16 state math, no quantization code).
- Paths/secrets: no absolute path outside the repo and no secret-like string in any added code line
  (grep over the eight files: clean).
- Commit hygiene per commit: named-path adds only (762f197a4: the five library/test files + CMake;
  e5384f62c: gdp_chunk.cu; b1d8f9635: the report, `-f` past the local info/exclude's REPORT-*.md entry as
  the N0.x series does), plain messages, no Co-Authored-By / Claude-Session / Assisted-by trailers
  (verified empty), no push (no upstream), the merge 243a392b2 merges the already-reviewed N0.3 tip.

## Findings

- **F1** (above): the sm_75 prep's uninitialized-read of A's dead rows on tail chunks - indeterminate T
  tiles, NaN risk in the state on real hardware; fix shape verified in scratch, no card needed. The sole
  FIX-FIRST driver.
- N1 (nit): models/nemochonk/CMakeLists.txt lost its trailing newline (the diff's `\ No newline at end of
  file`; the file now ends `endif()` with no 0x0a) - cosmetic, fix at the coder's next touch.
- N2 (nit): `gdp_chunk_path()`'s per-device cache (gdp_chunk.cu:1364-1385, `static known[]/cached[]`) is
  unprotected - two threads making the first call on a device race on the flags (benign in practice: the
  writes are idempotent, but formally a data race). wmma_optin right below does the same job correctly
  with a mutex (:1337-1352) - same shape would close it.
- I1: the report's open questions accepted as routed - r = 3 hardcoded for N0.2 to read from params.json;
  the TC tiers refusing non-family geometry (the plan pins 128/24/64/3, N0.2 confirms); the device kernels
  compile-verified only (card parity is the first real test - and must include a tail-chunk case, per F1);
  the workspace size at large rows (~604 MB at rows = 64, h = 24 - the report's own arithmetic checks:
  49152 slots x 12 KB; N0.11's to shrink); the MANAGER NOTE (GGUF shapes) N/A for a kernel library.
- I2: the full-tree ctest was not re-run (not plan-named; the report discloses it - only the nemochonk
  label was run here, 7/7, matching the report).
- I3: the N0.3/N0.1 content the merge carries is not re-litigated (reviewed MERGE at 5aa72d324 / 02cc38626).

GPU work owed to the manager (none run here - CPU only, no engine, no nvidia-smi; the only toolkit
activity was the two nvcc compiles, a build not a run): (1) **F1's fix first** (in-worktree, the verified
shape above), then (2) the HIP half of the compile rule - hipcc -fsyntax-only gfx1201 + a real HIP build
of nemochonk_kernels (toolkits only), (3) the device-memory harness before any GPU parity run (the tests
pass host std::vector pointers; gdp_chunk.hpp:198-200 states the convention), (4) then the per-tier
device-vs-CPU parity - **with a tail-chunk case (T % 16 != 0) in the set**, the F1 shape - and the
tile/fragment correctness runs (REPORT card checks #2-#4), (5) the real-weight new_state seam with N0.2's
slice goldens (card check #5). N0.11 (gfx1201 tuning) is separate work.

## Plan conformance

Every item PLAN-nc-n0-4.md binds (plus the ref/PLAN-nemochonk.md:315 N0.4 row the plan points at):

| # | Item (source) | Status |
|---|---------------|--------|
| 1 | LICENCE D-043: build only from MIT sources (llama.cpp 3ea58b12, jesdga95/basalt, Strata #10138, PolyStrata #872) + our own DS4/QFN code; never read/clone/copy/port the Maya paths (PLAN:7-9) | done: provenance is QFN gdn_chunk.cu / gdn_chunk_sm75.cuh + DS4 ds4_gguf.cu (ours) + llama.cpp MIT numerics as reference; forbidden paths absent from tree and history; tools/nemochonk + models/nemochonk absent at the base (the repo's own) |
| 2 | No Saguaro-made quants, no requantizing - published GGUFs as offered (PLAN:10-11) | done (N/A: no quantization code in a kernel library; the report says so and routes the note to N0.2) |
| 3 | N0 = libraries with CPU parity tests and the fake backend; no runtime dependency, no GPU, no card time (PLAN:12) | done: the library + 3 CPU test modules in ctest (7/7 re-run); 0-line diff in serve/ include/ src/ engines/; the device kernels compile-only, every run here CPU-only under CUDA_VISIBLE_DEVICES= (the fake-backend reading follows the N0.3 precedent this series established - the CPU backend is what the parity tests run, the gate test pins the dispatch rules as pure functions) |
| 4 | CUDA/HIP sources must compile - nvcc sm_75; HIP -fsyntax-only gfx1201 where you can (PLAN:13) | done: the CUDA half re-run at this HEAD (rc 0, zero output, scratch/review-nvcc/sm75.log) plus the report's real CMake CUDA build verified (scratch/build-cuda, six kernels in nm); the HIP half's "where you can" clause is void on this box (hipcc/clang++ re-probed absent) and routed to the manager, N0.3's accepted precedent |
| 5 | The N0.4 row's content (ref/PLAN-nemochonk.md:315): chunked WY prefill as DeltaProduct (3T updates, decay at token boundaries); sm_75 FP16 hi/lo from gdn_chunk_sm75.cuh; sm_70+ WMMA (CUDA); NEW HIP WMMA tier for gfx11/12; FP32 FMA for sm_61; parity vs the step kernel | done: the four tiers exist in gdp_chunk.cu (Fma / Wmma / Sm75 / HipWmma) over the header's one geometry; the DeltaProduct form (explicit-T, decay at the token boundary via the inclusive cumsum) is the body's math (gdp_chunk_body.inc) and pinned by the test's DeltaProduct identity; parity vs the step kernel tested (21 checks, worst 9.48e-07); sm_61: the Fma tier is arch-independent FP32 but sm_61 cannot be compiled on nvcc 13.1 (dropped, --list-gpu-arch starts at compute_75 - re-verified), disclosed; the HIP tier's compile is owed to the manager (item 4) and F1 must land before its card run |
| 6 | Depends on N0.3 (PLAN:4, ref row) | done: the merge 243a392b2 brings the reviewed N0.3 tip 5aa72d324; the chunk tests read its step kernel and fixtures |
| 7 | Code under the family's library location; one CMake target; tests in ctest (PLAN:14-15) | done: models/nemochonk/kernels/ (gdp_chunk.hpp, gdp_chunk_body.inc, gdp_chunk_cpu.cpp, gdp_chunk.cu), the same nemochonk_kernels target, three ctest seats labelled nemochonk |
| 8 | No SAGUARO_* env knobs (CFG-2) (PLAN:15) | done: grep clean over all eight changed code files |
| 9 | Minimal comments (PLAN:15) | done: the comments are the layout/contract documentation the repo's style demands |
| 10 | REPORT-nc-n0-4.md: what was built, tests run with results, what the card checks must prove (PLAN:16) | done: b1d8f9635; this review re-verified every figure (21/74/ok/7-7, the nvcc + CMake CUDA builds, the six kernels, the workspace arithmetic) - all reproduce |
| 11 | Commit named paths only, plain message, no attribution lines, no push (PLAN:17) | done: verified per commit (trailers empty, named-path adds, no upstream) |
| 12 | MANAGER NOTE: the GGUF dense shapes (PLAN:19-22) | done (N/A for this job: a kernel library, no weights, no quantization; the report records the N/A and routes the note to N0.2's real-weight path) |
| 13 | NC BAR: compare against llama.cpp 3ea58b12's seams, rel <= ~1.5e-2 (PLAN:24-27) | done at the tiny level: the chunked prefill's vs-llama new_state is 7.6e-07 f32 / 4.2e-07 mx, far inside the bar; GDP has no picks (the near-tie rule does not apply, as at N0.3); the real-weight run needs the goldens outside git, routed to N0.2 per the plan's own citation |

No item is missing or deferred - the FIX-FIRST verdict rides on F1, a correctness bug in delivered code,
not on a plan row.

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md absent from this worktree - ls confirms, as
the N0.1/N0.3 reviews recorded; the job adds no runtime/engine/spec surface; the plan's own CFG-2 and
D-043 rules verified directly, above).

tools/review_lint.py: run on this file before committing - OK.

## Process disclosure

Stayed inside the worktree; relative paths only; no cd, no git stash, no pkill -f / pgrep -f; no
sub-agents; no questions asked. No GPU/engine/nvidia-smi: the only toolkit activity was the two nvcc
sm_75 compiles (gdp_chunk.cu and the scratch fix diagnostic - builds, not runs; the plan's "build GPU
code" mandate and the compile rule at PLAN-nc-n0-4.md:13); the nvcc binary itself
(/usr/local/cuda/bin/nvcc, off PATH) and the `command -v hipcc clang++` probe are the same worktree-rule
extension the N0.3 reviews disclosed and justified - no data outside the worktree read, listed or written
(the /opt/llm/models goldens were not read; the tests use the committed tiny fixtures). Scratch under
scratch/ (review-gate.log, review-chunk.log, review-chunkfix.log, review-ctest.log, review-nvcc/,
review-sm75-fixdiag.cu). The three test modules ran one at a time under CUDA_VISIBLE_DEVICES= and
TMPDIR=scratch/tmp, plus the ctest nemochonk label once. REVIEW-RESULT.md is the only file written and
committed (named-path add, replacing the N0.3 review's copy per the house pattern); no code edited; no
Co-Authored-By / Claude-Session / Assisted-by lines; no push.