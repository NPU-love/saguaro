# REVIEW-RESULT.md - review of the pr21-review port (PR #21 onto v1.3.10-rc5)

**VERDICT: MERGE-WITH-NITS**

Reviewed `git diff 8c7766928b6a0826b5be83639bc1641713c21b3e..HEAD` (the review brief's range) against
PLAN-pr21-review.md and REPORT-pr21-review.md. The brief's range includes the 347-commit rc5 merge; the
coder's own delta is exactly `git diff e92ac95a97..HEAD` (rc5..HEAD) = the PR's 11 files (+502/-121,
matching the PR's stat file-for-file) + REPORT (+278) - verified: the line counts add up exactly and the
seven PR-only files are byte-identical to the PR tip at HEAD (empty diff per file). No correctness bug
found; the two algorithmic cruxes the report left to reading are now verified bitwise on CPU by this
review's own simulations (below); the default-on still stands on the manager's §6 card run, as the plan
intended. Nits below; nothing blocking, no plan item missing.

Rules checked: none touched

---

## Plan conformance (every numbered item of PLAN-pr21-review.md; the plan names no PLAN-UPDATE/RCA)

1. **Merge v1.3.10-rc5, list anything that needed resolving - DONE** (merge commit `069442560f`,
   report §1). Verified here: the merge's parents are `8c7766928b` (PR head) and `e92ac95a97` (rc5);
   the seven PR-only files (`router_p40.cuh`, `resident_plan_body.cuh`, `verify_kernels.cu`,
   `native_router.cu/.hpp`, `native_moe.cu`, `verify.hpp`) diff empty against the PR tip at HEAD; the
   four shared files carry exactly the PR's additions (SETTINGS.md +3 at :2447-2449, env_switches.py +3
   at :1524,1725-1726, test_repeatable_switches.py +3 at :418,608-609, verify.cpp +34 - the p40 block,
   the two skip guards, the allocation and the free). Nothing needed resolving, as reported.
2. **"Same bits" against the four replaced kernels, file:line both sides, pure move shown - DONE**
   (report §2a-2e). Re-verified here, independently of the report's reading:
   - 2a pure move: PROVEN by this review - the moved body (resident_plan_body.cuh:14-132) vs the
     pre-PR kernel body (`29b4387f77:engines/qfn/src/kernels/cuda/verify_kernels.cu`, resident_plan_kernel)
     diff EMPTY after substituting `kResidentPlanMax`->`MAXE`, `kResidentPlanWarps`->`(MAXE / 32)`
     (110 lines both sides; scratch/review/orig_body.txt vs new_body.txt). The call site
     (verify_kernels.cu:1387-1391) passes the same arguments in the same order.
   - 2b router projection: the report's structural reading is right, and this review went further -
     `scratch/review/sim_mmvf.py` simulates the fused phase-1 reduction (`s26ts::tsum<P>` + the three
     trailing `__shfl_xor_sync` at 4*S, 2*S, S + the write guard, router_p40.cuh:170-197) against the
     original `bf16_f32_mmvf_multi_kernel<256>` reduction (native_bf16.cu:83-142: thread t sums pairs
     t, t+256, t+512, t+768 with two ordered `__fmaf_rn`, warp butterfly, 8 partials + 24 zeros through
     a second butterfly) - **bitwise identical on 300 random trials for each of T=1,2,3,4** (every group
     shape: T=5..8 reuses the TS=4 shape in two groups; the dry block's gate row rides the same code,
     router_p40.cuh:149/196). The fast-math asymmetry the report relies on is confirmed: native_router.cu
     and native_moe.cu are in the `--use_fast_math` list (engines/qfn/CMakeLists.txt:885-898),
     iq_kernels.cu is not, so the fused kernel's pinned `__fdiv_rn` (router_p40.cuh:200,203) matches
     quantize_q8_1_rows' IEEE `/` (2c).
   - 2d top-k: `scratch/review/sim_p40.py` simulates `p40_route_row`'s Batcher sort + the five-level
     cross-lane bitonic top-8 merge (router_p40.cuh:24-74) against route_row's order (native_router.cu:184-256:
     per-lane sort_desc by value desc / in-lane index asc, serial K-rank loop with min (slot<<5)|lane) -
     **ids, order and weights bitwise identical on 4000 trials** including all-equal rows, heavy ties and
     a tie exactly at the rank-7/8 boundary; the selected_sum accumulation (owning lane, rank order,
     xor butterfly, the 6.103515625e-5 clamp) matches bit for bit. The turbo path calls route_row
     directly (router_p40.cuh:224) - identical by construction.
   - 2e plan: the same simulation checks `p40_plan`'s bit-mask form (router_p40.cuh:77-128) against
     resident_plan_body's loop form - **the full plan buffer (header, start, dst, tok, ptr, start2)
     identical on 4000 trials, 30% with a bad slot (the empty-plan + plan_err path)** - and the
     distinct-picks-premise holds (top-k picks distinct experts; the drp branch never fires). The gate
     row's scale expression matches the kernel it replaces (`__fdividef(1, 1+__expf(-g))` + one rounded
     multiply: native_moe.cu:99-105 vs shared_expert.cu:178-196), and `shared_expert_multi` returns
     before touching `g` when the gate is deferred (shared_expert.cu:278-282), so the dry block's
     `sh_g_` write is the only one (see 3).
   The residual the report names (ptxas codegen, tsum's on-device contract) is exactly what §6 settles;
   nothing in the reading contradicts it.
3. **The dry block: scratch only, cannot race, cost - DONE** (report §3). Verified here: the dry block
   (`blockIdx.x == NE/NW`, router_p40.cuh:146, launched native_router.cu:393-394) redirects
   logits/ids/weights/plan into the caller's zeroed scratch (`rp40_ + 64` = byte 256 of the
   256 + 16384 B allocation, verify.cpp:1309-1314/2412; router_p40.cuh:152-156) with
   `plan_err = nullptr`; it returns before the `done` atomicAdd (:160, :209) so the 16/32 real blocks
   own the counter and the last resets it (:212-215); its only real write is the gate row into `sh_g_`
   (:196), which `shared_expert_multi` does not touch when the gate is deferred (shared_expert.cu:278-282)
   and the gated combine reads only after the experts on the same stream (verify.cpp:2717-2721) - no
   race. Scratch sizing: the dry tail uses ~10.5 KB of the 16384 B (T*NE logits + T*K ids + T*K weights
   + the plan at capx = T*K, 455 int32) - inside. Cost: one extra block overlapping the real ones.
4. **Gating: Pascal only, never HIP, four-launch path unchanged - DONE** (report §4). Verified here:
   `router_p40_on()` gates on compute-capability major == 6 and the env (native_router.cu:411-419);
   HIP returns false at :382-383/:412-413 with the include and `P40Q81` behind `#if !defined(__HIPCC__)`
   (:264-267) and the combine's vec4 GATED branch behind the same guard (native_moe.cu:249-259);
   `rp40_` is allocated only when `router_p40_on()` (verify.cpp:1309-1314) and the `p40_entry`
   condition's first term is `rp40_ != nullptr` (:2399-2403), so on sm_75+ or with the switch off the
   fused path is never entered and `verify.cpp:2415-2482` is the original `else if` chain unchanged -
   router LoRA, prior/margin, profiling, >8 rows, other shapes, q8 dedup, folded layers, split-k /
   window-router all keep the four launches (the report's file:line list checks out); the separate q8_1
   pass (:2585) and resident_plan (:2499-2503) are skipped only when `p40_entry`. INFO-1 (the vec4 GATED
   combine is not Pascal-exclusive under LFUSE) is disclosed by the report and confirmed here.
5. **The PR's CPU tests - DONE** (report §5). Re-run by this review, one at a time, CPU-only, venv
   python 3.13.5 (outputs under scratch/review/t1-t6.txt): `tools.test_repeatable_switches` 5 OK,
   `tools.test_settings_doc` 5 OK, `tools.test_engine_env_names` 8 OK, `tools/check_hip_compat.py` exit 0
   (the SyntaxWarning is pre-existing, the file untouched), `tools/check_pre75.py` exit 0 with 187
   sources (185 + the two new headers), `tools/gen_env_switch_table.py --check` exit 0.
6. **Card check for the manager - DONE as a mapping** (report §6; the plan ends "No GPU runs", and this
   review ran no GPU either - the steps are listed for the manager below).

No required item is missing or deferred; no test changed from "answered" to "refused/fails" (all six
pass); no assertion weakened - the only test-file change is additive (three NEUTRAL names in
tools/test_repeatable_switches.py:418,608-609; the classification test passes with them).

## Findings by severity

**NIT-1 (new, this review) - the vec4 GATED combine skips the ZADD step the scalar one it replaces
performs.** `native_moe_combine_multi_hits_gated` (native_moe.cu:244-264) now takes
`combine_topk_vec4<K, true>` on every CUDA arch when `k == kTopK && n_embd % 4 == 0 &&` the three
pointers are 16 B-aligned (:250-259); the fallback and the pre-PR path are `combine<true, true>`
(:261-262), whose ZADD does `p0 = 0.0f + p0` per part (:53-54, :57). The vec4 kernel has no ZADD; the
comment at :250 argues "0.0f + x only turns a -0 into +0, which the sum of the products does not see".
That argument holds unless the whole combined element is zero with mixed zero signs (then the output can
be -0.0 where the scalar path gave +0.0) - i.e. only an exact-zero output element can differ, in its
sign bit. It also means the LFUSE path on non-Pascal cards changes code path (report INFO-1, confirmed:
output bitwise unchanged on reading apart from this corner). The §6.2 greedy byte-comparison on the P40
(with shgate on, which sets `sg_gated_`, verify.cpp:2569/2719-2721) exercises exactly this path and
would catch any occurrence; no action required beyond noting it - if the manager wants belt-and-braces,
one LFUSE=1 byte-run on a T4/sm_75 card covers the non-Pascal arm.

**NIT-2 (report's NIT-1, confirmed and mitigated) - the two new reimplementations had no committed CPU
parity test.** `p40_route_row`'s cross-lane bitonic merge (router_p40.cuh:52-65) and `p40_plan`
(:77-128) are new code `router_pick_parity.cpp` does not cover. This review's scratch simulations
(scratch/review/sim_p40.py: 4000+4000 trials, bitwise; scratch/review/sim_mmvf.py: 1200 trials,
bitwise) remove the algorithmic risk on CPU - what they cannot cover is ptxas codegen and the
`tsum` primitive's on-device contract, which §6 settles. Suggested follow-up (not required by the
plan, not a blocker): commit a parity harness porting the merge network and the mask plan, as the
report itself suggests.

**NIT-3 (report's INFO-3, confirmed) - a docs line is exact only with shgate off too.**
`docs/SETTINGS.md:2448` says `SAGUARO_ROUTER_P40_DRY=0`: "no such block", but the dry block exists
whenever `scratch && (want_dry || w_gate)` (native_router.cu:391) - with `SAGUARO_P40_SHGATE` on
(default), DRY=0 keeps the block (it still projects the gate; the scratch tail rides along). Output is
the same either way (the tail writes scratch only, finding 3), so this is wording, not behaviour.

**INFO-1 (report's, confirmed)** - the combine's vec4 GATED branch is not Pascal-exclusive (see
NIT-1); "nothing changes on sm_75+" is true of the output, not of the code path under LFUSE.

**INFO-2 (report's INFO-2, confirmed)** - `resident_plan_body`'s struct fields drop the original
kernel's `__restrict__` (resident_plan_body.cuh:9-10 vs the pre-PR signature); an aliasing hint does
not reorder FP, bits unaffected.

**INFO-3 (this review, trivial)** - `router_plan_p40` (native_router.cu:378-409) checks `x` and
`w_gate` alignment and `done != nullptr` but not `stream`; the only caller passes a valid `cs`
(verify.cpp:2412), and a null would silently mean the default stream - harmless, noted for completeness.

**INFO-4 (this review)** - the default-on "bitwise" claim rests on §6, as the plan intends: this review
plus the report's reading support it structurally (and the CPU simulations above close the algorithmic
gap), but ptxas codegen and the `tsum` contract are device questions. The PR's #19/#20 combinations
remain untested by anyone (the PR author included) - out of scope here, as the report says.

## Feature-OFF behaviour (byte-identical paths)

- Non-Pascal or `SAGUARO_ROUTER_P40=0`: `router_p40_on()` false -> `rp40_` never allocated
  (verify.cpp:1309-1314) -> `p40_entry` never true -> the `else if` chain (verify.cpp:2415-2482), the
  q8_1 pass (:2585) and the resident_plan (:2499-2503) run exactly as before; the two new skip guards
  are inert.
- `SAGUARO_LFUSE` off and shgate off: `sg_gated_[grp]` never set -> the gated combine is never called
  (verify.cpp:2719-2721); the vec4 GATED branch is unreachable.
- `route_multi`'s refactor into `route_row` + wrapper (native_router.cu:184-263) keeps the body and the
  launch shape (`__launch_bounds__(256, 1)`, tk = blockIdx.x*8 + threadIdx.y) - the diff's unchanged
  middle context confirms it; the four-launch path's top-k is the same code.
- `serve/qfn_engine.py` is not touched by the diff (the PR does not touch it; the generated-file rule
  owed nothing). No locks added; the env reads are function-local `static const` (thread-safe
  one-shot, consistent with the NEUTRAL classification); no stdout writes added; the device-side
  `done` counter is stream-ordered and reset by the last block (router_p40.cuh:212-215). No paths
  outside the repo and no secrets in the diff (only `std::getenv` reads).

## GPU tests left to the manager (none run here - no CUDA/HIP binary, no engine, no nvidia-smi load)

From report §6, on Paul's P40 (GPU 1): (1) build the QFN engine for sm_61 and confirm the build stamp
(this worktree has no nvcc - the build itself is untested here); (2) greedy bitwise off vs on
(`SAGUARO_ROUTER_P40=0` vs default) on UD-Q4_K_XL and UD-Q6_K - the gate for the default-on, and the
first real exercise of the §6.4 switch arms; (3) decode 4K/60K off vs on; (4) switch matrix
(`SAGUARO_ROUTER_P40=8`, `SAGUARO_ROUTER_P40_DRY=0`, `SAGUARO_P40_SHGATE=0`) - same output, no crash;
(5) declined-path regressions (router-LoRA / prior / margin, >8 rows, non-Qwen4 shape) on the
four-launch path; (6) optional: P100 (sm_60) and an AMD/HIP build (must compile, stay scalar). If
step 2 is not byte-identical on either quant, default `SAGUARO_ROUTER_P40` off until the divergence is
found (the report's §6 closing note - agreed).

## Review process

Read-only review: no code edited, nothing committed except this file (force-added past the shared
info/exclude, the house way). Stayed inside the worktree, relative paths only; the one sanctioned
absolute path was the venv python for the plan's six test modules, run one at a time. Temp files and
outputs under scratch/review/ (gitignored). No GPU of any kind. No sub-agents; unattended, no questions
asked. No `cd`, no `git stash`, no `pkill`/`pgrep`, no `git add -A`; no attribution lines.