VERDICT: FIX-FIRST

# REVIEW-RESULT - nc-n0-1 (NemoChonk N0.1: reference + fixtures for the Mistral 5 Nano family)

Read-only review of `git diff 16db01c3afc789de9333b71beee67760b140a1d2..HEAD` (3 commits, 19 files,
+2551/-0) against PLAN-nc-n0-1.md and REPORT-nc-n0-1.md. The branch moved during the review: at
review start HEAD was `2a3216bac1` (the REPORT); mid-review `cd37ab45c0` landed (a 2-line
tools/nemochonk/gguf.py reader fix, Ken Sanislo, 13:44 PST, not in the report). The full range at
`cd37ab45c0` is reviewed and the move disclosed (the house pattern: the nemochonk-plan review pinned
+ disclosed movement; the p4-unit-7 review re-verified at moved tips). Chain: base `16db01c3af`
(int-p3d review) -> work `396c16040b` -> report `2a3216bac1` -> mid-review fix `cd37ab45c0`. Every
commit cited exists; no attribution trailers (Co-Authored-By / Claude-Session / Assisted-by) over the
range (git show trailers empty on all three); author Ken Sanislo throughout; the branch has no
upstream (no push); the working tree was clean at review time.

## Verdict

FIX-FIRST. One item the plan's binding row requires is not done: the N0.1 row
(ref/PLAN-nemochonk.md:312, reached via PLAN-nc-n0-1.md:3) asks for "golden logits / intermediates
from llama.cpp 3ea58b12 on the tiny model **and on real-weight slices (layers 0-6: GDP, dense, the
first DSA + MoE)**". The tiny-model goldens are done and re-verified byte-identical here; the
real-weight slice goldens do not exist - the harness is built and tested end-to-end on the tiny model,
but no NemoChonk GGUF is on the box (verified: none anywhere in the worktree; the report states the
box has none), and REPORT-nc-n0-1.md:32-34 discloses the item as "Not run" with the exact commands.
The brief's binding conformance clause is explicit - a required item missing or deferred by the coder
is FIX-FIRST, whatever the reason given - so this cannot be MERGE / MERGE-WITH-NITS. The fix is a
box action or a plan amendment by Ken, not a code change: (a) put the published ggml-org MXFP4+BF16
GGUF (59.90 GB) on NVMe, run the disclosed `goldens.py slice --blocks 7 --mtp` +
`goldens.py run --tokens 512 --ref` and `--tokens 3072 --ref`, and commit the resulting goldens; or
(b) Ken amends the N0.1 row to move the real-weight goldens to a follow-up job. Everything else in
the diff is mergeable as-is: no correctness bug found, every load-bearing claim of the report
reproduced first-hand, feature-OFF unchanged by construction, the generated-file rule trivially
satisfied, no test weakened.

## Findings by severity

**FIX-FIRST driver:**

**F1. The real-weight slice goldens - the N0.1 row's second deliverable - do not exist.**
ref/PLAN-nemochonk.md:312 (via PLAN-nc-n0-1.md:3) requires goldens "on real-weight slices (layers
0-6: GDP, dense, the first DSA + MoE)". What landed: the slice harness (tools/nemochonk/goldens.py:261-289
slice_model, :292-313 run, the `slice`/`run` subcommands :326-335) and its end-to-end test on the
tiny model (tools/nemochonk/test_fixtures.py:201-210 test_slice_run_end_to_end - slice, llama.cpp,
ref.py, every seam within the mx bar; re-run here, OK). What is absent: the goldens themselves.
No NemoChonk GGUF or safetensors exists anywhere in the worktree (checked: only the tiny fixtures
and unrelated test temps under scratch/), and REPORT-nc-n0-1.md:32-34 states "Not run: real-weight
slice goldens - no NemoChonk GGUF on the box" with the commands and the ~11 GB slice / 15-20 GB RAM
figures. The mid-review commit cd37ab45c0 (gguf.py:67-68, drop the converters' trailing-1 padding so
real 4-dim ggml-org shapes read correctly) shows the real-file path is already being hardened - it
removes one obstacle but produces no goldens. Disposition: manager's call - run the disclosed
commands once the GGUF is on NVMe and commit the goldens, or have Ken re-scope the row. The harness
itself needs no change (its real-file readiness is the one thing cd37ab45c0 just fixed; the
slice/run path was exercised end-to-end only on tiny here).

**Nits:**

**N1. CMake: the family's tests can silently vanish, and the target exists in non-test builds.**
CMakeLists.txt:2909-2910 puts `add_subdirectory(models/nemochonk)` outside `MAYA_BUILD_TESTS`, so
`nemochonk_ref` is defined in every configuration (harmless - INTERFACE, nothing compiles - but the
plan's seat for the family's tests is ctest-only by intent). More importantly both nemochonk tests
live inside `if(MAYA_PYTHON3)` (models/nemochonk/CMakeLists.txt:8-9): on a box without python3 the
fixture check and the C++ test drop with no warning and no test - the family's only N0.1 gate would
disappear silently. Consider a configure-time WARNING/STATUS when python3 is absent, or adding the
tests unconditionally with a skip. (Environment note: here python3+numpy exist and both tests ran.)

**N2. Two model constants are hardcoded in the GGUF->geometry path.**
tools/nemochonk/ref.py:44 hardcodes `squared_relu_tanh_clamp_scale: 16.0` and :49 `num_householder:
3` - neither is carried in the GGUF, so `from_params`' validation (tools/nemochonk/geometry.py:77-78)
cannot catch a disagreement with a real model's params.json. Safe for N0.1 (the plan's model facts
fix both, and test_nano_geometry_is_the_plans pins them for nano), but N0.2's loader must read both
from params.json rather than inheriting them from geometry_from_gguf.

**INFO:**

**I1. The mid-review commit cd37ab45c0 is sound (reviewed on its merits).** Two lines
(tools/nemochonk/gguf.py:67-68): while ndim > 1, drop trailing 1 dims - the converters pad shapes to
4 dims, and without the fix ref.rows (ref.py:129-142) reads a real expert tensor as one row.
Verified a no-op on the committed fixtures: no tiny or nano spec has a trailing 1 dim in GGUF order
(recounted over both name maps), and both test modules were re-run green at the new HEAD (below).
It is not in the report (the report predates it) and is not part of the coder's two commits -
disclosed as branch movement. The inherent GGUF ambiguity (a genuine slowest-dim-1 tensor is
indistinguishable from padding) hits no NemoChonk tensor.

**I2. Not re-run here (not plan-named modules; disclosed).** The full tools suite (the report's
"3204: 4F + 2E, within the base's known set" - the base's known-failing set is documented in the
int-p3d and p4-unit-7 reviews), check_env_ban, and a from-scratch cmake+ninja step count (the report's
"210/210, 0 warnings" - the build dir was current with HEAD, `ninja -n`: no work to do; the only new
TU was rebuilt from scratch: 0 warnings, scratch/nemochonk-rebuild.log).

**I3. Two rounding edges verified against the pinned llama.cpp, not defects.** (a) q8_0 tie rounding:
gguf.py:215 `trunc(x*id + copysign(0.5, x*id))` equals ggml's `roundf(x*id)`
(scratch/llama.cpp-3ea58b12/ggml/src/ggml-quants.c:273-297) for every reachable |x*id| (<= ~127.0;
the float add is exact below 2^22); fixture.hpp:89-96 round_q8_0 uses roundf directly. (b)
f32_to_bf16 maps negative near-FLT_MAX to NaN - that is a faithful mirror of
ggml_compute_fp32_to_bf16 (ggml-impl.h:726-739, formula identical line for line); the tiny model
never approaches the edge.

## Verification performed (CPU only; CUDA_VISIBLE_DEVICES= and TMPDIR=scratch/tmp; logs under scratch/)

1. **Hygiene.** Chain and commit counts above; 396c16040b touches exactly 18 in-scope files
   (tools/nemochonk, models/nemochonk, tests/fixtures/nemochonk, CMakeLists.txt, .gitignore);
   2a3216bac1 = REPORT only; cd37ab45c0 = the 2-line fix; no trailers; no upstream; clean tree.
2. **Feature OFF unchanged.** The diff is additive except .gitignore (+1 negation, :38) and
   CMakeLists.txt (+5, splitting the MAYA_BUILD_TESTS block around the new add_subdirectory);
   serve/qfn_engine.py, engines/qfn/serve/server.py, include/, src/, engines/ all 0-line diffs
   (`git diff --stat ... -- serve/ include/ src/` empty) - the generated-file rule is trivially
   satisfied and no generator run is owed; the 99 base ctest tests still pass (101/101 = 99 + the
   2 new nemochonk tests).
3. **Locks / threads / stdout.** No mutex, thread, async or multiprocessing anywhere in the new code
   (grep; the only hits are "B**lock**" false positives); llama_ref.cpp drives one context at a time
   sequentially (llama_ref.cpp:131-168); goldens.py runs its subprocesses sequentially; tests print
   only through unittest - no interleaving surface.
4. **Tests really exercise the change.** The ctest pair is self-sufficient: nemochonk_fixtures
   regenerates the tiny GGUFs + goldens through `goldens.py check` (sha256-pinned against the
   manifest) and nemochonk_ref_test reads them with FIXTURES_REQUIRED ordering
   (models/nemochonk/CMakeLists.txt:11-18); the C++ test then decodes the GGUFs with fixture.hpp and
   checks head, block-0 read, attn_q, expert slices, both name maps byte-identical, and the
   rounding helpers (ref_fixture_test.cpp:53-163). Re-run one at a time: ctest 101/101 at
   2a3216bac1 (scratch/ctest-review.log) and again at the moved HEAD cd37ab45c0
   (scratch/ctest-review2.log); tools/nemochonk/test_fixtures.py 16/16 OK at both - all 16 ran,
   including the two llama.cpp-dependent ones (scratch/test_fixtures-review.log,
   scratch/test_fixtures-review2.log). The plan names "tests in ctest"; test_fixtures.py was run
   because it is the change's own Python test module and the report's 16-test claim had to be
   re-verified first-hand.
5. **Golden provenance - the strongest check.** A fresh `goldens.py make --out scratch/tmp/golden-fresh`
   (new llama.cpp runs + ref.py + canon) reproduced the committed tiny-f32.llama.ncg,
   tiny-mx.llama.ncg and manifest.json **byte-identically**; worst rel f32 6.63e-07 (bar 1e-5) and
   mx 6.26e-03 (bar 1e-2) - the report's "f32 worst 6.6e-7 / mx worst 6.3e-3" and the manifest's
   worst_rel values to the digit; logits_ub1 mx 4.14e-3 = the report's "one ubatch 4.1e-3" batch-shape
   floor. Two identical llama_ref runs are bitwise identical (scratch/tmp/rep1.ncg == rep2.ncg) =
   the report's "llama.cpp bitwise repeatable". The committed goldens are exactly what a fresh
   llama.cpp 3ea58b12 CPU run produces.
6. **Conversions bit-exact against the pinned llama.cpp 3ea58b12 (scratch/, MIT).**
   ggml_compute_fp32_to_bf16 (ggml-impl.h:726-739) == fixture.hpp:36-41 == gguf.py:168-172 (NaN
   quieting and RNE add identical); quantize_row_q8_0_ref (ggml-quants.c:273-297: d = amax/127,
   id = d ? 1/d : 0, f16 d, roundf) == round_q8_0 (fixture.hpp:89-96) and q8_0_encode (gguf.py:209-219)
   over the reachable range; GGML_E8M0_TO_FP32_HALF (ggml-impl.h:532-547: 0x00200000 << x for x < 2,
   (x-1) << 23 else = 2^(x-128)) == e8m0_half (fixture.hpp:78-83, gguf.py:186-190) - and the C++ test
   pins e8m0_half(127)=0.5, (128)=1.0, (1)=2^-127 (ref_fixture_test.cpp:158); kvalues_fp4
   (ggml-common.h:1156-1158, "e2m1 values (doubled)") == kvalues_mxfp4 (fixture.hpp:84-87) ==
   KVALUES_MXFP4 (gguf.py:183); the MXFP4 row layout (1 scale byte + 16 bytes, lo nibble first)
   matches block_mxfp4 (ggml-common.h:235-236) via mxfp4_from_codes/mxfp4_decode (gguf.py:193-206)
   and fixture.hpp:117-126.
7. **Name maps verified against the pinned converter.** nemochonk.py:51-54's suffix rule
   (.read_logit/.write_logit/.retention_logit/.A_log += ".weight"; .dt_bias/.router_biases +=
   ".bias") == test_fixtures.py:110-113's bridge == names.py's kind/orig pairing (suffix-less
   release names out, suffixed blk names in); the mtp_* table (nemochonk.py:144-147: mtp_linear /
   mtp_norm_e / mtp_norm_h / mtp_norm) == names.py:73-78 exactly - the report called these four
   "mirrored but uncheckable" via gguf-py, and they are in fact checkable against the converter and
   match; conv1d fusion (nemochonk.py:126-128, q/k/v conv1d -> one attention.conv1d.weight) ==
   names.py:42; the value grid mirrors nemochonk.py:150-166 (sigmoid reads, 2*sigmoid writes,
   diag(1 - max_forget*sigmoid(-x)) retention mixes, -exp(A_log), update-major k/v/beta reorder) ==
   tiny.py:38-59; the F32 rule (_tensor_requires_f32, base.py:1235-1268: ndim <= 1, *_norm.weight,
   FFN_GATE_INP, SSM_CONV1D, INDEXER_PROJ at :1264, non-.weight names; plus nemochonk.py's
   retention_logit.weight F32 force at :167-169) == names.py:86-87 _F32_KINDS + the tiny.py:67-68
   rule. llama.cpp's tn() convention (llama-arch.h:1013-1014; nemochonk.cpp:176
   `tn(LLM_TENSOR_FFN_EXP_PROBS_B, "bias", i)`) confirms the suffixed blk names are what the loader
   actually expects; gguf-py's mapping keys (tensor_mapping.py:3529, :3543) carry the suffix-less
   release names names.py emits.
8. **Name-map counts reproduce the report exactly.** nano: 1075 specs, 94 skipped (32 ssm_conv1d +
   29+29 fused experts + 4 mtp_* table entries), 981 checked - the report's "981/1075 checked,
   94 = fused conv1d/experts + mtp_* table"; test_orig_names_agree_with_llama_cpp_tensor_mapping
   passes (>900 checked, 0 mismatches).
9. **Geometry reproduces the plan's numbers.** test_nano_geometry_is_the_plans passes: 40 trunk +
   MTP, 32 GDP / 8 DSA / 28 MoE / 4 dense, sublayers to 71, trunk 95.19 B / experts 90.19 B / MTP
   3.30 B (the report's "nano() from params.json reproduces the plan's numbers"); the manifest's
   min_index_margin 0.00458 = the report's 4.6e-3 widest-margin pick (token_seed 20261259 =
   SEED+1+40 over 64 tries, goldens.py:158-169); the parse_pattern regex handles the bare-M / *E
   blocks correctly (traced by hand and by the round-trip tests).
10. **Licence (D-043).** The forbidden paths are absent from the tree and from this branch's
    history (src/nemochonk, tests/nemochonk, src/qwen4moe: no such files at HEAD;
    `git log HEAD -- src/qwen4moe` empty - qwen4moe exists only on origin/main's lineage, never
    touched by this branch). Provenance is verified as llama.cpp 3ea58b12 (MIT, scratch/) + the
    repo's own gguf reader (include/maya/artifact/gguf_reader.hpp, pre-existing, 0-line diff): the
    value grids and name maps match the MIT converter line for line (checks 6-7), which no Maya
    copy would. The new tools/nemochonk/ is this repo's own directory, created by this job.
11. **No env knobs, no outside paths, no secrets.** grep: zero SAGUARO_* reads/writes in the new
    code (the plan's CFG-2 rule); no absolute path outside the repo in any new file (goldens.py and
    the tests are ROOT-relative; test_fixtures.py's tempdirs are house practice - tools/calibrate_*.py
    use tempfile the same way - and were run with TMPDIR=scratch/tmp); no secrets (grep clean).
12. **No test weakened or inverted.** The diff adds tests only; no existing test file is touched;
    nothing went from "answered" to "refused/fails"; the assertions are strong (sha256 pins,
    byte-identical regeneration, exact index-set equality, per-seam rel bars).

## Plan conformance

Every numbered item PLAN-nc-n0-1.md requires, plus the N0.1 row of ref/PLAN-nemochonk.md it names as
binding (PLAN-nc-n0-1.md:3). No PLAN-UPDATE or RCA exists for this job.

| # | Required item | Status |
|---|---|---|
| 1 | N0.1 row: our own tiny-GGUF writer for both name maps (PLAN-nc-n0-1.md:3 -> ref/PLAN-nemochonk.md:312) | done - 396c16040b: tools/nemochonk/tiny.py (mx/f32 layouts, converter value grid), names.py (blk + orig maps); pinned by test_deterministic_bytes, test_name_maps_hold_the_same_bytes, test_orig_names_invert (python) and ref_fixture_test.cpp:136-154 (C++ byte checks); re-run green here |
| 2 | N0.1 row: golden logits / intermediates from llama.cpp 3ea58b12 on the tiny model | done - 396c16040b: tests/fixtures/nemochonk/{manifest.json, tiny-f32.llama.ncg, tiny-mx.llama.ncg}; regeneration verified byte-identical here (check 5); bars f32 1e-5 / mx 1e-2 met with margin (6.63e-07 / 6.26e-03) |
| 3 | N0.1 row: goldens on real-weight slices (layers 0-6: GDP, dense, the first DSA + MoE) | **missing** - the sole FIX-FIRST driver (F1). Harness done + tested end-to-end on tiny (goldens.py:261-313; test_slice_run_end_to_end re-run green); the goldens themselves absent: no NemoChonk GGUF on the box (verified in the worktree; REPORT-nc-n0-1.md:32-34 discloses with the exact commands). Fix = box action (place the GGUF, run the disclosed slice/run, commit the goldens) or a Ken plan amendment; no code change needed |
| 4 | LICENCE D-043: build ONLY from MIT sources; never read/copy/port Maya's src/nemochonk, tests/nemochonk, tools/nemochonk, src/qwen4moe (PLAN-nc-n0-1.md:7-9) | done - forbidden paths absent from the tree and this branch's history; provenance verified as llama.cpp 3ea58b12 (MIT) + the repo's own reader (checks 6-7, 10) |
| 5 | No Saguaro-made quants; support the published GGUFs as offered, no requantizing (PLAN-nc-n0-1.md:10-11) | done - no requantize code anywhere; the mx layout mirrors the published ggml-org MXFP4+BF16 (experts MXFP4, dense BF16, F32 where the converter keeps F32 - names.py:86-87 vs base.py:1235-1268); ref.py decodes F32/F16/BF16/MXFP4/Q8_0, IQ2_M/IQ3_S unsupported and disclosed (REPORT:36) |
| 6 | N0 = no runtime dependency, no GPU, no card time in this job (PLAN-nc-n0-1.md:12) | done - CPU-only library + fixtures; nothing links the runtime; every run here under CUDA_VISIBLE_DEVICES=; no GPU source added |
| 7 | CUDA/HIP sources must compile (nvcc sm_75 / HIP -fsyntax-only gfx1201) (PLAN-nc-n0-1.md:13) | done (vacuous) - this job adds no CUDA/HIP sources; the one C++ TU (ref_fixture_test.cpp) compiles clean, 0 warnings (scratch/nemochonk-rebuild.log) |
| 8 | Code under the family's library location (models/nemochonk), one CMake target, tests in ctest (PLAN-nc-n0-1.md:14-15) | done - models/nemochonk/ + one target nemochonk_ref (models/nemochonk/CMakeLists.txt:2-5); ctest nemochonk_fixtures + nemochonk_ref_test, label nemochonk (:11-18); both pass here (101/101). Nit N1 on the python3-conditional guard |
| 9 | No SAGUARO_* env knobs (CFG-2); minimal comments (PLAN-nc-n0-1.md:15) | done - grep clean over all new files; comments at house style |
| 10 | REPORT-nc-n0-1.md: what was built, tests run with results, what the card checks later must prove (PLAN-nc-n0-1.md:16) | done - 2a3216bac1; every numeric claim reproduced first-hand (checks 5, 8, 9); the "Not run" (F1's disclosure) and "Open" sections are accurate, including the git add -f note for models/nemochonk/ref/ (this worktree's exclude is empty; the file is tracked fine here) |
| 11 | Commit named paths only, plain message, no attribution lines, no push (PLAN-nc-n0-1.md:17) | done - 396c16040b: 18 in-scope files, plain message; 2a3216bac1: REPORT only; no trailers on any commit; no upstream. (cd37ab45c0 landed mid-review from the manager side - not a coder commit; disclosed, reviewed at I1) |

Rules checked: none touched - plans/arch-next/SPEC-saguaro.md is absent from this worktree (verified;
the house situation since the int-p3d and nemochonk-plan reviews); this job adds no runtime, engine
or spec-rule surface, and the plan's own binding rule with a testable seat (CFG-2, no SAGUARO_* env
knobs) was verified directly (check 11).

## GPU / card work owed to the manager

None from this job - it is CPU-only and no GPU test exists to defer (no CUDA/HIP sources, no engine,
nothing run with a card here). The follow-ups the report itself lists, all box/CPU actions:

- F1's fix: put the ggml-org MXFP4+BF16 GGUF (59.90 GB) on NVMe, then `goldens.py slice --blocks 7
  --mtp` (~11 GB) and `goldens.py run --tokens 512 --ref` / `--tokens 3072 --ref` (RAM 15-20 GB,
  minutes / 10-20 min), and commit the resulting goldens (REPORT-nc-n0-1.md:32-34).
- Read one community release-named GGUF header (~25 MB range read) before N0.2 relies on the orig
  name map - arch prefix, folded vs raw stream logits, fused conv1d/experts unverified
  (REPORT-nc-n0-1.md:34-36).
- N0.2 must read squared_relu_tanh_clamp_scale and num_householder from params.json, not inherit
  them from geometry_from_gguf (N2 above).

---

Process: REVIEW-RESULT.md is the only file written and committed (named-path add; it replaces the
base's int-p3d review copy per the house pattern); no code edited; no GPU, no engine, no
nvidia-smi; no path outside the worktree read, listed or written (the one /opt/llm/saguaro/.venv/bin/python
is the documented venv python); relative paths only; scratch/ for every log and temp output
(scratch/ctest-review.log, ctest-review2.log, test_fixtures-review.log, test_fixtures-review2.log,
nemochonk-rebuild.log, make-fresh.log, rep1/rep2.log, diff-modified.txt, tmp/golden-fresh/,
tmp/rep1.ncg, tmp/rep2.ncg); TMPDIR=scratch/tmp for the test runs; no cd, no cd .., no git stash, no
pkill -f/pgrep -f; no sub-agents; no questions asked; the plan-named tests run one at a time (ctest,
then test_fixtures.py - each twice: once at 2a3216bac1 and once at the moved HEAD cd37ab45c0);
tools/review_lint.py run on this file: OK; no Co-Authored-By / Claude-Session / Assisted-by lines.