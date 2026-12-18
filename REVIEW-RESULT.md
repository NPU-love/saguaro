VERDICT: FIX-FIRST

# REVIEW-RESULT - nc-n0-1 re-review (NemoChonk N0.1: reference + fixtures; after the fix run)

Read-only review of `git diff 16db01c3afc789de9333b71beee67760b140a1d2..HEAD` (6 commits, 21 files,
+2904/-199) against PLAN-nc-n0-1.md, REPORT-nc-n0-1.md and the coder's FIX-REPORT.md. This is a
re-review: the previous review (401b112c10) returned FIX-FIRST on one driver, F1 (the real-weight
slice goldens); since then the coder's fix run landed bec076246d (the N1 CMake WARNING) and
21f659fdae (FIX-REPORT.md, the disposition of every prior finding). Chain: base `16db01c3af`
(int-p3d review) -> work `396c16040b` -> report `2a3216bac1` -> manager-side gguf.py reader fix
`cd37ab45c0` -> prior review `401b112c10` -> N1 fix `bec076246d` -> FIX-REPORT `21f659fdae`. Every
commit cited exists; author Ken Sanislo throughout; no attribution trailers (Co-Authored-By /
Claude-Session / Assisted-by) over the range (git trailers empty on all six); no upstream (no push);
the working tree was clean at review time. Everything below was re-verified first-hand at the moved
HEAD, not carried over from the prior review.

## Verdict

FIX-FIRST. One item the plan's binding row requires is still not done, and the coder's fix run
defers it: the N0.1 row (ref/PLAN-nemochonk.md:312, reached via PLAN-nc-n0-1.md:3) asks for "golden
logits / intermediates from llama.cpp 3ea58b12 on the tiny model **and on real-weight slices (layers
0-6: GDP, dense, the first DSA + MoE)**". The tiny-model goldens are done and re-verified
byte-identical here; the real-weight slice goldens do not exist (F1 below). The brief's binding
conformance clause is explicit - a required item missing or deferred by the coder is FIX-FIRST,
whatever the reason given - and FIX-REPORT.md:9-33 defers F1 as "not fixable in-worktree: no
NemoChonk GGUF on the box", handed back to the manager with the disclosed commands. So this cannot be
MERGE / MERGE-WITH-NITS. The fix remains a box action or a Ken plan amendment, not a code change:
(a) put the published NemoChonk GGUF on NVMe, run the disclosed `goldens.py slice --blocks 7 --mtp`
+ `goldens.py run --tokens 512 --ref` / `--tokens 3072 --ref`, and commit the resulting goldens; or
(b) Ken amends the N0.1 row to move the real-weight goldens to a follow-up job. The prior review's
N1 is fixed and verified here (bec076246d); N2's deferral to N0.2 is accepted with reasons; no
correctness bug was found, every load-bearing claim of the report and of the FIX-REPORT reproduced
first-hand, feature-OFF unchanged by construction, the generated-file rule trivially satisfied, no
test weakened.

## Findings by severity

**FIX-FIRST driver:**

**F1. The real-weight slice goldens - the N0.1 row's second deliverable - still do not exist, and
the fix run defers them (FIX-REPORT.md:9-33).** Re-verified at this HEAD: no NemoChonk GGUF or
safetensors exists anywhere in the worktree (the only .gguf outside scratch/ is the unrelated
data/glm5-synth.gguf, 11.7 MB, another job's fixture; scratch/ holds only the tiny test GGUFs), and
tests/fixtures/nemochonk/ holds only the tiny artifacts (manifest.json, tiny-f32.llama.ncg,
tiny-mx.llama.ncg). The slice harness is built and its end-to-end test on the tiny model passes here
(tools/nemochonk/goldens.py:261-289 slice_model, :292-313 run, :326-336 the subcommands;
tools/nemochonk/test_fixtures.py:201-210 test_slice_run_end_to_end - re-run green, including the
llama.cpp leg). The disclosure is accurate (REPORT-nc-n0-1.md:32-34, "Not run: real-weight slice
goldens - no NemoChonk GGUF on the box", with the exact commands and the ~11 GB slice / 15-20 GB RAM
figures). The deferral is honest and the reason is real - the 59.90 GB model file is not on the
machine and this review/fix run is confined to the worktree - but the brief's clause admits no
exception: deferred is FIX-FIRST. Disposition stands with the manager: run the disclosed commands
once the GGUF is on NVMe and commit the goldens, or have Ken re-scope the row. The harness itself
needs no change (cd37ab45c0, tools/nemochonk/gguf.py:67-68, already hardened the real 4-dim-shape
read path; re-verified a no-op on tiny/nano below).

**One flag inside F1's hand-back, confirmed accurate and load-bearing for the manager**
(FIX-REPORT.md:43-48): REPORT-nc-n0-1.md:33 calls the file to place the "ggml-org MXFP4+BF16 GGUF
(59.90 GB)", but the plan's own MANAGER NOTE (PLAN-nc-n0-1.md:19-22, from the published GGUF
headers) says ggml-org's MXFP4 file is MXFP4 experts + **Q8_0 dense** - NOT BF16 dense - and that
the BF16-dense file is unsloth UD-Q8_K_XL (58.0 GB), with Q8_0 dense the primary real-weight path.
The 59.90 GB figure matches neither publication; ref/DECISIONS-ken-nemochonk.md:10 repeats the
"MXFP4+BF16" label, so the conflict spans the report, the decisions file and the MANAGER NOTE. The
coder was right to flag rather than silently pick: whoever places the file must confirm which
publication it is. The harness copes with either - ref.py/gguf.py decode both Q8_0 and BF16 dense
(tools/nemochonk/gguf.py:238-243; REPORT:36) - so the disclosed commands work with whichever file
the manager confirms.

**Fixed since the prior review:**

**N1 (prior nit) - FIXED, bec076246d, verified.** models/nemochonk/CMakeLists.txt:19-20 adds the
`else()` branch with `message(WARNING "nemochonk: python3 not found - nemochonk_fixtures and
nemochonk_ref_test are NOT registered")`, mirroring the house precedent for an unregistered test
(CMakeLists.txt:2862-2868, the expert-parity "NOT registered" STATUS). The family's two ctest tests
no longer vanish silently on a box without python3. Verified: the change is the minimal one the
prior review offered, ctest semantics are untouched, and at this HEAD both nemochonk tests are
registered and pass (check 4). The `add_subdirectory(models/nemochonk)` placement outside
MAYA_BUILD_TESTS (CMakeLists.txt:2909-2910) was left as-is on the prior review's own judgment
(harmless - the target is INTERFACE, nothing compiles in non-test builds); accepted.

**Deferred, accepted:**

**N2 (prior nit) - not changed; the deferral to N0.2 is accepted (FIX-REPORT.md:91-103).**
tools/nemochonk/ref.py:44 hardcodes `squared_relu_tanh_clamp_scale: 16.0` and :49
`num_householder: 3` in geometry_from_gguf. Re-verified: neither constant is carried in a GGUF, the
real params.json is not in the worktree (find: none), the plan's own model facts fix both (scale 16
at ref/PLAN-nemochonk.md:194, the 3-update step at :314), NANO_PARAMS pins them for nano
(tools/nemochonk/geometry.py:161-175), and from_params rejects any other value
(geometry.py:77-78) - so N0.1 has nothing to read and the goldens harness stays untouched. Carried
as an N0.2 requirement (the loader must read both from params.json, not inherit them from
geometry_from_gguf); it is already in the follow-up list below.

**INFO:**

**I1. cd37ab45c0 (manager-side, 2 lines) re-verified sound at this HEAD.** tools/nemochonk/gguf.py:67-68
drops trailing 1 dims while ndim > 1 (the converters pad shapes to 4 dims; without it ref.rows
reads a real expert tensor as one row). Re-verified a no-op on the committed fixtures: recounted over
both name maps - zero tiny or nano specs have a trailing 1 dim in GGUF order - and the sha256-pinned
regeneration plus the byte-identical fresh make (check 5) pass with the change in. It is not in the
coder's two commits and not in the report (the report predates it); disclosed as branch movement, as
before. The inherent GGUF ambiguity (a genuine slowest-dim-1 tensor is indistinguishable from
padding) hits no NemoChonk tensor.

**I2. Not re-run here (not plan-named modules; disclosed).** The full tools suite (the report's
"3204: 4F + 2E, within the base's known set"), check_env_ban, and a from-scratch cmake+ninja step
count (the report's "210/210, 0 warnings"). The build dir at this HEAD is current (`ninja -C
scratch/build -n`: no work to do) and the nemochonk TU's test passes (check 4); the prior review
rebuilt the TU from scratch with 0 warnings. The FIX-REPORT's own verification logs are present
(scratch/ctest-fix-n1.log, ctest-fix-n1-2.log, cmake-fix-n1*.log, ninja-fix-n1.log) and its scratch
hygiene claim checks out (the cfg-nopy/cfg-nopy2/cfgtest configure dirs are gone, the logs kept).

**I3. The FIX-REPORT's ctest "first run: 5 aborts" story is consistent.** Those five (host_ram_test,
lock_test, ds4_slots_test, exit_save_test, stdout_swap_test) hit the pre-existing fresh-build-dir
quirk (std::filesystem::temp_directory_path ENOENT while the build-local scratch/tmp did not yet
exist). At this HEAD that directory exists and my ctest run was clean - 101/101, no aborts (check 4)
- so the quirk is environmental and unrelated to the diff, as claimed.

## Verification performed (CPU only; CUDA_VISIBLE_DEVICES= and TMPDIR=scratch/tmp; logs under scratch/)

1. **Hygiene.** Chain, authorship, trailers, upstream, clean tree as header; the diff touches exactly
   21 paths, all in scope (tools/nemochonk, models/nemochonk, tests/fixtures/nemochonk, CMakeLists.txt,
   .gitignore, the three reports/reviews); the only modified (not added) files are .gitignore (+1),
   CMakeLists.txt (+5) and REVIEW-RESULT.md (the review file itself, replaced per the house pattern).
2. **Feature OFF unchanged.** serve/qfn_engine.py, engines/qfn/serve/server.py, include/, src/,
   engines/ all 0-line diffs (`git diff --stat ... -- serve/ include/ src/ engines/` empty) - the
   generated-file rule is trivially satisfied (the generated file is untouched; no generator run is
   owed) and nothing runtime-facing changed. The 99 base ctest tests still pass at this HEAD
   (101/101 = 99 base + the 2 nemochonk tests); the .gitignore change is a negation re-include
   (:38) and the CMake change is additive.
3. **Locks / threads / stdout.** No mutex, thread, async or multiprocessing anywhere in the new code
   (grep clean; the only "thread" hits are llama.cpp's own --threads argument, set sequentially).
   llama_ref.cpp drives one context at a time, sequentially (tools/nemochonk/llama_ref.cpp:131-168);
   goldens.py runs its subprocesses sequentially (goldens.py:64-75); tests print only through
   unittest; llama_ref writes its NCG1 file and touches stdout never, stderr only on failure - no
   interleaving surface.
4. **Tests really exercise the change - re-run one at a time at this HEAD.** The plan names ctest
   (PLAN-nc-n0-1.md:15): `ctest --test-dir scratch/build` -> **101/101 passed, 0 failed**
   (scratch/ctest-rereview.log), including nemochonk_fixtures (regenerates the tiny GGUFs + goldens
   through `goldens.py check`, sha256-pinned against the manifest, and re-runs ref.py against the
   committed llama.cpp seams within the bars) and nemochonk_ref_test (FIXTURES_REQUIRED ordering;
   decodes the GGUFs with fixture.hpp, re-derives the head and block-0 read, checks attn_q, expert
   slices, both name maps byte-identical, and the rounding helpers - ref_fixture_test.cpp:53-163).
   The report's own module, tools/nemochonk/test_fixtures.py, run because its 16-test claim had to
   be re-verified first-hand: **16/16 OK**, all 16 ran including the two llama.cpp-dependent ones
   (test_orig_names_agree_with_llama_cpp_tensor_mapping, test_slice_run_end_to_end - neither
   skipped; scratch/test_fixtures-rereview.log).
5. **Golden provenance - the strongest check, redone at this HEAD.** A fresh
   `goldens.py make --out scratch/tmp/golden-rereview` (new llama.cpp runs against the scratch
   checkout, which `git rev-parse` confirms is exactly the pinned 3ea58b123c87a5a9f414fd9cd7476092655e6b8f,
   + ref.py + canon) reproduced the committed tiny-f32.llama.ncg, tiny-mx.llama.ncg and
   manifest.json **byte-identically** (`cmp`: IDENTICAL x3); worst rel f32 6.63e-07 (bar 1e-5) and
   mx 6.26e-03 (bar 1e-2) - the report's "f32 worst 6.6e-7 / mx worst 6.3e-3" and the manifest to
   the digit; mx logits_ub1 4.14e-3 = the report's "one ubatch 4.1e-3" batch-shape floor; manifest
   seeds reproduce (weight_seed 20261218 = SEED, token_seed 20261259 = SEED+1+40 over 64 tries,
   min_index_margin 4.58e-3 = the report's 4.6e-3 widest-margin pick). Byte-identical reruns also
   confirm the report's "llama.cpp bitwise repeatable".
6. **Conversions bit-exact against the pinned llama.cpp 3ea58b12 (scratch/, MIT), re-read here.**
   ggml_compute_fp32_to_bf16 (ggml-impl.h:726-739: NaN -> (u>>16)|64, else RNE add) ==
   fixture.hpp:36-41 == gguf.py:170-174; quantize_row_q8_0_ref (ggml-quants.c:273-297: amax of
   |v|, d = amax/127, id = d ? 1/d : 0 from the f32 d, y.d = FP32_TO_FP16(d), qs = roundf(x*id)) ==
   round_q8_0 (fixture.hpp:89-96, quantize-then-dequantize with dh = f16(d)) and q8_0_encode
   (gguf.py:211-221; its `trunc(x*id + copysign(0.5, x*id))` is roundf's round-away-from-zero over
   the reachable range, the f16-stored d matching y.d); ggml_e8m0_to_fp32_half (ggml-impl.h:532-547:
   x<2 -> 0x00200000<<x, else (x-1)<<23 = 2^(x-128)) == e8m0_half (fixture.hpp:78-83, gguf.py:188-192)
   and pinned by ref_fixture_test.cpp:158; kvalues_fp4 (ggml-common.h:1156-1159, "e2m1 values
   (doubled)", `#define kvalues_mxfp4 kvalues_fp4`) == both kvalues tables (fixture.hpp:84-87,
   gguf.py:185); the MXFP4 row layout (block_mxfp4: 1 E8M0 byte + 16 packed bytes, ggml-common.h:233-236;
   dequantize_row_mxfp4: lo nibble -> element j, hi -> j+16, ggml-quants.c:572-591) ==
   mxfp4_from_codes/mxfp4_decode (gguf.py:195-208) == fixture.hpp:117-126, round-tripped by
   test_mxfp4_codes_round_trip.
7. **Name maps verified against the pinned converter and gguf-py, re-read here.** The suffix rule
   (conversion/nemochonk.py:51-54: .read_logit/.write_logit/.retention_logit/.A_log += ".weight";
   .dt_bias/.router_biases += ".bias") == the test bridge (test_fixtures.py:110-113) == names.py's
   kind pairing; the mtp_* table (nemochonk.py:144-148: mtp_linear / mtp_norm_e / mtp_norm_h /
   mtp_norm) == names.py:73-78 exactly - the report's four "mirrored but uncheckable" entries are
   checkable against the converter and match; conv1d fusion (nemochonk.py:126-128: q/k/v conv1d ->
   one attention.conv1d.weight, k/v reorder-updates) == names.py:42 (the fused tensor is skipped by
   the gguf-py test, test_fixtures.py:100-102); the value grid (sigmoid reads, 2*sigmoid writes,
   diag(1 - max_forget*sigmoid(-x)) retention, -exp(A_log), update-major k/v/beta reorder,
   nemochonk.py:150-166) == tiny.py:38-59; the F32 rule (base.py:1235-1268 _tensor_requires_f32:
   ndim <= 1, *_norm.weight, FFN_GATE_INP, SSM_CONV1D, INDEXER_PROJ at :1264, non-.weight names;
   plus nemochonk.py:167-169's retention force) == names.py:86-87 _F32_KINDS + the tiny.py:101-102
   rule; the blk naming convention is what the loader expects (llama-arch.h:1013-1014's tn() doc,
   llama-arch.cpp:611 "blk.%d.exp_probs_b", nemochonk.cpp:176); the release names match gguf-py's
   NEMOCHONK map (tensor_mapping.py:3516-3543) and the shared Mistral rows, exercised by
   test_orig_names_agree_with_llama_cpp_tensor_mapping (>900 checked, 0 mismatches - green here).
8. **Name-map counts and geometry reproduce the report exactly.** Recounted at this HEAD: nano has
   1075 specs, 94 skipped (32 ssm_conv1d + 29+29 fused expert tensors over the 28 trunk + 1 MTP MoE
   blocks + the 4 mtp_* table entries), 981 checked - the report's "981/1075 checked, 94 = fused
   conv1d/experts + mtp_* table"; test_nano_geometry_is_the_plans green: 40 trunk + MTP, 32 GDP /
   8 DSA / 28 MoE / 4 dense, sublayers to 71, trunk 95.19 B / experts 90.19 B / MTP 3.30 B, and
   blocks 0-6 = GDP+dense, GDP+dense, GDP, DSA+MoE, GDP+MoE, GDP+MoE, GDP - covering the plan's
   "layers 0-6: GDP, dense, the first DSA + MoE" slice.
9. **Licence (D-043).** The forbidden paths are absent from the tree and from this branch's history
   (src/nemochonk, tests/nemochonk, src/qwen4moe: no such files at HEAD; `git log HEAD --` over
   them empty). tools/nemochonk/ is this repo's own new directory (absent from the base tree,
   created by 396c16040b). Provenance is the pinned llama.cpp 3ea58b12 (MIT, scratch/, checkout
   confirmed at the exact commit) + the repo's own gguf reader (include/maya/artifact/gguf_reader.hpp,
   pre-existing, 0-line diff): the value grids and name maps match the MIT converter line for line
   (checks 6-7), which no Maya copy would.
10. **No env knobs, no outside paths, no secrets.** grep: zero SAGUARO_* reads/writes in the new
    code (the plan's CFG-2 rule, PLAN-nc-n0-1.md:15); no absolute path outside the repo in any new
    file; no secrets (grep clean). The tests' tempdirs are house practice and were run under
    TMPDIR=scratch/tmp.
11. **No test weakened or inverted.** The diff adds test files only - no existing test file is
    modified (git diff --name-status: the only M entries are .gitignore, CMakeLists.txt and the
    review file itself); nothing went from "answered" to "refused/fails"; the assertions are strong
    (sha256 pins, byte-identical regeneration, exact index-set equality, per-seam rel bars).
12. **FIX-REPORT.md claims checked first-hand.** F1 still missing (check above); N1 fixed and
    registered (check 4); N2's deferral reasons hold (no params.json in the worktree, plan facts pin
    16/3, from_params rejects others); the scratch hygiene and log claims (I2/I3); the MANAGER NOTE
    label conflict is real and accurately stated (F1's flag). No overstatement found.

## Plan conformance

Every numbered item PLAN-nc-n0-1.md requires, plus the N0.1 row of ref/PLAN-nemochonk.md it names as
binding (PLAN-nc-n0-1.md:3) and the DECISIONS-ken-nemochonk.md answers it names. No PLAN-UPDATE or
RCA exists for this job (none in the tree or the diff).

| # | Required item | Status |
|---|---|---|
| 1 | N0.1 row: our own tiny-GGUF writer for both name maps (PLAN-nc-n0-1.md:3 -> ref/PLAN-nemochonk.md:312) | done - 396c16040b: tools/nemochonk/tiny.py (mx/f32 layouts, converter value grid), names.py (blk + orig maps); pinned by test_deterministic_bytes, test_name_maps_hold_the_same_bytes, test_orig_names_invert (python) and ref_fixture_test.cpp:136-154 (C++ byte checks); re-run green here |
| 2 | N0.1 row: golden logits / intermediates from llama.cpp 3ea58b12 on the tiny model | done - 396c16040b: tests/fixtures/nemochonk/{manifest.json, tiny-f32.llama.ncg, tiny-mx.llama.ncg}; fresh regeneration verified byte-identical at this HEAD (check 5); bars f32 1e-5 / mx 1e-2 met with margin (6.63e-07 / 6.26e-03) |
| 3 | N0.1 row: goldens on real-weight slices (layers 0-6: GDP, dense, the first DSA + MoE) | **missing** - the sole FIX-FIRST driver (F1), deferred by the coder to the manager (FIX-REPORT.md:9-33; the brief's clause makes deferred FIX-FIRST whatever the reason). Harness done + tested end-to-end on tiny (goldens.py:261-313; test_slice_run_end_to_end re-run green here); the goldens themselves absent: no NemoChonk GGUF on the box (re-verified in the worktree). Fix = box action (place the GGUF - confirming which publication per the MANAGER NOTE conflict, F1's flag - run the disclosed slice/run, commit the goldens) or a Ken plan amendment; no code change needed |
| 4 | LICENCE D-043: build ONLY from MIT sources; never read/copy/port Maya's src/nemochonk, tests/nemochonk, tools/nemochonk, src/qwen4moe (PLAN-nc-n0-1.md:7-9) | done - forbidden paths absent from the tree and this branch's history; provenance verified as llama.cpp 3ea58b12 (MIT, exact-commit checkout) + the repo's own reader (checks 6-7, 9) |
| 5 | No Saguaro-made quants; support the published GGUFs as offered, no requantizing (PLAN-nc-n0-1.md:10-11) | done - no requantize code anywhere; the mx layout mirrors the published expert/dense split (experts MXFP4, dense BF16 or Q8_0 per the MANAGER NOTE; names.py:86-87 vs base.py:1235-1268); ref.py decodes F32/F16/BF16/MXFP4/Q8_0, IQ2_M/IQ3_S unsupported and disclosed (REPORT:36) |
| 6 | N0 = no runtime dependency, no GPU, no card time in this job (PLAN-nc-n0-1.md:12) | done - CPU-only library + fixtures; nothing links the runtime; every run here under CUDA_VISIBLE_DEVICES=; no GPU source added |
| 7 | CUDA/HIP sources must compile (nvcc sm_75 / HIP -fsyntax-only gfx1201) (PLAN-nc-n0-1.md:13) | done (vacuous) - this job adds no CUDA/HIP sources; the one C++ TU (ref_fixture_test.cpp) is built in scratch/build and its test passes at this HEAD (check 4) |
| 8 | Code under the family's library location (models/nemochonk), one CMake target, tests in ctest (PLAN-nc-n0-1.md:14-15) | done - models/nemochonk/ + one target nemochonk_ref (models/nemochonk/CMakeLists.txt:2-5); ctest nemochonk_fixtures + nemochonk_ref_test, label nemochonk (:11-18); both pass here (101/101). The prior N1 (tests vanish silently without python3) is fixed at bec076246d (:19-20) |
| 9 | No SAGUARO_* env knobs (CFG-2); minimal comments (PLAN-nc-n0-1.md:15) | done - grep clean over all new files; comments at house style |
| 10 | REPORT-nc-n0-1.md: what was built, tests run with results, what the card checks later must prove (PLAN-nc-n0-1.md:16) | done - 2a3216bac1; every numeric claim reproduced first-hand (checks 5, 8); the "Not run" (F1's disclosure) and "Open" sections are accurate, including the git add -f note for models/nemochonk/ref/ (this worktree's info/exclude is empty; the file is tracked fine here) |
| 11 | Commit named paths only, plain message, no attribution lines, no push (PLAN-nc-n0-1.md:17) | done - 396c16040b: 18 in-scope files; 2a3216bac1: REPORT only; bec076246d: the 2-line CMake fix; 21f659fdae: FIX-REPORT.md only; no trailers on any commit; no upstream. (cd37ab45c0 and 401b112c10 landed manager-side - not coder commits; disclosed, reviewed at I1 / header) |

Rules checked: none touched - plans/arch-next/SPEC-saguaro.md is absent from this worktree (verified;
the house situation since the int-p3d and nemochonk-plan reviews); this job adds no runtime, engine
or spec-rule surface, and the plan's own binding rule with a testable seat (CFG-2, no SAGUARO_* env
knobs) was verified directly (check 10).

## GPU / card work owed to the manager

None from this job - it is CPU-only and no GPU test exists to defer (no CUDA/HIP sources, no engine,
nothing run with a card here; this review ran no GPU binary either). The follow-ups, all box/CPU
actions:

- F1's fix: put the published NemoChonk GGUF on NVMe - **confirming which publication first** (the
  MANAGER NOTE conflict: ggml-org's file is Q8_0 dense per PLAN-nc-n0-1.md:19-22 vs the report's
  "MXFP4+BF16 (59.90 GB)" label; the BF16-dense file is unsloth UD-Q8_K_XL, 58.0 GB), then
  `goldens.py slice --blocks 7 --mtp` (~11 GB) and `goldens.py run --tokens 512 --ref` /
  `--tokens 3072 --ref` (RAM 15-20 GB, minutes / 10-20 min), and commit the resulting goldens
  (REPORT-nc-n0-1.md:32-34; FIX-REPORT.md:35-48).
- Read one community release-named GGUF header (~25 MB range read) before N0.2 relies on the orig
  name map - arch prefix, folded vs raw stream logits, fused conv1d/experts unverified
  (REPORT-nc-n0-1.md:34-36).
- N0.2 must read squared_relu_tanh_clamp_scale and num_householder from params.json, not inherit
  them from geometry_from_gguf (N2 above).

---

Process: REVIEW-RESULT.md is the only file written and committed (named-path add; it replaces the
prior review's copy per the house pattern); no code edited; no GPU, no engine, no nvidia-smi, no
CUDA/HIP binary; no path outside the worktree read, listed or written (the venv python was not
needed; system python3 + the worktree's scratch/ carried everything); relative paths only; scratch/
for every log and temp output (scratch/ctest-rereview.log, test_fixtures-rereview.log,
make-fresh-rereview.log, golden-rereview/); TMPDIR=scratch/tmp for the test runs; no cd, no cd ..,
no git stash, no pkill -f/pgrep -f; no sub-agents; no questions asked; the plan-named test module
(ctest) and the report's test module (test_fixtures.py) run one at a time, each once at this HEAD;
tools/review_lint.py run on this file before committing; no Co-Authored-By / Claude-Session /
Assisted-by lines.