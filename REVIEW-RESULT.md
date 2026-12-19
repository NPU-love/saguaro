VERDICT: MERGE

# REVIEW-RESULT - nc-n0-4 re-review (NemoChonk N0.4: the GDP chunked WY prefill)

Read-only re-review of `git diff 16db01c3afc789de9333b71beee67760b140a1d2..HEAD` at 661080ce0 against
PLAN-nc-n0-4.md, REPORT-nc-n0-4.md, FIX-REPORT.md and the refs the plan names (ref/PLAN-nemochonk.md
section 7 row N0.4 at :315; ref/DECISIONS-ken-nemochonk.md). This review replaces the FIX-FIRST copy at
976fac88d: its three findings - F1 (the sm_75 prep's uninitialized-read of A's dead rows on tail chunks),
N1 (the lost CMakeLists trailing newline), N2 (gdp_chunk_path()'s unprotected per-device cache) - are all
fixed and re-verified first-hand below, and the fix round introduces no new finding. The range is now 29
commits: the N0.3 dependency merge 243a392b2 (parents verified: 16db01c3 base + 5aa72d324, the N0.3 tip
reviewed MERGE - its content not re-litigated), the CPU library seat 762f197a4, the CUDA/HIP device source
e5384f62c, the report b1d8f9635, the first review 976fac88d, the fix round f69183773 (F1) / 7a05f1c42 (N2)
/ 9db9e3c9b (N1) and the FIX-REPORT 661080ce0. Chain, authorship Ken Sanislo throughout, `%(trailers)`
empty on every commit, no upstream configured (no push), clean tree.

Verdict MERGE: the one FIX-FIRST driver F1 is fixed in the exact verified shape (parallelised as the first
review permits), both nits are fixed, every test and the plan's compile rule re-run green at this HEAD with
every figure reproducing to the digit, and all 13 plan rows are done.

## The fix round, verified first-hand

- **F1 (the FIX-FIRST driver) - FIXED (f69183773, gdp_chunk.cu:676-680).** The sm_75 prep now zeroes
  skk's dead rows after the A-fold's `__syncthreads()` (gdp_chunk.cu:675) and before the T solve, under a
  second `__syncthreads()` (:680): `dead = (48 - M) * 48`, `for (e = tid; e < dead; e += 128) skk[M * at +
  e] = 0.0f`. Checked line by line: `at = kGdpChunkM = 48` (:639), so the flat range [M*48, 48*48) is
  exactly rows M..47 - the rows the solve reads (:686-691) and that were previously uninitialized on a tail
  chunk; the zeroing writes only dead rows, disjoint from the fold's live-row writes (:661-674, `tid < M`);
  the `if (M < kGdpChunkM)` guard is block-uniform (M derives from block-uniform values), so both
  syncthreads are reached by all 128 threads (the launch is `<<<..., 128, ...>>>`, :1462, matching the
  stride-128 loop). With the dead rows zeroed the solve is clean for every column: dead columns i >= M get
  the harmless identity T (every skk row t >= i >= M reads 0, s = 0, tc[i] = 1, tc[t>i] = 0), live columns'
  rows >= M get 0 - finite everywhere, the NaN x 0 = NaN path closed. This is the first review's verified
  shape with the zeroing parallelised across the kernel's 128 threads, which that review explicitly
  permitted. The other tiers are untouched, and the first review's clean verdict on them stands (the
  Wmma/HipWmma folds write the whole tile every chunk, dlt16 zeroes the dead updates, the Fma and CPU
  backends read only the live region). Compile rule re-run at this edit - see below. The device-side effect
  cannot be run here; the FIX-REPORT correctly carries the tail-chunk case (T % 16 != 0) into the manager's
  card parity set.
- **N2 - FIXED (7a05f1c42, gdp_chunk.cu:1369-1396).** gdp_chunk_path()'s `static known[]/cached[]` now sit
  under the wmma_optin mutex shape: one `std::mutex` (:1369), a single `lock_guard` acquire per call
  (:1373), the check inside the lock, no nesting - gdp_chunk_path_of_cuda/_of_hip are the header's pure
  functions, and wmma_optin's own mutex (:1342-1352) is acquired separately by gdp_chunk_prefill (:1419),
  never inside this lock, so no nested acquire of a non-reentrant lock. The unlocked `return cached[dev]`
  (:1396) is race-free: cached[dev] is written only under the lock while !known[dev] and known is never
  reset, so any reader that saw known[dev] true is ordered after the writer by the mutex's
  acquire/release. `<mutex>` already included (:43).
- **N1 - FIXED (9db9e3c9b).** models/nemochonk/CMakeLists.txt now ends `endif()` + 0x0a (verified with od);
  the ctest re-run below confirms registration is undisturbed.
- **I1-I3 - no action owed** (the first review's own routed / accepted / not-re-litigated rows), as the
  FIX-REPORT states. The FIX-REPORT's line references check out (F1 at gdp_chunk.cu:676-680, N2 at
  :1369-1396).

## Tests re-run at this HEAD (CPU only, one module at a time, CUDA_VISIBLE_DEVICES= + TMPDIR=scratch/tmp)

- Build: the five chunk TUs force-rebuilt (touch + ninja), rc 0, zero warnings.
- nemochonk_gdp_chunk_gate_test: **ok** (scratch/review2-gate.log).
- nemochonk_gdp_chunk_test: **21 checks, 0 failed, worst rel 9.48e-07** (scratch/review2-chunk.log) -
  every per-case figure reproducing the report's and the first review's to the digit (vs step worst o
  9.48e-07 / state 4.81e-07; vs f64 worst 6.32e-07; rows grouped == per-row bitwise over 37 tokens;
  explicit-T == serial solve 6.03e-16; col_scan state == T-form rebuild 2.49e-07; edges no-op, Fma tile
  max 16).
- nemochonk_gdp_chunk_fixture_test: **74 checks, 0 failed, worst rel 7.58e-07**
  (scratch/review2-chunkfix.log) - f32 core 3.8e-07 / state 3.8e-07 / vs-llama 7.6e-07; mx 4.9e-07 /
  4.2e-07 / 4.2e-07, the report's figures exactly.
- ctest -L nemochonk: **7/7 passed** (scratch/review2-ctest.log).
- The tests really exercise the change (re-checked): the parity test drives the real `gdp_chunk_prefill`
  against the real `gdp_step` over 8 geometries/lengths including every chunk boundary shape and an f64
  transcription of ref.py's gdp(); the fixture test drives the goldens' recorded GDP-block inputs through
  ONE call per layout (T = 40 = 16+16+8, the tail shape F1 triggers on device) against ref.gdp_core /
  ref.gdp_state and llama.cpp 3ea58b12's new_state at the layouts' bars. No assertion weakened, no test
  inverted - the fix round touched only gdp_chunk.cu and CMakeLists.txt; the three test files are pure
  additions over the base. Note the CPU tests do not execute the F1 fix (it is device-only shared memory);
  the compile rule + the line-by-line check above are its in-worktree verification, and the card parity set
  must carry the tail-chunk case (the FIX-REPORT and the GPU list below say so).

## The plan's compile rule (PLAN-nc-n0-4.md:13) - re-run at this HEAD

- CUDA half: `/usr/local/cuda/bin/nvcc -std=c++20 -arch=sm_75 -Xcompiler -Wall -Xcompiler -Wextra
  -D NEMOCHONK_BACKEND_CUDA=1 -I models -c models/nemochonk/kernels/gdp_chunk.cu` -> rc 0, zero output
  (scratch/review2-nvcc/sm75.log empty, 0 bytes). This compiles the F1/N2-fixed file at HEAD. Compile only -
  nothing run on a card. The first review verified the report's stronger real-CMake-CUDA-build claim
  (scratch/build-cuda, six device kernels in nm); the fix round's edits are inside the same TU and recompile
  clean under the same invocation.
- sm_61: re-verified - nvcc 13.1's `--list-gpu-arch` starts at compute_75, so the P40 arch cannot be
  compiled on this toolkit; the Fma tier's code carries no arch-specific feature (the report discloses this).
- HIP half: hipcc / clang++ re-probed absent (`command -v` empty, no /opt/rocm) - the rule's "where you
  can" clause routes `hipcc -fsyntax-only gfx1201` and a real HIP build of nemochonk_kernels to the
  manager, the N0.3 precedent this series accepted. The HIP source is guarded (`MAYA_USE_HIP &&
  MAYA_HAS_WMMA`) and its amdgcn fragment semantics are, as the report states, reasoned from DS4 but
  unverified.

## Standing checks

- Feature OFF unchanged by construction: 0-line diff in serve/ include/ src/ engines/ over the whole range;
  the N0.4 delta (243a392b2..HEAD) touches only models/nemochonk/ and the report/review/FIX-REPORT files.
  No runtime/engine/spec surface.
- Generated file: serve/qfn_engine.py untouched (empty diff over the range), no generator run owed -
  gdp_chunk.cu is not a generator input.
- Locks/threads/stdout: two mutexes (wmma_optin :1342-1352, gdp_chunk_path's cache :1369-1396), each a
  single acquire, no nesting; one thread_local workspace (ws(), :1327); the tests are single-threaded; the
  library prints only on the error path (stderr, then exit). No stdout-interleaving surface.
- D-043: the forbidden Maya paths are absent from the tree (src/nemochonk, tests/nemochonk, src/qwen4moe -
  ls confirms); the only nemochonk paths are the repo's own models/nemochonk, tools/nemochonk and
  tests/fixtures/nemochonk. Provenance: QFN's gdn_chunk.cu / gdn_chunk_sm75.cuh and DS4's ds4_gguf.cu (our
  own code) + llama.cpp 3ea58b12 MIT numerics as reference + the repo's own ref.py transcription.
- CFG-2: no SAGUARO_* env knob (grep over all eight new/changed code files: 0 hits; the tier is a
  parameter).
- No requantizing: N/A (FP32/FP16 state math, no quantization code; the MANAGER NOTE's GGUF shapes belong
  to N0.2's real-weight path, as the report records).
- Paths/secrets: no absolute path outside the repo and no secret-like string in any added code line.
- Commit hygiene per commit: named-path adds only (f69183773 / 7a05f1c42: gdp_chunk.cu; 9db9e3c9b:
  CMakeLists.txt; 661080ce0: FIX-REPORT.md; b1d8f9635: the report, `-f` past the local info/exclude's
  REPORT-*.md entry as the N0.x series does), plain messages, no Co-Authored-By / Claude-Session /
  Assisted-by trailers (verified empty), no push (no upstream), the merge 243a392b2 merges the
  already-reviewed N0.3 tip 5aa72d324 (parents verified).

## Findings

None open. F1 / N1 / N2 fixed and verified above; no new finding in the fix round - the F1 edit is five
lines inside one kernel with the two syncthreads the first review's shape requires, and the N2 edit is the
mutex shape the first review pointed at. Carried as INFO (unchanged from the first review):

- I1: the report's open questions accepted as routed - r = 3 hardcoded for N0.2 to read from params.json;
  the TC tiers refusing non-family geometry (the plan pins 128/24/64/3, N0.2 confirms); the device kernels
  compile-verified only (the card parity set must include a tail-chunk case, per F1); the workspace size at
  large rows (~604 MB at rows = 64, h = 24 - the report's own arithmetic; N0.11's to shrink); the MANAGER
  NOTE (GGUF shapes) N/A for a kernel library.
- I2: the full-tree ctest was not re-run (not plan-named; the report discloses it - only the nemochonk
  label was run here, 7/7).
- I3: the N0.3/N0.1 content the merge carries is not re-litigated (reviewed MERGE at 5aa72d324 / 02cc38626).

GPU work owed to the manager (none run here - CPU only, no CUDA/HIP test binary, no engine, no
nvidia-smi; the only toolkit activity was the one nvcc sm_75 compile, a build not a run): (1) the HIP half
of the compile rule - `hipcc -fsyntax-only` gfx1201 + a real HIP build of nemochonk_kernels (toolkits only;
absent on this box); (2) the device-memory harness before any GPU parity run (the tests pass host
std::vector pointers; gdp_chunk.hpp states the convention); (3) the per-tier device-vs-CPU parity -
**with a tail-chunk case (T % 16 != 0) in the set**, the F1 shape, since that fix is device-only and
compile-verified here - and the tile/fragment correctness runs (REPORT card checks #2-#3); (4) the workspace
+ WMMA opt-in gate on real hardware (card check #4); (5) the real-weight new_state seam with N0.2's slice
goldens (card check #5). N0.11 (gfx1201 tuning) is separate work.

## Plan conformance

Every item PLAN-nc-n0-4.md binds (plus the ref/PLAN-nemochonk.md:315 N0.4 row the plan points at):

| # | Item (source) | Status |
|---|---------------|--------|
| 1 | LICENCE D-043: build only from MIT sources + our own DS4/QFN code; never read/clone/copy/port the Maya paths (PLAN:7-9) | done: provenance is QFN gdn_chunk.cu / gdn_chunk_sm75.cuh + DS4 ds4_gguf.cu (ours) + llama.cpp MIT numerics as reference; forbidden paths absent from tree and history (762f197a4, e5384f62c; re-verified above) |
| 2 | No Saguaro-made quants, no requantizing - published GGUFs as offered (PLAN:10-11) | done (N/A: no quantization code in a kernel library; the report says so and routes the note to N0.2) |
| 3 | N0 = libraries with CPU parity tests and the fake backend; no runtime dependency, no GPU, no card time (PLAN:12) | done: the library + 3 CPU test modules in ctest (7/7 re-run at the fixed HEAD); 0-line diff in serve/ include/ src/ engines/; the device kernels compile-only, every run here CPU-only under CUDA_VISIBLE_DEVICES= (the fake-backend reading follows the N0.3 precedent - the CPU backend is what the parity tests run, the gate test pins the dispatch rules as pure functions) |
| 4 | CUDA/HIP sources must compile - nvcc sm_75; HIP -fsyntax-only gfx1201 where you can (PLAN:13) | done: the CUDA half re-run at the fixed HEAD (rc 0, zero output, scratch/review2-nvcc/sm75.log); the HIP half's "where you can" clause is void on this box (hipcc/clang++ re-probed absent, no /opt/rocm) and routed to the manager, N0.3's accepted precedent |
| 5 | The N0.4 row's content (ref/PLAN-nemochonk.md:315): chunked WY prefill as DeltaProduct (3T updates, decay at token boundaries); sm_75 FP16 hi/lo from gdn_chunk_sm75.cuh; sm_70+ WMMA (CUDA); NEW HIP WMMA tier for gfx11/12; FP32 FMA for sm_61; parity vs the step kernel | done: the four tiers exist in gdp_chunk.cu (Fma / Wmma / Sm75 / HipWmma) over the header's one geometry; the DeltaProduct form is the body's math, pinned by the test's identity; parity vs the step kernel tested (21 checks, worst 9.48e-07, re-run green); sm_61: the Fma tier is arch-independent FP32 but sm_61 cannot be compiled on nvcc 13.1 (re-verified), disclosed; the F1 fix (f69183773) closes the sm_75 prep's tail-chunk read before any card run |
| 6 | Depends on N0.3 (PLAN:4, ref row) | done: the merge 243a392b2 brings the reviewed N0.3 tip 5aa72d324 (parents verified); the chunk tests read its step kernel and fixtures |
| 7 | Code under the family's library location; one CMake target; tests in ctest (PLAN:14-15) | done: models/nemochonk/kernels/ (gdp_chunk.hpp, gdp_chunk_body.inc, gdp_chunk_cpu.cpp, gdp_chunk.cu), the same nemochonk_kernels target, three ctest seats labelled nemochonk (762f197a4) |
| 8 | No SAGUARO_* env knobs (CFG-2) (PLAN:15) | done: grep clean over all eight changed code files (re-verified above) |
| 9 | Minimal comments (PLAN:15) | done: the comments are the layout/contract documentation the repo's style demands |
| 10 | REPORT-nc-n0-4.md: what was built, tests run with results, what the card checks must prove (PLAN:16) | done: b1d8f9635; every figure re-verified twice (first review + this one) - all reproduce to the digit |
| 11 | Commit named paths only, plain message, no attribution lines, no push (PLAN:17) | done: verified per commit including the fix round (trailers empty, named-path adds, no upstream) |
| 12 | MANAGER NOTE: the GGUF dense shapes (PLAN:19-22) | done (N/A for this job: a kernel library, no weights, no quantization; the report records the N/A and routes the note to N0.2's real-weight path) |
| 13 | NC BAR: compare against llama.cpp 3ea58b12's seams, rel <= ~1.5e-2 (PLAN:24-27) | done at the tiny level: the chunked prefill's vs-llama new_state is 7.6e-07 f32 / 4.2e-07 mx, far inside the bar; GDP has no picks (the near-tie rule does not apply, as at N0.3); the real-weight run needs the goldens outside git, routed to N0.2 per the plan's own citation |

No item is open - every row done, nothing set aside by the coder.

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md absent from this worktree - glob confirms, as
the N0.1/N0.3 reviews recorded; the job adds no runtime/engine/spec surface; the plan's own CFG-2 and
D-043 rules verified directly, above).

tools/review_lint.py: run on this file before committing - OK.

## Process disclosure

Stayed inside the worktree; relative paths only; no cd, no git stash, no pkill -f / pgrep -f; no
sub-agents; no questions asked. No GPU/engine/nvidia-smi: the only toolkit activity was the one nvcc sm_75
compile (a build, not a run; the plan's "build GPU code" mandate and the compile rule at
PLAN-nc-n0-4.md:13); the nvcc binary itself (/usr/local/cuda/bin/nvcc, off PATH) and the `command -v hipcc
clang++` probe are the same worktree-rule extension the N0.3 / N0.4 reviews disclosed and justified - no
data outside the worktree read, listed or written (the /opt/llm/models goldens were not read; the tests use
the committed tiny fixtures). Scratch under scratch/ (review2-gate.log, review2-chunk.log,
review2-chunkfix.log, review2-ctest.log, review2-nvcc/). The three test modules ran one at a time under
CUDA_VISIBLE_DEVICES= and TMPDIR=scratch/tmp, plus the ctest nemochonk label once. REVIEW-RESULT.md is the
only file written and committed (named-path add, replacing the first review's copy per the house pattern);
no code edited; no Co-Authored-By / Claude-Session / Assisted-by lines; no push.