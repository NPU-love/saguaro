# FIX-REPORT - the REVIEW-RESULT.md findings on this branch (PR #25's port + the coder's report), fixed or dispositioned

Branch `saguaro/q1-pr25-review`, three commits onto the review's base f51da4e617, one per fix, then this report:

| commit | finding | files |
|---|---|---|
| df5b520bf6 | H-1 (HIGH, merge blocker) | `engines/qfn/src/kernels/cuda/expert_p40.cuh` |
| d38c662364 | H-2 (HIGH, FIX-FIRST) | `engines/qfn/src/kernels/sm61_expert_grp_parity.cpp` |
| 5c947c0871 | L-1 (nit, taken) | `engines/qfn/src/kernels/cuda/expert_p40.cuh`, `docs/SETTINGS.md` |

Diff over the base: 3 files, +17/-6. No GPU ran anywhere in this pass (no CUDA/HIP test binaries, no engine, no
nvidia-smi); GPU code was built compile-only, the CPU tests ran one at a time. The GPU gates are listed at the end
for the manager.

## H-1. `__funnelshift_r` breaks the AMD/HIP build - FIXED (df5b520bf6)

What changed: `p40_q6_take`'s one `__funnelshift_r` call (`expert_p40.cuh:105` as the PR stood) became the 64-bit
shift form 5d990bee00 established for this exact include chain - `o[i] = (uint32_t) ((((unsigned long long) c[i + 1]
<< 32) | c[i]) >> odd)` (`expert_p40.cuh:107` now) - with the same two-line why-comment (`:104-105`) per the
`sm61_expert_grp.cuh` / `s2_expert_grouped.cu` precedent, so the cleaner-looking intrinsic is not restored. Exact
for the only shift amount the kernel takes: `odd = (al & 2) << 3` is 0 or 16 (al even, < 32), both < 32, and the
callers' `>> (2 * c)` is applied after, as in #16's line (`sm61_expert_grp.cuh:97-98`). The CUDA/P40 build is
unaffected in values: the form IS the intrinsic's definition for shift < 32.

The rest of the file checked for the same class: the other device intrinsics it uses (`__ldg`, `__shfl_xor_sync`,
`__low2float`, `__half2float`, `__half22float2`, `__ushort_as_half`) are all already used by HIP-compiled sources
in this tree - `iq_kernels.cu` itself uses `__ushort_as_half` / `__half2float` (e.g. `:647`, `:3673`) and
`strata_hip.h` maps `__shfl_xor_sync` - so H-1 was the only instance.

Verified CPU-only: a per-bit reference of `__funnelshift_r`'s semantics (low 32 of `((u64)hi<<32|lo)>>s`, extracted
per bit) against the new form through the full `p40_q6_take` window+shift on every even `al` residue 0..14 x 100k
random word pairs, plus 200k direct cases for `odd` in {0,16} - 3,400,000 cases, 0 fails
(`scratch/p40_take_check.cpp`, g++ -Wall -Wextra clean). Compile-only `iq_kernels_qwen4.cu` (the translation unit
that carries the file) with nvcc 13.1, `arch=sm_75`: rc 0, no warning in any PR file - the 18 warnings are the
pre-existing `iq_kernels.cu` ones (`scratch/nvcc_sm75_fix.log`). sm_61 itself needs the manager's CUDA 12.x (this
box's 13.1 rejects `compute_61`, as the review recorded).

## H-2. `sm61_expert_grp_parity`'s fb-1B case faults on a P40 under the default-on - FIXED (d38c662364)

What changed: the fb-1B case (check arm only, `sm61_expert_grp_parity.cpp:393-420` now) reworked from Q5_K
(type 13, both halves) to Q4_K (type 12, both halves) - the review's "drop/rework the case" resolution. Why this
keeps the case answering: `p40_expert_launch` covers only Q5_K / Q6_K gate/up and Q6_K down, so a Q4_K call reaches
`sm61_grp_kernel`'s per-group alignment check and byte-at-a-time fallback (`sm61_expert_grp.cuh:58-65`) on every
card - a P40 with the p40 switch on or off, a T4 with the SM75 gate - which is the case's whole purpose (exercise
the fallback), and nothing routes it to a p40 kernel whose `uint4` `__ldg` would fault at base+1. The fallback's
copy is type-independent (bytes into the same aligned shared memory), and the zero-blob assertions hold for Q4_K
exactly as they did for Q5_K: zero weights -> zero dm / scales / nibbles -> zero products, so the unaligned run
must equal the aligned run bitwise and write nothing but zeros. The case is not part of the reference-file record
set (it compares its own two runs), so the dump arm, the ctest fixtures and the reference format are untouched;
the case's comment now records why the type is not Q5_K / Q6_K, and the printf names Q4_K.

Why not the review's other resolution (run fb-1B in a process with `SAGUARO_P40_EXPERT=0`): the switches are read
once per process - the test's own header says so, and that is why the arms are two ctest entries - so one case in
a different process means a new fixture and a re-exec path for a single check; the rework reaches the same
switch-independence inside the existing binary.

Verified CPU-only: `g++ -std=c++20 -fsyntax-only` over the test with the engine and toolkit includes, rc 0. The
test itself needs a GPU (it skips 77 without one) - the P40 parity run is the manager's, below.

## M-1. The alignment insurance is gone - NOT CHANGED; the review leaves the call to the manager

The review's own words: "Robustness regression, low practical risk; whether to keep a launch-time or per-group
check anyway is the manager's call (the report's open question 3)." It is also not a cheap fix: the group bases
arrive in a device-side plan array no host caller keeps a copy of (that is why #16's check is in the kernel,
`sm61_expert_grp.cuh:14-18`), so a host-side check would mean a D2H sync per launch, and an in-kernel fallback for
the p40 kernels would be a redesign of their register-resident loads, not a nit. Today's placements are safe as
the review verified (256-byte-aligned expert slots, `down_off % 16` checked at launch, `p40_q6_take` exact for
every even base), and the H-2 rework above keeps the only in-tree unaligned-base coverage - on #16's fallback,
which still takes Q4_K / Q8_0 gate/up and every non-Q6_K down even with the p40 switch on. Left as the manager's
decision, unchanged.

## L-1. No took-effect log line - FIXED (5c947c0871)

What changed: `p40_expert_on()` (`expert_p40.cuh:268-275` now) prints one stderr line from the function-local
static's initializer when the switch reads on - #16's pattern exactly (`sm61_expert_grp.cuh:188,201`: thread-safe,
once per process, no I/O after the first read): `saguaro p40-expert: the grouped expert kernel's Qwen4 Q5_K / Q6_K
gate / up and Q6_K down on the fewer-waits register kernels where the sm_61 and shape guards allow
(SAGUARO_P40_EXPERT=0 off)`. It fires only where the p40 path can actually be taken - the call site sits behind the
GRP switch, the shape guards, the cc gate and `dev_class() != 3` (`sm61_expert_grp.cuh:251-253`) - so no off arm,
no other card and no T4 ever prints it. `docs/SETTINGS.md`'s `SAGUARO_P40_EXPERT` row (`:2535`) carries the
sentence the neighbouring rows' convention asks for: "The engine says `saguaro p40-expert:` when the switch is
read on". Note for the record: the review's "Other brief checks" listed "no new stdout/stderr writes anywhere in
the diff" as a property of the PR as sent; this fix adds exactly one such write, deliberately, per L-1's ask, on
the established pattern - the card A/B's ON arm now has its log evidence.

Verified: the same compile-only nvcc 13.1 sm_75 pass, rc 0, no warning in any PR file
(`scratch/nvcc_sm75_l1.log`); the six CPU tests below re-ran after this commit.

## L-2. Switch semantics inverted from the neighbours - NOT CHANGED; the PR's stated contract, and the review defers it

`v == nullptr || v[0] != '0'` (unset = on, `0` = off) is the contract the PR states, the docs row documents
("`0`: that kernel everywhere", on by default on sm_61) and the manager's sweep commands are built on (the off arm
sets `SAGUARO_P40_EXPERT=0` explicitly, which both readings honour). The review itself: "Worth a word to the
author at re-push; not blocking." Flipping to the neighbours' `v[0] == '1'` would make unset = off - inverting the
PR's default-on design and contradicting the doc row - which is a behaviour change for the author to make, not a
port fix. Flagged here for that word; no code or doc change.

## L-3. The plan's "sm_60/sm_61" vs the actual 6.1-only gate - NOT A CODE DEFECT; nothing changed

The review's own assessment: "Not a coder defect - the report flags and justifies it (cc 6.0 never took #16's
kernel; `sm61_expert_grp.cuh:220` requires mnr == 1) - but the plan's wording should be read as 'the #16 scope',
which is 6.1." The plan file is the reviewer's input document, not this branch's code; the gate stays #16's scope
(6.1 only), as shipped and as justified in REPORT-pr25-review.md.

## Verification after all three fixes - CPU-only, the plan's test modules, one at a time, sanctioned venv python

| test | result |
|---|---|
| `tools/test_repeatable_switches.py` | 5 tests OK |
| `tools/test_settings_doc.py` | 5 tests OK (after the SETTINGS.md row edit) |
| `tools/test_engine_env_names.py` | 8 tests OK |
| `tools/check_hip_compat.py` | rc 0 - still blind to device intrinsics (H-1's class); the AMD build below is its gate |
| `tools/check_pre75.py` | rc 0, 186 sources |
| `tools/gen_env_switch_table.py --check` | rc 0 |

Plus the CPU-only verifications named under H-1 / H-2 / L-1 above. `serve/qfn_engine.py` and every other generated
file untouched (the diff is 3 files, none generated; no extraction needed). Scratch artifacts (gitignored):
`scratch/p40_take_check.cpp` + binary, `scratch/nvcc_sm75_fix.log`, `scratch/nvcc_sm75_l1.log`,
`scratch/iqk_qwen4_sm75_fix.o`, `scratch/iqk_qwen4_sm75_l1.o`.

## GPU tests left to the manager (none runnable here - no GPU, no CUDA 12.x, no ROCm on this box)

1. The real sm_61 build: `tools/qfn/build.sh <dir> --cuda <CUDA 12.8> --arch 61` - the first gate on the fixed
   code (the sm_75 compile-only passes here were clean; CUDA 13.1 rejects `compute_61`).
2. The AMD/HIP build - resolves H-1: it FAILS as the PR stood and should now compile with the 64-bit-shift form
   (or `tools/hip_syntax_check.py` with a ROCm install).
3. `sm61_expert_grp_parity` on the P40 - both arms now runnable under the default-on (H-2 reworked; the dump arm
   was never affected; fb-1B prints Q4_K and exercises #16's fallback on every switch setting).
4. The A/B + identity sweep and the 4-conversation runs - REPORT-pr25-review.md section 4's commands
   (`p40_sweep.sh --only SAGUARO_P40_EXPERT=1`, TABLE=1, CONTEXTS 4096,61440, ID_TOKENS=500, both quants), with
   the ON arm's `saguaro p40-expert:` log line (L-1) as the took-effect evidence beside the timing.

## Rules checked

- No GPU use of any kind: no CUDA/HIP test binaries, no engine, no nvidia-smi; GPU code built compile-only
  (`nvcc -c`, sm_75), CPU-only tests run. The two nvcc passes invoke no device.
- Relative paths only; nothing outside the worktree read, listed or written (the sanctioned venv python is the
  one exception, as instructed); temp files and logs under `./scratch/` only.
- Only the test modules the plan/PR name, one at a time; never `git add -A` (each commit names its files);
  no `git stash`, no sub-agents, no hand-edit of `serve/qfn_engine.py`.
- One commit per fix plus this report; no Co-Authored-By / Claude-Session / Assisted-by lines.