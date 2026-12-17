# REVIEW-RESULT - re-review of PR #25 (the P40 grouped expert kernel with fewer waits on memory), the coder's report, and the post-review fixes - at HEAD 724fbbd107

Verdict: MERGE-WITH-NITS

This is a re-review. The review this file replaces was FIX-FIRST on two HIGH findings, both in the PR's own code;
both are fixed on this branch (`df5b520bf6`, `d38c662364`) and the took-effect nit with them (`5c947c0871`). I
re-verified the three fixes, the whole ported diff against `ref/pr-25.diff`, the gating, the feature-OFF path, the
switch registration and the six PR-named CPU tests (all re-run here, all pass). No blocking finding remains. What
stands between this and a bare MERGE is a set of disclosed nits - one medium robustness note the manager owns and
two lower ones - and the card/build gates the plan itself hands to the manager (this box has no GPU, no CUDA 12.x,
no ROCm), listed at the end. Nothing required by the plan is absent, and no test was weakened.

Scope, disclosed as the previous review did: the brief's `git diff 81e52a2cc5..HEAD` is the coder's report plus the
three fix commits; the PR's own code is head commit `81e52a2cc5` on `d252157ace` (v1.3.10 = the tip of
`saguaro/release/1.3.x`, verified by `git rev-parse` both ways). So the code that would merge is
`git diff d252157ace..HEAD` - six files: `expert_p40.cuh` (new, +298), `sm61_expert_grp.cuh` (+2),
`sm61_expert_grp_parity.cpp` (+7/-3, the H-2 fix), `serve/env_switches.py` (+1),
`tools/test_repeatable_switches.py` (+1), and the `docs/SETTINGS.md` row (+1). I reviewed that net diff file by
file. I also re-verified the PR's original diff
(`d252157ace..81e52a2`) against `ref/pr-25.diff`: identical modulo git's hunk-header context labels and one
index-hash abbreviation length (re-derived here, `scratch/n_ref.diff` vs `scratch/n_mine.diff`) - the report's
faithfulness claim holds. The cumulative `81e52a2..HEAD` code diff is exactly the three fixes, nothing else
(verified by reading it whole).

## Plan conformance (PLAN-pr25-review.md, every numbered item)

The plan names no PLAN-UPDATE or RCA, so none applies. All five items are done by the coder's report commit
`f51da4e617`; the three fix commits refine items 2 and 3 as noted. Re-verified independently where I could on this
box.

| # | PLAN-pr25-review.md item | status |
|---|---|---|
| 1 | Merge onto release/1.3.x (v1.3.10); list overlaps/conflicts with #19-#23 in expert_p40.cuh and the dispatch | done (f51da4e617, report §1) - re-verified: `release/1.3.x` = `d252157ace` = v1.3.10 = the PR's parent, so the branch is a clean fast-forward; all five `q1-pr19..23-base` refs exist and carry zero of `expert_p40.cuh` / `sm61_expert_grp.cuh` (ls-tree count 0 each), so no overlap or conflict in the kernel file or the dispatch, as claimed |
| 2 | Confirm "same bits" from the code, per output element, the order of the int8 products / FP32 additions / reductions vs the #16 kernel, file:line both sides; flag any reordering | done (f51da4e617, report §2) - the report's no-reordering verdict stands; I re-derived the piece decomposition, weight-byte offsets, dp4a chain order, FP trees and shfl reductions against `sm61_expert_grp.cuh`, and the H-1 fix (`df5b520bf6`) is value-preserving (below), so the bitwise claim is intact |
| 3 | Gating: sm_60/sm_61 only, never HIP/sm_75+ (what compiles for those is unchanged); its default and its switch | done (f51da4e617, report §3) - re-verified the gate is cc 6.1 only and never HIP/sm_75+ at runtime; default on, `=0` off; the one wrinkle the report flagged (the new file compiles into the HIP build) is resolved by the H-1 fix; the plan's "sm_60" wording vs the 6.1-only gate is L-3 below, not a defect |
| 4 | Card check for the manager (exact commands, no GPU here): P40 GPU 1, UD-Q6_K + UD-Q4_K_XL, greedy bitwise output off vs on (3 prompts x 500 tokens, empty session dir per load), decode tok/s at 4K/60K, 1 and 4 conversations | done (f51da4e617, report §4) - the report gives the exact `p40_sweep.sh --only SAGUARO_P40_EXPERT=1` invocation (TABLE=1, CONTEXTS 4096/61440, ID_TOKENS=500), the identity gate, the NOISE arm for the one-card VRAM caveat, the 4-conversation arm, acceptance criteria, and the GPU-test list; the runs themselves are the manager's by the plan's own wording |
| 5 | CPU tests the PR names; REPORT maps 1-5 and "Rules checked"; no GPU runs | done (f51da4e617, report §5 + Rules-checked section) - I re-ran all six PR-named tests here, one at a time, all pass (below); no GPU ran |

## The three fixes, re-verified

**H-1 (was HIGH, the merge blocker) - FIXED, `df5b520bf6`.** `p40_q6_take`'s `__funnelshift_r(c[i], c[i+1], odd)`
became the 64-bit shift `(uint32_t)((((unsigned long long)c[i+1] << 32) | c[i]) >> odd)`
(`expert_p40.cuh:107`), with the why-comment at `:104-105`. This is the form `5d990bee00` established for this
exact include chain and that `sm61_expert_grp.cuh:95-98` and `s2_expert_grouped.cu` already use, so the CUDA-only
intrinsic the HIP build lacks is gone from the code the AMD build compiles. It is value-identical for the only
shift amounts the kernel takes: `odd = (al & 2) << 3` is 0 or 16 (`expert_p40.cuh:99`), both < 32, and for shift <
32 the 64-bit shift IS `__funnelshift_r`'s definition (low 32 of `((u64)hi<<32|lo)>>s`); no UB (the `c[i+1]` cast
to 64-bit precedes the shift). The fixer's `scratch/p40_take_check.cpp` (a per-bit reference of the intrinsic vs
the new form, exhaustive over even `al` residues 0..14 x 100k word pairs + 200k direct odd-in-{0,16} cases, 3.4M
cases, 0 fails) is a sound check and I read it; the CUDA values are unchanged by the edit. The residual risk is
compile-only and is the manager's: the sm_61 build (CUDA 12.x) and the AMD/HIP build, which is the gate that
retires this finding.

**H-2 (was HIGH, the FIX-FIRST test regression) - FIXED, `d38c662364`.** The parity test's fb-1B unaligned-base
case (`sm61_expert_grp_parity.cpp:399-420`, check arm only) ran type 13 (Q5_K) with the first group's base +1;
with `SAGUARO_P40_EXPERT` on (its default) a P40 routes the Q5_K gate/up call to `p40_gu_q5_kernel`, whose `uint4`
`__ldg` (`expert_p40.cuh:8-10`) at base+1 is a misaligned 16-byte load - a device fault at the case's first
`cudaStreamSynchronize`, i.e. a test that answered under #16 failing under the PR. The fix reruns the case in Q4_K
(type 12) in both halves (`:401`, and the printf's `name_of(12)` at `:418`). Q4_K is a type `p40_expert_launch`
declines - it covers only Q5_K gate/up, Q6_K gate/up and Q6_K down (`expert_p40.cuh:281-297`; T==12 falls to the
`else return false` at `:295-296`) - so both halves still reach `sm61_grp_kernel`'s per-group alignment check
(`sm61_expert_grp.cuh:60`) and byte-at-a-time fallback (`:63-65`) on every card and under either switch setting,
which is the case's whole purpose. The assertion is unchanged (`diffs == 0 && nonzero == 0`, `:416`) - no weakened
assertion, and this is the review's own "drop/rework the case" resolution, not a new one. The fallback copy is
type-independent (bytes into the same shared memory) and the zero-blob assertions hold for Q4_K as for Q5_K. The
case compares its own two runs (not the reference file), so the dump arm and the ctest fixtures are untouched.
Residual: the P40 parity run is the manager's (both arms are now runnable; the dump arm never was at risk).

**L-1 (was a nit) - FIXED, `5c947c0871`.** `p40_expert_on()` now prints one stderr line from the function-local
static's initializer when the switch reads on (`expert_p40.cuh:268-276`), the took-effect line #16's switches have
(`sm61_expert_grp.cuh:188,201`), and `docs/SETTINGS.md:2535`'s row carries the matching sentence. It is
thread-safe (C++11 magic static, once per process, no I/O after the first read), and it fires only where the p40
path can be taken - the call site `p40_expert_launch` (`expert_p40.cuh:280`) sits behind the GRP switch, the shape
guards, the cc gate and `dev_class() != 3` (`sm61_expert_grp.cuh:251-253`) - so no off-arm, no other card and no
T4 ever prints it. The off arm reads `yes = false` (`expert_p40.cuh:271`) and prints nothing, so the feature-OFF
path gains no output. This is the one new stderr write in the diff, deliberate and on the established pattern; the
card A/B's ON arm now has its log evidence beside the timing.

## Remaining findings (none blocking)

**M-1 (medium, the manager's call) - the alignment insurance is gone.** `sm61_grp_kernel` checks each group's base
at run time and copies byte-at-a-time when unaligned (`sm61_expert_grp.cuh:58-65`); the three p40 kernels do not
(the PR says so, `ref/pr-25.md:44`). Today's placements are safe and I confirmed the basis: expert slots are
256-byte aligned (`expert_cache.hpp:151` `slot_stride` rounds to 256; `expert_cache.cpp:587-589` "every blob
starts where the kernels' vector loads expect it"), and the launch declines a `down_off` that is not 16-byte
aligned (`sm61_expert_grp.cuh:252`). But a future unaligned placement would FAULT the Q5_K kernel (its `uint4`
`__ldg`, `expert_p40.cuh:8-10`, needs 16-byte alignment) or SILENTLY read wrong words in the Q6_K kernels (an odd
base: `p40_q6_take`'s `odd = (al & 2) << 3` drops the `al & 1` bit, `expert_p40.cuh:99`) instead of falling back.
A robustness regression, low practical risk. The FIX-REPORT leaves it to the manager, and I concur it is not a
cheap fix: the group bases arrive in a device-side plan array no host caller keeps a copy of (that is why #16's
check is in the kernel), so a host check would be a D2H sync per launch and an in-kernel fallback for the
register-resident loads would be a redesign. The manager should rule whether to keep a check anyway.

**L-2 (nit, the author's call at re-push) - the switch semantics are inverted from the neighbours.**
`v == nullptr || v[0] != '0'` (`expert_p40.cuh:271`) means "", "1" and even "false" all read ON, opposite of the
adjacent style (`v[0] == '1'`, `sm61_expert_grp.cuh:187`). It is the PR's stated contract (`ref/pr-25.md:50`),
documented (`docs/SETTINGS.md:2535`: "`0`: that kernel everywhere") and the manager's sweep off-arm sets `=0`
explicitly, which both readings honour. A `SAGUARO_P40_EXPERT=false` in a config would be read as on. Worth a word
to the author at re-push; not blocking, and flipping it would invert the PR's default-on design.

**L-3 (not a code defect) - the plan's "sm_60/sm_61" vs the actual 6.1-only gate.** The gate is compute
capability 6.1 only: `sm61_grp_dev_class()` returns 2 for exactly `maj==6 && mnr==1` (`sm61_expert_grp.cuh:220`),
so cc 6.0 is class 1 and never took #16's kernel either. The report flags and justifies this; the plan's wording
should be read as "the #16 scope", which is 6.1. Nothing to change in the code.

## The brief's other checks

- **Correctness bugs:** none found. The three p40 kernels' piece decomposition, weight-byte offsets, nibble
  assembly, dp4a chains, `k_scale_min` in-register decode, FP32 trees, `-32` offset, shfl butterfly and store
  indices all match `sm61_grp_kernel` per output element (report §2; re-derived here). The H-2 rework keeps the
  only in-tree unaligned-base coverage on #16's fallback, which still takes Q4_K / Q8_0 gate/up and every non-Q6_K
  down even with the p40 switch on.
- **Feature OFF unchanged (byte-identical paths):** yes. `p40_expert_launch` returns false on its first line when
  the switch is off (`expert_p40.cuh:280`, `:271`), and with `SAGUARO_SM61_EXPERT_GRP=0` or
  `SAGUARO_SM61_DEFAULTS=0` (which drops the table that sets GRP=1 on sm_61, `nv_defaults.cpp:106`)
  `sm61_grp_launch` returns before the p40 line (`sm61_expert_grp.cuh:251`), so the `sm61_grp_kernel` fall-through
  is textually untouched. The only OFF-path additions are the `#include` (`sm61_expert_grp.cuh:247`) and a branch
  that returns false; the L-1 log line does not fire when off.
- **Locks / threads / stdout interleaving:** no locks added; `p40_expert_on`'s function-local static is
  thread-safe-initialized with the single stderr write inside the initializer (once per process, the neighbours'
  pattern), so no nested acquire and no line-interleaving surface beyond one line.
- **Generated files:** `serve/qfn_engine.py` and `engines/qfn/serve/server.py` are untouched (verified: empty
  `git diff --stat` for both over `d252157ace..HEAD`); the diff carries no generated file, so no extraction was
  needed and the generator rule is moot here.
- **Tests that really exercise the change:** the PR adds no in-tree test for the new kernels. The parity test's
  check arm, on a P40 with the default switch, does route the covered types through the p40 kernels, but it
  compares against the dump arm's pre-#16 reference at the house activation-rounding tolerance, not bitwise against
  `sm61_grp_kernel` - so it is necessary but not sufficient for the bitwise claim. The real exercise is the card A/B
  with the identity gate (plan item 4), which is the manager's. The fixer's and report's CPU checks
  (`scratch/q5k_decode_check.cpp` 8M, `scratch/q6k_extract_check.cpp` 192M, `scratch/p40_take_check.cpp` 3.4M
  cases) verify the helper equivalences value-exactly; they are scratch, not in-tree coverage.
- **Paths outside the repo / secrets:** none in the code diff (scanned; the only grep hit was the word "tokens" in
  a comment). The report's references to the manager's pack dirs and the card box are by name only; the two
  `/opt/llm/saguaro/.venv/bin/python` mentions in the report are the sanctioned interpreter.
- **Switch registration:** `SAGUARO_P40_EXPERT` is in `serve/env_switches.py:1524` (sorted after
  `SAGUARO_P2P_HANDOFF`), classified NEUTRAL in `tools/test_repeatable_switches.py:418` (consistent with
  `SAGUARO_SM61_EXPERT_GRP`'s own NEUTRAL entry - a bitwise-same kernel choice is numerics-neutral), and documented
  at `docs/SETTINGS.md:2535`. It is not in the nv_defaults table, which is fine - the cc gate scopes it to 6.1.
- **CPU tests (the six the PR names, `ref/pr-25.md:54`), re-run here one at a time with the sanctioned venv
  python:** `tools/test_repeatable_switches.py` 5 tests OK; `tools/test_settings_doc.py` 5 OK;
  `tools/test_engine_env_names.py` 8 OK; `tools/check_hip_compat.py` rc 0 (but blind to device intrinsics - it
  cannot see H-1's class, so the AMD build is its real gate); `tools/check_pre75.py` rc 0, 186 Pascal-tier sources;
  `tools/gen_env_switch_table.py --check` rc 0. All match the report and the FIX-REPORT. No GPU ran; the only
  compiler work was the fixer's compile-only sm_75 nvcc passes (this box's CUDA 13.1 rejects `compute_61`).

## GPU / build gates left to the manager (none runnable here - no GPU, no CUDA 12.x, no ROCm)

1. The real sm_61 build: `tools/qfn/build.sh <dir> --cuda <CUDA 12.8> --arch 61` - the first gate on the ported
   and fixed code (the sm_75 compile-only passes here were clean; CUDA 13.1 rejects `compute_61`).
2. The AMD/HIP build - the gate that retires H-1: it FAILS as the PR stood and should now compile with the
   64-bit-shift form (or `tools/hip_syntax_check.py` with a ROCm install).
3. `sm61_expert_grp_parity` on the P40 - both arms now runnable under the default-on (H-2 reworked; the dump arm
   was never affected; fb-1B prints Q4_K and exercises #16's fallback on every switch setting).
4. The A/B + identity sweep and the 4-conversation runs - REPORT-pr25-review.md §4's commands
   (`p40_sweep.sh --only SAGUARO_P40_EXPERT=1`, TABLE=1, CONTEXTS 4096,61440, ID_TOKENS=500, both quants), with
   the ON arm's `saguaro p40-expert:` log line (L-1) as the took-effect evidence beside the timing. The bitwise
   identity gate (on-arm hash == off-arm hash per pair) is the ultimate confirmation of the same-bits claim; any
   difference blocks the merge.

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md is in neither this worktree nor its git history, so no engine SPEC rule ids could be named; the change is a self-contained kernel/switch port that touches no cross-cutting architectural contract; conformance was checked against the tools/review_lint.py contract the REVIEW-BRIEF names - run from the q1-p0-review-lint branch's copy into scratch/, it prints OK)