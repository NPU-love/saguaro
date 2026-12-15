# REVIEW-RESULT-sm61-grp-sm75-optin - review of `saguaro/q1-sm61-grp-sm75-optin` (SAGUARO_SM61_EXPERT_GRP_SM75, the T4 opt-in)

**VERDICT: MERGE-WITH-NITS**

Reviewed `git diff aaf9e5805a68cb598fca0620db7a5a79ad56b708..HEAD` (int-1310d, 5 commits: e12da6441d the switch +
precedence, b94e8720d1 the parity test on sm_75, fc76348097 the switch table + repeatable list, 5f60012041 the
SETTINGS.md row, 1203e0f871 the REPORT) against PLAN-sm61-grp-sm75-optin.md and REPORT-sm61-grp-sm75-optin.md.
Eight files, +282/-24. No code was edited by this review; the only command that touched the tree was the one
plan-named CPU test below. No GPU of any kind was touched (no CUDA/HIP binary, no engine, no nvidia-smi load).

## Findings

### Nits (do not block the merge)

1. **The sm75-mma branch's one-shot "took" line can fire when the branch yields to grp** -
   `engines/qfn/src/kernels/cuda/iq_kernels.cu:6399`: `if (sm75_mma_fits(L, s) && !grp_wins)` evaluates
   `sm75_mma_fits(L, s)` first, and the query emits its one-shot `saguaro sm75-mma:` note inside the call
   (`iq_kernels.cu:4754` -> `sm75_mma_note`, `iq_kernels.cu:4730`), the line the code itself documents as "the card
   test's proof it ran" (`iq_kernels.cu:4727-4729`). So with `SAGUARO_SM75_EXPERT_MMA=1` and both grp switches on
   on a 7.5+ card, the note prints although the branch yields and no mma kernel runs - a card test gating on that
   line would wrongly conclude mma took. Fix: `if (!grp_wins && sm75_mma_fits(L, s))` - short-circuits, and is
   behavior-identical whenever `grp_wins` is false (everywhere today). Same family as the report's disclosed open
   question 1 (`native_expert_sm75_mma_takes`, `iq_kernels.cu:6356`, does not consult the precedence); worth fixing
   together with it if the manager's `iq_multi_parity _sm75_mma` arm ever runs under the A/B's switch config.

### Observations (no action owed; recorded for the record)

1. **On a 7.5 card the parity test's tolerance cases pass even if the grp kernel never ran.** The dump arm's
   reference is what the card answers with the switches off (`sm61_expert_grp_parity.cpp:333-334`; on a T4 that is
   KQL - `kql_bits()`' Turing default 3, `iq_kernels.cu:4404-4421`), and if the check arm's precedence were broken
   the check arm would run KQL too and match the reference bitwise - rel L1 0, under the 3e-2 bound
   (`sm61_expert_grp_parity.cpp:243`). So the test exercises the kernel's numerics on T4 (it would catch a kernel
   bug given working dispatch, and the bitwise arms pin the declined shape/type) but cannot by itself prove the
   switch took effect there; the report correctly places that proof in the manager's A/B log-line check
   (REPORT §5.2: both log lines, the KQL/V2K lines going quiet). The property is inherent to the two-arm design
   and equally true on the P40 - not a regression of this diff. A positive assertion (the check arm's stderr
   carrying `saguaro sm61-expert-grp:`, or at least one tolerance case with rel L1 > 0) would make the 7.5 arm
   self-proving; the manager's §5.1 settling pair is the real gate either way.
2. **Log-line timing shifts when the first switch is explicitly on.** With `SAGUARO_SM61_EXPERT_GRP=1`, the
   `saguaro sm61-expert-grp:` line can now print on the first `native_expert_grouped` call of any type, because
   `sm61_grp_precedence` reads the switch on every call (`iq_kernels.cu:6390` -> `sm61_expert_grp.cuh:240`),
   where at base the read happened only when a covered-type `launch_gu`/`launch_down` head ran
   (`iq_kernels.cu:5027`, `iq_kernels.cu:5121`). Informational only - the documented meaning ("the engine says
   ... when the switch is read on", the `SAGUARO_SM61_EXPERT_GRP` row of `docs/SETTINGS.md`) still holds, and
   with the default off nothing prints on any card, so the feature-OFF clause is untouched.

## What was verified (with the evidence)

1. **Correctness of the precedence** - `sm61_grp_precedence` (`sm61_expert_grp.cuh:239-246`) is exactly the
   launch's own guard set (`sm61_grp_launch`, `sm61_expert_grp.cuh:250-251`: GRP on, `n_embd == kGeoN`,
   `n_ff == kGeoFF`, no tail, `kGeoN == 2048`, `cc_ok`, `down_off % 16 == 0`) plus dev class 3 (7.5 with the
   switch) and both halves' types in {8, 12, 13, 14} - the same set as the kernel's `if constexpr` instantiation
   (`iq_kernels.cu:5027`, `iq_kernels.cu:5121`) and the kernel's four type branches (`sm61_expert_grp.cuh:82`
   Q6_K, `:108` Q8_0, `:128` Q4_K, `:150` Q5_K). Wherever the predicate is true the launch is guaranteed to take
   the whole call; no path yields a branch and then declines the kernel. Uncovered types (Q5_1 7 among them) keep
   the paths below, as documented. The predicate is false before any device query when either switch is off
   (`sm61_expert_grp.cuh:240-241`).
2. **The four yielding branches are the complete set on sm_75** - S26 (types 21/20, `iq_kernels.cu:6372`),
   sm75-mma (`:6399`, gated), KQL (`:6426`, gated), v2k (`:6487`, gated), fused_gu / LDS / AMD gu (types
   16-23/29/42, `:6543-6600`), fused SwiGLU (`:6555`, gated), expdec gu (types 16/17/18/21/22, `:4267-4269`),
   expdec down (`!kQwen4` + 20/42, `:4271-4273`), down_ws (n_ff 640 + d 20/42 + cc 6.x, `:5424-5438`), LDS/AMD
   down (d 20/23/42), trellis down (144/146) - none meets a covered layout (2048/512, types 8/12/13/14). Turing's
   exp mode (4; `sm75_down_em` 4->0 past 30 groups, `:6295-6304`) routes covered types to `launch_gu` /
   `launch_down`, whose heads try the grp kernel first (`:5027`, `:5121`). The report's "no gate was needed
   elsewhere" claim holds.
3. **Feature OFF is byte-identical** - with either switch unset: `grp_wins` false (`iq_kernels.cu:6390-6393`),
   the four `&& !grp_wins` gates are pure conjunctions (`:6399`, `:6426`, `:6487`, `:6555`), and
   `sm61_grp_cc_ok()` == (class >= 2) (`sm61_expert_grp.cuh:227-229`) equals the base's `per_dev == 2` because
   class 3 requires the switch (`:221`); HIP returns 1 as before (`:210-211`). The parity test's dump arm is
   unchanged and the card gate widens only on 7.5 (`sm61_expert_grp_parity.cpp:346-350`) - the intended feature.
   The T4 defaults table (`nv_defaults.cpp`) and the test's case structure are untouched (not in the diff).
4. **A P40 keeps today's precedence** - dev class 2, never 3 (`sm61_expert_grp.cuh:222`: class 3 requires
   maj 7 / mnr 5), so `grp_wins` is false on 6.1 whatever the switch says; the switch is routing-inert there
   (its log line when explicitly set is the only observable difference - disclosed, REPORT §4).
5. **Locks, threads, stdout** - no new locks and no nested acquisition anywhere in the diff. The two switch reads
   are C++11 magic statics (single thread-safe initialization, `sm61_expert_grp.cuh:184-193`, `:197-206`); the new
   stderr line follows the sibling's one-shot pattern, so no interleaving regression. `sm61_grp_dev_class`'s
   per-device cache (`:208-226`) is the same lock-free shape as `gu_swiglu_on` (`iq_kernels.cu:5072-5096`) and
   `sm75_mma_device` (`:4711-4724`) - a benign same-value race at worst - and the switch is read once per process,
   so the cached class cannot go stale under it (report open question 6).
6. **Generated files** - `serve/qfn_engine.py` untouched (last changed at the base, 0c561f79cf; not in the diff),
   so no `tools/saguaro/extract_qfn_engine.py` run was owed, as the report says. `serve/env_switches.py` carries
   the one generated addition (`:1772`); I ran `tools/gen_env_switch_table.py --check` myself: rc 0, and the table
   is 1896 switches, sorted in file, the scan picking the new `std::getenv` up (`tools/gen_env_switch_table.py:22-23`).
   `tools/test_repeatable_switches.py:647` classifies the new read NEUTRAL beside its sibling - consistent with the
   module's definition (level 1 neither forces nor inerts a card-routing switch; the sibling is NEUTRAL too) and
   with the read regex (`:29`). I did not re-run that module (not a plan-named module); the classification checks
   out by reading.
7. **Tests exercise the change** - the ctest check arm's ENVIRONMENT carries both switches
   (`engines/qfn/CMakeLists.txt:1523`), verified in the generated
   `scratch/build-sm75-optin/qfn/CTestTestfile.cmake:257-260` (fixture pair, SKIP_RETURN_CODE 77 and TIMEOUT 300
   unchanged). The test sets both switches before the first kernel call (`sm61_expert_grp_parity.cpp:331-334`)
   and the bitwise arms stay bitwise on a T4 through the declined shape (2560, `:368`) and uncovered type (42/42,
   `:369`) - both fail the precedence and `sm61_grp_launch` declines them too, so both arms run the same per-entry
   kernels; fb-1B (`:393-416`) keeps exercising the kernel's byte-copy path (the in-kernel base check,
   `sm61_expert_grp.cuh:58-66`). `SAGUARO_Q6K_EXPERTS=ON` in the build
   (`scratch/build-sm75-optin/qfn/CMakeCache.txt:989`), so the type-14 instance is compiled and tested
   (`sm61_expert_grp_parity.cpp:358-362`). I ran one plan-named CPU test directly:
   `ctest --test-dir scratch/build-sm75-optin/qfn -R "^nv_defaults_test$"` - passed (0.00 s), confirming the T4
   defaults table the plan says stays is intact. The coder's full CPU-subset run (174 one at a time: 172 passed,
   `pool_cores_test` and `pool_tasks_test` failing, `scratch/ctest-cpu-results.txt:101,104`) is on record; both
   link only `strata_kernels_cpu`, built solely from `src/kernels/cpu/*` which the diff does not touch, and the
   failures are host topology / timing on this 2-NUMA box - attributed to the host, and I concur; the report's
   open question 5 (base confirmation) is the right follow-up.
8. **Build** - `scratch/build-sm75-optin.log` ends `[202/202] Linking CXX executable saguaro-qfn` with 275 warning
   lines, all at pre-existing spots: zero in `sm61_expert_grp.cuh`, and none in the edited `iq_kernels.cu` region
   (the qwen4-copy warnings sit at 3828/3939/3956/4107/4190/5675/6056 - baseline lines, log lines 1880-2006,
   2112). Both geo copies compiled (`iq_kernels.cu.o`, `iq_kernels_qwen4.cu.o`, log lines 1879, 2010). The
   sub-build log has 25 warning lines, zero in `sm61_expert_grp_parity.cpp`
   (`scratch/build-sm75-optin-tests.log:171,517` - the parity object and link are clean).
9. **No paths outside the repo, no secrets** - the eight files reference only repo-relative paths; the CMake test
   uses `${CMAKE_CURRENT_BINARY_DIR}`; no credentials or tokens anywhere; the report's cmake line uses `$PWD`
   (the worktree's own path) and the system nvcc.
10. **Commits** - five, each touching exactly the files the report's table names (checked with `git show --stat`);
    no Co-Authored-By / Assisted-by / session trailers (`git log --format=%B | grep`: none); working tree clean;
    REPORT tracked, PLAN and REVIEW-BRIEF untracked per the house convention.

## GPU owed to the manager (nothing run here)

Unchanged from REPORT §5, and none of it was run by this review: the settling parity pair on the T4 and the P40
(it has never run on any card), the plan's A/B with the two log lines and the KQL/V2K lines going quiet, the KL
confirmation flow, the 116 GPU tests (`scratch/ctest-gpu-final.txt`, dispatch-adjacent first), and the carried-over
sm_61-target and HIP compiles. With Nit 1 in mind: if the `iq_multi_parity _sm75_mma` arm is run with the grp
switches on, its `takes()` query and the dispatch will disagree (report open question 1) - fix Nit 1 and the query
together before trusting that arm's proof lines under the A/B config.