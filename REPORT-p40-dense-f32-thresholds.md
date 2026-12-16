# REPORT-p40-dense-f32-thresholds

Plan: PLAN-p40-dense-f32-thresholds.md (issue #16's DENSE_F32 thresholds on sm_61, ref/issue-16-thresholds.md's
2 x P40 measurements). This report maps the plan's steps 1-3 to what changed, the tests run, and the GPU checks
owed to the manager. No GPU was touched: no CUDA/HIP test binary, no engine, no `nvidia-smi`; the two `.cu` files
were compile-checked only (nvcc 13.1 `-c`, scratch/p40-thresholds/, gitignored), and the CPU test ran under
/opt/llm/saguaro/.venv/bin/python.

## Step 1 - the thresholds (commit d24486e27d)

`dense_f32_min_t`'s kQwen4 branch (engines/qfn/src/prefill/gemm.cu:1087-1099) now carries the issue #16
measurement, where the route takes each Qwen4 shape from:

| shape | N x K | was | now |
|---|---|---|---|
| qkv / query | 8192 x 2048 | 256 | **640** (gemm.cu:1094) |
| gate | 4096 x 2048 | 512 | **768** (gemm.cu:1095) |
| out | 2048 x 4096 | 4096 | **8192** (gemm.cu:1096) |

The branch's comment records the why: the two routes agree bitwise above T 128 / 256 / 512 (the reporter's
test-only min_t=1 sweep over T 1..8192), the FP32 route loses below the new T (gate -16 % at 512, out -12 % at
768) and wins at 8192 on all three (+6 % to +13 %); the sign flips between neighbouring sizes (cuBLAS choosing
another kernel), so one minimum T cannot follow it - `SAGUARO_GEMM_AUTOTUNE`'s prompt buckets are the per-size
place (the reporter's suggestion, out of this plan's scope, open question 2).

Untouched, as the plan asks:

- Flash-Next's 2560-column branch (gemm.cu:1099-1101): issue #14's 256 / 512 / 4096 stand - issue #16 measured
  Qwen4's shapes only.
- The env overrides: `SAGUARO_DENSE_F32` (gemm.cu:1071-1081, `dense_f32_on()`'s cc 6.x gate), the
  `gemm_set_dense_f32` test hook (gemm.hpp:147) and `SAGUARO_SM61_DEFAULTS=0` (nv_defaults.cpp:85's row) all
  behave as before - the change is to the default table only.
- The autotune sweep's use of the table (gemm.cu:2015) reads `dense_f32_min_t` live; no value there to update.

`engines/qfn/src/prefill/gemm_f32_parity.cu` follows the table: its Qwen4 shape set's first-T values are now
640 / 768 / 8192 (gemm_f32_parity.cu:72-73), and its header's "not yet measured on a P40" note is spent
(gemm_f32_parity.cu:5-7). A sweep start below the route's threshold would test sizes where both arms are the
same FP16 call - a vacuous pass the threshold change would otherwise leave behind. One consequence to know on
the card: "qwen4 out" now covers a single T (8192 = its min_t = the test's TMAX), the only size where the route
takes that shape; the sizes below it are the FP16 call whatever the table says.

Compile checks (build only, nothing run): nvcc 13.1 `-std=c++20 -c` clean on both files, with and without
`-DSAGUARO_PRE75_BUILD=1` (the route's guard). This host has no CUDA 12.x, so the real sm_61 engine build is
the manager's (GPU list item 3).

## Step 2 - the test, the docs, the changelog (commit ad8b6a8513)

- **tools/test_dense_f32_thresholds.py** (new; the plan's CPU/source test - none existed for this table): it
  reads `dense_f32_min_t`'s body out of gemm.cu and evaluates the parsed rules, so a value moving without the
  measurement behind it fails here. Seven tests: the kQwen4 gate is exactly 640 / 768 / 8192 and nothing else;
  it refuses every other shape under Qwen4 geo; Flash-Next's branch keeps issue #14's values and refuses Qwen4's
  shapes; gemm_f32_parity's eight shapes carry the same first-T per shape as the table (both geo sets); the env
  overrides stay wired (`SAGUARO_DENSE_F32`'s getenv, the cc 6.x gate, the `gemm_set_dense_f32` hook).
  Negative control: the same parser reads the pre-change table (256 / 512 / 4096) out of HEAD~1's gemm.cu, which
  the new assertions fail.
- **docs/SETTINGS.md:2497** - the `SAGUARO_DENSE_F32` row's shape list now reads "Qwen4's 8192x2048 from T 640,
  4096x2048 from 768, 2048x4096 from 8192 - issue #16's 2 x P40 speed table, which also keeps the bitwise side;
  the Flash-Next shapes keep issue #14's 256 / 512 / 4096" (one line, as the plan asks). No other doc carries
  the Qwen4 values: DIVERGENCE.md item 14 and FEATURES.md name the route without its thresholds, and
  INKLING2-MINI.md:138's "from 512" is ik2's own route (src/ik2/ik2_pascal.cu), a different engine.
- **CHANGELOG.md:22-35** - the plan's bullet under a "### Saguaro 1.3.11 (unreleased)" heading. The heading did
  not exist in this tree (it is on 1.3.9; the 1.3.10 work is on sibling branches), so step 2 created it above
  the released 1.3.9 section, per the 1.3.8-unreleased precedent (c75989d8b0) and the 1.3.7-dev one (86ed5f00b7).
  No names in the bullet, as the plan asks.
- **VERSION** 1.3.9 -> 1.3.11-dev: serve/test_update.py's `test_version_file_is_the_changelog_s_release` pins
  the CHANGELOG's top heading to VERSION's release (VERSION.split("-")[0] == heading), so an unreleased 1.3.11
  heading requires the VERSION move - the 1.3.7-dev precedent's stated reason ("per the gate"). The plan names
  no VERSION change, so this is a decision, flagged here and in open question 1; the release owner's
  VERSION + CHANGELOG commit owns the final number.

## Step 3 - no GPU runs here

None performed, per the plan: Paul's P40 checks it at the batch with the PR #19/#20 card tests.

## Tests run (CPU only, one module at a time)

| module | command | result |
|---|---|---|
| tools.test_dense_f32_thresholds (the plan's named test) | `/opt/llm/saguaro/.venv/bin/python -m unittest tools.test_dense_f32_thresholds -v` | 7 tests, OK |
| nvcc syntax check, gemm.cu | `nvcc -std=c++20 -c` (+ `-DSAGUARO_PRE75_BUILD=1`) | clean, both ways |
| nvcc syntax check, gemm_f32_parity.cu | same | clean |
| VERSION/CHANGELOG pin (manual, the gate's own regex) | top heading 1.3.11 == VERSION 1.3.11-dev | ok |

serve.test_update was NOT run (the plan names no such module; the pin was verified by hand with the test's own
regex). No other test module was run.

## Files changed

- engines/qfn/src/prefill/gemm.cu (step 1)
- engines/qfn/src/prefill/gemm_f32_parity.cu (step 1)
- tools/test_dense_f32_thresholds.py (step 2, new)
- docs/SETTINGS.md (step 2)
- CHANGELOG.md (step 2)
- VERSION (step 2)
- REPORT-p40-dense-f32-thresholds.md (step 3, this file; force-added past the shared info/exclude's REPORT-*.md,
  the house way)

## GPU tests left to the manager

1. **gemm_f32_parity on the P40** (the bitwise gate before trusting the route on the box's cuBLAS):
   `build/gemm_f32_parity` (both sets) or `--qwen4` for the Qwen4 set alone; exit 0 required. The Qwen4 sweep
   now starts at the new first-T (640 / 768 / 8192); "qwen4 out" is one size (T 8192) by construction. The
   reporter's numbers are cuBLAS 12.8.5.5; the tree's bitwise claims belong to 12.4.5.8 / 12.0 - the box's run
   is the authority (open question 4).
2. **The engine read A/B at the batch** (with the PR #19/#20 card tests): a Qwen4 P40 start with the sm_61
   defaults (`SAGUARO_DENSE_F32=1`, the route's stderr line "prefill gemm: the dense projections' FP16 GEMMs run
   as cublasSgemm on FP32 copies" firing once), reads at 8K/32K and short-chunk sizes: the 8192 chunk should win
   (+6 % to +13 % per the reporter's table), the 512/768 losses gone, decode unchanged, greedy answers unchanged.
   `tools/card_tests/p40_sweep.sh --only SAGUARO_DENSE_F32=1` is the house tool; the reporter offered a real-read
   A/B (open question 5).
3. **The real pre-sm_75 build**: the engine on CUDA 12.x for sm_61 (this host has only nvcc 13.1, which refuses
   sm_61; the two changed files were syntax-checked with it only) - gemm.cu and gemm_f32_parity.cu compile in the
   real build, and gemm_f32_parity builds and runs.
4. Optional: the P100 (sm_60) smoke - the table is kQwen4-geo-wide and the route's gate is cc 6.x-wide, so a P100
   build takes the same values; nothing in issue #16 measured a P100.

## Open questions

1. **The 1.3.11 heading and VERSION**: the tree is on 1.3.9 and the 1.3.10 work lives on sibling branches, so
   step 2 created the "### Saguaro 1.3.11 (unreleased)" heading and moved VERSION to 1.3.11-dev to keep
   serve/test_update.py's pin green. If the integration branch already carries 1.3.10/1.3.11 headings, the merge
   will collide there and the release owner's VERSION + CHANGELOG commit settles the final number. The plan names
   no VERSION change - flagged as this run's one decision beyond the plan's letter.
2. **Per-size choice**: the reporter's `SAGUARO_GEMM_AUTOTUNE` suggestion (prompt buckets are 512 / 2048 only;
   adding 4096 and 8192 would cover the sizes this box runs) is out of this plan's scope and not done; the
   CHANGELOG bullet and the gemm.cu comment point at it as the follow-up.
3. **Autotune sweep and the new thresholds**: with min_t raised, the sweep (gemm.cu:2015) no longer offers the
   fp32 variant at T 512 (qkv, gate) or at any current prompt bucket (out, min_t 8192) - consistent with the
   route's own gate, but it means autotune cannot find an fp32 win at those buckets even if one existed; adding
   the 4096/8192 buckets (open question 2) would resolve it.
4. **cuBLAS versions**: the speed table is cuBLAS 12.8.5.5 power-capped (~850-1300 MHz); the bitwise claims in
   the tree belong to 12.4.5.8 (and 12.0 in DIVERGENCE.md). The box's `gemm_f32_parity` run (GPU list item 1) is
   the authority; if the P40 box runs another cuBLAS, re-run it before the thresholds are trusted there.
5. **End-to-end value unmeasured**: the reporter guesses "a few % of read speed at most" and has not run the
   engine A/B; the real-read A/B offer stands (GPU list item 2).
6. **The reporter's full-range bitwise sweep is not in the tree**: their min_t=1 hook over T 1..8192 was
   test-only; gemm_f32_parity checks from each shape's first T only (sizes below are the FP16 call on both arms,
   trivially equal). If broader bitwise coverage at the Qwen4 shapes is wanted, the hook would have to be
   productised - not done here.