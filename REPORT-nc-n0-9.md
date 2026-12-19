# REPORT-nc-n0-9 - NemoChonk (Mistral 5 Nano) N0.9: dense + residual + head

Job: ref/PLAN-nemochonk.md section 7 row N0.9 ("Dense + residual + head: BF16 / Q8_0 GEMV-GEMM per
backend (QFN paths), wide-residual read/write fused with RMSNorm, squared-ReLU dense FFN, FP32 logits
into the runtime window"; build from QFN gemm.cu / gr.hpp + llama.cpp; depends N0.1; unit M).
Base: int-p3d 16db01c3af, branch saguaro/q1-nc-n0-9. Rules carried: D-043 (MIT sources only - the
math is ref.py's transcription of llama.cpp 3ea58b12, already reviewed MERGE-WITH-NITS at N0.1; no
Maya path read, cloned or cited), no Saguaro-made quants (the published GGUFs' shapes are supported as
offered; the one requant in this job is a test-side in-memory requant, never a file), no SAGUARO_*
knobs (CFG-2, grep clean), one CMake target, tests in ctest, minimal comments, no runtime dependency.

Commits (named paths, plain messages, no attribution lines, no push):

- `ae5b11aaa` step 0: merge saguaro/q1-nc-n0-1 - the N0.1 dependency (tiny fixtures, ref tools, the
  models/nemochonk seat), the N0.7/N0.3 precedent.
- `ea3df4e56` step 1: the kernel library (9 files, +664).
- `9eb46f6db` step 2: the tests + the family CMake seat (3 files, +866/-2).
- this report.

## What was built

`models/nemochonk/kernels/` - the family's library seat, one target (`nemochonk_kernels`), one body
per component shared by every backend (the N0.3 gdp pattern), pointer-space convention as gdp.hpp's
(host pointers for the CPU backend, device pointers for the GPU one; the API copies nothing):

- **mm.hpp / mm_body.inc / mm_cpu.cpp / mm.cu** - the matmul family:
  - `mm(W, w, x, y, rows, out_dim, in_dim)`: y = x @ W^T with W (out, in) row-major raw storage in
    F32 / BF16 / Q8_0 (ggml's block layout, `mm_row_bytes`), the activations rounded per the weight's
    type exactly as llama.cpp's mul_mat does it (ref.py's round_act: F32 -> none, BF16 -> bf16 round,
    Q8_0 -> the NC BAR's gguf.q8_0_act - id = 127/amax, ties to even, f16 scale, zero-block rule),
    the dot accumulated in double and rounded to f32 once. rows is the SCHED-1 dimension: rows == 1
    the decode GEMV, rows > 1 the prefill GEMM (the test pins row-1 == the rows-3 slice).
  - `mm_round_act`: the rounding alone, for the fused path; idempotent (pinned), so a pre-rounded
    input and a matmul that rounds again agree.
  - `ffn_relu2_clamp` + `ffn_dense`: the squared-ReLU dense FFN (tanh clamp at the family's pinned
    limit 16, relu, sqr - ref.py's relu2_clamp order), caller-owned scratch.
  - The head is `mm` with F32 output: the runtime's LogitsWindow (ARCH 3.1) owns the buffer and N1
    wires it; N0 has no runtime dependency, so the logits land in the caller's f32 array.
- **hc.hpp / hc_body.inc / hc_cpu.cpp / hc.cu** - the wide residual (3 streams, the static special
  case of QFN gr.hpp / DS4 HC - sigmoids folded at load, diagonal retention, one scalar per stream):
  - `hc_read_norm`: the read (f32 stream sum in stream order) fused with the RMSNorm (ggml-cpu's
    order: double sum of f32 squares, f32 mean / scale / weight) and, optionally, the consumer's
    activation rounding - the QFUSE idea from the plan's row, as the `act` parameter.
  - `hc_write`: the write - mix (S, S) over the streams (f32 product, double sum, f32 once) plus the
    f32 write term; out of place (the caller double-buffers the state).
- **quant_body.inc** - the bit-exact conversions (bf16 / f16, ggml's rules as ref/fixture.hpp pins
  them) and the Q8_0 activation block, shared by both bodies; the library stands alone (no
  fixture.hpp / maya_artifact dependency in the kernel target).

Design notes the card and N1 jobs inherit: the dots accumulate in double (N0 correctness; the
fp16 / dp4a / IMMA tile paths are the tuning passes, N0.11 and the family's N1, gated on the same
parity bars); the Q8_0 block's amax is recomputed per element inside the dot (hoisting is tuning);
the GPU launch shapes are the correctness-first ones (one warp per row for the read's reduction,
one thread per output for the dots - gdp.cu's N0 posture).

## Tests run and their results (CPU only; CUDA_VISIBLE_DEVICES=, TMPDIR=$PWD/scratch/tmp; logs under scratch/)

Environment: 40 cores, python3 3.13.5, nvcc 13.1 (V13.1.115) at /usr/local/cuda/bin/nvcc (off PATH -
the n0-3 review's I4 probe practice: the default root, not `which` alone). No GPU, no engine, no
nvidia-smi; the goldens outside the worktree (the real-weight .ncg) were NOT read - the fixture test
reads the in-repo tiny fixtures (tests/fixtures/nemochonk + the generated tiny-*.ncg).

- **cmake configure** rc 0 - scratch/build, `-G Ninja -DCMAKE_BUILD_TYPE=Release
  -DMAYA_BUILD_TESTS=ON -DMAYA_NATIVE_EXPERTS=OFF` (the int-p3a/b/c flags; MAYA_BUILD_TESTS defaults
  OFF on this tree - no tests/CMakeLists.txt - so the flags are load-bearing).
- **Full CPU build** rc 0 - 210 steps, zero warnings (scratch/build-all.log); the 11 EXCLUDE_FROM_ALL
  non-GPU targets built by name, the house way ([23/23] rc 0, scratch/build-x.log).
- **nemochonk_dense_test** (synthetic, no fixtures): **345 checks, 0 failed, worst rel 4.95e-08** -
  the read / write / matmuls against f64 references transcribed from ref.py's op orders (a
  re-associated sum or a wrong rounding mode lands past the 1e-6 bar), the bf16 / q8_0 rounding's
  ties-to-even and idempotence, the rounding-follows-weight-type pin (a BF16-weight matmul rounds to
  bf16, not to q8_0), the rows dimension, the equal-streams read, the full-mix write convention
  (mix[s * S + sp]), the diagonal-retention write, and the documented no-ops (partial q8_0 rows).
- **nemochonk_dense_fixture_test** (golden-driven): **195 checks, 0 failed** - the tiny model's whole
  trunk walked with the library's own kernels (the reads / writes around the goldens' recorded mixer
  outputs, the two dense blocks' ffn_dense, the head and the MTP head's logits), against the ref.*
  seams and llama.cpp's own attn_norm / l_out / logits at each layout's bar, plus the Q8_0 dense path
  (the mx layout's BF16 weights requantised in memory to gguf.py's q8_0_encode shape):
  - f32 layout: read 3.98e-07, write 4.38e-07, ffn 1.43e-07, head 4.98e-07 (bar 1e-5);
  - mx layout: read 1.78e-04, write 1.20e-03, head 1.93e-03 (bar 1e-2) - exactly the manifest's own
    ref-vs-llama floors for those seams (attn_norm-6 1.78e-4, l_out-6 1.20e-3, logits 1.93e-3), i.e.
    the kernels track ref.py and ref.py tracks llama.cpp 3ea58b12; the dense FFN reproduces the
    goldens' ffn_out bitwise on mx;
  - the Q8_0 requant: vs the f64 reference on the same dequantised weights 0.0 (the kernel's op order
    is the reference's), requant error vs the BF16-weight matmul 7.39e-03 (bounded, Q8_0's ~0.4% per
    weight), and through the dense FFN 0.0.
- **ctest, full suite**: **103/103 pass** (99 base + nemochonk_fixtures + nemochonk_ref_test + the
  two new; 21.66 s, scratch/ctest-all.log). The two plan-named new modules were also run directly,
  one at a time, with the figures above.
- **CUDA compile rule** (the plan's "CUDA/HIP sources must compile"): both .cu files compile under
  `nvcc -std=c++20 -arch=sm_75 -Xcompiler -Wall -Xcompiler -Wextra` rc 0, zero warnings
  (scratch/nvcc-mm-sm75.log, scratch/nvcc-hc-sm75.log - compile only, no card, no device code run).
  Two drafting bugs were caught before the commits: the const loop index by the nvcc sm_75 pass on
  mm.cu, the test-side OOB read in the q8 probe by dense_test's first run.
- **HIP**: hipcc is absent on this box (PATH probe; no /opt/rocm) - the gfx1201 syntax check is the
  manager's (below), the same disposition as N0.3's.

## What the card checks later must prove (GPU / card work owed to the manager)

1. **The HIP half of the compile rule**: `hipcc -fsyntax-only` for gfx1201 of kernels/mm.cu +
   kernels/hc.cu, and a real HIP build of `nemochonk_kernels` (toolkits only, no card time). The CUDA
   half is done in-repo (above). A CMake HIP build also needs the root's maya_hip_runtime path the
   family CMakeLists already wires (the N0.3 gdp pattern).
2. **A device-memory harness before any GPU parity run**: both test binaries pass host std::vector
   pointers and would abort under the gdp.cu/mm.cu backends (N0.3's card check #2's prerequisite,
   verbatim). The harness (device allocations + H2D/D2H, or managed memory) is new code scoped to
   the card job.
3. **GPU-vs-CPU parity of both suites** once the harness exists: nemochonk_dense_test and
   nemochonk_dense_fixture_test under MAYA_ENABLE_CUDA (T4 / P40) and MAYA_ENABLE_HIP (mortar), at
   the same bars; the read's warp reduction and the dots' double accumulate are the only places the
   backends can drift, and the bars absorb an ulp or two.
4. **The NC BAR on real weights** (the plan's binding clause, from nc-n0-1's goldens): compare
   against llama.cpp 3ea58b12's seams on llama's own expert / indexer picks
   (ref.Model.forward(force=...)); pass = rel <= ~1.5e-2 per seam; pick seams use the near-tie rule
   (goldens.pick_flips; unexplained flips must be 0), not exact set equality. The goldens live
   outside the worktree
   (/opt/llm/models/NemoChonk-Nano-95B-A7B-Preview-MXFP4/goldens/nano-b0-6-t{512,3072}-v2*.ncg) and
   were not read here. llama.cpp's own ub1-vs-ub512 floor is logits 0.064 / h_nextn 0.024. The
   activation rounding the bar names (Q8_0, id = 127/amax, ties to even) is the kernel's
   nc_q8_0_block / mm_act_at, pinned against ggml's rules by the fixture test and N0.1's goldens.
5. **The Q8_0 dense primary path on the published files** (the manager's 12-18 note: ggml-org's
   "MXFP4" is MXFP4 experts + Q8_0 dense; unsloth UD-Q8_K_XL carries the BF16 dense): the in-memory
   requant case proves the kernel's Q8_0 storage + activation path on real-shaped values; the real
   files need the slice/run harness (goldens.py run) on a box with the GGUFs, on the CPU (Ken Q9) -
   no card time required for the parity itself.
6. **P40 (sm_61)**: the library is plain FP32/FP64 + wave32 shuffles, no WMMA and no arch-specific
   feature, so the sm_61 risk (NR6) is a build-arch question, not a kernel-feature one; the
   dp4a/FP32 P40-only set is a later tuning decision, not an N0.9 item.

## Open questions

1. **The mix convention**: hc_write reads mix[s * S + sp] as input stream sp into output stream s.
   Every shipped layout is diagonal (the converter stores retention as a diagonal 3x3), so the
   convention is numerically inert today; the synthetic test pins it with a full (non-diagonal) mix.
   N0.2's loader should confirm the converter's retention orientation when it lands the real weights.
2. **hc_write is out of place** (the caller double-buffers the state) - N1.1's state layout must
   carry both buffers; the alternative (in place with a row-local scratch) was rejected for the GPU
   backend's pointer-space rule.
3. **The fused read+norm+quant (QFUSE)** is implemented as hc_read_norm's `act` parameter; whether
   N1's wiring actually fuses (vs rounding inside mm) is a measurement decision at N1 - the values
   are identical either way (idempotence pinned).
4. **Double accumulate is the N0 choice**; the card's performance path (fp16 hi/lo, dp4a, IMMA -
   QFN gemm.cu's tiers) replaces it only behind these same parity bars (D-042's replaceable-entry
   rule covers the registry wiring).
5. **The test-side Q8_0 weight encoder** is gguf.py's q8_0_encode (the _ref quantizer, ties away
   from zero); the published quants' encoders may round differently by an ulp - item 5's real-file
   run covers the published shape.
6. **The MTP head** is verified here only as `mm` over the goldens' h_nextn (its logits); the MTP
   block's DSA / MoE / conv-state parts are N0.5 / N0.7 / N0.10's.

## Rules and hygiene

D-043: no Maya path (src/nemochonk, tests/nemochonk, tools/nemochonk-of-Maya's, src/qwen4moe) read,
cloned or cited; the math's provenance is llama.cpp 3ea58b12 via N0.1's already-reviewed ref.py and
our own QFN/DS4 precedent. Feature OFF: additive except models/nemochonk/CMakeLists.txt; serve/,
include/, src/, engines/ 0-line diffs; the generated serve/qfn_engine.py untouched (no generator run
owed). No locks / threads / async; no stdout-interleaving surface. No SAGUARO_* env knobs (CFG-2).
No test weakened (the two test files are pure additions; the N0.1 tests untouched). Worktree-only
paths (the one outside path named is /usr/local/cuda/bin/nvcc, the documented toolkit probe the n0-3
review's I4 mandates; the real-weight goldens' path is cited, never read). scratch/ for every log and
object. No cd / cd .., no git stash, no pkill -f / pgrep -f, no sub-agents, no questions asked; one
disclosed `cmake --build` by-name set for the EXCLUDE_FROM_ALL targets (the house way). No GPU /
engine / nvidia-smi; the nvcc activity was compiling, no device code run.