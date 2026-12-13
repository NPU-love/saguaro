# REVIEW-RESULT - port-zerocopy-combine (review of cde67168cb..HEAD, 5 commits)

**Verdict: MERGE-WITH-NITS** - no correctness bug found; the nits below are cosmetic / disclosed-residual and none
blocks the merge. The card gates (the report's manager list) remain owed before the switch is defaulted on - the
house rule, which the report already states (switch ships default-off).

## Scope

`git diff cde67168cba1de508992100b75664a22f5af2f84..HEAD`: 8 files, +269/-12 - NOTICE.md,
REPORT-port-zerocopy-combine.md, engines/qfn/include/strata/kernels/native_moe.hpp,
engines/qfn/src/core/verify.cpp, engines/qfn/src/kernels/cuda/native_moe.cu,
engines/qfn/src/kernels/native_multi_parity.cpp, serve/env_switches.py, tools/test_repeatable_switches.py.
Commits 0fc0808966 (kernel), 74d11e19e9 (wiring), 79f9b0e823 (parity test), 7bb4a2df5c (NOTICE), 280c0765bb (report).
Upstream reference: scratch/pr9539.diff (Strata PR #9539).

## What I verified (file:line)

**Kernel (native_moe.cu:106-162, native_moe.hpp:19-22).** The hit-row form `p0 = make_float4(0.0f + hh.x, ...)`
(:132-138, :144-150) is byte-faithful to upstream's hunk (scratch/pr9539.diff:236-268). Bitwise argument holds:
every existing source of a hit row's part is +0.0 - `copy_rows_from_mapped_kernel` writes +0.0 for hit rows
(elementwise.cu:258-260), and the device_plan_ branch's `m_ymiss_` hit rows are the pool's memset (+0.0,
expert_source.cpp:5468-5476, "y_miss is a REUSED pinned buffer") - so old `parts(+0.0) + hit` and new `0.0f + hit`
are the same IEEE add, including the -0.0 -> +0.0 and NaN cases. The edit is unconditional (as upstream's), but
`native_moe_combine_multi_hits_added` has exactly one production caller (verify.cpp:2693; grep-verified the only
other users are the parity test and the header) and that caller's every reachable source zeroes hit rows, so no
existing path's values move. Dropped picks (w == 0) are skipped before any read (:143); expert 0 cannot be a
repeat (elementwise.cu:252-254), and a non-hit expert-0 row is read from the same place old code read it.

**Wiring (verify.cpp:2645-2679, :2693).**
- `zero_copy_combine_on()` (:458-461): `SAGUARO_ZERO_COPY_COMBINE`, `std::atoi != 0`, default off; same static-lambda
  pattern as the tree's other switches; no `STRATA_*` getenv exists in the tree (grep-verified).
- Feature OFF is behaviour-unchanged: with `zc_here` false, `hits_in_combine` (:2651-2653) reduces to the old
  expression term-for-term (`fuse_hits_on() && !prof_on_ && !remote_opt_ && !sg_gated_[grp] && dec_batch && n > 1 &&
  native_moe_combine_enabled() && n <= 8 && supported(parts_...)`) plus the new 16-byte `hit_out` alignment check
  (:2647) - which upstream added and which is a pure hardening: `native_moe_combine_multi_hits_added` already
  validates `hits` alignment and throws (native_moe.cu:208), so the check converts a would-be window failure into
  the scalar fallback. The `fuse_rows` hoist (:2645) is a side-effect-free expression moved above the
  `device_plan_` branch; `combine_hits_ok` adds only an atomic load and pointer tests on windows that previously
  short-circuited earlier. `parts_out` is a per-call local (:2585); its reassignment (:2679) is read only by the
  gated combine (:2688 - unreachable when `zc_here`, which requires `!sg_gated_[grp]`) and the hits-added combine
  (:2693); every later use goes through `parts_` directly (:2697-2705). The `ar_on()` branch (:2603-2606) and the
  `device_plan_` branch (:2654-2657) are untouched in effect (`zc_here` requires `!device_plan_`; our tree has no
  `peer_autonomous_`, so upstream's `!(device_plan_ && !peer_autonomous_)` correctly becomes `!device_plan_` -
  essential, since a device-planned group's `m_ymiss_` rows are not written by the pool and a zero-copy read there
  would consume the reused buffer's stale contents).
- The n <= 8 bound is not lost on the zc path: `native_moe_combine_hits_supported` enforces `n_tok` 1..8
  (native_moe.cu:201-204), which `zc_here` calls with `m_ymiss_` as `parts` (:2649) - larger windows fall back.
- Ordering: the flag wait still runs before the combine (`!fuse_rows` is a `zc_here` precondition, so the
  `if (!fuse_rows)` wait at :2659-2664 executes; the `m_bal_` stamped variant is covered too), the same gate the
  copy ran behind; the combine is queued on the same stream `cs`. Mapped-read visibility is the copy's own
  guarantee (the copy kernel read the same mapped rows behind the same wait).
- `m_ymiss_` is a `cudaHostAllocMapped`/`hipHostMallocMapped` block (verify.cpp:944, :480-493) - page-aligned;
  the `tb * K * N` float offset stays 16-byte aligned whenever `N % 4 == 0`, which `native_moe_combine_hits_supported`
  requires, so the vec4 kernel's float4 reads are aligned on both sides.
- One window site only: upstream's first hunk (a second, simpler window in their verify.cpp) has no counterpart
  here - `copy_rows_from_mapped*` and `moe_hit_add` each have exactly one call site in this tree (grep-verified),
  and the port covers it.
- The `pcie_mode == 2` staging rebases (:2629-2634) touch expert blobs (`p_ptr2`), not `m_ymiss_` rows - no
  interaction. No locks added, no threads added, no engine stdout added (upstream's `notef` line is correctly not
  ported - this tree has no `strata::dispatch::notef`). Statics are function-local lambdas (thread-safe init).

**Parity test (native_multi_parity.cpp:192-271).** Exercises the real kernel from both sources: the fused path's
zeroed VRAM parts (:218-220, :228-229) and a `cudaHostAllocMapped` block whose hit rows hold NaN (:230-236) - one use of a
hit-row part would poison the sum and fail the memcmp, so the block pins "never read" by value. The old path
(hit rows zeroed + `moe_hit_add` + `native_moe_combine_multi`, :217-226) and the contract's host replay
(:238-253) are both compared by memcmp, n = 1..8, random hit subsets including the empty-dst case
(:205-212, allocation guarded there). Signatures match the headers (s2_expert_grouped.hpp:91-92,
native_moe.hpp:23-24); `moe_hit_add` and `native_moe.cu` are both in `strata_kernels` (engines/qfn/CMakeLists.txt:674,
:685), and the test target exists (:1602-1605). It needs a card - correctly left to the manager.

**Switch registries.** `serve/env_switches.py:1891` and `tools/test_repeatable_switches.py:759` (NEUTRAL, like
SAGUARO_FUSE_HITS/WAIT - a perf switch `--repeatable` does not touch). No docs file in this tree catalogues
SAGUARO_FUSE_* switches, so no doc omission. `serve/qfn_engine.py` is untouched and contains nothing this port
changes (no C++ switch/verify content; grep-verified) - no regeneration owed; the generator
tools/saguaro/extract_qfn_engine.py no longer exists in this tree (deleted by ancestor 3b064de7d9), and the
brief's rule about it is moot since the file did not change.

**NOTICE.md:302-310.** Credits the combine half of Strata PR #9539 (MIT), names the DMA half N/A and the
measurements as upstream's - the plan's credit rule is met.

**Report accuracy.** Every file:line the REPORT cites checks out (verify.cpp:459/2648/2659/2666/2679/2693,
native_moe.cu:106/135/147/49-51, elementwise.cu:252-254/259-260/262-263, expert_source.cpp:5468-5475,
native_multi_parity.cpp:192, test_repeatable_switches.py:759, env_switches.py:1891). The gfx12 note is correct:
HIP `fuse_wait_on` defaults on for gfx12 (verify.cpp:392-406), `fuse_rows_on` follows it (:417-419), and `zc_here`
excludes `fuse_rows` - so on the 9070 XT the switch needs `SAGUARO_FUSE_WAIT=0` to do anything, exactly as the
report's manager item 5 says. On CUDA, `fuse_rows` defaults off (Turing defaults `fuse_wait_on` to 2, not 1:
:408-413, :421), so T4/P40 need no extra env.

## Tests I ran (CPU only, one at a time; no GPU, no engine, no nvidia-smi)

- `python3 -m unittest tools.test_repeatable_switches` - 5 tests OK.
- `python3 tools/gen_env_switch_table.py --check` - rc 0 (serve/env_switches.py current).
- `python3 tools/check_hip_compat.py` - rc 0 (the SyntaxWarning at `<string>:1` is the tool's own pre-existing
  output; the tool file is untouched by this diff).
- `python3 tools/check_non_linux.py` - 30 of 31 checked clean, 1 skipped (`mtp.cpp`, no ggml.h checkout -
  pre-existing, as the report says); `verify.cpp` is in the checked set.
- `nvcc 13.1 -std=c++20 -arch=sm_75 -Iengines/qfn/include -c engines/qfn/src/kernels/cuda/native_moe.cu` - rc 0
  (re-run of the report's T4 compile; the .o went to scratch/review_native_moe_sm75.o). No hipcc on this box -
  the HIP compile stays on the manager's list, as disclosed.

## Findings by severity

**Critical / major:** none.

**Nits (non-blocking):**

1. `engines/qfn/src/kernels/native_multi_parity.cpp:266` - the new line's label is 65 characters in a `%-52s`
   column, so it widens the table by 13 spaces. Cosmetic.
2. `engines/qfn/src/kernels/native_multi_parity.cpp:203` - weights are `(1 + rng() % 1000) / 1000`, never 0, so
   the new block does not exercise the w == 0 skip (native_moe.cu:143) against a NaN/garbage row; that skip is
   pre-existing behaviour and the report's comment discloses the reasoning, but a single w == 0 case with a poison
   value would pin it too. Optional follow-up, not owed.
3. `engines/qfn/src/core/verify.cpp:2665` - `stamp(l, 23, grp)` still fires on the `zc_here` path where no copy
   ran, so the profiler's stage-23 count now includes zero-copy windows. Profiling semantics only; harmless, and
   arguably right (the window's CPU-rows stage completed).

**Disclosed residuals (accepted, as the REPORT states them):**

4. The kernel edit is unconditional; its 0-ULP guarantee on existing paths rests on the hit-row-is-+0.0 invariant
   (REPORT open question 3). Pinned by the parity test's fused-path block and owed to the card parity run
   (manager item 3). The invariant holds at every current call site (verified above), so this is a maintenance
   note, not a defect: a future caller of `native_moe_combine_multi_hits_added` that leaves non-zero parts under
   hit rows would silently change values - the header contract comment (native_moe.hpp:20-22) now names the rule.
5. Our gain is unmeasured (upstream's +1.9-6.2% is their cards); the switch ships default-off until the manager's
   A/B (items 3-4) says exact AND faster - the house rule, correctly applied.

## GPU tests left to the manager (unchanged from the REPORT's list, confirmed appropriate)

1. Engine build on the card boxes, CUDA and HIP (the HIP compile of native_moe.cu is owed - no hipcc here).
2. `native_multi_parity` build + run (expect `native_multi_parity OK`, the new hits-added line bitwise, 8 cases).
3. 0-ULP parity A/B on T4 and P40 RAM-expert decode, `SAGUARO_ZERO_COPY_COMBINE` unset vs `=1`, `--expert-cache <N>`
   pinned for both arms; tokens/logits bitwise.
4. Decode tok/s A/B, same two arms.
5. 9070 XT (if run): `SAGUARO_FUSE_WAIT=0` on BOTH arms or the switch silently does nothing there.
6. House rule: default on only if exact AND faster; until then the switch stays default off (as shipped).

## Process compliance

Stayed inside the worktree (relative paths only, scratch/ for the one .o); no GPU, no engine, no nvidia-smi; no
sub-agents; no code edited; no `cd`, no `git stash`, no `git add -A`. `serve/qfn_engine.py` untouched. The only
file written is this REVIEW-RESULT.md, committed alone.