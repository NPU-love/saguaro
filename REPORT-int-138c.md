# REPORT-int-138c.md - the third 1.3.8 merge (code-only, host q4)

Run of 2026-12-13 on branch `saguaro/q1-int-138c`, base `saguaro/q1-int-138b` (93ab48d277). Coder role: no GPU of
any kind (no CUDA/HIP test binary, no engine, no nvidia-smi/rocm-smi), no sub-agents, no questions asked, relative
paths only, one test module at a time, scratch only under `scratch/`. 12 commits on top of the base: the v1.3.7
rebase-check merge, seven `--no-ff` port merges (two of the plan's nine branches skipped - no code), one nit commit,
one standalone row commit, one docs follow-up, and the VERSION/CHANGELOG bump. Range `93ab48d277..HEAD` = 34 files
+3515/-144 (the v1.3.7 base merge 5 files +50/-21; the port work `80bd64e2d4..HEAD` 32 files +3466/-124). VERSION
rides to **1.3.9-beta.1** and the CHANGELOG opens **### Saguaro 1.3.9 (beta.1, unreleased)**.

## 0. Base, inputs, and the version-number finding

The worktree branch had been created from `saguaro/q1-rel-137` (= cde67168cb), not from `saguaro/q1-int-138b` as the
plan's base line assumes. It was fast-forwarded onto `saguaro/q1-int-138b` (93ab48d277) before any merge - no commit
of its own.

The plan's rebase-check clause fired: `git merge-base --is-ancestor v1.3.7 HEAD` was FALSE on the 138b base - the
`v1.3.7` tag (60d7fdb7b8) was absent, so the rc10 lineage (the Metal prompt-beside-decode fix, the batch-read double
count, the `--batch` window chunking) had not reached this base. It was merged first (80bd64e2d4, 5 files:
CHANGELOG.md, VERSION, `engines/qfn/metal/src/engine/window.cpp`, `engines/qfn/src/prefill/prefill.cpp`,
`engines/qfn/src/program/generate.cpp`), after which `v1.3.7` IS an ancestor (re-verified at the end).

**The version number.** The plan says bump to `1.3.9-beta.1`, and that is what was done - not 1.3.8. Reason: the
`v1.3.8-rc1` tag (a59614e86d, "v1.3.7 + the Mac K/V give-way fix") is a SEPARATE lineage and is NOT an ancestor of
this tree (verified). The 1.3.8 number is therefore already carried by that rc line, and this integration line
(138a + 138b + 138c) takes the next number, 1.3.9. The branches had opened their CHANGELOG section as
`### Saguaro 1.3.8 (unreleased)`; it is retitled `### Saguaro 1.3.9 (beta.1, unreleased)` and now lists every merged
change. `serve/test_update.py`'s agreement test (VERSION's base == the top CHANGELOG heading) passes at 1.3.9.

Review status: each merged branch's `REVIEW-RESULT.md` was read from git (`git show <branch>:REVIEW-RESULT.md`),
because the plan's referenced review worktrees `/data/llm/saguaro-q1-<name>` are outside this worktree and off-limits.
Copies of every dropped REPORT / REVIEW-RESULT / FIX-REPORT are under `scratch/inputs/`.

## 1. The nine branches, in the plan's order - merged / skipped and why

| # | branch | commit(s) | verdict | outcome |
|---|--------|-----------|---------|---------|
| 1 | `q1-q8il-onecopy` (issue #15) | merge `cb78816da4`, nits `bd08fda717` | MERGE-WITH-NITS | **merged** |
| 2 | `q1-p40-dense-f32-default` (issue #14) | merge `3ed4e6369b`, row `1d9c0dc251`, docs `745214ef95` | (no review of its own; report-only) | **merged** |
| 3 | `q1-port-toolcall-repair` (Strata #6315/#6285) | merge `e3918332f0` | MERGE-WITH-NITS | **merged** |
| 4 | `q1-port-slots-save-restore` (Strata #9483) | merge `06582a898b` | (branch's own FIX-REPORT) | **merged** |
| 5 | `q1-turn3-reasoning-prefix` | merge `34c890974d` | (no REVIEW-RESULT of its own) | **merged** |
| 6 | `q1-batch-mtp-wiring` | merge `297519a09b` | re-reviewed MERGE (HIGH-1 fixed pre-merge) | **merged** |
| 7 | `q1-audit-hip-rdna3` | - | DOES NOT APPLY | **skipped - no code** |
| 8 | `q1-topk-reg-minblocks` | - | MERGE, "ZERO code, GPU measure only" | **skipped - no code** |
| 9 | `q1-gate-soak-betas` | merge `321f16a5d8` | (no REVIEW-RESULT of its own) | **merged** |

The plan qualifies branches 7 and 8 "only if it changed code" / "only if code". Both were verified to carry no code:
`git diff --stat <merge-base> <branch>` shows each touches only its own `REPORT-*.md` and `REVIEW-RESULT.md`.

- **7 `audit-hip-rdna3` - skipped.** Strata PR #8376 is a **q4lite** speedup PR against Strata's
  `engine/src/q4lite` engine, a codebase this tree does not have (our Qwen4 runs on `engines/qfn`). Its 25 files are
  24 x `engine/src/q4lite/*` plus one shared-lineage kernel (`qsa_prompt_attn.cu`) that has diverged here. The
  branch's own verdict is "DOES NOT APPLY as a port. NO CODE CHANGED." Its review (MERGE-WITH-NITS) is report
  wording only - nothing to merge, nothing to fix.
- **8 `topk-reg-minblocks` - skipped.** Item #9489 ("QSA top-k register kernel from 2048 blocks"), marked by its own
  plan "ZERO code, GPU measure only". The audit finds the cited file:line (`qsa_select.cu:3190-3195`) applies to this
  tree byte-identically, and the upstream change is **already expressible** here as the pre-existing
  `SAGUARO_TOPK_REG_MIN_BLOCKS` (default 7168; the upstream value 2048 is a setting, not a code change). The plan
  defers the decision to a mortar A/B. Nothing to merge. (The switch is carried in the combined table, section 6.)

## 2. Conflicts, per merge

Every merge is `--no-ff`, one commit each. No merge left a conflict marker in the tree (`git grep` clean at the end).
REVIEW-RESULT.md conflicts were resolved house-style - the base's kept, the branch's copy under `scratch/inputs/`;
each branch's REPORT / PLAN / FIX-REPORT files were dropped from the tree per the plan's no-report rule (copies under
`scratch/inputs/`); NOTICE.md conflicts kept both credits.

- **Merge 1 (q8il-onecopy).** Three conflicts: `CHANGELOG.md` (the branch's new 1.3.8 section kept, our
  `### Saguaro 1.3.7 (2026-12-13)` heading re-inserted above it), `engines/qfn/CMakeLists.txt` (both sides' test
  targets kept), `REVIEW-RESULT.md` (ours). Dropped `REPORT-q8il-onecopy.md` and the branch's
  `scratch/q8il-onecopy/{CAUSE,AUDIT}.md` to `scratch/inputs/`. Its two code nits were fixed in `bd08fda717`:
  NIT-3 (the `ggml_type == 8 &&` short-circuit placed before `native_q8_0_planes_of` in
  `native_mmvq.cu`, so the planes lookup is not done for non-Q8_0 types) and NIT-2 (the test file's missing trailing
  newline). `q8il_one_copy_select_test` rebuilt and re-run green after the fix.
- **Merge 2 (p40-dense-f32).** No conflict on the parity-test merge. See judgement call JC1 (section 5) on the
  sm_61 default row: the branch shipped it only as a prepared patch; it was landed as its own commit `1d9c0dc251`.
  The docs follow-up `745214ef95` brought `docs/SETTINGS.md` (the DENSE_F32 row, the SM61_DEFAULTS "holds" clause,
  the family list) and `docs/DIVERGENCE.md` (item 14) in line with the landed row.
- **Merge 3 (port-toolcall-repair).** Two conflicts: `NOTICE.md` (the branch's Strata #6315 credit vs 138b's
  save-pingpong and zero-copy-combine credits at the same spot - all three kept) and `REVIEW-RESULT.md` (ours). See
  judgement call JC2 (section 5) on NIT-1.
- **Merge 4 (port-slots-save-restore).** One conflict: `NOTICE.md` (the branch's Strata #9483 credit vs the base's -
  both kept). The branch's own FIX-REPORT records findings 1/3/4 fixed and nits 2/5 deliberately left before the
  merge; those dispositions stand.
- **Merge 5 (turn3-reasoning-prefix).** Clean.
- **Merge 6 (batch-mtp-wiring).** One conflict in `engines/qfn/src/program/generate.cpp`: resolved by keeping HEAD's
  `#if !defined(SAGUARO_GPU_METAL)` / `#endif` around `stride` and placing `pround` / `pt` AFTER the `#endif` (they
  are used outside that guard, at ~18877+). Only four files differ from HEAD (the MTP-pass machinery already arrived
  with int-138a's merge of `q1-batch-mtp-passes`): `engines/qfn/src/core/mtp.cpp` (+5, the NIT-3 comment),
  `engines/qfn/src/program/generate.cpp` (+159/-16, the wiring), `serve/env_switches.py`,
  `tools/test_repeatable_switches.py`.
- **Merge 9 (gate-soak-betas).** Six conflict hunks, all the same shape - HEAD's `long-answer` model step (from
  60efe78d1d, the 1.3.7 Metal slot-watchdog fix) versus the branch's `soak` step. Both were kept everywhere:
  `MODEL_STEPS` gains `soak` after `load`; the dry-run line, the `knobs()` defaults, the four step-list pins and the
  paul-holds test (7 hold pairs, 5 tools) all carry both. `docs/RELEASE-CHECKS.md`'s model-steps enumeration was
  re-added `long-answer` to the branch's list so it matches the merged code. No REVIEW-RESULT of its own (the file
  on the branch is the inherited slot-picture-saves review).

## 3. Off-card tests (CPU-only, one module at a time)

Interpreters: `/opt/llm/saguaro/.venv/bin/python` for the serve/tools suites; g++ 14.2.0 and nvcc 13.1
(`/usr/local/cuda/bin/nvcc`, off-PATH) for the C++ modules. No ROCm on this host (no `/opt/rocm*`, no hipcc) - see
section 5. Builds and outputs under `scratch/build/`; the pinned llama.cpp (3cf03257f2, CMakeLists.txt:2187) was
shallow-fetched into `scratch/llama-cpp` for `check_non_linux.py`'s `--ggml-dir`.

**C++ CPU tests** - rebuilt standalone and again through the project's own cmake (`scratch/build/cmake-cpu`,
`-DSAGUARO_BUILD_TESTS=ON -DSAGUARO_ENABLE_CUDA=OFF`, configure clean, which also proves the merged
`engines/qfn/CMakeLists.txt` is well-formed), then `ctest`:

| module | result |
| --- | --- |
| `q8il_one_copy_select_test` (the #15 decline rule's truth table) | ok, rc 0 (ctest #69) |
| `nv_defaults_test` (the sm_61 defaults table, incl. the landed DENSE_F32 row) | OK, rc 0 (ctest #39) |
| `slot_grid_test` (merge 5's settle keep-set) | OK, 31 checks, rc 0 (ctest #54) |
| `mtp_pass_rows_test` (merge 6's row-packing rules) | ok, rc 0 (ctest #33) |
| `q8il_rows_test`, `dp4a_tab_test`, `q8_one_copy_rule_test`, `gdn_conv_fuse_test`, `batch_rows_test` | all Passed (ctest #66-68, #40, #70) |

ctest over the nine: **100% passed, 0 failed**.

**nvcc / host-compiler syntax checks on the touched files** (compile-only, no GPU touched; nvcc has no
`-fsyntax-only`, so `-c` to an object is the equivalent):

| file | check | result |
| --- | --- | --- |
| `engines/qfn/src/kernels/cuda/native_mmvq.cu` | nvcc 13.1 `-c` | rc 0, 0 errors (only the pre-existing line-1260 unreachable-loop warnings) |
| `engines/qfn/src/prefill/gemm_f32_parity.cu` | nvcc 13.1 `-c` | rc 0, 0 errors |
| `engines/qfn/src/core/mtp.cpp` | g++ `-fsyntax-only` | rc 0 |
| `engines/qfn/src/program/generate.cpp` | g++ `-fsyntax-only -DSTRATA_VERSION` | rc 0 |
| `engines/qfn/src/prefill/prefill.cpp` | g++ `-fsyntax-only` | rc 0 |
| `engines/qfn/src/core/nv_defaults.cpp` | g++ `-fsyntax-only` (+ built into its test) | rc 0 |
| `engines/qfn/src/kernels/mmvq_il_parity.cpp` | g++ `-fsyntax-only` | rc 0 |

**Repo checks:**

| check | result |
| --- | --- |
| `tools/check_non_linux.py --ggml-dir scratch/llama-cpp` | **31 of 31** rc 0 (the Linux and non-Linux worlds compile and define the same `strata::` symbols; mtp.cpp's pre-existing skip closed by the fetch) |
| `tools/check_hip_compat.py` | rc 0 (every CUDA name/header the HIP build compiles has a mapping; the `<string>:1` SyntaxWarning is the tool's own pre-existing output) |
| `tools/gen_env_switch_table.py --check` | rc 0 |

**serve/ and tools/ Python tests** (venv python):

| module | result |
| --- | --- |
| `serve.test_tools` (merge 3's repair: ArgumentRepair + RepairOverHttp) | 38 OK |
| `serve.test_slot_files` (merge 4's surface) | 14 OK |
| `serve.test_turn3_reasoning_prefix` (merge 5's repro) | 1 OK |
| `serve.test_server` (the server suite, server.py touched by merge 4) | 248 OK |
| `serve.test_update` (VERSION/CHANGELOG agreement) | 31 OK |
| `tools.test_release_gate` (merge 9's gate, re-run after the VERSION bump) | 135 OK |
| `tools.qwen4.test_ckpt_reuse_bench` (merge 9's bench) | 17 OK |
| `tools.test_repeatable_switches` (the env-switch registry, merge 6) | 5 OK |
| `tools.test_settings_doc` (the settings doc gate) | 5 OK |

The plan's "nvcc + ROCm-7.1 clang -fsyntax-only on touched files": the nvcc half is done (above). **ROCm is not
installed on this host** (no `/opt/rocm*`, no hipcc/hipify-clang anywhere on the filesystem), so the ROCm-7.1 clang
half cannot run here - the mirror image of int-138b's finding (nvcc absent there, present here). The HIP-compatibility
surface is covered instead by `check_hip_compat.py` (rc 0) and `check_non_linux.py` (31/31); the real HIP compile of
the touched engine files is the manager's engine build. The on-card parity tests (`mmvq_il_parity`, `gemm_f32_parity`'s
Qwen4 shapes) are GPU runs and are the manager's (section 7).

## 4. Nits fixed in this pass

The plan says fix each branch's review NITS in the same pass. Only merge 1 carried fix-owed code nits, fixed in
`bd08fda717` (NIT-2, NIT-3 above). The rest were either fixed by the branches themselves before the merge or are
disclosed with no code fix owed:

- **Merge 3 (toolcall-repair):** NIT-1 left unfixed - see JC2. NIT-2 (the streamed name of an undeclared `arguments`
  now waits for its value) and LOW-1 (the tool-markup guard no longer covers a borrowed name's value) are disclosed
  relaxations/timing changes the review owes no code fix for. DECISION-1 (no default-off switch) is the manager's to
  ratify (section 5).
- **Merge 4 (slots-save-restore):** the branch's FIX-REPORT records findings 1/3/4 fixed and nits 2/5 deliberately
  left, with reasons, before the merge.
- **Merge 6 (batch-mtp-wiring):** re-reviewed MERGE; its HIGH-1 (the dpend index) and its two pre-range nits were
  fixed on the branch before the merge (`10fde1d9b8`, `d39b56e465`). No NIT-level findings outstanding.
- **Merges 2, 5, 9:** no review NIT-level findings owed.

## 5. Judgement calls, findings, open questions

- **JC1 - the P40 sm_61 default row was landed, in its own commit.** The plan says of branch 2: "keep its sm_61
  default row in its OWN commit - the manager card-tests it before release." The branch shipped the row only as a
  prepared, verified patch (its report's step 3, gated "ONLY behind the manager's card A/B", so a no-GPU run could not
  flip it). It was landed here as a dedicated commit `1d9c0dc251` (`nv_defaults.cpp`'s sm_61 table gains
  `{"SAGUARO_DENSE_F32","1"}`, plus the test and CHANGELOG bullet), **revertable in one `git revert`** - which honours
  the plan's "own commit, card-tests before release" requirement: the manager's card A/B on Paul's P40 (UD-Q4_K_XL)
  is the row's go, and a failure drops the row with a single revert. Disclosed as a judgement call because the branch
  itself stopped short of flipping it.
- **JC2 - NIT-1 of merge 3 is NOT fixed, and the merge-3 commit message is wrong about it.** The message of
  `e3918332f0` says NIT-1 "(duplicate JSON keys in the stream when a borrowed slip is written AFTER the declared
  name) is fixed in the next commit." **It was not fixed in any commit of this run**, and the message's claim is
  false; it is corrected here. NIT-1 is left as the review left it, for the reasons the review itself gives: the
  duplicate key is **inert**. When a borrowed slip (`command`) is written before the declared name (`commands`), the
  stream carries `{"commands":[<borrowed>],"commands":[<declared>]}`; a last-wins `json.loads` (every JSON client's
  behaviour) yields the declared value - the final call - so the duplicate changes nothing. The code already drops the
  borrowed write when the declared name came FIRST (`_repaired_args`, `serve/frontend.py:2065-2069`). A naive "fix"
  that suppressed the LATER (declared) write would hand the client the borrowed value - wrong; a correct dedup would
  have to defer the borrowed emission until the stream closes (to know whether the declared name also appears), which
  restructures the scanner's hot path for a pathological case. The review rates NIT-1 "pathological", notes "last-wins
  clients agree with the final call", and files it as the report's open question 2 - the manager's call. No code was
  changed; the commit message's claim is retracted here. (The commit itself is not amended - it is a made merge
  commit, and history is not rewritten.)
- **JC3 - the version number is 1.3.9, not 1.3.8** (section 0): `v1.3.8-rc1` is a separate, non-ancestor lineage, so
  this integration line takes 1.3.9. The plan's bump line says 1.3.9-beta.1 and was followed literally.
- **DECISION-1 (merge 3, the manager's call).** The toolcall-repair port shipped with **no default-off switch** - the
  coder took the plan's "unless it is a pure fix" clause and shipped it unconditional (additive: a call the schema
  already settles is untouched, pinned by the no-op test; one `git revert` reverses it). The review left whether a
  default-off switch is owed to the manager. Recorded for ratification.
- **The toolcall-repair field check is not measured on our cards.** Upstream measured the loss at 7 refusals/270 and
  9/330 tool calls (~3% of agent turns, two agentic runs); on our cards the recovered-call rate is the manager's
  agent-shaped smoke run (the branch report's two arms, <=5 min each). Marked "not yet measured" in the CHANGELOG.
- **Skipped branches 7 and 8 carry no code** (section 1), so they add no switch, no test and no card work of their
  own; `SAGUARO_TOPK_REG_MIN_BLOCKS` (branch 8's subject) is a pre-existing switch carried in the table for the
  manager's mortar A/B.
- **Pre-existing, disclosed not introduced:** `turn_save_test`'s flakiness (int-138b's finding 1) is untouched by any
  merge here; the two unreviewed 138b branches and the other standing findings of int-138a/138b stand as those
  reports left them.

## 6. The combined switch table - every 1.3.8 port (138a + 138b + 138c)

One table, as the plan asks. "exact?" is whether the on-arm is bitwise/behaviourally identical to the off-arm (the
house rule: a switch defaults off unless its report proved exact AND faster). Hosts/cards: mangonel = 4x Tesla T4
(CUDA 13, sm_75), paul = Tesla P40 (CUDA 12, sm_61), mortar = RX 9070 XT (HIP/gfx1201), mac = Apple Silicon (Metal).

| port (run) | env / where read | default | on / off | exact? | host / card |
|---|---|---|---|---|---|
| MTP draft passes (138a machinery + 138c wiring) | `SAGUARO_MTP_DRAFT_PASSES` - `engines/qfn/src/program/generate.cpp` (machinery `mtp_pass.hpp`/`mtp.cpp`) | off | `=1` on; unset/`0` off | parity is the gate (accepted tokens identical arm-for-arm); **not yet measured on our cards** | T4 (mangonel) + HIP (AMD box); card A/B = the review's section 6 |
| loop-guard hesitation (138a) | `SAGUARO_LOOP_GUARD_HESITATION` - `serve/loop_guard.py` `hesitation_on()`, via `SERVER_ENV` | off (the integration flipped the branch's on-by-default) | `=1` on | the score only closes the thinking, no penalty, sampling identical after the call; decode-speed cost **not measured** | serve-side, any host/model |
| mtp_q4 / spec_min_p (138a) | run-config keys (`serve/models.py` `QFN_KEYS`) -> engine flags `--mtp-q4`, `--spec-min-p` | unchanged (`mtp_q4` unset = off, `spec_min_p` 0.0; upstream's hardcoded 0.5 min-p NOT imported) | config-level arms (one engine start per arm) | **exact: false** (a near-tie can round differently on a T4; the verify window decides every committed token) | T4 (mangonel) + P40 (paul, sm_61) |
| DF2 ring one (138a) | `SAGUARO_DF2_RING_ONE` - **does not exist** (audit-only, report-and-stop) | n/a | n/a | n/a | n/a |
| ple-reopen-hang (138b) | none - unconditional fix (`max_inflight` ordering) | - | - | fix, no switch | - |
| sampler-nan-temp (138b) | none - unconditional routing fix | - | - | `t <= 0` / `t > FLT_MIN` byte-identical | - |
| logit-bias-key (138b) | none - unconditional `.9g` at both key sites | - | - | serve-side fix | - |
| lane-mgpu-race (138b) | none - unconditional call mutex + atomic stats counter | - | - | fix, no switch | - |
| iq1s-shiftmask (138b) | none - unconditional read replacement | - | - | bit-exact by construction | - |
| schema-refs (138b) | `SAGUARO_SCHEMA_REFS` - `serve/response_schema.py:15` | off | any value not `""`/`"0"` on | serve-side schema resolution (`$ref`/`$defs`, oneOf/allOf); does not touch sampling | serve-side, any |
| convcache-publish (138b) | none (runtime); `SAGUARO_BUILD_CONVERSATION_TESTS` is a build option for the test target only | - | - | unconditional transactional put | - |
| save-pingpong (138b) | none ("there is no switch and none is owed") | - | - | bytes identical by construction | - |
| session-ladder (138b) | n/a - audit-only, no code | - | - | - | - |
| q8v70-turing (138b) | n/a - audit-only; the PR's `STRATA_Q8_V70` does not exist in this tree | - | - | - | - |
| zerocopy-combine (138b) | `SAGUARO_ZERO_COPY_COMBINE` - `verify.cpp` `zero_copy_combine_on` | off | `atoi != 0` on | **unverified** - "default on only if exact AND faster"; on the 9070 XT it needs `SAGUARO_FUSE_WAIT=0` on BOTH arms or it silently does nothing there | RX 9070 XT (mortar, gfx12) |
| q8il one-copy decline (138c, issue #15) | `SAGUARO_SM61_Q8IL` - `native_mmvq.cu:3560` | off (`=1` only; not in the sm_61 table) | `=1` on | the one-copy decline runs `native_mmvq`'s packed kernel - **bitwise the non-IL path's**; does nothing for one-copy matrices (their rows run the packed kernel whatever it says); `=1` only opts Q8_0 rows in where the weights are two-copy **(amended by the q8il-not-exact run: not exact after all - `=1` also takes the head's separate packed copy (`native_head.cpp:82-83`, GGUF key, not declined) at T 2..8, where the default arm runs the Pascal packed kernel (`q8sm60`) whose per-32 order differs from the exact kernels' (`q8_sm60.cuh:20-22`) - so `=1` is NOT token-identical to the default: card batch 12-13's one differing two-chat greedy answer; solo T=1 (no type-8 one-column row on sm_61) and T>8 (`mmvq_columns` both arms) stay byte-identical; the qkv/gate row views take IL in both orders exact-vs-exact. Analysis: scratch/q8il-not-exact/ANALYSIS.md, REPORT-q8il-not-exact.md)** | Tesla P40 (paul, sm_61); the manager's P40 check decides the default |
| (same fix) one-copy layout | `SAGUARO_Q8_ONE_COPY` - `native_mmvq.cu:2409` (pre-existing, interacts with the fix) | **ON on Pascal** (`q8_sm60_on()` && not `=0` && `b6_rows_mode() <= 0`); CUDA only (HIP returns false) | `=0` off | layout switch, not a perf switch | Tesla P40 / Pascal |
| (same fix) two-copy layout | `SAGUARO_Q8_PACKED` - `native_mmvq.cu:2307` (pre-existing) | the two-copy GGUF layout; keeps the IL kernel | - | - | Pascal |
| dense F32 (138c, issue #14) | `SAGUARO_DENSE_F32` - `nv_defaults.cpp:84` (sm_61 table = `"1"`), `gemm.cu` | **ON for sm_61** (in the table; own revertable commit `1d9c0dc251`, JC1) | `SAGUARO_SM61_DEFAULTS=0` or `SAGUARO_DENSE_F32=0` off | bitwise the cuBLAS FP16 call at the taken sizes (a measurement of that library, not a guarantee); reporter measured +4-5%, identical greedy | Tesla P40 (paul, sm_61); the manager's card A/B (UD-Q4_K_XL) is the go |
| toolcall-repair (138c, Strata #6315) | **none** (DECISION-1, the manager's call - JC/section 5) | unconditional | n/a | additive - a call the schema already settles is untouched (the no-op pin); field check **not yet measured on our cards** | serve-side, any agent host |
| slots-save-restore (138c, Strata #9483) | `--slot-save-path DIR` (config `slot_save_path`) | `None` -> surface off (501) | pass DIR on | feature surface; 501 for a batch/parallel engine (no line sent) | serve-side, QFN engine only |
| turn3-reasoning-prefix (138c) | **none** - unconditional fix (uses `SAGUARO_SLOT_GRID`, `SAGUARO_CKPT_SPREAD`) | - | - | fix, no switch | engine, any (the Mac's rc9 report) |
| gate-soak-betas (138c) | release-gate tooling: `--soak` / `--no-soak` / `--soak-min N` (15-30, default 20) | rc tags soak by default | CLI flags | release tooling + docs, not an engine switch | the release-gate hosts |
| topk-reg-minblocks (138c SKIPPED; pre-existing) | `SAGUARO_TOPK_REG_MIN_BLOCKS` - `qsa_select.cu:3193` | 7168 | set N | the upstream PR's 2048 is a setting, not code; the plan defers to a mortar A/B | RX 9070 XT (mortar, gfx1201) |

## 7. What the manager owes (GPU / card work - none of it run here)

1. **The P40 (paul, sm_61) card batch:** the `SAGUARO_DENSE_F32` row's A/B (JC1 - parity gate first on the box's
   cuBLAS, then the read sweep; a failure drops row `1d9c0dc251`), and the `SAGUARO_SM61_Q8IL` default decision
   (issue #15's five-step P40 check in the branch report). The on-card halves of `mmvq_il_parity` (the #15 decline's
   bitwise outputs + counter) and `gemm_f32_parity`'s Qwen4 shapes (issue #14's equality on the box's cuBLAS).
2. **The MTP draft passes' card A/B** (`SAGUARO_MTP_DRAFT_PASSES`): the review's section 6 gate - first start + the
   stderr line, the 2/4/8-chat parity (the 2-chat arm catches the HIGH-1 class), the draft/probability parity, the
   fallback incl. the refusal shapes, throughput at 2/4/8 slots vs Basalt's +1.32/+3.23/+6.66%, the
   switch-combination arms, HIP on the AMD box, the VRAM watch at `kMaxCached` 8.
3. **The toolcall-repair field check** (DECISION-1 ratification + the agent-shaped smoke, <=5 min an arm).
4. **The T4 (mangonel) + P40 arms** for `mtp_q4`/`spec_min_p` and the **9070 XT (mortar)** arms for
   `SAGUARO_ZERO_COPY_COMBINE` and `SAGUARO_TOPK_REG_MIN_BLOCKS`.
5. **The real HIP compile** of the touched engine files (ROCm is absent on this host - section 3) and the full engine
   build; every branch's review already names the engine build as its compile gate.
6. **The next rc's full gate** per host (mangonel first), now including the soak step (merge 9), and the win VM's
   PowerShell soak on a GPU-armed VM.

No GPU of any kind was run in this pass. No sub-agents. No questions asked. Relative paths only (the one
interpreter/toolchain outside the worktree is `/opt/llm/saguaro/.venv/bin/python` and `/usr/local/cuda/bin/nvcc`, as
the plan allows); no `cd`, no `git stash`, no `git add -A`; REPORT/PLAN/REVIEW/FIX-REPORT files are not committed
(copies under `scratch/inputs/`, `scratch/` gitignored).