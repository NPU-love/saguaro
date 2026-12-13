# REPORT-p40-dense-f32-default

**Plan:** `PLAN-p40-dense-f32-default.md` - GitHub issue #14 (ksanislo/saguaro): `SAGUARO_DENSE_F32=1` on Qwen4 / P40
is bitwise equal and reads +4-5 % (the reporter's numbers, 2x P40, UD-Q6_K). 1.3.8 work, code-only.
**Branch:** `saguaro/q1-p40-dense-f32-default` (base `cde67168cb`, 1.3.7-rc1).
**Commits:** `17e63fb5d3` (step 2, the parity test's Qwen4 shapes), this report. Step 3's row is prepared and
verified, NOT flipped - see the gate note below and open question 1.

## Step 1 - SAGUARO_DENSE_F32: what it is and what it changes

**The route** (`engines/qfn/src/prefill/gemm.cu`, pre-sm_75 CUDA builds only - `SAGUARO_PRE75_BUILD`, the sm_60/61/70
arch list the P40 box builds): in `Gemm::f16` (the FP16-operand GEMM, `cublasGemmEx` with `CUDA_R_16F` in,
`CUBLAS_COMPUTE_32F`), for the measured dense projection shapes at `T >= dense_f32_min_t(N, K)`, the product runs as
`cublasSgemm` on exact FP32 copies of the FP16 operands instead (gemm.cu:1048-1100 the gate, :1543-1581 the dispatch,
:1555-1556 the `min_t` gate, :1565-1566 the one stderr line the route says when it first takes). On a P40 with cuBLAS
12.4.5.8 the FP16-operand call gets cuBLAS's slow `maxwell_sgemm_fp16_64x64` for most chunk sizes (4.3-7.6 TFLOPS;
the 10240x2560 qkv drops 7.6 -> 4.3 TFLOPS at T 7041), while `cublasSgemm` (`maxwell_sgemm_128x64`) runs 8.4-9.8
TFLOPS for every T from 512 (gemm.cu:1049-1060). The copies are exact (FP16 -> FP32 widening); for the shapes and
sizes taken the two kernels add every output's products in the same order, so the result is bitwise the cuBLAS FP16
call's - a measurement of that library, not a guarantee of cuBLAS's (gemm.cu:1056-1062; the reporter's build is cuBLAS
12.8, DIVERGENCE.md's earlier P40 measurement cuBLAS 12.0, gemm.cu's own 12.4.5.8 - the bitwise property belongs to
whichever cuBLAS a build runs, which is why the parity test runs on the box). Below `min_t` cuBLAS switches one of
them to another kernel family and the bits differ, so small T keeps the FP16 call (gemm.cu:1056-1059).

**Which products reach it:** `Gemm::native` - the GGUF-quantised weight path - dequantises the weight to FP16 in the
scratch and calls `f16()` (gemm.cu:1768, :1772-1773), so UD-Q4_K_XL / UD-Q6_K's dense projections go through the
route's shapes. The expert gate/up/down FP16 products (prefill.cpp:6002, :6014) call `f16()` too but at shapes `min_t`
does not list, so they never take it. The BF16 pack-weight path is already FP32 on Pascal (`bf16_path() == 2`,
gemm.cu:1436-1475, `cublasSgemm` "bf16 on Pascal") and is untouched by the switch.

**The Qwen4 gate is already in the tree:** `dense_f32_min_t`'s `kQwen4` branch (gemm.cu:1088-1095, added `8571948b26`
2026-12-04 - verified an ancestor of the reporter's 1.3.6 `5e3df4a14f` and of HEAD): 8192x2048 (qkv and query) from
T 256, 4096x2048 (gate) from 512, 2048x4096 (out) from 4096 - the issue's three shapes exactly - each carrying the
"not yet measured on a P40 - run gemm_f32_parity before turning SAGUARO_DENSE_F32 on" note (gemm.cu:1089-1090). The
thresholds are "the same as Flash-Next's, not yet measured" - the measurement is the card batch below.

**The sm_61 table** (`nv_default_env()`'s `mj == 6 && mn == 1` entry, nv_defaults.cpp:69-79): holds `SAGUARO_PATTN_SM60`
only (issue #4, landed `236b2516e9`); off switch `SAGUARO_SM61_DEFAULTS=0`; a user-set switch wins over the table
(nv_defaults.cpp:87); the start-up line names what it set (:95-106). The table's join rule (nv_defaults.cpp:70-73):
"a switch joins only when it is faster on a P40 AND its greedy tokens equal the default's".

**Setup side:** `tools/qfn_fit.py:158` `PASCAL_ENV_QUANT = {"gsq-iq3_s": {"SAGUARO_DENSE_F32": "1"}}` - the setup
writes it on Pascal configs for GSQ IQ3_S only ("measured exact there", qfn_fit.py:153); `tools/test_qfn_fit.py:511-512`
pins that `ud-q4_k_xl` gets no `SAGUARO_DENSE_F32` from the setup. The engine's table is a separate layer: for a
Q4_K_XL config the setup writes nothing, so once the row lands the table's `1` applies on every sm_61 card whatever
the quant; an explicit `=0` in a config still opts out (:87). No test conflict (the pin is setup-side).

**The issue, verified and not trusted** (the plan's rule):

- Shapes: match `dense_f32_min_t`'s `kQwen4` branch exactly (above).
- "3218 sizes, all bitwise equal" - **suspect as described.** The tree's `gemm_f32_parity` had NO geo handling before
  step 2, and the route's gate reads `geo::kQwen4`: under the default (Flash-Next) geo, `dense_f32_min_t` returns 0
  for all three Qwen4 shapes, the FP32 arm never fires, and both arms are the same FP16 call - "all bitwise equal"
  then passes vacuously. A copy "changed to the Qwen4 shapes" (the report's words) is only meaningful if it also
  selected Qwen4 geo. The engine-level numbers (8K 1295 -> 1328, 32K 1433 -> 1511 tok/s, identical greedy answers)
  are independent of that - the engine loads with Qwen4 geo set (`geo::kQwen4` at load, generate.cpp:259,
  compiled_geo.hpp:51-53) - and stand as the reporter's measurements. The bitwise claim is pinned by step 2's test,
  which sets the geo per shape set, when the manager runs it on the card.
- "+4-5 %" - consistent with the switch's earlier P40 measurement on Flash-Next's shapes (reads +4.9 % at 10.5K,
  +1.9 % at 33.9K, docs/DIVERGENCE.md:600-601, citing ref/reports/REPORT-p40-batch.md - that file is NOT in this
  tree, `git log --all` finds no such path, so the figures are taken from DIVERGENCE.md's summary, not re-verified).
- The route exists only in pre-sm_75 builds: the P40's CUDA 12.x sm_61 build has it; a CUDA 13 / sm_75+ build never
  compiles it in (the `#if` is `SAGUARO_PRE75_BUILD`, gemm.cu:1543).

## Step 2 - gemm_f32_parity covers the Qwen4 shapes (commit `17e63fb5d3`)

`engines/qfn/src/prefill/gemm_f32_parity.cu` (+27/-11):

- A second shape set: the issue's three Qwen4 shapes with `dense_f32_min_t`'s kQwen4 thresholds - `qwen4 qkv`
  8192x2048 from T 256, `qwen4 gate` 4096x2048 from 512, `qwen4 out` 2048x4096 from 4096 (:69-72).
- Each shape set runs under its own geo: `strata::geo::select(qwen4)` per shape (:83-84), `select(false)` at the end.
  The vacuity trap (above) is documented at :64-66 - a set run under the wrong geo takes `min_t` 0 for every shape
  and the parity check would pass comparing the FP16 call with itself.
- `--qwen4` runs the Qwen4 set alone; the default runs both sets (Flash-Next's, then Qwen4's). The sweep
  (every 7th T to 8192 + the 7000-7100 and 6540-6570 windows + the powers-of-two neighbourhood), `--quick`,
  `--full`, `--bench` and the exit code are unchanged. The two windows were chosen for Flash-Next's 2560-column
  shapes (the T 7040/7041 kernel cliff; the K 2560 activation slice's first split); on the K 2048 shapes they are
  harmless extra sizes - that slice's first split is at T 8192 = TMAX, already in the set.
- The per-shape line and the summary print as before, so the card run's output names the three `qwen4 ...` shapes
  and their size counts.

Off-card verification: `nvcc 13.1.115 -std=c++20 -I engines/qfn/include -c` clean, rc 0, zero diagnostics
(`scratch/gemm_f32_parity.o`). The file has no arch-specific code, so the 13.1 compile covers the edit; the card
build is CUDA 12.x (13.x refuses sm_61) and is the manager's. The test is not a ctest (CMakeLists.txt:1448-1452:
"whether the two agree is a property of the cuBLAS build, which this checks") - it is run by hand on the card.

## Step 3 - the sm_61 row: prepared and verified, NOT flipped (the plan's gate)

The plan adds the row "ONLY behind the manager's card A/B" - and that A/B is the manager's post-run work (the plan's
header: "card A/B is the manager's on Paul's P40"; step 4 defines it, in the section below). A no-GPU run cannot
perform it, so the tree is not flipped: the row, the `nv_defaults_test` update and the CHANGELOG line are prepared
as a ready-to-apply patch, verified to build and pass, for the manager to land as ONE dedicated commit after the A/B
passes (or to order a follow-up run to land it). The house rule this follows: nv_defaults.cpp:70-73's join rule and
the MMQ_DIRECT precedent (`67a8dc05b7`: "the P40 (sm_61) default waits on its measured A/B - that table joins only
switches measured on a P40"). The reporter's issue #14 IS a P40 measurement and would arguably satisfy the rule
(the issue #4 precedent, `236b2516e9`, landed PATTN_SM60 on the reporter's own measurement) - but the plan gates on
the manager's A/B on Paul's single P40 with UD-Q4_K_XL (a different card count and quant), and the gate is explicit.
Open question 1 records the reading; if the manager meant "land it now", the patch below is one `patch -p1` + commit
away, and the row's own comment names the A/B as the go and the revert.

**Prepared change 1 - `engines/qfn/src/core/nv_defaults.cpp`** (the row; applies with `patch -p1`):

```diff
--- a/engines/qfn/src/core/nv_defaults.cpp
+++ b/engines/qfn/src/core/nv_defaults.cpp
@@ -76,6 +76,12 @@
             // issue #4, 2 x P40, Qwen4 Q8_0: reads +4.4 .. +5.8 % (2K - 41K), writing unchanged; bit for bit the
             // decode kernels' attention (qsa_pattn_parity), so the tokens are the same
             {"SAGUARO_PATTN_SM60", "1"},
+            // issue #14, 2 x P40, Qwen4 UD-Q6_K - the reporter's numbers: the dense projections' FP16 GEMMs as
+            // cublasSgemm on FP32 copies, 8K reads 1295 -> 1328, 32K 1433 -> 1511 tok/s (+4-5 %), identical greedy
+            // answers; bitwise the FP16 call at the taken sizes (the reporter's 3218; gemm_f32_parity's Qwen4 shapes
+            // pin it on the cuBLAS a build runs).  The manager's card A/B (Paul's P40, UD-Q4_K_XL) is the row's go:
+            // a failure drops this row, its own commit.
+            {"SAGUARO_DENSE_F32", "1"},
         };
     }
     return t;
```

**Prepared change 2 - `engines/qfn/src/core/nv_defaults_test.cpp`** (the test pins the two-row table):

```diff
--- a/engines/qfn/src/core/nv_defaults_test.cpp
+++ b/engines/qfn/src/core/nv_defaults_test.cpp
@@ -1,6 +1,6 @@
 // src/core/nv_defaults_test.cpp - the per-architecture exact-switch tables (nv_defaults.cpp): sm_75's is the default
-// since K1 (SAGUARO_SM75_STACK=0 turns it off), sm_61's is the empty scaffold the P40 sweep fills (its off switch is
-// SAGUARO_SM61_DEFAULTS=0).
+// since K1 (SAGUARO_SM75_STACK=0 turns it off), sm_61's holds the two measured Pascal rows (its off switch is
+// SAGUARO_SM61_DEFAULTS=0; tools/card_tests/p40_sweep.sh fills the rest).
 #include "strata/core/nv_defaults.hpp"
 
 #include <cstdio>
@@ -35,22 +35,24 @@
     check(strata::core::nv_default_env(7, 0).empty(), "sm_70 untouched by the sm_75 table");
     check(!strata::core::nv_default_env(8, 6).empty(), "sm_86 table unchanged");
 
-    // sm_61 (Tesla P40 / GTX 10): PATTN_SM60 (issue #4's measurement) and nothing else yet.  Its off switch
-    // SAGUARO_SM61_DEFAULTS=0 must be honoured, must not touch sm_60's table, and must not make 6.0 answer as 6.1.
+    // sm_61 (Tesla P40 / GTX 10): PATTN_SM60 (issue #4's measurement) and DENSE_F32 (issue #14's, the reporter's;
+    // the manager's card A/B is the row's go).  Its off switch SAGUARO_SM61_DEFAULTS=0 must be honoured, must not
+    // touch sm_60's table, and must not make 6.0 answer as 6.1.
     unsetenv("SAGUARO_SM61_DEFAULTS");
     unsetenv("SAGUARO_SM60_PERF");
     check(!strata::core::nv_default_env(6, 0).empty(), "sm_60 table unchanged");
-    check(strata::core::nv_default_env(6, 1).size() == 1 && has(strata::core::nv_default_env(6, 1), "SAGUARO_PATTN_SM60", "1"),
-          "sm_61 table: the Pascal prompt attention");
+    check(strata::core::nv_default_env(6, 1).size() == 2 && has(strata::core::nv_default_env(6, 1), "SAGUARO_PATTN_SM60", "1") &&
+              has(strata::core::nv_default_env(6, 1), "SAGUARO_DENSE_F32", "1"),
+          "sm_61 table: the Pascal prompt attention and the dense FP32 GEMMs");
     check(has(strata::core::nv_default_env(6, 0), "SAGUARO_PATTN_SM60", "1"), "sm_60 table: the Pascal prompt attention");
     setenv("SAGUARO_SM61_DEFAULTS", "0", 1);
     check(strata::core::nv_default_env(6, 1).empty(), "sm_61 table empty with SAGUARO_SM61_DEFAULTS=0");
     check(!strata::core::nv_default_env(6, 0).empty(), "SAGUARO_SM61_DEFAULTS=0 leaves the sm_60 table alone");
     setenv("SAGUARO_SM61_DEFAULTS", "1", 1);
-    check(strata::core::nv_default_env(6, 1).size() == 1, "sm_61 table back with SAGUARO_SM61_DEFAULTS=1");
+    check(strata::core::nv_default_env(6, 1).size() == 2, "sm_61 table back with SAGUARO_SM61_DEFAULTS=1");
     const auto t60 = strata::core::nv_default_env(6, 0);
     check(has(t60, "SAGUARO_ADAPT_NOWAIT", "1") && has(t60, "SAGUARO_GR_UP75", "1"),
-          "sm_60 keeps its own stack while sm_61 has only PATTN_SM60");
+          "sm_60 keeps its own stack while sm_61 has only its two Pascal rows");
     unsetenv("SAGUARO_SM61_DEFAULTS");
     std::printf(fails ? "nv_defaults_test: FAIL\n" : "nv_defaults_test: OK\n");
     return fails ? 1 : 0;
```

**Prepared change 3 - `CHANGELOG.md`**: a new `### Saguaro 1.3.8 (unreleased)` section above the 1.3.7 rc1 section
(the house pattern: `966beff95a` / `086712b04c` opened 1.3.6's the same way), one line:

```markdown
### Saguaro 1.3.8 (unreleased)

- **The Tesla P40's Qwen4 prompt reads get the dense projections' FP16 GEMMs on cuBLAS's FP32 kernel (issue #14;
  `SAGUARO_DENSE_F32=1` joins the sm_61 defaults table).** On a Pascal card cuBLAS answers the FP16-operand GEMM with
  its slow `maxwell_sgemm_fp16_64x64` for most chunk sizes; the switch runs the measured dense shapes - Qwen4's
  8192x2048, 4096x2048 and 2048x4096, from T 256 / 512 / 4096 - as `cublasSgemm` on exact FP32 copies of the FP16
  operands. The reporter measured it (2x Tesla P40, Qwen4 UD-Q6_K): 8K reads 1295 -> 1328 and 32K 1433 -> 1511 tok/s
  (+4-5 %), identical greedy answers. The equality belongs to the cuBLAS build, and `gemm_f32_parity` now covers the
  Qwen4 shapes to pin it on yours; `SAGUARO_SM61_DEFAULTS=0` or `SAGUARO_DENSE_F32=0` keeps the FP16 call.
```

**Verification of the prepared pair** (off-card, CPU only, one module at a time - `nv_defaults_test` is the plan's
named module; CPU-only by construction, CMakeLists.txt:1860-1862, no CUDA):

- Base (tree as committed): `g++ 14.2.0 -std=c++20 -Wall -Wextra -I engines/qfn/include` clean, `nv_defaults_test: OK`,
  rc 0 (`scratch/nv_defaults_test_base`).
- Prepared (row + test update): same flags, clean, `nv_defaults_test: OK`, rc 0 (`scratch/nv_defaults_test_prepared`,
  built from `scratch/p40-dense-f32/`).
- Both patches apply clean to the tree (`patch --dry-run -p1`, re-checked after the host move).
- The prepared copies and the patches live under `scratch/p40-dense-f32/` (git-ignored); the patch text above is
  committed, so it survives the scratch.

## Tests run and their results

| What | How | Result |
|---|---|---|
| `gemm_f32_parity.cu` (step 2) | `nvcc 13.1.115 -std=c++20 -c`, sm_61 not targetable here (CUDA 13 refuses it; the file is arch-free) | rc 0, zero diagnostics |
| `nv_defaults_test` base | `g++ -std=c++20 -Wall -Wextra`, run | OK, rc 0 |
| `nv_defaults_test` + prepared row | same | OK, rc 0 |
| step-3 patches | `patch --dry-run -p1` | apply clean |

No GPU touched: no engine, no card binary, no `nvidia-smi`, no CUDA/HIP test run. The engine build (CUDA 12.x,
sm_61) and every on-card run are the manager's (the list below).

## The exact card A/B for Paul's single P40 (the plan's step 4)

Host: Paul's P40 (sm_61), Qwen4-35B-A3B UD-Q4_K_XL, the box's CUDA 12.x sm_61 build (`CMAKE_CUDA_ARCHITECTURES`
naming 61 - the route is `SAGUARO_PRE75_BUILD`-only). The measured part of each arm is <= 5 min (an 8K read is ~6-8 s
and a 32K read ~22-30 s at the reporter's rates, plus three short greedy prompts); the model load is on top. The
reporter's figures are theirs (2x P40, Q6_K, cuBLAS 12.8) - do not expect the exact numbers on one card with Q4_K_XL.

**0. The bitwise gate first** (the equality belongs to the box's cuBLAS build - gemm.cu:1061-1062): build the engine
(CUDA 12.x, sm_61), then run `build/gemm_f32_parity` (default: both shape sets) or `build/gemm_f32_parity --qwen4`.
Expect exit 0, `gemm_f32_parity: N sizes, OK (bitwise)`, and the three `qwen4 ...` lines reading `0 with different
bits (bitwise equal)` (the default sweep is ~3,000+ sizes over the Qwen4 set; the reporter's copy measured 3218 -
the count depends on the sweep knobs). Optionally `--bench` for the per-shape timings. **Any size with different
bits: stop - the row does not land** (and gemm.cu's "not yet measured" note stands).

**1. The engine A/B.** Two ways; (a) is the house tool, (b) the reporter's own shape and the fastest:

(a) `tools/card_tests/p40_sweep.sh`, the switch named explicitly (its off arm sets 0 - the switch has no documented
    off value in the sweep's table, so it prints a NOTE and assumes 0, which is the documented off):

        CFG=<Paul's Qwen4 UD-Q4_K_XL config> PAIRS=1 CONTEXTS="0" \
            ./tools/card_tests/p40_sweep.sh --only SAGUARO_DENSE_F32=1
        CFG=<same config> PAIRS=1 CONTEXTS="0" READ_CTX=32768 \
            ./tools/card_tests/p40_sweep.sh --only SAGUARO_DENSE_F32=1

    The first gives the 8K prompt read (`READ_CTX` default 8192) + the greedy identity gate (three fixed prompts,
    the on arm's hash must equal the off arm's - the plan's "greedy equality"); the second the 32K read. `CONTEXTS="0"`
    drops the long decode so each run is load + the reads + three short prompts. The sweep interleaves the pair,
    samples every card's clock state (p40_gpu_state.py) and only compares same-state pairs, and prints its noise
    floor beside the delta - the night-1 lessons (two clock states made a +-4 % swing a "result"). Expect: identity
    IDENTICAL on every pair; the read delta positive and above the noise floor (the reporter: 8K +2.5 %, 32K +5.4 %).

(b) Manual: start the engine once per arm (`SAGUARO_DENSE_F32=0`, then `=1` in the server's env), send one fixed
    greedy ~8K-token prompt and one fixed ~32K-token prompt per arm, compare (i) the engine summary line's read
    figure (`prompt N tokens = ... read in ... ms (X tok/s)`) and (ii) the answer text byte-for-byte.

**2. Proof the route fired:** the on arm's engine log carries `prefill gemm: the dense projections' FP16 GEMMs run as
cublasSgemm on FP32 copies (SAGUARO_DENSE_F32=1; gemm_f32_parity checks the bits against this cuBLAS)`
(gemm.cu:1565-1566, once per server start); the off arm's log must not carry it. At 32K, the out projection
(2048x4096) takes the route only from T 4096 (`dense_f32_min_t`) - the read's chunking must reach that for the 32K
gain; if 8K gains and 32K does not, check `--prefill`'s chunk size before concluding anything about the switch.

**3. The decision:** identity hashes equal on every pair AND the reads faster (or equal, same-state pairs) -> land
the prepared step-3 patch as ONE commit (row + `nv_defaults_test` + CHANGELOG; the row's comment names the A/B as
the go). Any greedy difference -> the row does not land; report the first differing prompt and both hashes. A read
slower than the noise floor -> the row stays out (or waits for `--lock-clocks`/`--warm` re-measurement - the
sweep's own hint).

## GPU tests left to the manager

1. **The engine build**, CUDA 12.x, `CMAKE_CUDA_ARCHITECTURES` naming 61 (`SAGUARO_PRE75_BUILD`): the sm_61 build
   path; this box has CUDA 13.1, which refuses sm_61 (the parity file compiled clean under 13.1 - it is arch-free -
   but the card build is 12.x). Includes compiling `gemm_f32_parity.cu` as part of the target list.
2. **`gemm_f32_parity`** on the P40 (default and/or `--qwen4`; `--bench` optional): the Qwen4 bitwise gate - step 2's
   commit, the reporter's 3218-size claim pinned by our own test. Exit 0 required before the row lands.
3. **The card A/B** above: `p40_sweep.sh --only SAGUARO_DENSE_F32=1` with `READ_CTX=8192` then `32768`
   (`PAIRS=1 CONTEXTS="0"`), or the manual two-arm - greedy identity + 8K/32K read tok/s + the route's stderr line.
4. **After the row lands** (if the A/B passes): a P40 server start on the untouched config - the start-up line reads
   `saguaro: sm_61 (Pascal GP102): 2 exact speed switches on by default (SAGUARO_SM61_DEFAULTS=0 turns them off; ...):
   PATTN_SM60 DENSE_F32` (nv_defaults.cpp:95-106), the route's line fires on the first prompt, and `nv_defaults_test`
   via ctest in a CPU configure passes (the prepared test).
5. Optionally: the full `p40_sweep.sh` Qwen4 list night (the table's other candidates) - unrelated to this issue.

## Open questions

1. **The step-3 gate's reading.** This run read "ONLY behind the manager's card A/B" literally: the row waits for the
   manager's A/B (the section above), prepared and verified, not flipped. If the manager meant the row lands now on
   the strength of issue #14's own P40 measurement (the issue #4 precedent `236b2516e9` landed PATTN_SM60 on the
   reporter's measurement, and the issue's numbers do satisfy nv_defaults.cpp:70-73's join rule on their face), the
   prepared patch is one `patch -p1` + commit away - the row's comment already names the A/B as the go and the
   revert, and the commit is dedicated, so dropping it later is one `git revert`.
2. **Docs drift when the row lands** (not touched - the plan names nv_defaults.cpp, nv_defaults_test, CHANGELOG):
   `docs/DIVERGENCE.md:599` "`SAGUARO_DENSE_F32` stays opt-in, written only on GSQ IQ3_S" (true of the setup's
   `PASCAL_ENV_QUANT`, which stays IQ3_S-only; the engine's table would then cover every quant on sm_61 - the
   sentence needs a "the engine's sm_61 table since 1.3.8" clause), and `:602-603` "The P40 (sm_61) has no defaults
   table of its own yet" (pre-existing drift - PATTN_SM60 landed 12-05, the line was never updated).
   `docs/SETTINGS.md:2477` lists `SAGUARO_DENSE_F32` among the opt-in Pascal family and has no table row for it
   (PATTN_SM60's is at :2484) - a row is owed when the row lands.
3. **The setup's `PASCAL_ENV_QUANT` stays IQ3_S-only** (`tools/qfn_fit.py:158`): once the engine's table lands, the
   IQ3_S write is redundant on sm_61 (same value) and `test_qfn_fit.py:512`'s "(measured on IQ3_S only)" comment
   becomes half-stale (the engine would take the route on every sm_61 quant). A follow-up decision: widen
   `PASCAL_ENV_QUANT` to all Pascal quants, or leave the setup quiet and let the engine's table speak.
4. **cuBLAS versions:** the reporter's is 12.8 (CUDA 12.8, driver 580.196.07), DIVERGENCE.md's earlier P40
   measurement 12.0, gemm.cu's own 12.4.5.8. The bitwise property is per-build (gemm.cu:1061-1062: "run
   gemm_f32_parity with yours") - the box's own parity run (A/B step 0) is the authority, not any of the three.
5. **`ref/reports/REPORT-p40-batch.md`** (the prior P40 DENSE_F32 measurement DIVERGENCE.md:600-601 cites: +4.9 %
   10.5K / +1.9 % 33.9K, 5,201 sizes bitwise) is not in this tree and not in any ref's history - the figures are
   taken from DIVERGENCE.md's summary, not re-verified against the source report.
6. **The out projection's threshold:** 2048x4096 takes the route only from T 4096 (`dense_f32_min_t`), so a read's
   benefit depends on the prefill chunking reaching it; the reporter's +5 % at 32K says it does on their chunking.
   No action owed (the thresholds are the measured ones, gemm.cu:1082-1095) - recorded because the A/B's 32K number
   is the sensitive one (A/B step 2).

## Notes

Off-card only: no GPU, no engine, no card binary, no `nvidia-smi`. Stayed inside the worktree; scratch files (the
prepared copies, the two patches, the two test binaries, the parity object) under `scratch/` (git-ignored). Relative
paths only; no `cd`, no `git stash`, no `git add -A`; `nvcc` by its `/usr/local/cuda/bin` path (not on PATH here).
`serve/qfn_engine.py` untouched (no `serve/` change, no re-extraction owed). The PLAN was not committed (untracked);
this REPORT is force-added past the shared `info/exclude` (`REPORT-*.md`) the house way. No attribution lines.