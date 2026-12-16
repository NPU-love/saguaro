MERGE-WITH-NITS

# REVIEW-RESULT.md - pr19-review: read-only review of the PR #19 port onto v1.3.10-rc4

Reviewed the port of GitHub PR #19 (StrikeDeader, LLM-written; `ref/pr-19.md`, `ref/pr-19.diff`) onto v1.3.10-rc4,
against `PLAN-pr19-review.md` and `REPORT-pr19-review.md`. HEAD = `494f32ddb6`. Read-only: no code edited, nothing
else written; this file is the only deliverable.

**Scope note.** The brief names `git diff 146849d..HEAD`; `146849d` is the PR's head as sent (on 1.3.9 main), and that
range is dominated by the v1.3.10-rc4 merge itself (288 files, +21656/-71863 - plan item 1's base update, not this
port). The review target is therefore the port's net contribution on top of rc4, `git diff v1.3.10-rc4..HEAD`: 13
files, +712/-1 - the PR's 11 files as merged, plus `generate.cpp` (step 4's VRAM gate; the PR did not touch it) and
`REPORT-pr19-review.md`. Every one of the 13 was read.

## Verdict

**MERGE-WITH-NITS.** All six plan items are done (none missing, none deferred); no correctness bug was found; the
feature-OFF path is unchanged by construction; gating is Pascal-only and HIP-safe; every plan-named CPU test passes
(re-run here). The nits are test-coverage gaps and caveats the coder already flagged (F1-F6) or that follow from them.
The port's hardware correctness - the bitwise "same answers" claim and the VRAM gate on a real card - is NOT verified
here (no GPU); it is the manager's card check (plan item 6, REPORT §6), and the merge stands on that check passing.

## Plan conformance (binding)

`PLAN-pr19-review.md` names no PLAN-UPDATE / RCA as binding (none exist in this tree; `git ls-files` has no
`PLAN-UPDATE`/`RCA`, and `plans/` is absent). Its six required items, each done (commit) or missing:

1. **Merge onto v1.3.10-rc4, resolve conflicts keeping BOTH sides' intent, list each conflict - DONE** (merge commit
   `56c0fa6a53`). Verified independently: `git diff v1.3.10-rc4..56c0fa6a53` is exactly the PR's 11 files, +502/-1, so
   no rc4-side change was lost and no PR-side change dropped. The one conflict (`docs/SETTINGS.md`, recorded in the
   merge message) was resolved keeping rc4's reworded `SAGUARO_Q8_ONE_COPY` row verbatim (`docs/SETTINGS.md:2526`) and
   appending the PR's two new rows (`:2527-2528`); REPORT §1 lists it and the resolution.
2. **"Same bits" - every changed kernel against the one it replaces, from the code (FP32 add order, int8 products,
   reductions, file:line both sides), flag anything not bit-identical - DONE** (REPORT §2, analysis; no code change
   this item owes). The two new kernels (`q8_sm60.cuh:143 kernel_exact`, `hc_p40.cuh` down/mid/up/tail) are traced
   against the GGUF-layout / GR kernels they replace; the coder's CPU emulation (`scratch/kernel_exact_parity.cpp`,
   1000/1000 bitwise; `scratch/tsum_check.py`; `scratch/norm_sum_repro.cu` -> sm_75 PTX) is genuine walk-vs-walk
   evidence, the GGUF walk taken from the in-tree `q8sm60_order_test` ref_row. Flags F1-F6 are recorded (see Findings).
3. **Gating - new paths only sm_60/sm_61, never HIP, nothing changes on sm_75+/HIP - DONE** (REPORT §3). Verified
   independently in source: `q8_sm60_on()` is false under `__HIPCC__` and defaults on only for cc major 6
   (`native_mmvq.cu:1993-2028`); `q8_sm60_pack_impl` returns false unless `q8_sm60_on()` (`native_mmvq.cu:2374`) and
   false on HIP (`:2370-2372`), so `native_q8_0_sm60_pack_exact` (`:2360`) packs nothing off-Pascal/off-HIP;
   `hc_p40_pack` returns nullptr on HIP (`fused_gr.cu:2351-2353`) and when `major != 6` or `SAGUARO_HC_P40=0`
   (`fused_gr.cu:2357-2361`); `launch_hc_p40` and the `hc_p40.cuh` include are under `#if !defined(__HIPCC__)`
   (`fused_gr.cu:2257`, `:2288-2290`); the exact key is registered only where packed. `check_hip_compat.py` and
   `check_pre75.py` pass (re-run). On sm_75+/HIP the new kernels compile but stay unreachable (registry empty /
   nullptr), so the reachable code is unchanged.
4. **VRAM gate - default ON only when the copies fit without shrinking the expert cache below every expert, else off
   with one load line; a 24 GB P40 that cannot hold every expert must not get it by default - DONE** (commit
   `f2283105c7`, the port's only code change). Verified: `NativeDense` tracks the copies and releases them
   (`native_dense.hpp:64-80`, `native_dense.cpp:275-292`); the primary gate releases + re-sizes + prints one line when
   `slots < cap` (`generate.cpp:8794-8810`, `cap` = `cap_auto_cache_slots(INT64_MAX,...)` = every (layer, expert) pair,
   `expert_cache.hpp:91-96`); the layer-split gate does the same per card (`generate.cpp:9391-9402`). `release_second_copies`
   is idempotent (clears the vectors, resets the counters) and nulls the `weights_` slots, so the destructor's `cudaFree`
   is a no-op on them - no double-free. `=1` on either switch forces; unset/empty = default (gated); `0` = off.
5. **Run the CPU tests the PR names + host-side parity tests; CUDA compile-only sm_61 + sm_75 - DONE** (REPORT §5).
   Re-run here, one at a time, all pass: `tools/test_repeatable_switches.py` 5 OK, `tools/test_settings_doc.py` 5 OK,
   `tools/test_engine_env_names.py` 8 OK, `tools/check_hip_compat.py` rc 0, `tools/check_pre75.py` rc 0 (186 sources),
   `tools/gen_env_switch_table.py --check` rc 0; host-side `q8sm60_order_test` OK (283/384 rows differ, greedy flip)
   and `q8il_rows_test` OK. sm_61 is not buildable on this box (CUDA 13.1 dropped sm_60/70; `engines/qfn/CMakeLists.txt`
   says Pascal needs CUDA 12.x) and is correctly handed to the card check's build step; sm_75 compile-only per REPORT §5.
6. **The exact card check for the manager on Paul's P40 - SPECIFIED for the manager** (REPORT §6) **+ GPU tests listed.**
   This item is inherently a GPU run the coder cannot do (the task forbids any GPU use and requires GPU tests to be
   listed for the manager); the plan itself words it "for the manager". REPORT §6 gives the exact runs (OFF / DEFAULT /
   FORCED / OFF-again, both quants, greedy bitwise + tok/s at 4K/60K, the gate-line assertion) and the "GPU tests left
   to the manager" list. This is delivery of item 6 as the plan and the no-GPU rule require, not a deferral.

No required item is missing or "deferred". No test was changed from answered to refused/fails and no assertion was
weakened: the only test edit is `tools/test_repeatable_switches.py:264,:564` adding `SAGUARO_HC_P40` /
`SAGUARO_QKV_PACKED` to the NEUTRAL set, which that test REQUIRES for any newly-read switch
(`test_every_switch_read_is_classified`) - an addition, not a weakening. Hence not FIX-FIRST.

## Findings

### NIT

- **N1 - the port's only code change has no in-tree test.** The step-4 VRAM gate (`generate.cpp:8794-8810`,
  `:9391-9402`; `native_dense.cpp:275-292`) is exercised by no CPU test; its decision (release when the cache would
  fall below every expert, re-size, the one line) is verified only by the manager's card check (REPORT §6 run 2). The
  logic reads correct (guard `second_copy_default() && second_copy_bytes() > 0`; `slots < cap`; re-read
  `cudaMemGetInfo`; idempotent release), and plan item 5 names no such test, so this is not a blocker - but a
  host-side pin of the gate's condition (as the house pins other load-time decisions) would put it under CI.
- **N2 - no in-tree test pins the new kernels' bits (coder's F5).** Nothing in-tree pins `kernel_exact` == the
  GGUF-layout walk; the evidence is the coder's `scratch/kernel_exact_parity.cpp` (review-only, gitignored). The
  in-tree `q8sm60_order_test` pins the OLD Pascal order vs exact (the `SAGUARO_SM61_Q8IL` fact), not the new kernel.
  `tsum` == `warp_sum` is pre-existing and already S26-verified (`s26_tsum.cuh:1-7`, `fused_gr.cu:2033`). The coder
  recommends a `kernel_exact` case in `q8sm60_order_test` before merge; agreed, though the card check is the
  definitive gate.

### INFO

- **I1 - contraction coupling (coder's F1/F2).** The bit-identity of the hyper-connection norm sum
  (`hc_p40.cuh:102`, the explicit `__fmaf_rn` chain) and of the GGUF side (`native_mmvq.cu` `tmp[j][i] +=`) holds only
  under the tree's forced-FMA build (`--use_fast_math` / `-fmad=true`); verified with nvcc 13.1 (sm_75 PTX), but the PR
  author built with CUDA 12.8 (`ref/pr-19.md:45`). The card check should record the build toolkit's version (REPORT §6
  step 0 does). Not a bug - a documented build gate.
- **I2 - the NEUTRAL classification presumes the card check passes.** `tools/test_repeatable_switches.py:264,:564`
  classifies the two switches NEUTRAL ("--repeatable does not touch it"), which is only true if the packed paths are
  bitwise the GGUF ones on the card. If REPORT §6's bitwise arm finds any difference, the classification - and the
  merge - must be revisited. Tied to item 6.
- **I3 - forcing one switch disables the gate for both copies.** `second_copy_default()` is
  `second_copy_default_ && !second_copy_forced_` (`native_dense.hpp:67`), so `=1` on either switch skips the gate for
  BOTH the forced and the default copies. On a tight card, `SAGUARO_QKV_PACKED=1` therefore also keeps the default
  `SAGUARO_HC_P40` copies ungated. This is the documented semantics ("the operator opted into the VRAM cost", REPORT
  §4) and is not the default path; worth the manager knowing it is per-process, not per-switch.
- **I4 - the release path logs twice.** When the gate fires, the log shows the load's `native dense: SAGUARO_HC_P40:
  ... MiB` / `SAGUARO_QKV_PACKED: ... MiB` line (`native_dense.cpp:557`, `:644`) and then the gate's "off by default:
  ... given back" line. Accurate (packed, then released) but a reader may pause; REPORT §6 run 2(a) correctly requires
  the gate line exactly once and the OFF run's slot count.
- **I5 - global accounting stays short (coder's F6, pre-existing).** The copies' bytes are not added to the engine's
  `bytes_()`/`tensor_count()`; the gate's own figure `second_copy_bytes()` (`native_dense.hpp:64`) is what the sizing
  needs and matches the per-matrix allocations (`native_dense.cpp:552`, `:639` vs `fused_gr.cu:2362`,
  `native_mmvq.cu:2376-2377`), modulo `cudaMalloc`'s granule rounding (which only under-estimates freed VRAM - safe).
  Pre-existing PR behaviour, not worsened.
- **I6 - sm_61 compile is owed to the card check.** This box has CUDA 13.1 only, which rejects sm_61; the real sm_61
  build of `fused_gr.cu` / `native_mmvq.cu` (with `hc_p40.cuh`, `q8_sm60.cuh`) is REPORT §6 step 0. `check_pre75.py`
  covers the sm_61 pass at source level here.

## What was verified, and how (no GPU)

- Re-ran, one at a time, CPU-only, `/opt/llm/saguaro/.venv/bin/python`: the six plan-named tools (results in item 5
  above) plus the two host-side parity binaries (`scratch/bin/q8sm60_order_test`, `scratch/bin/q8il_rows_test`, both
  OK). No CUDA/HIP binary, no engine, no `nvidia-smi` was run.
- Feature-OFF unchanged: with `SAGUARO_HC_P40=0` / `SAGUARO_QKV_PACKED=0` (or off-Pascal/off-HIP) every new path is
  skipped by construction - the QKV block is gated out (`native_dense.cpp:627`), `hc_p40_pack`/`pack_exact` return
  nullptr/false with no side effect (`fused_gr.cu:2357-2361`, `native_mmvq.cu:2370-2374`), the registries stay empty,
  the gate guards on `second_copy_bytes() > 0` (`generate.cpp:8794`, `:9391`), and the destructor's new loops are over
  empty vectors (`native_dense.cpp:269-270`). So the OFF path runs the pre-PR kernels.
- Locks / threads / stdout: no new lock or mutex is introduced; `release_second_copies` and the gates run at load /
  cache-sizing time on the main thread, before any inference thread dispatches, and the registries
  (`hc_p40_registry`, `q8_packed_registry`) are plain maps read at dispatch - the same lock-free shape as the
  pre-existing `q8_packed_registry` (`native_mmvq.cu:2116`). No nested acquire of a non-reentrant lock. The new output
  is `stderr` startup/load lines only (the house pattern); the stdout batch protocol is untouched, so no line
  interleaving is introduced.
- Generated file: `serve/qfn_engine.py` is unchanged in the diff, and in this tree it is a source file ("This file is
  the source: edit it directly", its header) - the switch additions live in `serve/env_switches.py:905,:1676`, so no
  generated-file path is involved and the no-hand-edit rule owed nothing. `gen_env_switch_table.py --check` rc 0.
- Paths / secrets: no out-of-repo path and no secret in the diff (the only absolute paths are the two sanctioned ones
  in REPORT §5/§Rules-checked: the venv python and the plan's nvcc). The three task commits
  (`56c0fa6a53`, `f2283105c7`, `494f32ddb6`) carry no Co-Authored-By / Claude-Session / Assisted-by lines; step 4
  touched only the four expected files.
- Not re-derived: the full bitwise "same answers" proof of the two new kernels (item 2) rests on the coder's source
  trace + CPU emulation; it cannot be closed without a card, which is item 6.

## GPU tests left to the manager (not runnable here - no GPU)

Per REPORT §6, unchanged by this review: the real sm_61 build (step 0); `mmvq_il_parity` on the card; the engine's
identity gate on the card; the bitwise OFF == DEFAULT == FORCED runs + decode tok/s at 4K/60K on Paul's P40 (GPU 1),
both quants; and the `SAGUARO_SM61_Q8IL=1` + new-exact-key combination (I1/F3) if the manager wants it pinned. The
merge stands on the bitwise arm of that check passing (I2).

Rules checked: none touched - `plans/arch-next/SPEC-saguaro.md` is not in this branch (the tree's own commits note "the
SPEC ids' document not in this branch") and `tools/review_lint.py` is likewise absent, so neither could be consulted or
run; the port changes no SPEC-governed behaviour (a Pascal decode-kernel port behind `SAGUARO_HC_P40` /
`SAGUARO_QKV_PACKED` plus a load-time VRAM gate). Process rules honoured: stayed in the worktree, relative paths only
(the two sanctioned absolutes above), no `cd`/`cd ..`, no `git stash`, no `pkill -f`/`pgrep -f`, scratch only under
`scratch/`, only the plan-named test modules run one at a time, no GPU/engine/`nvidia-smi`, no sub-agents, no questions
asked.