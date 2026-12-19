VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT - nc-n0-2 (NemoChonk N0.2: GGUF loader + describe() + --describe JSON)

Read-only review of `git diff 16db01c3afc789de9333b71beee67760b140a1d2..HEAD` against
PLAN-nc-n0-2.md, REPORT-nc-n0-2.md and the refs the plan names (ref/PLAN-nemochonk.md sections
3/6/7, ref/DECISIONS-ken-nemochonk.md, ref/DECISIONS.md D-043). Scope note: the range carries the
already-reviewed N0.1 work (reviewed MERGE-WITH-NITS at 02cc38626, merged at 9229089d2; that tree is
unchanged here - `git diff 02cc38626..9229089d2` is empty), so the detailed audit below is of the N0.2
delta `9229089d2..HEAD`: work `869c169ed` + report `1d3ec9faf`, six files, +1762/-0, all additions.
Chain author Ken Sanislo throughout; no attribution trailers over the range; no upstream (no push);
working tree clean at review time.

## Verdict

MERGE-WITH-NITS. Every item the N0.2 row (ref/PLAN-nemochonk.md:313) and the plan's binding rules
require is done and tested; no correctness bug found; feature OFF unchanged by construction (the
delta is purely additive - serve/ include/ src/ engines/ are 0-line diffs, the generated
serve/qfn_engine.py untouched, no generator run owed); no test weakened (the two test files are pure
additions); D-043 and CFG-2 clean; no locks/threads/async, no stdout-interleaving surface. The two
N0.2 test modules pass at this HEAD CPU-only (nemochonk_loader_test 1616 checks 0 failures,
test_loader.py 12 OK), the N0.1 family tests still pass (nemochonk_fixtures, nemochonk_ref_test),
test_fixtures.py is 17 OK + 2 skipped, and the full ctest is 110/110 on a clean run. The numbers the
tests pin reproduce the plan's section 3/6 to the digit (95.19/90.19/3.30 B, 3.342 MB an expert,
9x528=4752 K/V + 9x132=1188 indexer = 6.23 GB at 1M, 31.7 MB GDP, decode 9.32/5.39/5.22/5.05 GB,
layout 55.6758 GiB). One nit (a stale CMake WARNING message) and three INFO notes below; nothing
blocks the merge and no code change is required.

## Findings by severity

**N1 (nit, CMake message - one line, no functional effect): the python3-absent WARNING names two of
the four tests it now gates.** models/nemochonk/CMakeLists.txt:35 still reads "nemochonk_fixtures and
nemochonk_ref_test are NOT registered", but the `if(MAYA_PYTHON3)` block (CMakeLists.txt:12-36) now
also registers nemochonk_loader_test (:26-29) and nemochonk_loader_py (:30-33), both of which vanish
on a box without python3. The gating itself is correct (all four are inside the block; the full ctest
registers and passes all four here); only the message text is stale. Comment/message-only fix for the
coder's next touch.

**I1 (INFO, test methodology - pre-existing, unrelated to N0.2): the documented relative TMPDIR is
fragile and aborted five base tests on the first full ctest run here.** With `TMPDIR=scratch/tmp`
(the report's own invocation, REPORT:63), the first `ctest --test-dir scratch/build` aborted
host_ram_test, lock_test, ds4_slots_test, exit_save_test and stdout_swap_test with
`temp_directory_path: No such file or directory [scratch/tmp]` (scratch/review-ctest-full.log:13-14
et al). Cause: ctest runs each test with cwd = the build dir, so the relative TMPDIR resolves to
`scratch/build/scratch/tmp`, which must already exist - this is the same fresh-build-dir quirk the
N0.1 FIX-REPORT and review documented, and it touches only base tests the additive N0.2 diff never
nears. A clean re-run is 110/110 (scratch/review-ctest-full2.log), and an absolute-TMPDIR run is
110/110 (scratch/review-ctest-abs.log); the five pass in isolation. No action for this job; future
N0 runs should pass an absolute TMPDIR (or pre-create the dir) so the gate is reproducible.

**I2 (INFO, expected behaviour worth a report line): describe() on a real file sizes each non-expert
tensor at that tensor's own quant, so its dense bytes come out slightly larger than the uniform
section 3/6 table the tests pin.** With `types` set (a real file; describe_main.cpp:73-74), describe()
uses `quant_for(types->at(blk)).bytes(n)` per tensor - the F32 norms / conv1d / gate at 4 B, F16 at
2 B (gguf_loader.hpp:645-650) - whereas the metadata-only path the nano_uniform test pins sizes every
non-expert tensor at `dense.bytes_per_element()` (gguf_loader.hpp:652). For an MXFP4+Q8_0 file the
F32/F16 leftovers add roughly 0.1-0.2 GB over the 4.46 GB uniform dense figure, so a real ggml-org
file's decode_total / layout_gib will sit a few tenths of a percent above the table's 5.39 GB /
51.24 GiB. This is correct (per-tensor is the accurate path) and the report's table is explicitly
"the numbers the tests pin" (REPORT:78), i.e. the uniform estimate - but a reader could take the table
as what a real file reproduces. One disclosure line in the report would close it; no code change.

**I3 (INFO, unexercised-on-real-file assumptions, disclosed by the report): the loader demands an
exact tensor-set match and takes the expert type from the first expert tensor.** load() throws on any
unexpected tensor and on any spec tensor it cannot find (gguf_loader.hpp:808-812), and the expert
quant is the type of the first expert tensor with no check that the rest agree (gguf_loader.hpp:834-835,
:897-911 strides both up and down by it). Both are right for uniform converter-produced publications
(the tiny fixture exercises the full path tensor-for-tensor) and the report discloses that no real
GGUF was loaded (REPORT:133-136) and defers the real-weight read to N1.7 / the card checks
(REPORT:99-114). The first real-file load may surface a spec-match refusal; that is a N1.7 import
concern, not an N0.2 defect.

**Note (the report is honest about the plan's own arithmetic).** Section 6 of ref/PLAN-nemochonk.md
heads "MXFP4+BF16 = 55.84 GiB" but its listed components (44.63 + 1.59 + 6.31 + 1.50 + 1.50 + 0.15)
sum to 55.68 GiB. The report flags this as a plan slip and pins the component sum (55.6758 GiB,
experts 44.625; REPORT:128-131), which is what the geometry produces and what the test asserts
(loader_test.cpp:283-284). Verified by hand against the plan's components - the report is correct.

## What was verified

**Correctness of the loader (read line by line).** Geometry rebuild from the three per-block arrays
(gguf_loader.hpp:265-288) mirrors tools/nemochonk/geometry.py's parse_pattern + gguf_metadata keys
(ssm.group_count -> gdp_qk_heads, ssm.state_size -> gdp_qk_dim, ssm.time_step_rank -> gdp_v_heads,
ssm.inner_size / time_step_rank -> gdp_v_dim, geometry.py:124-128); gdp_channels h*(d + r*(d+v))
(:138-140) equals geometry.py:51 (both 16896 for nano, 1408 for tiny - tested). The two name maps
(orig_table/orig_mtp/orig_global, :349-415) and specs() (:422-509) are a faithful mirror of
tools/nemochonk/names.py:32-84, :90-169 (every kind, shape and the F32 rule match); orig_name /
blk_from_orig (:511-560) invert correctly, including the MTP block (mtp_* + mtp_layers.0.* -> last
block) and the sublayer->block rule. Quant sizes checked against the tree's own ggml block table
(include/maya/artifact/gguf_reader.hpp:118-212) + the MXFP4 extension (:44-51, 32 elems / 17 bytes =
ggml block_mxfp4): MXFP4 3342336 B, IQ3_S 2703360 B (256/110), IQ2_S 2015232 B (256/82), IQ2_M
2162688 B (the 0.34375 B/weight estimate, the tree's own figure at include/maya/kernels/glmd_batch.hpp:95).
The expert-index stride (expert.bytes(latent*expert_hidden), :886-887) is one matrix per expert and
is half of describe()'s expert_bytes (which counts up+down, :626-627) - 3264 vs 6528 on tiny, both
tested - and the per-expert contiguity it assumes holds because the GGUF stores dim 0 fastest
(tools/nemochonk/gguf.py:41), putting the expert axis outermost; the dense byte-weighted vote
(:836-843) lands on Q8_0 for an MXFP4+Q8_0 file because the dense matrices dominate the F16/F32
leftovers by bytes. No integer overflow at nano scale (largest product ~8e8, sums ~5e10, int64).
Errors are std::runtime_error naming the key / tensor / id.

**Feature OFF unchanged by construction.** The N0.2 delta is six added files; the only pre-existing
file touched is models/nemochonk/CMakeLists.txt (+15, purely additive - the N0.1 lines are untouched,
verified by diff). serve/ include/ src/ engines/ are 0-line diffs over `9229089d2..HEAD`; the
generated serve/qfn_engine.py is untouched over the whole range (no generator run owed); the 99 base
ctest tests pass. No SAGUARO_* env knobs anywhere in the diff (CFG-2 grep clean; the MAYA_GLM_*
knob at glmd_batch.hpp:90 is pre-existing and unreferenced by the new code).

**Locks / threads / stdout.** The new C++ is single-threaded (header-only loader + a sequential CLI);
no std::thread / async / mutex / lock_guard / dup2 / freopen in the delta. test_loader.py drives the
CLI through subprocess.run(..., capture_output=True) (test_loader.py:25), so stdout and stderr are
captured separately - no line-interleaving surface. The CLI writes JSON to stdout and errors to
stderr in one process (describe_main.cpp:70-96).

**Generated file.** serve/qfn_engine.py: 0-line diff over the range; nothing in the delta is a
generator source, so no generator run is owed.

**Tests exercise the change.** nemochonk_loader_test (1616 checks) drives both name maps end to end
(tiny-mx.blk vs tiny-mx.orig byte-identical tensor-for-tensor, loader_test.cpp:143-175), the nano
geometry at the section 3/6 numbers for all five published layouts (:244-297), the refusals (wrong
architecture, unknown quant, tampered expert index, householder 4 / scale 8 / head_dim 48,
metadata-only index, :299-326) and the expert index build/verify/round-trip/tamper (:114-134).
test_loader.py (12) drives the nemochonk_describe CLI end to end - both maps through the CLI, the
nano numbers for every layout, the params.json overlay (good/bad/missing), the refusals, and the
expert index build+verify+tamper. Re-run here at this HEAD, CPU-only (CUDA_VISIBLE_DEVICES=,
absolute TMPDIR), logs under scratch/: nemochonk_loader_test 1616/0 (scratch/review-loadertest.log),
test_loader.py 12 OK (scratch/review-loaderpy.log), nemochonk_fixtures + nemochonk_ref_test pass
(scratch/review-fixtures.log, review-reftest.log), test_fixtures.py 17 OK + 2 skipped
(scratch/review-fixtures-py.log), full ctest 110/110 (scratch/review-ctest-abs.log); the loader TU
force-rebuilt with 0 warnings (scratch/review-build-n02.log). The two skipped test_fixtures legs are
the llama.cpp-checkout ones the report discloses (REPORT:74-75).

**D-043 / licence.** Provenance is llama.cpp 3ea58b12 (MIT) tensor names + the repo's own
include/maya/artifact/gguf_reader.hpp (0-line diff over the range). The forbidden Maya paths
(src/nemochonk, tests/nemochonk, src/qwen4moe) are absent from the tree and unreferenced by the new
code; tools/nemochonk/ is this repo's own directory (created in N0.1). No requantizing: the loader
reads and sizes tensor bytes as offered (the plan's "mix" requantize is N1.7's setup job).

**No paths outside the repo, no secrets.** No absolute path outside the repo in the new code (the
GGUF and params.json paths come from argv); no api-key/secret/password/private-key patterns in the
delta.

## Plan conformance

| # | Item (source) | Status |
|---|---|---|
| 1 | Loader + describe() + --describe JSON (ref/PLAN-nemochonk.md:313) | done - gguf_loader.hpp load()/describe()/to_json() + the nemochonk_describe CLI (869c169ed) |
| 2 | Both GGUF name maps (blk.* + the release's safetensors names), mixed refused (same row) | done - orig_table/orig_mtp/orig_global + blk_from_orig; mixed refused at load() (gguf_loader.hpp:795); tiny-mx.blk vs tiny-mx.orig byte-identical tensor-for-tensor (loader_test.cpp:143-175) |
| 3 | MXFP4 / BF16 / Q8_0 / IQ3_S / IQ2_M (same row) | done - quant_for covers all five; IQ2_M is the plan's 2.75-bit estimate (glmd_batch.hpp:95); nano_uniform tests all five layouts (loader_test.cpp:281-297) |
| 4 | Sidecar expert index (same row) | done - build_expert_index / to_text / from_text / verify; contiguity + bounds + tamper reject + round-trip tested (loader_test.cpp:114-134, test_loader.py:180-193) |
| 5 | Numbers equal section 3/6, a test (same row; PLAN-nc-n0-2.md:3) | done - nano_uniform pins 95.19/90.19/3.30 B, 3.342 MB expert, 9x528=4752, 9x132=1188, 6.23 GB, 31.7 MB GDP, decode 9.32/5.39/5.22/5.05, layout 55.6758 GiB; all reconcile with ref/PLAN-nemochonk.md:121-169, :259 by hand |
| 6 | LICENCE D-043: MIT sources only, never read the Maya paths (PLAN-nc-n0-2.md:7-9) | done - provenance llama.cpp 3ea58b12 (MIT) + the repo's own gguf_reader.hpp (0-line diff); src/nemochonk, tests/nemochonk, src/qwen4moe absent from the tree and unreferenced |
| 7 | No Saguaro-made quants; published GGUFs as offered, no requantizing (PLAN-nc-n0-2.md:10-11) | done - the loader reads and sizes tensor bytes as-is; no requantize path in the delta |
| 8 | N0 = CPU only, no runtime dependency, no GPU/card time (PLAN-nc-n0-2.md:12) | done - header-only, CPU-only; every test here ran CPU-only with CUDA_VISIBLE_DEVICES=; no card surface |
| 9 | CUDA/HIP sources compile (PLAN-nc-n0-2.md:13) | n/a - the job adds no CUDA/HIP sources (all .hpp/.cpp/.py/.txt); the rule binds only if such sources are added |
| 10 | Code under the family's library location, one CMake target (PLAN-nc-n0-2.md:14) | done - models/nemochonk/loader/ + target nemochonk_describe (models/nemochonk/CMakeLists.txt:9) |
| 11 | Tests in ctest (PLAN-nc-n0-2.md:14) | done - nemochonk_loader_test + nemochonk_loader_py registered (CMakeLists.txt:26-33); full ctest 110/110 on a clean run |
| 12 | No SAGUARO_* env knobs (CFG-2, PLAN-nc-n0-2.md:15) | done - grep clean over the delta (0 hits) |
| 13 | Minimal comments (PLAN-nc-n0-2.md:15) | done - comments are short and load-bearing |
| 14 | REPORT: what was built, tests run with results, what the card checks later must prove (PLAN-nc-n0-2.md:16) | done - REPORT-nc-n0-2.md covers all three (built :9-59, tests :61-92, card checks :94-114) |
| 15 | Commit named paths only, plain message, no attribution, no push (PLAN-nc-n0-2.md:17) | done - 869c169ed (work) + 1d3ec9faf (report), named paths only, no trailers, no upstream |
| 16 | MANAGER NOTE: Q8_0 dense is the primary real-weight path; the vote must land on Q8_0 (PLAN-nc-n0-2.md:19-22) | done - dense type detected by a byte-weighted vote over the non-expert tensors (the Q8_0 matrices dominate); test_mxfp4_q8 covers MXFP4+Q8_0 (decode 5.39, layout 51.24, loader_test.cpp:285-287); the real-file vote is a card-check item (no real file on the box), disclosed REPORT:106-108 |
| 17 | NC BAR (PLAN-nc-n0-2.md:24-27) | n/a - the NC BAR is N0.1's parity-seam bar (ref.Model.forward(force=...), the goldens); a loader job adds no compute seam. The loader's own bar (name-map byte-identity + the section 3/6 number tests) is met (1616 checks + 12 CLI tests) |
| 18 | N0.1 review's N2: read num_householder / squared_relu_tanh_clamp_scale from params.json, not hardcoded (401b112c10 N2) | done - read_params_json + the --params overlay + validate_geometry (rejects != 3 / != 16, gguf_loader.hpp:292-307); test_params_overlay valid/invalid/absent-key green (test_loader.py:139-154) |

No item is open; nothing was passed over by the coder.

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md is absent from this worktree; the job
adds no runtime/engine/spec surface; the plan's own CFG-2 and D-043 rules were verified directly by
grep and by the tree/history check above).

## GPU work owed to the manager

None from this job: it is CPU-only by design (N0), no GPU tests exist to hand over, and nothing in
this review ran a GPU binary, the engine, or nvidia-smi. The report's own card-check list stands
(REPORT:94-114: the expert-index offsets on a real publication, the MXFP4 block geometry vs the
kernel decode, the detected layout landing on Q8_0 for the ggml-org shape, the two validated
constants, the int8 K/V rule) - those arrive with the kernel jobs (N0.3-N0.10) and the N1 gates. The
box/CPU follow-ups are N1's report-disclosed items (no real GGUF on the box; the real-weight read is
N1.7) plus the two notes above for the coder's next touch (N1's CMake message, I2's report line).

## Process

REVIEW-RESULT.md is the only file written and committed (named-path add, replacing the N0.1 review's
copy per the house pattern); no code edited; relative paths only (the one /opt/llm path is the
documented venv python, not used here); no cd, no git stash, no pkill -f/pgrep -f; no sub-agents; no
questions asked; no Co-Authored-By / Claude-Session / Assisted-by lines. tools/review_lint.py: OK.