# REPORT-port-q8v70-turing (1.3.8, shortlist-138 §3, #9434) - verdict: DOES NOT APPLY, nothing ported

Base: branch saguaro/q1-rel-137 at cde67168cb (the plan names v1.3.7-rc7; the tree's VERSION reads 1.3.7-rc1, tag
v1.3.7-rc1 at da6bf91c61, the slot-picture-saves range on top). Code-only run, no GPU touched, no sub-agents. The plan's stop rule fired: "audit our tree at the cited file:line first; if it does not apply,
say so in the report and stop." It does not apply. No file was changed; this report is the only commit.

## What the PR is

Niko1221/Strata PR #9434 (open, +13/-10): "[Engine] native_mmvq: STRATA_Q8_V70 also on Turing (sm_75)". It is NOT a new
kernel - it widens an existing opt-in switch (`STRATA_Q8_V70`, opt-in since 2026-11-22, first_commit 53f59c0640 in the
Strata repo) from Volta sm_70 to also accept Turing sm_75. The code half is +5/-5 in Strata's
`engine/src/kernels/cuda/native_mmvq.cu`: the `q8_v70_kernel` device guard admits `__CUDA_ARCH__ == 750` and `q8_v70_on()`
accepts compute capability 7.5 beside 7.0. The kernel itself is unchanged: dense Q8_0 GEMV of 2..4 columns with its block
loop unrolled, taken for ncols 2..4, `n_in` a multiple of 1024 (nit = n_in/1024 in 2..8) and an even `n_out`, not with
STRATA_TSUM, bitwise the default kernel. Claim: ~+2% decode with speculative verify windows on a Tesla T4 and a Quadro
RTX 6000, token ids unchanged. The rest is docs (NVIDIA_V100.md, OLDER_GPUS.md, SETTINGS.md) and a settings-register
entry - all Strata-repo artifacts.

## Audit of our tree

1. **The PR's subject does not exist here.** `q8_v70_kernel`, `q8_v70_on`, `STRATA_Q8_V70`: zero hits anywhere in the
   worktree (grep). Our counterpart file is `engines/qfn/src/kernels/cuda/native_mmvq.cu`; the plan's cited
   :2980-2988 is the `SAGUARO_SM75_Q8G` section, present as the ledger said. Porting "the PR" would mean first writing
   the whole base kernel (absent here) and then its widening - a new kernel, not a port of a 5-line diff.

2. **Our decode does run 2-4-column dense Q8_0 GEMVs** - the plan's audit question. The speculative verify window runs
   the dense projections as multi-column MMVQ with ncols = the window's rows (2..8): `mmvq_columns` / `native_mmvq`
   at `engines/qfn/src/core/verify.cpp:1320-1326,1745-1760,2882-2884`, the MTP draft projections at
   `src/core/mtp.cpp:1213-1346`, the heads at `src/core/dflash2.cpp:612-615` and `src/core/mtp.cpp:1518`. For a Q8_0
   pack (ggml type 8) every one of those lands in `native_q8_0_mmvq`
   (`engines/qfn/src/kernels/cuda/native_mmvq.cu:3342,3263-3270`).

3. **...but on sm_75 the default-on SAGUARO_SM75_Q8G kernel already takes them.** Dispatch order in
   `native_q8_0_mmvq` (:3263-3270): packed planes, then `q8g_mmvq` (SAGUARO_SM75_Q8G), then the default
   `small_mmvq`. `q8g_takes` (:3054-3058): ncols 2..8 (`MAX_NCOLS = 8`, :832), `g_multi_exact` (default on, :1160),
   `n_in % 32 == 0`, `n_out >= 2048` (`SAGUARO_SM75_Q8G_MIN_OUT`), shared-memory staging <= 48 KB. `q8g_on()`
   (:2997-3027): ON by default on a 7.5 card since K1 (`docs/DIVERGENCE.md` item 1; the live 4x T4 box also pins
   `SAGUARO_SM75_Q8G=1` via `tools/qfn_fit.py:131` T4_ENV), `=0` turns it off. Bitwise the default kernel (the comment
   at :2980-2983 and the `SAGUARO_SM75_Q8G_CHECK` machinery at :3036-3052; `mmvq_multi_parity.cpp:211-282` and
   `q8_gemv_bench.cpp --ab` are its on-card proofs). The pair path defers to it too (:3245).

4. **Shape-by-shape: the ported kernel would be dead code on every shape our decode makes.** The engine's Q8_0 dense
   shapes (`engines/qfn/src/kernels/q8_gemv_bench.cpp:31-36`, the same family as the IL class comment at
   `native_mmvq.cu:3395-3397` - keys 512, out 2560, gate 6144, qkv 10240, queries 12288, head 248K):

   | shape | n_out >= 2048 (Q8G takes, sm_75, default on) | upstream q8_v70 guard (n_in % 1024 == 0, nit 2..8, even n_out) |
   |---|---|---|
   | GDN qkv 2560->10240 | yes | n_in 2560: no |
   | GDN gate 2560->6144 | yes | no |
   | GDN/QSA out 6144->2560 (the PR's own measured shape) | yes (smem at 4 cols = 4*(6144+192*4) = 27,648 B <= 48 KB) | yes - but Q8G already took it |
   | QSA q 2560->12288 | yes | no |
   | QSA k/v 2560->512 | no (n_out < 2048) | no (n_in 2560 % 1024 != 0) |
   | HC down 10240->320 | no | no (nit = 10 > 8) |
   | HC up 320->10240 | yes | no (n_in 320) |
   | shared gate/up 2560->640 | no | no (n_in 2560) |
   | shared down 640->2560 | yes | no (n_in 640) |
   | head 2560->248320 | yes | no |

   The only region the upstream kernel covers that Q8G does not is `n_out < 2048` with ncols 2..4 - and of the three
   engine shapes below 2048, none passes the upstream guard (two have n_in 2560, one has nit 10). So on Turing a ported
   `q8_v70_kernel` would never fire on a call our engine actually makes: the +2% claim cannot manifest here. On Volta
   (sm_70, where V100s do run in our fleet - `CMakeLists.txt:305-306`) the base kernel was never in our tree either,
   and widening a switch to sm_75 is precisely what this PR does - the base's absence is out of this card's scope.

5. **Precedent agrees.** The last sm_75 Q8_0 dense kernel attempt was measured and rolled back: the Q8_0 dense row
   kernels of branch pr/qfn-q8rows-sm75 gave no measurable gain on the live T4 box and were rolled back
   (`docs/DIVERGENCE.md` item 16, ref/PERF-LEDGER.md:337-344,359-379). Q8G is the shipped, default-on, bitwise Q8_0
   Turing path; `SAGUARO_SM75_Q8G_ROWS=4` was likewise measured and not shipped (item 16).

6. **The PR's docs half does not apply**: `docs/NVIDIA_V100.md`, `docs/OLDER_GPUS.md` and
   `terminal/data/settings-register.json` do not exist in this tree, and `docs/SETTINGS.md` documents SAGUARO_ switches,
   not STRATA_. There is no switch here to document.

## Verdict

Does not apply. The workload the PR accelerates (2-4-column dense Q8_0 GEMVs of the verify window, e.g. 6144->2560) is
already served on every sm_75 card we have by the default-on, bitwise SAGUARO_SM75_Q8G kernel - the ledger's
ALREADY-HAVE classification of the Q8G half extends to the Q8_V70 half's benefit, and its literal code (a widening of a
kernel we do not have) has nothing to attach to. Porting it would add dead code. Stopped per the plan; nothing changed,
so no NOTICE credit is owed (no MIT code taken), and no default-off switch was needed.

## Files changed

- `REPORT-port-q8v70-turing.md` (this file) - the only commit. No source, build, doc or tool file touched.

## Tests run and results

- No module was touched, so the plan's "the touched module's tests" and the nvcc/hipcc `-fsyntax-only` checks have no
  subject; none run.
- `tools/check_non_linux.py` (the plan's named off-card check), run anyway as a baseline: rc 0 - "30 of 31 source(s)
  checked ... 1 skipped" (the skip is the pre-existing mtp.cpp ggml.h note).
- No GPU command of any kind was run; no CUDA/HIP binary was built or executed.

## Card tests for the manager (optional confirmation, <= 5 min each, on any T4/sm_75 box)

Nothing was ported, so no card test is required. If the manager wants on-card confirmation that the ALREADY-HAVE
classification holds (that Q8G takes the PR's own measured shape and is bitwise), the existing bench does it in one
command - no new code:

1. Build (on the card box, as usual): `cmake --build build --target q8_gemv_bench` (target at
   `engines/qfn/CMakeLists.txt:2730-2732`).
2. Run: `./build/q8_gemv_bench --cols 2,3,4 --ab`
   Expected: every shape with n_out >= 2048 (incl. "GDN/QSA out 6144->2560") shows arm B taking the Q8G kernel
   (no "(B = default kernel)" marker) with "bitwise equal" outputs; the three n_out < 2048 shapes show the marker;
   the final line "q8_gemv_bench: 0 shape/column count(s) differing" and rc 0.

## Open questions

- None for this card. If a future ledger item wants a Volta (sm_70) unrolled Q8_0 GEMV - the PR's *base* kernel, which
  our tree never had - that is a new-kernel port with its own bitwise audit (V100s run GLM/maya per CMakeLists.txt:305;
  whether their packs issue Q8_0 dense 2-4-column verify calls was not audited here), and it should be planned as such,
  not as "#9434".