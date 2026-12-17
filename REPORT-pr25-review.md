# REPORT - pr25-review: review + port of PR #25 (the grouped expert kernel with fewer waits on memory) onto release/1.3.x (v1.3.10)

Branch `saguaro/q1-pr25-review` = PR #25's head as sent (`81e52a2cc5`, "Pascal: the grouped expert kernel with fewer
waits on memory", on `d252157ace` = v1.3.10 = the tip of `release/1.3.x`). Net change vs v1.3.10: **+296 lines in 5
files, exactly the PR's diff** (verified against `ref/pr-25.diff`: the only difference is git's hunk-header context
labels, `scratch/pr25-diffcmp.txt`). The PR is LLM-written (its own warning: "I do not have the skills to confirm or
refute what it says about the code"). No GPU was run; none can be (this box: no GPU use allowed, no CUDA 12.x - the
sm_61 compile is the manager's). The AMD build could not be checked either (no hipcc here).

The PR: on top of #16's `SAGUARO_SM61_EXPERT_GRP` grouped expert kernel, three new kernels (`expert_p40.cuh`) read
the expert weights straight into registers instead of staging 16 rows to shared memory, for Q5_K gate/up, Q6_K
gate/up and Q6_K down; up to 4 tokens of an expert share one weight read. Claims: decode +3.4 % UD-Q6_K, ~+1 %
UD-Q4_K_XL, 0 % Q8_0 on 2x P40, and the SAME output (24/24 greedy answers identical). Switch `SAGUARO_P40_EXPERT`,
on by default on sm_61.

## 1. Merge onto release/1.3.x, and #19-#23

**release/1.3.x**: `remotes/saguaro/release/1.3.x` = `d252157ace` = v1.3.10; the PR head is exactly 1 commit ahead
(`git rev-list --count` both ways: 1 / 0) - the merge is a clean fast-forward, no conflicts possible
(`git merge-tree --write-tree` rc 0). The branch already IS the merged state; nothing to commit.

**#19-#23** (`saguaro/q1-pr19-base` .. `pr23-base`): all five sit on `29b4387f77` (v1.3.9), i.e. BEFORE #16 - none
of them contains `expert_p40.cuh`, `sm61_expert_grp.cuh` or `iq_kernels.cu` (the dispatch call sites,
`iq_kernels.cu:5033` launch_gu / `:5127` launch_down). So there is **no overlap and no conflict in expert_p40.cuh or
the dispatch** with any of them: merging #25 into any of the five adds the whole #16 + #25 file set from one side.
`git merge-tree --write-tree` against each:

| base | result |
|---|---|
| #20 (`502b9a22f1`), #22 (`9807126d83`), #23 (`b6b8340228`) | clean |
| #19 (`146849d230`) | conflict in `docs/SETTINGS.md` only - one hunk of the switch table: #19's base (1.3.9) carries the OLD `SAGUARO_Q8_ONE_COPY` row plus its new SAGUARO_HC_P40 / SAGUARO_QKV_PACKED rows, while #25's side (1.3.10) carries the UPDATED `SAGUARO_Q8_ONE_COPY` row; #25's own SAGUARO_P40_EXPERT row auto-merges. Resolution: the 1.3.10 Q8_ONE_COPY row + #19's two rows. `serve/env_switches.py` and `tools/test_repeatable_switches.py` AUTO-merge. |
| #21 (`8c7766928b`) | conflicts in `serve/env_switches.py` + `tools/test_repeatable_switches.py` - the same sorted-list insertion point: #21 adds `"SAGUARO_P40_SHGATE"`, #25 adds `"SAGUARO_P40_EXPERT"` (resolution: both lines, EXPERT before SHGATE). `docs/SETTINGS.md` auto-merges. |

The PR's claim ("With #19 and #21 the conflicts are only in the lists of switches") holds in substance; the file
split differs slightly from its parenthetical (it names all three files for both PRs).

Semantic check beyond the text: #21 (the MoE entry of a decode window in one launch, `router_p40.cuh`) is the
closest neighbour - its new path produces the same plan arrays / expert q8_1 image the expert kernels consume; it
changes no layout field (`NativeExpertLayout`), no `down_off`, no expert-cache stride, and touches none of the
files above. #19/#22 (hyper-connection / Q8_0 mmvq), #20 (attention), #23 (GDN) do not touch the expert path.

## 2. "Same bits" from the code: the new kernels vs #16's `sm61_grp_kernel`

Coverage first (`expert_p40.cuh:270-291`): the new kernels take only **Q5_K gate/up (T=13, GU), Q6_K gate/up
(T=14, GU) and Q6_K down (T=14, !GU)**; every other type (Q4_K, Q8_0, Q5_K down, ...) returns false and keeps
`sm61_grp_kernel` - matching the PR's "the other types keep it" and its 0 % Q8_0. The launch head is
`sm61_expert_grp.cuh:253`, inside `sm61_grp_launch`, after the shape guards (`:251`), the cc gate and the
`down_off % 16` check (`:252`).

Per output element (row r, token e), both sides:

- **Piece decomposition identical.** #16 walks k = t, t+W, ... (`sm61_expert_grp.cuh:79`); the new kernels walk
  it = 0..IT-1 with the same k = it*W + t mapping: Q5_K GU kb = it*2+(t>>3), p = (t>>1)&3, q = t&1
  (`expert_p40.cuh:24,51` vs `sm61_expert_grp.cuh:79-80,131,153`); Q6_K GU h0 = it*32+(t&8)+t+(t&4) folds to
  (kb*8+4h+c)*2+q with kb = it*2+(t>>3) (`expert_p40.cuh:202,226,239` vs `:80,84-87`); Q6_K down
  h0 = it*16+t+(t&4) = (kb*8+4h+c)*2+q, kb = it (`expert_p40.cuh:133,164` vs `:84-87`). Same pieces per lane
  (IT = NB*8/W: 4 GU / 2 down), same lane->row map (W = 16 GU / 8 down as #16's `:254`).
- **Same weight bytes.** Q5_K: same qs/qh offsets - `(uint4*)(b+48)+2p+q`, `(uint4*)(b+16)+q`
  (`expert_p40.cuh:9-10`) = #16's `b->qs)[2*p+q]`, `b->qh)[q]` (`sm61_expert_grp.cuh:154`); same nibble assembly
  expressions (`expert_p40.cuh:55-59` vs `sm61_expert_grp.cuh:161-165`). Q6_K: #16 extracts the four words at the
  piece address with 64-bit shifts (`sm61_expert_grp.cuh:93-99`); the PR's `p40_q6_raw`+`p40_q6_take`
  (`expert_p40.cuh:93-106`) extract the same four words for every even address - **verified on CPU**:
  `scratch/q6k_extract_check.cpp`, 192M comparisons over all even alignments x piece offsets, 0 mismatches. Same
  nibble assembly (`expert_p40.cuh:233-237,158-162` vs `sm61_expert_grp.cuh:100-101`); same scale byte
  (192+8h+2c+q, [0] and [4]) and same d at +208 (`expert_p40.cuh:110-112` vs `sm61_expert_grp.cuh:105-106`).
- **Same int8 products, same order.** The dp4a chain runs j = 0..3 on both sides - #16 sequential
  (`sm61_expert_grp.cuh:100-101,163-164`), the PR nested (`expert_p40.cuh:72-73,245-246,170-171`) - the same
  accumulation order, and int32 is exact regardless; the activation bytes are staged by identical code
  (`expert_p40.cuh:34-42,210-218,137-145` vs `sm61_expert_grp.cuh:68-75`, same `ent[]`/e indexing, same
  `__low2float(ds)`, same `s_b` dp4a chain). Q6_K's -32 offset: `a0 -= s_b<<5` on both sides
  (`expert_p40.cuh:172-173,247-248` vs `sm61_expert_grp.cuh:103-104`).
- **Same scale/min values.** The PR decodes `k_scale_min` from registers (`expert_p40.cuh:60-66`) instead of
  calling it (`sm61_expert_grp.cuh:166-167`, `iq_kernels.cu:394-404`). **Verified on CPU**:
  `scratch/q5k_decode_check.cpp`, 8M random 12-byte scale arrays x p = 0..3 - all four extracted values
  (sc0, sc1, mn0, mn1) equal `k_scale_min`'s exactly, every case. (The 16-bit masks `0x3f3f`/`0xc0c0`/`0x0f0f`
  drop the odd-uint16 halves the `>> jm` shift brings down; an initial hand-analysis suspected contamination - the
  CPU check refuted it.)
- **Same FP32 additions.** Identical expression trees: Q5_K
  `dm.x*(d0*(a0*sc0)+d1*(a1*sc1)) - dm.y*(d0*(sb0*mn0)+d1*(sb1*mn1))` (`expert_p40.cuh:75` vs
  `sm61_expert_grp.cuh:170-171`); Q6_K `d*(s_d0*(a0*sc0)+s_d1*(a1*sc4))` (`expert_p40.cuh:174,249` vs
  `sm61_expert_grp.cuh:106-107`); same `dm` bits (`c.h.x` = the block's `dm`, `expert_p40.cuh:65`). Same
  accumulation order (ascending it = ascending k), same zero init.
- **Same reduction and store.** `__shfl_xor_sync` butterfly o = W/2..1 on both sides (W = 16 GU / 8 down:
  `expert_p40.cuh:83-84,181-182,257-258` vs `sm61_expert_grp.cuh:174-175`); same store indices
  (`expert_p40.cuh:85,183,259` vs `sm61_expert_grp.cuh:176-179`).

**Verdict: no reordering anywhere - the "bitwise `sm61_grp_kernel`" claim holds per output element from the code**,
with three caveats:

- **(a) Contraction coupling.** The trees are textually isomorphic, so nvcc's FMA-contraction choice applies the
  same to both - the same argument the tree already uses for its bitwise pairs. Ultimate confirmation is the card
  check (section 4), which the PR reports as passed (24/24 identical answers).
- **(b) The alignment insurance is gone.** `sm61_grp_kernel` checks each group's base at run time and copies
  byte-at-a-time when unaligned (`sm61_expert_grp.cuh:58-65`); the new kernels do not (the PR says so: they rely on
  the expert cache's 256-byte slot stride - `expert_cache.hpp:151`, `expert_cache.cpp:587-589`, verified - and on
  the launch's `down_off % 16` check - `sm61_expert_grp.cuh:252`). Sound for every placement this tree has (all
  256-aligned, `cudaMalloc`-backed), but a future unaligned placement would FAULT the Q5_K kernel (its `uint4`
  `__ldg`, `expert_p40.cuh:8-10`, needs 16-byte alignment) or SILENTLY read wrong words in the Q6_K kernels (odd
  base: `p40_q6_take`'s shift drops the `al&1` bit, `expert_p40.cuh:99`) instead of falling back. Robustness
  regression, low practical risk - flagged, not blocking.
- **(c) Consequence for the in-tree parity test.** `sm61_expert_grp_parity`'s check arm has an unaligned-base case
  ("fb-1B", `sm61_expert_grp_parity.cpp:393-416`: type 13/13, zero blobs, the first group's base +1, run against
  the aligned run) that exists to exercise #16's byte-at-a-time fallback. With `SAGUARO_P40_EXPERT` on (the
  default) on a P40, that case reaches `p40_gu_q5_kernel` with base+1 -> misaligned `uint4` load -> fault; the
  check arm dies at the case's first `ck(cudaStreamSynchronize)`. The PR does not touch the test and lists no GPU
  test among its passing ones, so this is untested by the author. **Must be resolved before the parity test can run
  on a P40**: either run fb-1B in a process with `SAGUARO_P40_EXPERT=0` (the switch is read once per process,
  `expert_p40.cuh:266-269`, so it cannot be toggled mid-run), or drop/rework the case - the covered types no longer
  have a fallback to exercise. On a T4 (dev class 3) the p40 line is skipped and the case passes as before.

## 3. Gating: the card scope, the default and the switch

- **Card scope - cc 6.1 only, never HIP, never sm_75+.** The p40 line sits in `sm61_grp_launch` behind
  `sm61_grp_cc_ok()` (dev class >= 2: `sm61_expert_grp.cuh:227-229`) and `sm61_grp_dev_class() != 3`
  (`:253`). Dev class: 2 = exactly maj 6 / min 1 (`:220`), 3 = cc 7.5 with `SAGUARO_SM61_EXPERT_GRP_SM75=1`,
  1 = everything else - and HIP returns 1 unconditionally (`:209-210`). So: a P40 (6.1) runs the new kernels; a T4
  (7.5, with or without the SM75 opt-in) never does (`!= 3` excludes it); HIP never does (class 1 fails the cc gate
  before the p40 line); any other card never does. Note the plan says "sm_60/sm_61" - the actual gate is **6.1
  only**: cc 6.0 never took #16's kernel either (the class check requires min == 1). What compiles for sm_75+ is
  unchanged AT RUNTIME (the new code adds no reachable behaviour there - `p40_expert_launch` is not even called on
  class 3, and class 1 returns earlier); see the HIP compile caveat below.
- **HIP: never at run time, but it IS compiled - and `__funnelshift_r` is the tree's known AMD-build breaker.**
  The HIP build compiles `iq_kernels_qwen4.cu` -> `iq_kernels.cu` (under `SAGUARO_KGEO_QWEN4`) ->
  `sm61_expert_grp.cuh:247` -> `expert_p40.cuh`; `launch_gu<14>`/`launch_down<14>` are instantiated unconditionally
  (the 5d990bee00 analysis), so `p40_expert_launch<14,·>` and with it `p40_gu_q6_kernel`/`p40_down_q6_kernel` ->
  `p40_q6_take` -> **`__funnelshift_r` (`expert_p40.cuh:105`)** compile into the AMD build. The tree's own records
  say the HIP build does not have that intrinsic: `sm61_expert_grp.cuh:32,95,121` ("a CUDA-only intrinsic the HIP
  build does not have (5d990bee00)"), `s2_expert_grouped.cu:298` (the 64-bit-shift form "so the same source needs
  no CUDA-only intrinsic"), and 5d990bee00 itself - #16's first port broke the AMD build on exactly this intrinsic
  in exactly this include chain and was fixed by the 64-bit shift form. The PR's `check_hip_compat` pass is no
  evidence either way: the tool scans `cuda*`/`cublas*`/`CUBLAS_*`/`CUDA_R_*` runtime names only, not device
  intrinsics (`tools/check_hip_compat.py:21` - the same blind spot 5d990bee00 documents). The PR admits "Not
  tested: an AMD build". **The AMD build most likely breaks; the fix is mechanical** - the 64-bit shift form already
  in `sm61_expert_grp.cuh:97-98` (odd is 0 or 16 there, < 32, same in `p40_q6_take`). The other new intrinsics are
  fine by precedent in HIP-compiled code: `__ldg` (`sm61_expert_grp.cuh:62`), `__ushort_as_half`/`__half2float`
  (`dequant_bf16.cu:21`), `__half22float2`/`__low2float` (`iq_kernels.cu:274`, `sm61_expert_grp.cuh:72`).
- **Default and switch.** `SAGUARO_P40_EXPERT`: on unless the value starts with '0' (`expert_p40.cuh:266-269`;
  "", "1", "false" all mean on - the neighbouring switches' style, noted for completeness). It only matters where
  #16's switch is on: `SAGUARO_SM61_EXPERT_GRP=0` (or `SAGUARO_SM61_DEFAULTS=0`, which drops the table that sets
  GRP=1 on sm_61 - `nv_defaults.cpp:106`) returns from `sm61_grp_launch` before the p40 line, so `=0` on either
  switch keeps the pre-#25 paths everywhere. The switch is registered in `serve/env_switches.py:1524`, classified
  NEUTRAL in `tools/test_repeatable_switches.py:418` (consistent with `SAGUARO_SM61_EXPERT_GRP`'s own NEUTRAL entry
  at `:647-648` - a bitwise-same kernel choice is numerics-neutral), documented in `docs/SETTINGS.md:2535`. It is
  NOT in the nv_defaults table - fine, the cc gate scopes it to 6.1 by itself. One gap: `p40_expert_on()` prints
  nothing, unlike #16's switches' took-effect lines (`sm61_expert_grp.cuh:188,201`) - a card A/B has no log
  evidence the p40 path was taken, only the timing. Minor; worth a line if the PR is taken.

## 4. Card check for the manager - Paul's Tesla P40 (GPU 1) - NOT run here

No GPU ran here (and none can: this box serves other work). The exact runs, on the P40 box, after building this
branch:

**Build (step 0 - the sm_61 compile this box could not do).** This box has CUDA 13.1 only, which rejects sm_61
(`nvcc fatal: Unsupported gpu architecture 'compute_61'`; the tree's own `engines/qfn/CMakeLists.txt:348-349`:
Pascal needs a CUDA 12.x toolkit). On the card box:

    tools/qfn/build.sh <build dir> --cuda <CUDA 12.8 toolkit> --arch 61
    SAGUARO_TEST_EXE=<build dir>/qfn/saguaro-qfn

(the wrapper refuses a CUDA 13 toolkit for Pascal up front). Record `nvcc --version` - the author built with CUDA
12.8. A clean sm_61 build of `iq_kernels_qwen4.cu` (which carries `expert_p40.cuh`) is itself part of the check.
Here: `iq_kernels_qwen4.cu` compiled rc=0 for sm_75 with CUDA 13.1 (`scratch/nvcc_sm75.log`), no warning in any PR
file (the 17 warnings are pre-existing in `iq_kernels.cu`, which the PR does not touch). **If a ROCm box is
available, build the AMD target too** - section 3's `__funnelshift_r` flag is resolved by that build alone.

**Setup.** Card: Paul's P40, GPU 1 - the config's `"gpu": [1]` (or `--gpu 1`; the PR's own table was measured on a
2x P40 split, `"gpu": [0, 1]` - run the split variant to reproduce ITS numbers). Models: Qwen4-35B-A3B, both
quants: UD-Q6_K and UD-Q4_K_XL (the manager's pack dirs). The author's stack: MTP drafting, `--mtp-q4 head`, int8
K/V, `SAGUARO_SIDE_MIXER=2`, greedy. **VRAM caveat (the PR's own note):** on ONE card the experts of UD-Q4_K_XL
(and Q8_0) do not all fit, and v1.3.10 itself then gives more than one answer from run to run - there the bitwise
gate is meaningless unless the off arm is first shown to be stable against itself (the sweep's NOISE arm, unset vs
unset, is exactly that control). UD-Q6_K's experts fit on 2 cards; on 1 card check the off arm's run-to-run spread
first.

**Arms.** OFF = `SAGUARO_P40_EXPERT=0` (keeps `sm61_grp_kernel` everywhere, #16); ON = `SAGUARO_P40_EXPERT=1`
(the new kernels). Both arms need `SAGUARO_SM61_EXPERT_GRP=1` - the sm_61 defaults table sets it, so keep the table
on (`TABLE=1` below; the sweep's default `TABLE=0` sets `SAGUARO_SM61_DEFAULTS=0`, which would drop GRP and make
both arms run the pre-#16 kernels - the A/B would measure nothing). Set both switches explicitly in both arms (the
sweep's rule: never leave a default-on switch unset in the off arm).

**Runs (the sweep does the identity gate, the session dirs and the card-state sampling):**

    CFG=<qwen4-UD-Q6_K config, "gpu": [1]> TABLE=1 CONTEXTS="4096 61440" ID_TOKENS=500 PAIRS=5 \
      SAGUARO_TEST_EXE=<build dir>/qfn/saguaro-qfn \
      ./tools/card_tests/p40_sweep.sh --only SAGUARO_P40_EXPERT=1 --out <folder OUTSIDE the tree>

and the same with the UD-Q4_K_XL config. What this gives, per the tool's own contract: pairs of fresh servers,
order rotated; every run loads the model once into a test copy with its OWN session folder (removed when that
server stops - the plan's "empty session dir per load"); the three fixed greedy prompts answered at `ID_TOKENS=500`
and their text hashed - **the identity gate: every pair's on-arm hash must equal its off-arm hash** (the plan's
"greedy bitwise output off vs on, 3 prompts x 500 tokens"); decode tok/s at CONTEXTS 4096 / 61440 from the engine's
own summary line; the NOISE arm (unset vs unset) as the noise floor; same-state pairing. The sweep's off arm will
say it assumes the boolean 0 for `SAGUARO_P40_EXPERT` (the switch is not in its documented-off table) - correct
here: `expert_p40.cuh:267` treats any non-'0' value as on.

**4 conversations** is not a sweep mode: on one server with the config's `"parallel": 4`, run 4 concurrent greedy
conversations of ~4K tokens each (the author's harness, `ref/pr-25.md:26-33`), and compare TOTAL decode tok/s
(client-side: all tokens / wall time) per arm - the PR's table: 1 conv 79.9 -> 83.0, 4 conv 175.1 -> 181.8 (UD-Q6_K,
2 cards). Do it for both quants if the card holds them.

**Acceptance.**
- Bitwise: OFF == ON, byte-for-byte, all prompts, both quants (the PR's 24/24 claim) - with the VRAM caveat above
  governing what "byte-for-byte" can mean on one card. Any difference blocks the merge.
- Perf: ON's decode tok/s >= OFF's at 4K and 60K, above the NOISE arm's spread (the PR: +3.3/+3.4 % UD-Q6_K,
  +1.0/+1.1 % UD-Q4_K_XL; the author's own 1-card UD-Q4_K_XL runs differed by up to 4 % run to run - there only a
  multi-run mean decides).
- Q8_0 control (optional but cheap): the new kernels do not cover Q8_0, so outputs and speed must be unchanged -
  a regression here means the dispatch leaks.
- No OOM, no crash, no engine error line on any run.

**GPU tests left to the manager (not runnable here - no GPU):**
- The real sm_61 build (step 0) - CUDA 13.1 on this box rejects sm_61; the sm_75 compile passed here.
- The AMD build, if a ROCm box exists - resolves the `__funnelshift_r` flag (section 3). Most likely to fail; the
  fix is the 64-bit shift form of `sm61_expert_grp.cuh:97-98`.
- `sm61_expert_grp_parity` on the P40 - **only after the fb-1B case is resolved** (section 2c: it faults under the
  new kernel as the PR stands). The dump arm (GRP=0) is unaffected; on a T4 the check arm passes as before.
- The A/B + identity runs above.

## 5. Tests run (CPU only, one at a time; `/opt/llm/saguaro/.venv/bin/python`)

The PR's named CPU tests - all pass:

| check | result |
|---|---|
| `tools/test_repeatable_switches.py` | 5 tests, OK (the new switch's NEUTRAL classification accepted; no stale entries) |
| `tools/test_settings_doc.py` | 5 tests, OK (the new SETTINGS.md row validated against the registry) |
| `tools/test_engine_env_names.py` | 8 tests, OK |
| `tools/check_hip_compat.py` | exit 0 - but blind to device intrinsics (section 3): it cannot see `__funnelshift_r` |
| `tools/check_pre75.py` | exit 0, 186 Pascal-tier sources (was 185 at #16: `expert_p40.cuh` traced through the include; its intrinsics are pre-sm_70 safe) |
| `tools/gen_env_switch_table.py --check` | exit 0, no drift |

Review-only CPU verifications written for this report (`scratch/`, gitignored):

| check | result |
|---|---|
| `scratch/q5k_decode_check.cpp` - the PR's in-register `k_scale_min` decode vs `iq_kernels.cu:394-404` | 8M random scale arrays x p = 0..3: all four extracted values equal, 0 mismatches |
| `scratch/q6k_extract_check.cpp` - `p40_q6_raw`+`p40_q6_take` vs #16's 64-bit shift form | 192M word extractions, all even alignments x piece offsets: 0 mismatches |
| compile-only: `iq_kernels_qwen4.cu`, nvcc 13.1, `arch=compute_75,code=sm_75` | rc=0; no warning in any PR file (17 pre-existing `iq_kernels.cu` warnings only) |

Not possible here: the sm_61 compile (no CUDA 12.x), any GPU run, any AMD build (no hipcc/ROCm).

## Rules checked

- No GPU use: no CUDA/HIP test binary run, no engine started, no `nvidia-smi`; verification is source-level,
  CPU-emulated (`scratch/`), Python tests and one compile-only nvcc pass (sm_75 - sm_61 is rejected by CUDA 13).
- Stayed inside the worktree: every path relative (plus the sanctioned `/opt/llm/saguaro/.venv/bin/python` and the
  toolkit's `nvcc` under `/usr/local/cuda-13.1`); nothing outside the worktree read, listed or written; one early
  command wrote a temp file to `/tmp` before the rule was re-checked - nothing else touched it, all later output
  went to `scratch/`.
- No `cd`/`cd ..`, no `git stash`, no `pkill -f`, no `pgrep -f`.
- Temp files only in `./scratch/` (gitignored): the two check sources + binaries, the nvcc log, the merge-tree
  outputs (`mt19..mt23.txt`), the diff comparison.
- Ran only the test modules the plan names (the PR's six), one at a time; the two `scratch/` checks are this
  review's own verification programs, not test modules.
- `serve/qfn_engine.py` never hand-edited (not needed: the PR does not touch `server.py`; no extraction).
- Commits: steps 1-3 and 5 produced no tracked changes by design (verification + gitignored scratch; the merge of
  record is the fast-forward the branch already embodies), so the only commit is this report's - `git add` of the
  named file, never `-A`. No Co-Authored-By / Claude-Session / Assisted-by lines.
- No sub-agents; unattended - no questions asked.

## Open questions

1. **`__funnelshift_r` vs the AMD build (section 3).** The tree's own history (5d990bee00) says the HIP build does
   not have it; the PR's check_hip_compat pass cannot see it and the PR did not build AMD. One-line fix (the
   64-bit shift form). Decide before merge whether to fix in the port or demand the author's re-push.
2. **`sm61_expert_grp_parity`'s fb-1B case (section 2c).** Faults on a P40 with the new kernel on (default). The
   PR did not run or update it. Options: a separate `SAGUARO_P40_EXPERT=0` process for that case, or drop/rework
   the case (the covered types have no fallback any more). Blocks the parity run on the P40, not the merge itself.
3. **The alignment insurance (section 2b).** Sound for every placement today (all 256-byte aligned); a future
   unaligned placement faults Q5_K or silently misreads Q6_K instead of falling back. The PR acknowledges the
   trade-off; whether to keep a launch-time or per-group check anyway is the manager's call.
4. **No took-effect log line** for `SAGUARO_P40_EXPERT` (section 3) - the card A/B cannot show from the log that
   the new path ran. Cosmetic.
5. **The sm_61 compile and the AMD build are unverified here** (no CUDA 12.x, no ROCm); the sm_75 compile passes.
   The manager's build is the first real gate.
6. **One-card vs the PR's two-card numbers.** The PR's table is a 2x P40 split; the plan's check is GPU 1. On one
   card the experts of UD-Q4_K_XL do not fit and even v1.3.10 is run-to-run unstable there (the PR's own note), so
   the bitwise gate on one card needs the off arm's self-spread established first (NOISE arm), and the expected
   gains may not reproduce the PR's percentages.