VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT - p4-unit-3

Reviewed `git diff 80ea09b5e87b14c1cdd5d56db897439f2e1a249f..HEAD` (2 commits: `b896b976b7` the move,
`0719177391` the report; 7 files, +604/-39) against PLAN-p4-unit-3.md and REPORT-p4-unit-3.md. CPU only - no GPU
binary, engine or nvidia-smi run; the manager-owed GPU list is confirmed below, not run.

The move is sound. The two lambdas left main() verbatim modulo exactly the disclosed capture-read rewrites, the
reference/value split in `GroupPolicy` is provably equivalent to the `[&]` capture (the one once-read,
`stages.size()`, has no mutator in range - checked), the HIP-guard view is identical between `strata` and
`strata_sched` in every CMake arm by construction, behaviour is unchanged on every path (there is no feature
switch - the moved code is the always-on path), and the new test pins the moved behaviour and really exercises it.
No correctness bug found. The four findings are all disclosed by the report; none blocks the merge.

## Findings (by severity - all nits, all disclosed)

**N1 - stale "resolved below" pointer in the moved doc comment (nit, next cleanup).**
engines/qfn/src/sched/group_policy.cpp:32 - the moved comment's "the groups as resolved below" pointed down main()
before the move; in the new file `batch_groups_for` is defined ABOVE `slots_in_windows` (group_policy.cpp:14 vs
:35), so the pointer is wrong within the file as well as across the include. Kept byte-identical per the verbatim
standard (REPORT open question 3, p4-unit-2's N2 precedent) - correct call for this commit; fix the comment in the
next cleanup. The header's own doc (engines/qfn/include/strata/sched/group_policy.hpp:41-45) reads correctly
("the groups as resolved by batch_groups_for").

**N2 - namespace is the tree's convention, not ARCH's target naming (nit, manager's call).**
engines/qfn/include/strata/sched/group_policy.hpp:20 (`strata::sched`) follows p4-unit-1's `strata::spec` /
p4-unit-2's `strata::turbo`; ARCH 8's sched/ = Scheduler (ranks, admission, StepPolicy, ReadPipeline) is the
target state. A rename is a change beyond the move - flagged not made (REPORT open question 1). No action owed
here.

**N3 - the report is committed, the plan said "untracked" (nit, house precedent).**
Commit `0719177391` adds REPORT-p4-unit-3.md (310 lines, the only file in it). The plan's note said untracked;
the report discloses the deviation (REPORT section 7 item 6) with the house precedent: REPORT-p4-unit-1.md and
REPORT-p4-unit-2.md are both tracked, force-added past the same shared info/exclude (the `REPORT-p4-unit-3.md`
entry at line 1761 re-verified here via git's own `check-ignore --no-index` resolution). All three required
content pieces are present and their claims re-verified by this review (regions moved + lines: REPORT section 2
table; expected conflicts per branch: section 6, two of its simulations re-run - see Verification). The tracking
status is the only deviation; nothing required is absent.

**N4 - unit choice: sched/ (M10) taken, not sample/ (M9), the map's lower-collision unit (disclosed deviation,
reviewed and accepted).** PLAN-p4-unit-3.md:4-5 scopes "sample/ or sched/ per the map" and names "the next unit
the split map rates lowest-collision". The report (REPORT section 1) took sched/ because sample/ has no movable
slice: every one of its regions is device-coupled and would fail the plan's own binding "behaviour identical
(build, ctest, the launch-order check p4-unit-1 used)" - a moved body making device calls cannot pass it. Spot-
checked at the base file (scratch/review/base_generate.cpp, from 80ea09b5e8): R34 - `native_head.run` (:9815),
`routed_cudaMalloc` (:9818, :9827, :10228), `cudaMemcpyAsync` (:9846), `device_sync` (:9852, :10104); R48 - the
watchdog sampler with `std::this_thread` + `progress_now_ms` + `file_tier_activity`/`disk_wait_thread_count`
(:16038-16060), `mtp_on` reading `mtp.vram_bytes()` (:15976), `slot_state` reading `vmm_available`/`session_bytes`
(:15983-15986); R60 - `vk.copy_logits` (:18983), `vk.nonfinite_in` (:19008), `vk.batch_out` (:19085),
`cudaEventCreateWithFlags`/`cudaMemcpyAsync` (:19224-19225). The claims hold. Both candidates are plan-named;
the report's choice is the only one satisfying all of the plan's binding requirements, and the per-branch
collision analysis is documented (REPORT section 1.1) with its core claims re-verified here (int-p3c's
generate.cpp merge clean; no branch references `batch_groups_for`/`slots_in_windows` outside generate.cpp -
`git grep` over all five generate.cpp-touching branches). The map's M10 row names R31 first (scratch/p4/
P4-SPLIT-MAP.md:329; R31 row :184 - 7014-7200, `batch_groups_for`/`slots_in_windows`/`slot_drop`/`bslot_ss`),
and the move took exactly the map's R31 pure half, leaving `slot_drop`/`bslot_ss`/`resolve_groups_auto` (the
latch-lifetime reason at REPORT section 2.3 is sound: `groups_said` is declared at generate.cpp:6974, after the
struct's required construction point :6904, so a reference member would dangle).

## Verification performed by this review (CPU only, plan-named tests, one at a time)

- **Verbatim re-check:** the base lambdas extracted from 80ea09b5e8 (scratch/review/base_bgf.txt :6891-6906,
  base_siw.txt :6937-6953) equal the new bodies (group_policy.cpp:14-30, :35-48) modulo exactly the disclosed
  rewrites (`o.*` -> `st.*`, `(int) stages.size()` -> `st.later_stages`, `piped_mtp_env` -> `st.piped_mtp`,
  `!stages.empty()` -> `st.later_stages > 0`, the nested call re-qualified, the return type made explicit -
  `resolve` returns `Result` by value, batch_groups.hpp:52, so the explicit type matches the deduced one). The
  4-line doc comment moved byte-identical.
- **State-struct equivalence:** `later_stages` is the only once-read of a mutable source - the local `stages`
  (generate.cpp:5672) has its sole `push_back` at :5718 (before the struct at :6904-6905); a range scan of
  :6900-7215 finds no other mutation of it (the :13674/:18809/:18837/:20133/:24976 hits are other structs'
  members). `piped_mtp_env` is `const bool` (generate.cpp:6884) - value copy safe. `batch_mtp` rides as
  `const bool&` - the validation block's `batch_mtp = false` (~:6925) is seen through the reference as the capture
  saw it. The Options fields ride by reference - `resolve_groups_auto`'s `o.batch_groups` write (:6978) is visible
  to the second call, as before. Aggregate-init order matches the declaration order (group_policy.hpp:26-33 vs
  generate.cpp:6904-6905); the test's Ctx order matches too (group_policy_test.cpp:36-48).
- **Build:** the report's fresh CPU-only build dir (scratch/build-qfn-new, CUDA=OFF/HIP=OFF/tests=ON) is current
  - incremental `cmake --build` = "ninja: no work to do"; the report's logs show 325/325 zero-warning.
  generate.cpp's `-fsyntax-only` gate re-run here (metal_compat stub, the report's command): **rc 0, zero
  output** - the edited 31K-line TU (31,304 -> 31,278 lines, counted) compiles clean. Note the CPU-only build has
  no `strata` target, so this gate is generate.cpp's only compile coverage on this host - as in p4-unit-1/2.
- **ctest re-run (full, -j4):** **129/131** - `group_policy_test` #52 OK, `batch_groups_test` #85 OK (the pure
  `resolve` library the adapter feeds), `registry_test`/`draft_glue_test` OK; the 2 failures are
  `pool_tasks_test` (Timeout) + `pool_cores_test` (Failed) - the exact pre-move baseline pair (128/130,
  scratch/p4/ctest-base.log), i.e. this host's known env pair, one for one; 4 GPU-gated skips. `group_policy_test`
  alone: rc 0. No test changed from answered to refused; the suite grew 130 -> 131 additively.
- **Test quality:** all 17 `check()` arms traced against `resolve`'s logic (batch_groups.hpp:52-69) - every
  expectation correct (default resolution; SAGUARO_BATCH_MTP_SERIAL set/unset both arms in-process; the `mtp_on`
  parameter vs the state flag; adapt_async; the nv guard arm unset/=0; the clamp's ask/as-split/walk-down cases
  and the `st.batch` mutate-and-restore through the reference). 16 arms compile on this non-HIP build (the
  `#if !defined(SAGUARO_USE_HIP)` block's 2 vs the HIP block's single-check guard arm - the report's count is
  exact). `kVerifyMaxT` is `inline constexpr` (verify_kernels.hpp:22) and batch_groups.hpp is header-only - no
  kernel-TU link dependency for `strata_sched`.
- **CMake / guard view:** `strata_sched` (CMakeLists.txt:2084-2092) sits beside `strata_spec`/`strata_turbo`,
  unconditional; `_strata_gpu_runtime_target` is set only in the gfx906-compat (:386), CUDA (:460) and HIP (:464)
  arms; `SAGUARO_USE_HIP` is defined nowhere else than `strata_hip_runtime`'s INTERFACE (hip_backend.cmake:106),
  and both `strata` and `strata_sched` link the same runtime target - so the moved body's guard sees exactly the
  define generate.cpp sees in every arm (CUDA/HIP/gfx906-compat/CPU-only/Metal); the test target links the same
  target (:2151-2153) so the test TU's view matches the library's. The Metal host list gains the file
  (metal/CMakeLists.txt:126) beside the p4-unit-1/2 entries; group_policy.cpp carries zero cuda names. The
  generate.cpp diff is exactly +12/-38: +1 include (:34), +6 the struct block (:6900-6905), 5 qualified call-site
  rewrites (:6913, :6914, :6954, :6976, :7204 - same statements, same arguments, same positions), -33 the moved
  lines. Nothing else touched.
- **Merge simulations re-run here:** generate.cpp clean (merge-file rc 0) against int-p3c (merge-base
  8136ddd990, as the report says), p3-mem-thread-pregrow, p3-pause-engine, p5-conv-identity, p6-exact-verify;
  metal/CMakeLists.txt vs p6-kernel-registry: exactly ONE conflict (:135-153) - ours' p3-binding-probe
  `binding_selftest.cpp` lines vs theirs' `../../include` path change, adjacent lines, keep-both-sides trivial;
  this move's own host-list line (:126) merged clean. Both match REPORT section 6. The p5-conv-identity N1 carry
  verified on that branch: unqualified `Turbo tb;` (:20867) / `turbo_key(tb, key, val);` (:20882) - pre-existing
  there, ~14k lines from this move, correctly disclosed as a merge carry, not this move's.
- **Brief checks:** no locks, no threads, no stdout in the moved bodies (zero printf in group_policy.cpp; the
  call sites' stderr messages unchanged); serve/qfn_engine.py 0-line diff (the extract tool not owed) and no
  generated file in the diff; no paths outside the repo in the code diff (0 hits) and no secrets; commit hygiene
  clean - 2 commits, named-path adds only (6 files + 1 file), no Co-Authored-By/Claude-Session/Assisted-by
  trailers (the single grep hit is the report commit's own body text naming the strings); no `git add -A`
  footprint, no stash. The launch-order check the plan names: no launch-trace test exists in the tree
  (re-verified: 0 matches over tests/, engines/qfn/tests/, serve/, tools/), and the report's three substitute
  arms hold (no device/kernel/clock in the moved bodies - read + diffed; the 5 reference lines identical
  statements/arguments; no compile flag or kernel-target input changed - G0's premise; the card-side G0
  confirmation is the manager's).

## GPU work owed to the manager (confirmed listed in REPORT section 5, none run here)

1. The `strata` target's real builds with the moved file: CUDA (nvcc), HIP (hipcc - the arm exercising the
   `strata_sched` -> `strata_hip_runtime` link and the guard's exclusion), Metal (macOS - the metal/CMakeLists.txt
   list change is compile-unverified on this host), the gfx906-HIP-compat arm, Windows clang-cl.
2. G0 (build-identical kernel inputs) on the CUDA and HIP arms; G1 not owed (no behaviour path changed).
3. Card-side status of the host-env pair (pool_tasks_test timeout, pool_cores_test).

## Plan conformance

PLAN-p4-unit-3.md carries no numbered items (one paragraph); its requirements are the rows below. No PLAN-UPDATE
or RCA file is named by the plan.

| # | Requirement (PLAN-p4-unit-3.md) | Status |
|---|---|---|
| 1 | Base: p4-unit-2 | done - `b896b976b7`'s parent is `80ea09b5e8`, p4-unit-2's reviewed tip |
| 2 | Read ref/REPORT-p4-unit-2.md (worktree, else the p4-unit-2 branch) and REPORT-p4-split-map.md | done - REPORT-p4-unit-2.md is in the worktree root (the plan's ref/ fallback not needed); the map + its report were read via `git show` (the branch is not in this history - REPORT open question 4) and the scratch/p4/ copies are byte-identical to the branch's docs/dev/P4-SPLIT-MAP.md + REPORT-p4-split-map.md, re-verified here |
| 3 | Take the next unit the map rates lowest-collision against the seven named branches - sample/ or sched/ per the map | done with a disclosed deviation (finding N4) - sched/ (M10) R31's pure half taken; sample/ (M9) is the lower-collision unit but has no device-free slice (spot-verified above), so moving it would break the plan's binding behaviour-identical requirement; both are plan-named candidates |
| 4 | Move it the same way: a verbatim move commit (explicit state struct for the captured locals), separate from any cleanup | done - `b896b976b7`: verbatim bodies + the explicit `GroupPolicy` state struct; no cleanup commit was needed (the move forced none); the commit carries only the move, its build wiring and the additive test |
| 5 | Behaviour identical (build, ctest, the launch-order check p4-unit-1 used) | done - build + ctest + syntax gate re-run here (129/131, the pre-existing pair only; syntax rc 0); the launch-order check: no launch-trace test exists (re-verified 0 matches), the report's three substitute arms hold (above) |
| 6 | REPORT-p4-unit-3.md untracked: regions moved, lines, expected conflicts per active branch | done with a disclosed deviation (finding N3) - committed as `0719177391` per house precedent (unit-1/2 reports tracked past the same info/exclude:1761); all three content pieces present (REPORT sections 2 and 6), claims re-verified |

No required item is absent or put off by the coder; the two deviations are disclosed in the report with precedent
and justification, and both were re-verified above. No test weakened (group_policy_test is additive; suite
130 -> 131; nothing answered -> refused).

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md is absent from this worktree and from git history;
the move touches no spec rule - the p4-split-map re-review's precedent line).

This file is the only one written; nothing else edited or committed.