# REVIEW-RESULT.md - int-1311d review (independent, re-verified first-hand)

**VERDICT: FIX-FIRST** - the plan's UPDATE 4 (merge `saguaro/q1-hip-hide-igpu`, 8422aebebd, and run
`serve/test_pick_hip_devices.py` after the merge) is missing: the branch exists but is not an ancestor of HEAD,
nothing from it is in the tree, its CHANGELOG bullet is absent, and the report does not mention it at all (not even
as deferred - REPORT-int-1311d.md:9-23 lists seven merges where the plan binds eight). Every other plan item is done
and every merged change verified sound below; the one missing item is FIX-FIRST whatever the reason.

Reviewed `git diff df7ac3d323..HEAD` (base int-1311c's tip; 40 files, +2700/-410 incl. the report's own commit)
against PLAN-int-1311d.md (incl. UPDATEs 1-4) and REPORT-int-1311d.md. No code edited; the plan-named CPU tests were
run (below); no GPU, no engine, no nvidia-smi.

---

## Plan conformance (binding; every numbered item the PLAN and its UPDATEs require)

Base plan (PLAN-int-1311d.md:3):

1. **Base int-1311c** - DONE. `df7ac3d323` is an ancestor of HEAD; the 39 commits above it start with the seven
   merges (`git rev-list --count df7ac3d323..HEAD` = 39).
2. **Merge pr19-review** (`SAGUARO_HC_P40` + `SAGUARO_QKV_PACKED`, default on Pascal when the copies fit) - DONE.
   Merge `0fb6233ea1`, branch tip `a02b1cc188` an ancestor (re-verified). Switches in `serve/env_switches.py:40,906`;
   packing gated in `engines/qfn/src/core/native_dense.cpp:535-558` (HC) and :625-645 (QKV); the "copies fit" gate is
   `engines/qfn/src/program/generate.cpp:8850-8866` and :9447-9458 (release the second copies when the cache would
   fall below every expert, one load line, `=1` forces).
3. **Merge pr25-review** (`SAGUARO_P40_EXPERT`, default on sm_61) - DONE. Merge `51df773520`, tip `dc8bdff54d` an
   ancestor. `engines/qfn/src/kernels/cuda/expert_p40.cuh:268-300`: env-unset-or-not-`0` default, only T 13/14 gu and
   T 14 down, entered only from `sm61_expert_grp.cuh:253` behind `sm61_grp_dev_class() != 3` (so sm_61 only, never the
   7.5 opt-in) and the existing `sm61_expert_grp_on()`/shape guards.
4. **Merge prefill-pipe-stale** (issue #27) - DONE. Merge `3ba2fdd68c`, tip `b2f9803186` an ancestor. The saved row's
   key now covers the setup (`pipe_auto.hpp` Row/row_key/find_row/keep_line/format_row :324-410, `prefill.cpp:2790-2890`),
   the 2x replace-at-once rule (`pipe_auto.hpp:250-260`), the state string built at load where the effective figures are
   known (`generate.cpp:11524-11538` - the branch's own fix-pass N1, FIX-REPORT.md's N1 / commit 52f803c0e8).
5. **Conflict rule** (shared lists) - DONE. `serve/env_switches.py` +9 names, sorted, and `tools/gen_env_switch_table.py
   --check` rc 0 (re-run here); `docs/SETTINGS.md` 9 new rows + the reworded `SAGUARO_SM61_DEFAULTS` and `--prefill-pipe`
   rows; `tools/test_repeatable_switches.py` +9 NEUTRAL (5 tests OK, re-run here); CHANGELOG 1.3.11 one bullet each,
   contributors credited by GitHub name ("by StrikeDeader", #19/:227, #25/:237, #20/:246, #21/:255), measured P40 numbers
   only - #19 "+8 % solo, +12 % with four chats at once" on Qwen4 UD-Q4_K_XL (CHANGELOG:234-235), #25 "+1 to +6 % decode"
   (CHANGELOG:243). The CHANGELOG diff vs base is pure insertions (63/-0, `git diff --numstat`), the released 1.3.10
   section byte-identical (472882 bytes both sides), 1.3.11 grows 12 -> 18 bullets (counted both sides).
6. **Do NOT merge pr25-kernel-check** - DONE. `4f0db1dff4` is not an ancestor of HEAD.
7. **A check failing also on int-1311c is listed, not fixed** - vacuously satisfied: the three plan checks all pass on
   the merged tree (re-run here - below), so nothing was listed and nothing was fixed.
8. **REPORT-int-1311d.md untracked** - DISCLOSED DEVIATION, not FIX-FIRST: the report is committed (`dd7caabc7c`) per
   the run instruction and the house pattern int-1311b/c took (both manager-accepted; the int-1311c review ruled the
   same shape not FIX-FIRST). The substance - the report exists and says what changed - is met; the untracking belongs
   to the rc final commit. `tools/test_repo_tidy.py`'s `test_no_task_files_tracked` will flag it until then (it already
   flags the base's `REPORT-int-1311c.md`). Flagged for the manager to overrule, as REPORT-int-1311d.md:139-143 does.

UPDATE (PLAN-int-1311d.md:5-8):

9. **Merge pr20-review** (`SAGUARO_SCORES_P40` / `TOPK_P40` / `ATTN_P40`, default on Pascal) - DONE. Merge
   `18e7741dfc`, tip `40aeb3d756` an ancestor. Gates: `scores_p40.cuh:100-112` (up to 8 queries, Pascal SM count),
   `topk_p40.cuh:288-297` and `attn_p40.cuh:181-191` (env `=0` off, `major == 6` only, per-device cache), dispatch
   sites fall through to the kernels they replace when off (`qsa_select.cu:2210-2216`, :3238-3242,
   `qsa_decode_attn.cu:1012-1014`, :1105-1110).
10. **Merge pr21-review** (`SAGUARO_ROUTER_P40` / `ROUTER_P40_DRY` / `P40_SHGATE`, default on Pascal) - DONE. Merge
    `abf643ee13`, tip `453da181ef` an ancestor. `router_p40_on()` (`native_router.cu:411-419`: HIP false, env `=0` off,
    `major == 6`) guards the `rp40_` allocation (`verify.cpp:1312-1318`, freed at :779); the fused entry's gate
    (`verify.cpp:2401-2408`) additionally requires the Qwen4 256/8 shape, `n <= 8`, no LoRA/prior/margin/profiling and
    the native layout, and every skip it introduces (`:2419-2420`, :2501-2502, :2588) is behind `p40_entry`.
11. **CHANGELOG bullets say "measured by the contributor on 2 x P40"** - DONE, both of them: CHANGELOG:252-254 (#20:
    "+3.5 % at 60K and +5 % at 140K ... our single-P40 box ... cannot resolve that") and :262-264 (#21: "+1.7 % - our
    single-P40 box cannot resolve that either"), as the plan asks.
12. **NOT #22 or #23** - DONE. `saguaro/q1-pr22-*` and `saguaro/q1-pr23-*` tips: none is an ancestor of HEAD.

UPDATE 2 (PLAN-int-1311d.md:10):

13. **Merge sm61-tsum** (5879478cdd: `SAGUARO_TSUM` in the sm_61 table, its test + SETTINGS + CHANGELOG bullet) -
    DONE. Merge `23c9ff0543`, tip `5879478cdd` an ancestor. `nv_defaults.cpp:109-111` (the sixth row), the SETTINGS.md
    `SAGUARO_SM61_DEFAULTS` row reworded (:2525), the CHANGELOG bullet byte-identical to the branch's (CHANGELOG:35-39,
    inside 1.3.11).
14. **nv_defaults_test counts 6 sm_61 rows** - DONE. `nv_defaults_test.cpp:54` and :62 pin `size() == 6` + the TSUM
    row; `arch_kernel_map_test.cpp:122-123` too. Built standalone (`g++ -std=c++20 -Iengines/qfn/include`) and run
    here: **OK, rc 0**.

UPDATE 3 (PLAN-int-1311d.md:12):

15. **Merge prefill-pipe-explore** (issue #27 follow-up: an unchecked saved chunk size explores other sizes on ~1 read
    in 5) - DONE. Merge `f6440d9915`, tip `988e281b02` an ancestor. `pipe_auto.hpp:195-200` (`explore_chunk`), :217-218
    (`kExploreEvery` 5 / `kExploreMinChunks` 4), :272-283 (`Estimator::explore`, stops once checked), wired into
    `plan_chunk` (`prefill.cpp:2936-2946`, never for a per-request `strata_tune.prefill_pipe`: `g_pipe_req < 0.0` guard).
16. **CHANGELOG: fold into the #27 bullet** - DONE. The #27 bullet carries the exploring-read text as one bullet
    (CHANGELOG:208-225: "about one read in five - a prompt planned in 4 or more chunks only - plans at a chunk size
    1.25x or more away ..."); no separate explore bullet exists.

UPDATE 4 (PLAN-int-1311d.md:14) - **MISSING, all three parts**:

17. **Merge saguaro/q1-hip-hide-igpu (8422aebebd)** - MISSING. `git merge-base --is-ancestor 8422aebebd HEAD` fails;
    the branch `saguaro/q1-hip-hide-igpu` exists (tip 8422aebebd, built on rc1 2b17107757, so it would need the usual
    shared-list care - it touches `serve/qfn_engine.py`, `CMakeLists.txt:2865-2870`, `CHANGELOG.md`, and adds
    `serve/test_pick_hip_devices.py`); no merge commit for it exists in `df7ac3d323..HEAD`; REPORT-int-1311d.md never
    mentions it.
18. **Its CHANGELOG bullet (kept in the 1.3.11 section)** - MISSING (it comes with the merge; the 1.3.11 section has
    no AMD/iGPU bullet - counted: the 18 bullets are the plan's six plus the base's twelve).
19. **Run serve/test_pick_hip_devices.py after the merge** - MISSING, and impossible on HEAD: the file is not in the
    tree (`git ls-files` has no match; it exists only on the branch).

Per the review brief, a required item missing is FIX-FIRST whatever the reason given - hence the verdict. The fix is
mechanical: merge `saguaro/q1-hip-hide-igpu` (resolve `serve/qfn_engine.py` / `CMakeLists.txt` / CHANGELOG against the
merged tree; the branch's `serve/qfn_engine.py` edit is a direct edit of the generated file, which this tree's absent
generator makes the standing practice - DIVERGENCE.md item 2, as the int-1311b/c reviews recorded), then run
`serve/test_pick_hip_devices.py`, then re-run the three plan checks and this review's range.

---

## The merged seven, checked (findings by severity)

### Correctness

No correctness bug found in what was merged. The host-side logic (the Row parse/find/keep/save, the 2x replace, the
explore cadence and sizes, the VRAM copy gate, the router entry's guard chain, the `rp40_`/`qcnt_` alloc/free pair)
reads correct; the Pascal kernels themselves are card-verifiable only, and every bitwise claim they carry is disclosed
as such (REPORT-int-1311d.md:109-130). Spot re-derivations I made first-hand:

- The `resident_plan_body.cuh` extraction is a pure move: the body vs the base's `resident_plan_kernel` body diff EMPTY
  after substituting `kResidentPlanMax`->`MAXE`, `kResidentPlanWarps`->`(MAXE / 32)` (110 lines both sides,
  `scratch/int1311d-review/on.txt` vs `n.txt`); the call site (`verify_kernels.cu:1390`) passes the same arguments, and
  the fused caller (`router_p40.cuh:227`) instantiates `MAXE = NW * 32` (512 or 256 - both multiples of 32, the
  `s_wsum[MAXE / 32]` layout holds).
- `route_multi`'s refactor into `route_row` + wrapper keeps the body and the launch shape (the diff's unchanged middle
  context; pr21's own review re-derived it - carried below).
- The pipe-auto state string records the EFFECTIVE figures (`generate.cpp:11524-11538` reads `o.batch`,
  `o.resident_budget` and the VRAM share at load time, after the sizing moved them) - the prior review's N1 fix is in.
- `explore_chunk` (`pipe_auto.hpp:195-200`): down-half on the 256 grid clamped to >= 512 keeps the exploring size
  >= 1.25x away (pinned at `pipe_auto_test.cpp`'s new block: 1024->512, 1536->768, 2048->1024, 6144->3072, 768->512,
  640->512); the `c < 640` up-doubling edge where a fit may not form is disclosed (the branch's own report's open question 2,
  REPORT-prefill-pipe-explore.md:121).
- Locks: `pa.mu` (a plain `std::mutex`, non-reentrant) is taken in `pipe_auto_record`/`pipe_auto_read_done`/
  `set_pipe_auto`/`load_pipe_auto`/`plan_chunk`/`log_plan` (`prefill.cpp:2824,2848,2854,2861,2944,2961`) and NEVER
  nested: `plan_chunk`'s take is in its own scope and its callers (`prefill.cpp:3434`, `generate.cpp:22764,27664`) hold
  nothing of theirs (`pa.mu` is file-local to prefill.cpp's anonymous namespace); `pipe_auto_record`'s `pipe_auto_save`
  call runs under the lock it took and takes no second one. The static `ids` map inside `pipe_auto_record` is under the
  same lock. No new threads; the per-device `static` caches (`attn_p40_on` etc.) are one-shot function-local statics -
  thread-safe init, benign reads after.
- stdout interleaving: every new engine line is `stderr` and gated (`native_dense.cpp:557,644`,
  `generate.cpp:8860-8865,9452-9457`, `expert_p40.cuh:272`, `prefill.cpp:2840-2841,2875-2877,2882-2885`); no stdout
  writes added; `serve/qfn_engine.py` untouched (the UPDATE 4 branch's print changes are NOT in - part of the missing
  merge).

### Feature OFF = unchanged (byte-identical paths)

Verified per feature, all gates read at the call site and the gate itself:

- PR #19: `hc_p40_pack` returns null on HIP, on `!kHcP40Shape`, on `SAGUARO_HC_P40=0`, and on `major != 6`
  (`fused_gr.cu:2350-2372`) - so on non-Pascal nothing packs, `second_copy_default_` stays false, both VRAM gates
  (`generate.cpp:8850`, :9447) are inert, and `launch_q8_t`'s `launch_hc_p40` falls through on an empty registry
  (`fused_gr.cu:2267-2268`). `SAGUARO_QKV_PACKED`'s pack block runs on any card only to the extent that
  `native_q8_0_sm60_pack_exact` (`native_mmvq.cu:2360-2367`) -> `q8_sm60_pack_impl` declines unless `q8_sm60_on()`
  (`native_mmvq.cu:2375`) - false off Pascal - and returns false on HIP (:2370-2373). `=0` arms everywhere.
- PR #20: `scores_p40`/`topk_p40_on`/`attn_p40_on` all false unless `major == 6` (and env not `0`); each dispatch site
  falls through to the kernel it replaces. `attn_merge_v2`'s Pascal default (`qsa_decode_attn.cu:1012-1014`) is behind
  `attn_p40_on()` and an unset env - the off path returns exactly what it returned before.
- PR #21: `router_p40_on()` false off Pascal / on `=0` -> `rp40_` never allocated -> `p40_entry` never true -> the
  `else if` chain, the q8_1 pass and `resident_plan` run as before; the three new skip guards are inert. The one
  cross-card change is the gated combine's vec4 kernel (NIT-1 below) - output-identical by construction, code-path
  different under LFUSE on non-Pascal, disclosed by pr21's own review.
- PR #25: `p40_expert_launch` is entered only on `sm61_grp_dev_class() == 2` (sm_61) and declines every type but
  Q5_K/Q6_K gu and Q6_K down (`expert_p40.cuh:278-300`); `SAGUARO_P40_EXPERT=0` returns false before any launch. Off
  Pascal / off switch: `sm61_grp_kernel` runs exactly as before.
- issue #27 + explore: everything is behind `--prefill-pipe auto` on a layer split (`pipe_auto_on()`); with the flag
  off, `plan_chunk`'s explore branch is skipped (`g_pipe_req < 0.0 && pipe_auto_on()`), `log_plan`'s saved text stays
  empty, and no save/load happens. The saved-row format change is backward compatible by design (old 5-field rows load
  as unknown age under the same 2x rule - `pipe_auto.hpp:345-365`, pinned in `pipe_auto_test.cpp`'s row block).
- sm61-tsum: the table row is the intended default change (issue #16), `SAGUARO_TSUM=0` / `SAGUARO_SM61_DEFAULTS=0`
  arms disclosed; the sm_60 and sm_75 tables are untouched (the test pins their counts - run green).

### Tests really exercise the change

- `pipe_auto_test.cpp` +158: the 2x replace (planted 92 vs true 500, replaced at once, saved value reported), the
  within-2x no-jump arm, the no-fit-keeps-saved arm, the explore loop mirrored from `plan_chunk` (planted 92 vs true
  900 on same-size reads: replaced within 5 reads with >= 1 exploring, nothing explores once checked; a fresh run
  settles the same way), `explore_chunk`'s sizes and the >= 1.25x invariant, and the Row round-trip/find/keep/describe
  blocks. These run the real `Estimator`/`Row` code, not a mirror. (The branch built and ran it standalone - the plan
  names no build for it; I did not re-run it, the plan's named modules being the three below.)
- `nv_defaults_test.cpp` / `arch_kernel_map_test.cpp`: the 6-row sm_61 pins are the plan's UPDATE 2 requirement; ran
  green here.
- `tools/test_repeatable_switches.py`: the +9 NEUTRAL entries classify the nine new switches; the test scans every
  `getenv` read in the tree, so it really exercises the new reads' classification (5 tests OK here). NOTE (pr19's I2,
  carried): NEUTRAL presumes the card bitwise checks pass - if REPORT-int-1311d.md:120-121's arms ever find a
  difference, the classification is revisited.
- `sm61_expert_grp_parity.cpp`'s fb-1B case moved Q5_K -> Q4_K (:391-404): NOT a weakened assertion - the check
  (`diffs == 0 && nonzero == 0`) is unchanged; the type had to change because with `SAGUARO_P40_EXPERT` on by default a
  P40 routes Q5_K gu to the p40 kernel, which has no unaligned-base fallback and would fault the misaligned case, so
  the fallback is now exercised through a type `p40_expert_launch` declines (Q4_K), exactly as before PR #25. Disclosed
  in REPORT-int-1311d.md:116-118 and ruled on by pr25's review (its H-2 fix). The related production robustness point
  (the p40 kernels' missing alignment insurance) is pr25's M-1, the manager's call - carried below.
- No test went from "answered" to "refused/fails"; no other assertion weakened. The `size() == 5 -> 6` changes are the
  plan-mandated table growth, not relaxations.

### Generated files / repo hygiene

- `serve/qfn_engine.py` and `serve/server.py`: byte-identical, out of the diff (`git diff df7ac3d323..HEAD --` empty).
  The generator `tools/saguaro/extract_qfn_engine.py` is absent from this tree (DIVERGENCE.md item 2), so the
  generator rule is moot and honoured - as in int-1311b/c. (The missing UPDATE 4 branch edits `serve/qfn_engine.py`
  directly - the standing practice given the absent generator; whoever carries the fix should note it.)
- No conflict markers in any tracked file (`git grep -lE '^(<{7}|>{7}|={7})( |$)'` empty - re-run).
- No out-of-repo paths, no secrets in the diff (scanned the whole `+` side for absolute paths, key/token/password
  patterns: the only hits are the report's own permitted-venv mention and kernel-comment words like "token").
- The branch agent task files are kept out at the merges (house pattern, `tools/test_repo_tidy.py:12`'s TASK regex):
  the only tracked task-pattern files are the base's `REPORT-int-1311c.md` and this run's `REPORT-int-1311d.md`
  (disclosed, item 8 above); the pr19 merge dropped the base's `REVIEW-RESULT.md` per the same pattern (committed, in
  history - REPORT-int-1311d.md:144-147).
- Commits: no `Co-Authored-By` / `Claude-Session` / `Assisted-by` trailers in `df7ac3d323..HEAD`; `VERSION` stays
  `1.3.11-rc1` (the rc2 bump is the release owner's).

### Nits and inherited items (none blocking; all carried from the branches' own reviews, re-checked here)

- **N1 (pr21's, re-confirmed)** - `native_moe.cu:249-259`: the gated combine's new vec4 branch is NOT Pascal-exclusive
  - under LFUSE (`sg_ready` via `bf16_gemv_fp32_mmvf_multi_aux`, `verify.cpp:2450-2452`) it replaces `combine<true,
  true>` on every CUDA arch. The GATED math is bitwise the same by construction (one `__fmul_rn` product = the old
  contract-off multiply, same `__fdividef`/`__expf`), but the vec4 kernel skips the scalar one's ZADD `0.0f + p` step:
  an exactly-zero combined element can differ in its sign bit (-0.0 vs +0.0) in the mixed-zero-signs corner. pr21's
  review's suggested belt-and-braces stands: one LFUSE=1 byte-run on a T4 arm covers the non-Pascal path.
- **N2 (pr25's M-1, the manager's call)** - `expert_p40.cuh:8-10,99`: the p40 kernels dropped #16's per-group
  alignment insurance (byte-at-a-time fallback). Today's placements are safe (256-byte slot rounding,
  `sm61_expert_grp.cuh:252`'s `down_off % 16` decline), but a future unaligned placement would fault the Q5_K kernel or
  silently misread in Q6_K. The fb-1B parity case's type change (above) is the visible consequence. pr25's review
  concurs it is not a cheap fix; the manager rules whether to keep a check anyway.
- **N3 (pr25's L-2)** - `expert_p40.cuh:271`: `SAGUARO_P40_EXPERT`'s parse (`v == nullptr || v[0] != '0'`) reads "",
  "1" and even "false" as ON - inverted from the neighbouring switches' `atoi`-style semantics. The same shape is in
  `SAGUARO_HC_P40` (`native_dense.cpp:536`) and `SAGUARO_QKV_PACKED` (:627) and disclosed in SETTINGS.md's rows
  ("`1` forces"; unset/empty default), so it is documented, but the odd-value semantics differ from the house norm.
- **N4 (pr19's N1/N2)** - the VRAM copy gate (`generate.cpp:8850-8866`, :9447-9458) and `kernel_exact`
  (`q8_sm60.cuh:136-205`) have no in-tree CPU test; both are card-gated (REPORT-int-1311d.md:120-121's arms are the
  definitive gate). pr19's review recommended a host-side pin of the gate and a `kernel_exact` case in
  `q8sm60_order_test` before merge; neither was added - noted, the card check is the gate the plan binds.
- **N5 (trivial, report accuracy)** - REPORT-int-1311d.md:35-36 says SETTINGS.md carries "10 rows"; the diff touches 11
  lines (9 new + the reworded `SAGUARO_SM61_DEFAULTS` and `--prefill-pipe` rows). REPORT-int-1311d.md:28 lists
  `q8_sm60.cuh` among the files the merges "add" - it is modified, not added (the seven added files are attn_p40,
  expert_p40, hc_p40, resident_plan_body, router_p40, scores_p40, topk_p40 - `git diff --name-status` A-list). Neither
  affects the tree.
- **N6 (observation, interaction)** - on a P40 where both land by default (`SAGUARO_TSUM=1` from the sm_61 table and
  `SAGUARO_HC_P40` packed), the hyper-connection read takes `hc_p40_down/up` (`fused_gr.cu:2289` runs before the
  `ts` read at :2291), whose bitwise claim is against the non-TSUM `gr_down_q8_kernel` order - the two default-on
  switches do not compose additively for that read. The card A/B (REPORT-int-1311d.md:120-121) covers P40 behaviour;
  the CHANGELOG's #19/#25 bullets do not mention the interaction.

---

## Rules checked: none touched

(`plans/arch-next/SPEC-saguaro.md` and `tools/review_lint.py` are absent from this worktree - same as the int-1311b/c
reviews recorded.)

## Tests run (the plan's, one at a time, all CPU - no GPU, no engine, no nvidia-smi)

| check | result |
|---|---|
| `tools/gen_env_switch_table.py --check` | rc 0 - the merged `serve/env_switches.py` is what the scan gives |
| `nv_defaults_test` (built standalone `g++ -std=c++20 -Iengines/qfn/include`, as its CMake target) | **OK**, rc 0 - six sm_61 rows pinned |
| `tools/test_repeatable_switches.py` (`python -m unittest -v`) | **5 tests OK**, 3.6 s |
| `serve/test_pick_hip_devices.py` (UPDATE 4) | **NOT RUN - impossible**: the file is not in the tree (the merge is missing - FIX-FIRST item 17/19) |

Logs under `scratch/int1311d-review/`. The coder's report's numbers re-verified: all seven merged branch tips are
ancestors, `pr25-kernel-check`/`pr22`/`pr23` are not, the CHANGELOG diff is pure insertions with the 1.3.10 section
byte-identical, and the 1.3.11 section holds 18 bullets.

## GPU work left to the manager (unchanged from the report, plus the UPDATE 4 gap)

The report's list (REPORT-int-1311d.md:111-130) is accurate and complete for what was merged - the CUDA 12.x engine
build (the real gate: nvcc 13.1 here cannot compile sm_60/61), `sm61_expert_grp_parity` both arms on the P40, the HIP
build (resolves pr25's H-1 and the `expert_p40.cuh` compile), PR #19's bitwise A/B + the VRAM gate's load line, PR
#20's three kernels, PR #21's router fusion (plus N1's optional T4 LFUSE byte-run), `SAGUARO_TSUM`'s P40 A/B, issue
#27's end-to-end check, and the full ctest. **Added by this review**: once UPDATE 4's merge is carried, the HIP
automatic-start behaviour it changes (`serve/qfn_engine.py`'s `pick_hip_devices`/`hip_auto_devices` + the
`strata-device` build target) needs the AMD box's own check - `serve/test_pick_hip_devices.py` is CPU-side and the
manager runs it, but the iGPU-hiding behaviour on a real Ryzen-APU-with-dGPU box is a card question the branch's own
report owns.

## This review's own conduct

REVIEW-RESULT.md the only file written (force-added past the shared `info/exclude` line 42 by named path - the house
way; no `git add -A`); no code edited; no test module beyond the plan's run, one at a time; no GPU, no engine, no
nvidia-smi; relative paths only; no `cd`, no `git stash`, no `pkill -f`/`pgrep -f`; no sub-agents; no questions asked;
scratch under `scratch/int1311d-review/`; no `Co-Authored-By` / `Claude-Session` / `Assisted-by` lines.