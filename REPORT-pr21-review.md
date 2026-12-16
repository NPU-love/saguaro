# REPORT-pr21-review.md

Review + port of GitHub PR #21 (StrikeDeader; LLM-written per the PR's own warning, `ref/pr-21.md`) onto
v1.3.10-rc5. Plan: `PLAN-pr21-review.md`. Subject: `router_p40.cuh` fuses a decode window's MoE entry -
the router projection, the experts' q8_1 image of its input, the top-k and the all-resident plan - into
one launch, Pascal only, claimed bitwise equal to the four launches it replaces. No GPU was run here;
the card check is the manager's (section 6). Worktree: `saguaro-q1-pr21-review`, base = the PR head
`8c7766928b` on 1.3.9.

**Verdict: the port is clean and the code review finds no correctness bug; the change is correctly gated
and the CPU-side plumbing is right. The crux - "bitwise the four launches" - is structurally sound on
reading but can only be confirmed on the P40, so the default-on should stand down to the manager's
section-6 card check before it is trusted. Two review notes (NIT-1, INFO-1) below; nothing blocking.**

---

## 1. Merge v1.3.10-rc5 - clean, nothing needed resolving

- Base: `saguaro/q1-pr21-base` = the PR head `8c7766928b` ("Pascal: the MoE entry of a decode window in
  one launch"), whose parent is `29b4387f77` on 1.3.9. `v1.3.10-rc5` = `e92ac95a97`.
- Merge-base of the two: `29b4387f77`. The PR is one commit over that base; rc5 carries 347 commits over
  it - a genuine divergent merge.
- `git merge-tree --write-tree HEAD v1.3.10-rc5` dry-run: exit 0, no `CONFLICT` lines. The real merge
  (`git merge --no-ff v1.3.10-rc5`) was therefore conflict-free: **nothing needed resolving**. Merge
  commit `069442560f` (parents `8c7766928b`, `e92ac95a97`), working tree clean afterwards.
- The PR touches 11 files (`git show --stat 8c7766928b`: +502/-121). Seven are byte-identical to the PR
  tip at the merge HEAD; four are shared with rc5 and auto-merged - `docs/SETTINGS.md`,
  `engines/qfn/src/core/verify.cpp`, `serve/env_switches.py`, `tools/test_repeatable_switches.py`. The
  PR's own additions were re-confirmed present at the merge HEAD in all four: the three switch rows in
  `docs/SETTINGS.md:2447-2449`; the three names in `tools/test_repeatable_switches.py:418,608,609` and
  `serve/env_switches.py:1524,1725,1726`; the `p40_entry` block and `rp40_` plumbing in `verify.cpp`
  (12 hits). The two new files (`router_p40.cuh`, `resident_plan_body.cuh`) are present unchanged.
- The PR text claims it merges into "v1.3.10-rc4, #19 and #20"; this review merged it onto **rc5** (the
  plan's base) only, and did not build or test the #19/#20 combinations (as the PR author also did not).

## 2. "Same bits" - the fused kernel against the four it replaces

All four comparisons below are on reading; the bitwise claim is confirmed only by section 6's card run.
File:line are at the merge HEAD.

### 2a. resident_plan_body.cuh is a pure move - PROVEN

`resident_plan_body.cuh:12-133` (`resident_plan_body<MAXE>`) vs the pre-PR `resident_plan_kernel` body
(`29b4387f77:engines/qfn/src/kernels/cuda/verify_kernels.cu:1389-1497`). The moved body is 109 lines on
both sides; after substituting the two compile-time constants the moved copy uses (`kResidentPlanMax` ->
`MAXE`, `kResidentPlanWarps` -> `(MAXE / 32)`, the caller passes `MAXE = kResidentPlanMax` and
`kResidentPlanWarps == kResidentPlanMax/32`), `diff` is **empty** - a pure move, byte for byte. The call
site (`verify_kernels.cu:1386-1391`) passes the same arguments in the same order through
`ResidentPlanArgs{res, n_expert, cache_base, slot_off, blob, pl, capx, skip, ring, plan_err}`. One
observation, not a defect: the original kernel's `ids`/`res`/`pl` carried `__restrict__`; the struct
fields do not. `__restrict__` is an aliasing hint and does not reorder any FP operation, so the bits are
unaffected; noted only because it is the one textual difference beyond the two constants.

### 2b. Router projection (logits) - FP32 sum order

- Replaced: `bf16_f32_mmvf_multi_kernel<256>`, `native_bf16.cu:83-142`. Thread `t` (of 256) sums weight
  pairs `t, t+256, t+512, t+768`, two ordered `__fmaf_rn` per pair (low bf16 then high, `:112-123`);
  per-warp `mmvf_warp_sum` (xor 16,8,4,2,1, `native_bf16.cu:41-46`, called `:126`); then the 8 warp
  partials plus 24 zeros through a second `mmvf_warp_sum` (`:127-137`); thread 0 stores (`:138-141`).
- Fused: `route_plan_p40` phase 1, `router_p40.cuh:159-208`. One warp owns one output row; lane `L`,
  accumulator index `i` sums pairs `(32i + L) + 256q` (`q=0..3`), two ordered `__fmaf_rn` per pair
  (`:178-187`) - i.e. fused `(L, i)` is exactly original thread `32i + L`, same pairs, same order. The
  warp sum is one `s26ts::tsum<P>` (`:189`), the transposed-butterfly primitive `s26_tsum.cuh:38-53` whose
  own contract is "bitwise equal to P separate xor-butterfly warp sums" and which `native_bf16.cu` already
  uses for its TS variant; the block reduction is three `__shfl_xor_sync` at `4*S, 2*S, S` (`:190-192`).
- Reading: `tsum<P>` reproduces the per-warp `mmvf_warp_sum` for each of the P values; the three trailing
  xors are an 8-lane butterfly over the 8 warp sums, and a 32-lane butterfly over `[S0..S7, 0x24]` lands
  lane 0 on the same association tree (the 24 zeros add nothing, `x+0==x` bitwise), so it equals the
  original's block reduction. Both TUs are built `--use_fast_math` (`engines/qfn/CMakeLists.txt:885-898`),
  the products are explicit `__fmaf_rn`, and the reductions are plain adds (no contraction applies).
  Structurally bitwise equal. Residual risk: the exact ptxas codegen and the `tsum` primitive's bitwise
  contract - the card run is the check.

### 2c. q8_1 image (xq) - int8 products

- Replaced: `quantize_q8_1_rows` -> `quantize_q8_1_kernel` -> `q8_1_store`, `iq_kernels.cu:2934-2952`,
  `:5500-5505`. Per 32-value block: `amax`/`sum` by a hand xor butterfly (`:2935-2940`);
  `d = q8_1_finite(amax / 127.0f)` (plain `/`, `:2941`); `q8_1_quant` = `roundf(xi / d)` clamped to
  [-127,127] (`q8_1_finite.hpp:45-49`); `ds = q8_1_ds(d, sum)` (`:51-53`).
- Fused: `router_p40.cuh:198-206`. `amax`/`sum` by `warp_max`/`warp_sum` (`native_router.cu:41-50`) -
  the same xor 16,8,4,2,1 butterfly the hand loop uses; `d = q8_1_finite(__fdiv_rn(amax, 127.0f))`
  (`:200`); `q = roundf(__fdiv_rn(xi, d))` clamped (`:203`); `ds = q8_1_ds(d, sum)` (`:205`).
- Reading: the reductions are the identical butterfly. The one deliberate difference is the division: this
  file is built `--use_fast_math` (`engines/qfn/CMakeLists.txt:890,898`) where `xi / d` would become the
  approximate `__fdividef`, while `iq_kernels.cu` is **not** in that list (verified: the fast-math list at
  `:885-898` names `native_router.cu`, `native_bf16.cu`, `native_moe.cu` and friends, not `iq_kernels.cu`),
  so its plain `/` is IEEE round-to-nearest. The fused kernel pins `__fdiv_rn` (explicitly IEEE), so the
  two divisions agree bitwise - exactly what the code comment at `router_p40.cuh:202` says. The clamp and
  `q8_1_ds` are the same helpers, and the `P40Q81{half2 ds; int8_t qs[32]}` struct (`native_router.cu:265`)
  is `block_q8_1`'s 36-byte layout, written at the same block index. Bitwise equal on reading.

### 2d. top-k (ids, weights) - tie order

- Replaced: `route_row`, `native_router.cu:184-256` (the body `route_multi` now wraps, `:257-263`).
  Softmax by `warp_max`/`warp_sum`/`expf`; each lane sorts its 8 with `router_pick::sort_desc`
  (`native_router_pick.hpp:67-84`, value descending then in-lane index ascending = smaller expert id, via
  `pack` `:57-59`); a serial K-rank loop reduces the lane heads with `warp_max_u32`/`warp_min_u32`, the
  tie-break `cand = (slot<<5)|lane` being exactly the expert id, so the smallest expert id wins
  (`:226-251`); `selected_sum` accumulated by the owning lanes in rank order, `warp_sum`, inverse
  (`:252-255`).
- Fused, turbo path (a row carries a turbo drop/skip): calls `route_row<NE,K>` directly
  (`router_p40.cuh:224`) - identical by construction.
- Fused, non-turbo path (the common case; the gating keeps prior/margin out, so drop/skip are absent):
  `p40_route_row`, `router_p40.cuh:24-74`. Same softmax; `key[i] = router_pick::mono(v)`,
  `id[i] = lane + 32*i` (the expert id); a Batcher odd-even sort (`:47-51`) then a five-level cross-lane
  bitonic top-8 merge (`:52-65`), both ordered by `p40_before` = key descending then id ascending
  (`:17`); `selected_sum` accumulated by the owning lanes in rank order `r`, `warp_sum`, inverse
  (`:66-73`).
- Reading: the comparator and the `selected_sum` accumulation match `route_row`'s, and `mono`/`unmono`
  are inverse bijections (`native_router_pick.hpp:40-52`), so the weights round identically. The order
  both produce is "value descending, then smaller expert id". Residual risk - **NIT-1**: the cross-lane
  bitonic merge in `p40_route_row` is new code that `router_pick_parity.cpp` does **not** cover (that test
  exercises `sort_desc` and the pick shape, not this merge network); its correctness rests on the reading
  above plus the card run.

### 2e. The plan (all-resident) - and the shared expert's gate row

- Plan, turbo path: `resident_plan_body<NW*32>` (`router_p40.cuh:227`) - the 2a pure move.
- Plan, non-turbo path: `p40_plan`, `router_p40.cuh:77-128`, a bit-mask reimplementation ("an expert's
  entries are the tokens of its bit mask"). Reading: with no turbo drop/skip the top-k picks K distinct
  experts per token, so `resident_plan_body`'s repeated-pick (`drp`) branch never fires and `p40_plan`'s
  mask form computes the same groups (distinct experts in first-occurrence order), the same entry order
  (increasing entry index within a group), the same counts and the same cache pointers; the `slot < 0`
  bad-path writes the same empty plan + `plan_err` (the fused `ResidentPlanArgs` passes `skip = nullptr`,
  `native_router.cu` `router_plan_p40`, so neither path touches a skip word). Same residual-risk class as
  NIT-1: new code, no dedicated CPU parity test, card run is the check.
- Gate row: before, the shared expert's gate logit was projected by its own launch and the shared row
  scaled by `sigmoid_scale_rows_vec4_kernel` (`shared_expert.cu:183-195`: `gt = __fdividef(1, 1+__expf(-g))`,
  `v *= gt`), then added unscaled-by-gate by the combine. After (`SAGUARO_P40_SHGATE`, default on), the
  gate logit is projected inside the router launch by the dry block (`router_p40.cuh:196`, `wg -> gate[tk]`)
  and applied inline by `combine_topk_vec4<K, true>` (`native_moe.cu:98-106`: same `__fdividef`/`__expf`
  sigmoid, `sh = __fmul_rn(shared, g)`, then `sum += sh`). Reading: `__fmul_rn` rounds the product on its
  own, matching `sigmoid_scale_rows_vec4_kernel`'s separate rounded multiply - and it is necessary, because
  `native_moe.cu` is `--use_fast_math` and a plain `shared * g` followed by `sum += ` could contract to one
  FMA and change the bits (the scalar `combine<.., GATED>` at `native_moe.cu:60-65` pins the same product
  with `#pragma clang fp contract(off)`). The gate logit itself rides the same projection code as 2b, so it
  matches the original gate launch if 2b matches. Bitwise equal on reading.

## 3. The "dry" block - scratch only, cannot race, and what it costs

The extra block is `blockIdx.x == NE/NW` (17 blocks for the default 16 warps, 33 for `SAGUARO_ROUTER_P40=8`;
`router_p40.cuh:146`, launched `native_router.cu:393-394`). It does two things (`router_p40.cuh:141-156`):

- **Phase 0 - the tail on scratch.** Its `logits`/`ids`/`weights`/`plan` pointers are redirected into the
  caller's zeroed scratch (`rp40_ + 64`, `kRouterP40Scratch` = 16384 B; `verify.cpp:2412`,
  `router_p40.cuh:152-156`), `plan_err = nullptr`, `capx = T*K`. It then runs the top-k and the plan over
  those scratch buffers (`:219-232`) purely so the SM/L2 has the tail's ~13 KB of code resident before the
  real tail runs (the PR's 20.7 -> 16.9 us). Every byte it writes here is scratch.
- **Phase 1 - the shared expert's gate row.** If `wg != nullptr` it projects `wg` against the input and
  warp 0 writes `gate[tk]` (`router_p40.cuh:193-197`); with no gate weights it returns at `:160`/`:209`.

**No race with the real block's outputs.** The dry block never writes `logits_`/`ids_`/`w_`/`plan_`/`nat_xq_`
(those pointers are the scratch redirects); its only real write is the gate row into `sh_g_`, a buffer the
real blocks do not touch and the combine reads only after the experts, on the same stream (ordered). It does
not touch the `done` counter (it returns at `:209` before the `atomicAdd` at `:212`), so the 16 real blocks
own the counter and the last of them resets it (`:215`). Its tail reads only the read-only residency table.
Scratch sizing checks out: for the gated `T <= 8` the dry block uses about 10.5 KB of the 16384 B
(`T*NE` logits + `T*K` ids + `T*K` weights + the plan at `capx = T*K`), inside the allocation
(`verify.cpp:1310`, `256 + 16384` B; the 64 `done` counters are the first 256 B, `rp40_+64` is the scratch).

**Cost.** One extra block that overlaps the real blocks (the grid is 17 vs 16 on a P40 with spare SMs, so
it does not serialise); it does a full tail's worth of scratch work plus one gate projection. The payoff is
the warmed instruction cache for the real tail and the gate row riding the launch instead of costing its own.

## 4. Gating - Pascal only, never HIP, four-launch path intact

- **Pascal only.** `router_p40_on()` (`native_router.cu:411-419`) returns true only when
  `SAGUARO_ROUTER_P40` is not `0` and the device's compute-capability **major == 6** (sm_60/61). It gates the
  one allocation that enables the path: `verify.cpp:1309-1314` allocates `rp40_` only if `router_p40_on()`,
  and the `p40_entry` condition's first term is `rp40_ != nullptr` (`verify.cpp:2400`). On sm_75+ (major 7)
  and sm_80+ (major 8+) `rp40_` stays null and the fused path is never entered.
- **Never HIP.** `router_plan_p40` and `router_p40_on` both `return false` under `__HIPCC__`
  (`native_router.cu:382-383`, `:412-413`); the kernel include and the `P40Q81` struct are behind
  `#if !defined(__HIPCC__)` (`native_router.cu:264-267`); the combine's vec4 GATED branch is behind
  `#if !defined(__HIPCC__)` (`native_moe.cu:249-259`), so HIP keeps the scalar `combine<true,true>`.
  `check_hip_compat` (section 5) passes.
- **What compiles on sm_75+ (nothing changes there).** `native_router.cu` is compiled for every CUDA arch, so
  `route_plan_p40`/`p40_route_row`/`p40_plan` are compiled but never launched (major != 6). `check_pre75`
  confirms the new sources call no sm_70+ intrinsic on the sm_61 pass (section 5). **INFO-1 (scope note):**
  the combine change is *not* Pascal-exclusive - `native_moe_combine_multi_hits_gated` (`native_moe.cu:244-264`)
  now takes the vec4 GATED branch on every CUDA arch when `sg_gated_[grp]` is set (`verify.cpp:2719-2721`),
  which happens under `SAGUARO_LFUSE` on sm_75+ as well as under P40 shgate. The vec4 GATED and the scalar
  GATED it replaces round the gate product on its own and add it the same way (`native_moe.cu:98-106` vs
  `:60-65`), so the output is bitwise unchanged and this is a speed/path change only - but "nothing changes
  on sm_75+" is true of the output, not of the code path taken when LFUSE is on.
- **The four-launch path, unchanged, for everything the fused path declines.** `verify.cpp:2416-2482` is
  `if (p40_entry) {} else if ...`, so when `p40_entry` is false the pre-existing branches run untouched. The
  `p40_entry` guard (`verify.cpp:2400-2403`) declines, and routes to the old path: router LoRA (`has_gate_l`,
  branch `:2417`), a routing prior (`!p40_prior`, `:2399`; the prior re-pick at `:2486-2487` still runs),
  a routing margin (`:2401`; the resident re-pick at `:2488-2494`), profiling (`!prof_on_`), more than 8 rows
  (`n <= 8`), other shapes (`NE == 256 && K == 8 && N == 2048`), q8 dedup (`!g_qdedup()`), a folded layer
  (`!...had_gu`), the split-k / window-router / per-token cases, and the non-native / non-all-resident
  layouts. The two launches the fusion replaces are skipped only when it ran: the separate q8_1 pass at
  `verify.cpp:2585-2586` (`&& !p40_entry`) and the separate `resident_plan` at `:2498-2502`.

## 5. The PR's CPU tests - all pass on the merged tree

Run one at a time, CPU-only, with the sanctioned venv python (3.13.5); no GPU, no engine, no build (this
worktree has no `nvcc` and no `third_party/llama.cpp`, so the CUDA build and the card run are the
manager's). Results in `scratch/pr21/cpu-tests.txt`.

| test | result |
|---|---|
| `tools.test_repeatable_switches` (`-m unittest`, 5 tests) | OK |
| `tools.test_settings_doc` (`-m unittest`, 5 tests) | OK |
| `tools.test_engine_env_names` (`-m unittest`, 8 tests) | OK |
| `tools/check_hip_compat.py` | exit 0 (its `SyntaxWarning` is pre-existing; the file is untouched) |
| `tools/check_pre75.py` | exit 0, 187 sources (185 before the PR + `router_p40.cuh` + `resident_plan_body.cuh`) |
| `tools/gen_env_switch_table.py --check` | exit 0 (table current) |

These confirm the three new switches are classified, documented and named consistently, and that the new
sources are HIP- and pre-sm_75-clean. They do **not** exercise any kernel's output - the "same bits" claim
is untouched by them and stands or falls on section 6.

## 6. Card check for the manager - Paul's P40 (GPU 1)

The bitwise question is the manager's to settle on the card. Nothing here was run on a GPU. Suggested
sequence, extending the PR's own two-P40 / UD-Q6_K run to a single card and a second quant (the PR lists
"this change alone on a single card or with another quant" as not tested):

1. **Build** the QFN engine for sm_61 (CUDA) on Paul and confirm the first load line / build stamp; this is
   also the compile check this worktree could not do (no nvcc here).
2. **Bitwise, greedy, off vs on** - the gate for the default-on. For each of **UD-Q4_K_XL** and
   **UD-Q6_K**, run the same greedy conversation set with `SAGUARO_ROUTER_P40=0` (four launches) and with
   the default (on), and confirm the outputs are **byte-identical**. This is the direct test of sections 2b-2e.
3. **Decode speed at 4K and 60K context**, off vs on, on the same two quants - the PR measured +1.6/+1.8 %
   at 4K/60K on UD-Q6_K with MTP; confirm the gain (or not) on this card and this quant pair.
4. **Switch matrix** (cheap, same build): `SAGUARO_ROUTER_P40=8` (smaller blocks), `SAGUARO_ROUTER_P40_DRY=0`
   (no dry block), `SAGUARO_P40_SHGATE=0` (gate keeps its own launch) - each must produce the same output as
   the default and not crash.
5. **The declined paths still run** (regression): a router-LoRA or prior/margin config, and a >8-row or
   non-Qwen4 shape, must take the four-launch path and match the pre-PR output.
6. Optional, per the PR's untested list: a P100 (sm_60, `major == 6` so the kernel starts there too) and an
   AMD/HIP build (must compile and stay on the scalar path). Images were not tested by the PR and are out of
   scope for this text-only check.

If step 2 is not byte-identical on either quant, the default-on is not safe and `SAGUARO_ROUTER_P40` should
default off until the divergence is found; the gating (section 4) means an off default costs only the speed.

## Rules checked

- No GPU run: no CUDA/HIP binary, no engine, no `nvidia-smi` load; no build attempted (no nvcc here). GPU
  work is listed for the manager in section 6.
- Stayed inside the worktree; relative paths only. The one sanctioned absolute path was the venv python
  (`/opt/llm/saguaro/.venv/bin/python`) for the section-5 tests. (One early command that reached outside the
  worktree with `../../` was refused by the tool and was not retried; the git-common-dir `info/exclude` was
  read once via git's own pointer to learn the REPORT force-add convention and was not touched again.)
- Temp files and command output under `scratch/` only (`scratch/pr21/`), which is gitignored.
- Ran only the six test modules the plan names, one at a time.
- No sub-agents; unattended, no questions asked.
- No `cd`, no `git stash`, no `pkill`/`pgrep`.
- `serve/qfn_engine.py` not edited (the PR does not touch it; the no-hand-edit rule owed nothing).
- Committed per step with named paths (the step-1 merge is `069442560f`; this report is the next commit,
  force-added past the shared `info/exclude` that names `REPORT-*.md`, the house way); no `git add -A`; no
  Co-Authored-By / Claude-Session / Assisted-by lines.

## Findings and open questions

- **NIT-1** - the two reimplementations the fusion adds for the common (no-turbo) case, `p40_route_row`'s
  cross-lane bitonic top-8 merge (`router_p40.cuh:52-65`) and `p40_plan` (`:77-128`), have no dedicated CPU
  parity test; `router_pick_parity.cpp` covers `sort_desc` and the pick shape, not these. They are sound on
  reading (section 2d/2e) but the card run (section 6.2) is their first real exercise. A CPU parity harness
  for the merge network would de-risk future changes to it.
- **INFO-1** - the combine's vec4 GATED branch is not Pascal-exclusive (section 4): on sm_75+ with
  `SAGUARO_LFUSE` the gated combine now takes the vec4 path instead of the scalar one. Output bitwise
  unchanged; noted so "nothing changes on sm_75+" is read as "no output change", not "no code-path change".
- **INFO-2** - `resident_plan_body`'s struct fields drop the original kernel's `__restrict__` (section 2a);
  no effect on the bits (an aliasing hint does not reorder FP), noted for completeness.
- **INFO-3** - the extra block exists when `scratch && (want_dry || w_gate)` (`native_router.cu:391`), so
  `SAGUARO_ROUTER_P40_DRY=0` does **not** remove it while `SAGUARO_P40_SHGATE` is on (the block is still
  needed for the gate projection, and it runs the scratch tail as a side effect). The docs' "`0`: no such
  block" (`docs/SETTINGS.md:2448`) is therefore exact only with shgate off too; the output is the same
  either way (the tail writes scratch only). Section 6.4's `DRY=0` arm still holds as an output test.
- Open: whether the manager wants the P100 (sm_60) and HIP compile arms of section 6.6, and whether the
  #19/#20 series combinations the PR did not build are in scope for a later integration (this review merged
  onto rc5 only).
- The PR is LLM-written and its author states they could not confirm its claims; this review's structural
  reading supports them, but the bitwise default-on stands on the section-6 card result, not on this report.