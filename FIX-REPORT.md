# FIX-REPORT-port-sm61-expert-grp (issue #16, 1.3.10)

Response to REVIEW-RESULT.md (verdict **FIX-FIRST**). Two of the three findings are fixed and committed; the
third (MEDIUM) is verification debt that needs a GPU / nvcc / ROCm, none of which is on this box, so it is
recorded here as a merge condition for the manager rather than "fixed". **No GPU was touched at any point**
(no CUDA/HIP test binaries, no engine, no `nvidia-smi`); every check below is CPU-only - source-reading tools
or host-side integer arithmetic. The GPU / card tests I could not run are listed at the end for the manager.

| Finding | Severity | Disposition |
|---|---|---|
| `__funnelshift_r` breaks the HIP build | HIGH (blocker) | **Fixed** - commit `5d990bee00` |
| Nothing compiled or run anywhere | MEDIUM | **Not fixed here** - owed, needs a card; merge condition |
| REPORT §6.2 overstates "never reaches the older kernels" | NIT | **Fixed** (one clause, no code change) - commit `f239ada673` |

## HIGH - the HIP build breaks on `__funnelshift_r` (blocker) - FIXED

**What was wrong.** The Q6_K branch of the ported kernel - `engines/qfn/src/kernels/cuda/sm61_expert_grp.cuh`,
the `if constexpr (T == 14)` arm - called `__funnelshift_r`, a CUDA-only device intrinsic, in code the HIP
build compiles. The chain the review traces: the HIP build compiles the same sources
(`engines/qfn/CMakeLists.txt:629` wraps the `strata_kernels` list under `SAGUARO_ENABLE_CUDA OR
SAGUARO_ENABLE_HIP`, and that list carries `iq_kernels.cu` / `iq_kernels_qwen4.cu`); `iq_kernels_qwen4.cu`
defines `SAGUARO_KGEO_QWEN4 1` and includes `iq_kernels.cu`, whose `:4646-4648` include of the `.cuh` sits
under `#if SAGUARO_KGEO_QWEN4`; the Qwen4 copy instantiates the kernel unconditionally (`STRATA_GU_FMTS` /
`STRATA_D_FMTS` carry type 14 with no Q6K guard, and the dispatch switches instantiate `launch_gu<14>` /
`launch_down<14>`), and for `T == 14` the `__funnelshift_r` line compiles. No HIP compat layer maps the name
(`strata_hip.h` maps `__dp4a` / `__byte_perm` / `__shfl_xor_sync`; `maya/hip_compat/intrinsics.hpp` does not
define `__funnelshift_r`), and the tree's own dual-backend source says so outright: `s2_expert_grouped.cu`'s
`load_x_chunk` (`:298-301`) replaces it with a 64-bit shift "rather than `__funnelshift_r`, so the same source
needs no CUDA-only intrinsic" - and `s2_expert_grouped.cu` is in the same shared list. `check_hip_compat.py`
cannot see this class (it scans `cuda*` / `cublas*` / `CUBLAS_*` / `CUDA_R_*` runtime names, not device
intrinsics), which is why its rc 0 did not clear the file; `tools/hip_syntax_check.py` needs a ROCm install
(none on this box).

**What I changed.** Both calls in the Q6_K branch now use the 64-bit form `s2_expert_grouped.cu:300-301`
already uses:

```cpp
const uint32_t vl = (uint32_t) ((((unsigned long long) l1 << 32) | l) >> odd);
const uint32_t vh = (uint32_t) ((((unsigned long long) m1 << 32) | m) >> odd) >> (2 * c);
```

with a two-line comment recording why (the `s2_expert_grouped.cu` precedent), so the cleaner-looking
intrinsic is not restored. This is exact for the only shift amounts this kernel takes: `odd = (bo & 2) << 3`
is 0 or 16, both < 32; the `vh` variant likewise, then `>> (2 * c)`. The CUDA/P40 build (the port's target)
is unaffected - `__funnelshift_r` is standard there.

**Verification (CPU-only, no GPU).**

- A standalone bit-by-bit reference of `__funnelshift_r`'s semantics (low 32 of `((u64)hi<<32|lo)>>s`,
  extracted per bit) matches the new 64-bit form on 800000 cases - `odd` in {0,16} x `c` in {0,1} x random
  operands - **0 fails**; compiled `-Wall -Wextra` clean (`scratch/funnel_check.cpp`, a gitignored temp
  artifact). This is a non-circular check: per-bit extraction vs 64-bit arithmetic.
- `tools/check_hip_compat.py .` **rc 0** (its SyntaxWarning is pre-existing, reproduced on the base tree per
  the review).
- `tools/check_pre75.py .` **rc 0** (185 sources; the new lines are plain integer arithmetic, no sm_70+
  intrinsic).

**Commit.** `5d990bee00` (one file, `engines/qfn/src/kernels/cuda/sm61_expert_grp.cuh`, +4/-1).

**Owed to the manager (cannot run here).** The HIP compile after this fix (or `tools/hip_syntax_check.py` with
a ROCm install) - the blocker's gate - and the sm_61 CUDA compile of the kernel. No ROCm, no nvcc, no GPU on
this box.

## MEDIUM - nothing was compiled or run anywhere (verification debt) - NOT FIXED HERE (owed, needs a card)

**Why not fixed.** This is not a code defect to fix but verification that requires hardware and toolchains
this box does not have: no nvcc, no GPU, no ROCm. The review restates them as merge conditions; merge should
wait on them. I attempted none of them, per the constraint to leave GPU work to the manager.

**What is owed** (the review's list, with the REPORT anchors): the sm_61 CUDA compile of the kernel and its
`static_assert`s; the Q4_K branch's numerics (written by substitution from the proposal's Q5_K branch - the
parity test's Q4_K cases are its gate, the review's nibble-pairing suspect at REPORT §9.2); the parity test's
two arms (`ctest -R sm61_expert_grp` on a P40); and the full engine build + existing expert tests with the
switch off. The review's reading is that the substitution is structurally sound on inspection (the Q4_K branch
keeps the Q5_K branch's h0/h1 mapping and nibble masks minus the vh term, mirroring the tree's own
`vec_dot_q4_K_q8_1_impl_vmmq` vs `vec_dot_q5_K_q8_1_impl_vmmq` pair, which differ only in the vh term with
identical u indexing), but "reading is not running". All are listed in the GPU tests owed section below.

## NIT - REPORT §6.2 overstates "a covered Qwen4 call never reaches the older kernels" - FIXED

**What was wrong.** The §6.2 Placement bullet claimed that with the switch on, a covered Qwen4 call never
reaches the older kernels. True for the default P40 config (verified: the sm_61 table carries only PATTN_SM60
+ DENSE_F32, `nv_defaults.cpp:69-87`; V2K/KQL/EXPDEC/GU_SWIGLU/DOWN_WS all default off or decline Qwen4's
shape on Pascal - v2k is env-only on CUDA `iq_kernels.cu:6053-6066`, kql is Turing-default `:4378`, GU_SWIGLU's
80-dot gate rejects 2048-wide K-quants `:4729`, down_ws needs n_ff 640 `:5053`). But with `SAGUARO_KQL` /
`SAGUARO_EXPERT_V2K` / `SAGUARO_EXPDEC` set to non-default values, some half routes to those kernels ahead of
the `launch_gu`/`launch_down` heads (e.g. V2K's q36geo path runs `s27` for gate/up and only `launch_down<13>`
below, `:6074-6089`). Correct kernels either way - no correctness issue - but the new kernel is not guaranteed
to take every half under switch combinations.

**What I changed.** One clause added to the §6.2 Placement bullet: it now qualifies "never reaches" with
"under the default P40 config" and records the non-default caveat with the V2K q36geo example. **No code
change** - the review's "no code change"; the dispatch is correct as-is. Anchors re-verified against the tree
before writing (`nv_defaults.cpp:69-87`; `iq_kernels.cu:6053-6066`, `:4378-4381`, `:4232`, `:6074-6089`,
`:4729`, `:5053`).

**Commit.** `f239ada673` (one file, `REPORT-port-sm61-expert-grp.md`, +7/-2).

## GPU / card tests owed (manager - none run here, per the constraint)

Carried from REVIEW-RESULT.md's list (and REPORT §7/§8):

1. The HIP compile after the HIGH fix (or `tools/hip_syntax_check.py` with ROCm) - the blocker's gate.
2. The sm_61 CUDA compile (nvcc 12.x, Qwen4 geo copy, warning-clean) - REPORT §8.1.
3. `ctest -R sm61_expert_grp` on a P40: both arms, the Q4_K branch's tolerance cases first (REPORT §9.2's
   nibble-pairing suspect), the two bitwise fall-throughs, the fallback case - REPORT §7.1/§8.2.
4. The full engine build + existing expert tests with the switch off - REPORT §8.3.
5. The §7 card matrix (UD-Q4_K_XL first, KL gate, greedy not expected equal).

## Notes

- No GPU touched: no CUDA/HIP test binaries, no engine, no `nvidia-smi`. Every check above is CPU-only
  (source-reading tools or host-side integer arithmetic). The GPU tests owed are left to the manager.
- `serve/qfn_engine.py` not touched (no server change). `PLAN-port-sm61-expert-grp.md` / `REVIEW-RESULT.md`
  untouched. `issue-16.md` / `issue-16-comment1.md` stay untracked as placed.
- Temp artifacts under `scratch/` (gitignored): `funnel_check.cpp` (+ its binary), the two commit-message
  files. `FIX-REPORT.md` is named by the repo's shared `info/exclude` (as `REVIEW-RESULT.md` and this branch's
  `REPORT` were), so it is committed force-added past that - the house way.