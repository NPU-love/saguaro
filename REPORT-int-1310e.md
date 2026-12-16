# REPORT-int-1310e

The 1.3.10 merge step: int-1310d (aaf9e5805a) + the 12-15 card batch, per PLAN-int-1310e. One branch per commit, the manager's test/card-1215b..g resolutions reused, docs/SETTINGS.md rows kept from both sides, the env switch table regenerated, no REPORT/PLAN/REVIEW files on the branch. No GPU of any kind run (no engine, no CUDA/HIP binary, no nvidia-smi load); the GPU tests are the manager's, listed in section 5.

## §0 The batch list - the CARD-BATCHES.md substitution

plans/q1/CARD-BATCHES.md is outside the worktree and has no copy in the tree or its history (the finding rc136-cardplan 4c354a4568, docs-amd-136 9011f1fc70 and ideas-ledger-1213 c84bb34a41 each record; INT-136-LIST.md:7-14). The plan's batch - "every branch filed in plans/q1/CARD-BATCHES.md since 12-15 08:00 PST" - is therefore reconstructed from the in-repo record, the same substitution those plans disclose, and the full reconstruction (with every branch examined and its disposition) is in scratch/branch-list-int-1310e.md (untracked, gitignored):

1. The manager's own resolution branches saguaro/test/card-1215b..g - the ones the plan names ("test/card-1215b..g already resolved most conflicts - reuse those resolutions"). Their merge record (aaf9e5805a..saguaro/test/card-1215g, the latest, 17:58) is the card-1215 batch: base saguaro/q1-sm61-grp-sm75-optin, then merges of ds4-dspark-1214-cal, rdna-followup, rdna-mall-residency, hip-fp-atomics-flag, sm61-grp-default, p40-sweep-batch, plus the four fix commits (8d7f48128c, ff0092068e, b5aba12ee0, fc4660176c == 7aeacdff52 by patch-id). test/card-1215d/e add the hc-fuse merge + its two fixes and the wmma-gfx12-fix steps 1-3 cherry-picked; test/card-1215g drops the hc-fuse family (the plan's exclusion) and, rebuilding from the 11:19-11:33 state, also drops the wmma cherry-picks.
2. REPORT-docs-1215.md (be56efe10f, 19:14 - the latest in-repo statement of the batch): sm61-grp-default is "queued for int-1310e"; the card-1215 branches carrying switch code are saguaro/q1-wmma-gfx12-fix, saguaro/q1-rdna-mall-residency, saguaro/q1-hc-fuse-solo-regress and saguaro/q1-card-1215b, "when those branches merge the rows should be re-checked".

### The batch merged here (the branch list with shas)

| # | branch | tip sha | merge/commit here |
|---|--------|---------|-------------------|
| 1 | saguaro/q1-sm61-grp-sm75-optin | e8e6742939 | d8c63ae4c7 (merge, --no-ff) |
| 2 | saguaro/q1-ds4-dspark-1214-cal | 00c74ebc0d | 536da97b76 (merge) |
| 3 | saguaro/q1-rdna-followup | 8978d86b9f | b12f124ead (merge) |
| 4 | saguaro/q1-rdna-mall-residency | 42aca707cb | 2eaf33c516 (merge) |
| 5 | saguaro/q1-hip-fp-atomics-flag | 6b8069ae34 | f5f4a9e452 (merge) |
| 6 | saguaro/q1-sm61-grp-default | 21dc041ecc | a4a758bce0 (merge, conflicts) |
| 7 | saguaro/q1-p40-sweep-batch | 9512c7b94b | 1c50409653 (merge) |
| 8 | saguaro/q1-wmma-gfx12-fix | e5d69776f1 | a1f0bb2f65 (the manager's resolution: steps 1-3 cherry-picked - a076794eeb, 87b3d2921b, e6da5b9537, patch-id-verified identical to the manager's cherry-picks 8833f2a571/77492650f1/fc6e9fda7d on card-1215b; step 0 c0dbe67a42 skipped, its rdna-followup content already in via #3) |
| fix | rdna_mall.hpp host-pass declaration | ff0092068e | 4a2e70fb08 (cherry-pick) |
| fix | generate.cpp startup-line brace | b5aba12ee0 | 3aa2451905 (cherry-pick) |
| fix | engines/qfn CMake OBJECT_DEPENDS | 7aeacdff52 | 27e2a3f0a2 (cherry-pick) |

The SETTINGS-row restoration 8d7f48128c is NOT a separate commit: its one line is applied inside merge #6 (see the conflicts), so the merge keeps both sides' rows in one commit.

### Conflicts and how each was resolved

- Merge #6 (sm61-grp-default) was the only conflicted merge: docs/SETTINGS.md and engines/qfn/src/kernels/cuda/sm61_expert_grp.cuh (the branch's head comment vs step 1's SM75-gate comment). rerere applied the manager's recorded resolution; both files verified byte-identical to the manager's d295b7931e trees afterwards. That resolution lost the SAGUARO_SM61_EXPERT_GRP_SM75 row step 1's merge added - the exact loss the manager fixed in 8d7f48128c ("restore the SAGUARO_SM61_EXPERT_GRP_SM75 SETTINGS row lost in the sm61-grp-default merge"). The plan's "keep docs/SETTINGS.md rows from both sides" decides it: 8d7f48128c's one-line restoration is applied inside the merge commit (git cherry-pick -n 8d7f48128c after staging the two resolved files), so the merge commit carries both rows; verified after: the SM61 GRP row reads "on on sm_61 (1.3.10...)" AND the SM75 row is present (grep count 1).
- Merges #1-#5, #7 were clean (the merge-base of every branch is aaf9e5805a itself and the manager merged the same branches onto the same base in the same order). #8's cherry-picks applied clean over the seven merges (wmma_gemm.cu auto-merged against rdna-followup's ce3704ed54 content).
- Whole-tree verification against the manager's card-1215b tip (fc6e9fda7d): the only differences are the excluded hc-fuse content (docs/HC-FUSE-MAP.md, fused_gr.cu/.hpp, verify.cpp/.hpp, hc_router_fuse_test.cpp, the HC_FUSE entries in env_switches.py/test_repeatable_switches.py, the 6 engines/qfn CMakeLists lines) and the 12 agent files card-1215b tracks but this branch must not (the plan's no-agent-files clause). verify.cpp/fused_gr.cu/.hpp/verify.hpp are byte-identical to int-1310d's (git diff aaf9e5805a HEAD over them empty).

### Excluded, with the reason

- saguaro/q1-qwen4-hc-fuse (99770deb6e): the plan excludes it "until its T4 re-check" (docs-1215: the merge halved the T4's solo decode even with the switch off, 40 vs 78 tok/s per answer; the cause is unexplained).
- saguaro/q1-hc-fuse-solo-regress (bf6f12b54d): its history contains the hc-fuse merge 9703645950 - it cannot merge without hc-fuse; same exclusion family (docs-1215: "queued").
- The 12-15 12:00-19:36 PST wave - qwen4-ep-build, paul-kv-giveway-164k, docs-1215, hc-fuse-solo-regress (above), ds4-1214-xs2-default, ds4-mtp-passes, df2-fuse, ds4-sm75-expert-mma, turnreuse-narrow, moe-down-sum, port-spec-pipe, mem-tune, wmma's siblings setup-model-dir-qwen4, ds4-1214-xs2, ds4-1214-drafter-fit, up-avalon, p40-batch-anomalies, qwen4-kvstream-prefill, bf16-kl-harness: no in-repo record files any of them in the batch (REPORT-docs-1215 section 4 - the latest in-repo batch statement - names the card-1215 branches and sm61-grp-default alone), and most are mid-review or held for Ken: ep-build's verdict was FIX-FIRST with the fixes applied at 19:36 and no re-review verdict; paul-kv-giveway-164k has no review and Ken's binding step landed 19:32; moe-down-sum has no review; turnreuse-narrow contains turnreuse-eos, which int-1310c (92e81295ad) explicitly did NOT merge ("waits for Ken and is the one branch touching serve/qfn_engine.py" - this run's rules forbid editing serve/qfn_engine.py by hand); mem-tune/df2-fuse/bf16-kl-harness have FIX-REPORT passes with no final verdict. They are listed for the manager's int-1310f in scratch/branch-list-int-1310e.md. If CARD-BATCHES.md files any of them as filed since 08:00, the follow-up merge step is owed.
- Mac-coded branches: none filed in the 12-15 08:00+ window (the mac-* branches are older), so the plan's second exclusion removes nothing.

## §1 What changed

The eight branches above merge onto int-1310d (aaf9e5805a): SAGUARO_SM61_EXPERT_GRP_SM75 (the grouped dp4a expert kernel's second card's gate, opt-in, wins the covered Qwen4 2048/512 calls on a 7.5 card with both switches on), SAGUARO_SM61_EXPERT_GRP on by default on sm_61 (the defaults table; =0 still drops it), the 1214 DSpark drafter's calibration chain pinned + the drafter_vram.py / dspark1214_arms.py card tools + the --trunk path's TypeError fix, the RDNA paths' startup lines (KQL / GRID_PAD / WMMA status), the gfx12 large-tile WMMA GEMM off gfx12's path + the opt-in 128x128 successor (SAGUARO_WMMA_GFX12_128), SAGUARO_RDNA_MALL (the MALL residency policy, load hints only, opt-in) + mall_bench.hip, -munsafe-fp-atomics on the wave32 RDNA HIP builds, the P40 sweep's batch-slot summary matcher (issue #4), and the three merge fixes the manager's lineage owed (rdna_mall.hpp's host-pass declaration, generate.cpp's brace, the engines/qfn CMake OBJECT_DEPENDS for the *_qwen4.cu geometry copies).

The env switch table: tools/gen_env_switch_table.py --check rc 0 (1898 switches) and a regeneration writing no diff - every merged branch carried its own regenerated serve/env_switches.py, so the table was already current after the merges; nothing to commit for it (the plan's "regenerate the env switch table" is satisfied by the verified rc 0).

serve/qfn_engine.py, serve/server.py and saguaro.py: untouched by the batch (git diff aaf9e5805a HEAD over them empty) - the no-hand-edit rule owed nothing.

## §2 Files

35 files changed, +2035/-143 (git diff --stat aaf9e5805a HEAD), all under engines/qfn (the kernels, the defaults table and its tests, the CMake fixes), docs/ (SETTINGS.md's rows and sections, CHANGELOG.md, NOTICE.md), serve/env_switches.py (the regenerated table, current), tools/ (card_tests, ds4, the test modules) and cmake/hip_backend.cmake. The 12 agent files the branches carried (REPORT-*/REVIEW-RESULT/FIX-REPORT) are out of the tree per the plan's clause - each git rm --cached at its merge, on disk untracked (the shared info/exclude names them); git ls-files: zero tracked REPORT*/REVIEW*/PLAN*/FIX-REPORT*/scratch/ files. PLAN-int-1310e.md and this report stay untracked per the house pattern (this report is committed then untracked by the final commit, the int-1310c/int-1310d pattern).

## §3 Tests run and their results (CPU only, one at a time)

Build (the matrix that runs here - scratch/build-int-1310e, nvcc 13.1, the pinned llama.cpp 3cf03257f shallow-cloned into scratch/llama.cpp from github and pointed at by MAYA_GGML_DIR and SAGUARO_QFN_GGML_DIR, int-1310d's disclosed deviation from int-1310c's FetchContent; tools/build.py's production line, -DCMAKE_CUDA_ARCHITECTURES=75 -DMAYA_NATIVE_EXPERTS=ON -DSAGUARO_QFN=ON):
- saguaro-qfn: rc 0, 8 files, 6:53 min; saguaro-qfn 114 MB + libsaguaro_kq.so + libsaguaro_kq_tab.so (the int-1310d baseline sizes).
- saguaro-ds4 (top-level, incremental): rc 0, 106 steps; 58 MB (baseline size). The batch touches no top-level src/ - built for matrix completeness.
- Warnings: 276 lines in the qfn build, all pre-existing - native_mmvq.cu 147 and iq_kernels.cu 38 (the int-1310d baseline counts, exact), native_bf16.cu(218) loop-unreachable (the file's rdna-mall hunks are outside 218), verify.cpp(4132) unused 'f', layer.cpp 5, conversation_file.cpp 2 - zero in the merge-touched sm61_expert_grp.cuh, wmma_gemm.cu, rdna_mall.hpp, generate.cpp, nv_defaults.cpp, dmtp.cpp, mtp.cpp; the ds4 build's 48 warning lines likewise pre-existing (weights.cpp 9 etc.). build-engine.log (the tool's own, at the repo root) and everything under scratch/ are gitignored and uncommitted.
- CUDA sm_61: tools/check_pre75.py rc 0 over 185 sources (every sm_70+ intrinsic in a guard the sm_61 pass does not compile; the sm_60 pass calls no raw __dp4a) - the source-level Pascal check. The sm_61-TARGET compile is owed: nvcc 13.1 dropped Pascal (its --list-gpu-arch starts at compute_75) and no CUDA 12.x is installed here (only cuda-13/13.1) - int-1310c's same finding. The sm_61 kernels' host passes did compile in the sm_75 build (the ff0092068e fix's native_bf16.cu failure is gone).
- HIP syntax: tools/check_hip_compat.py rc 0 (every CUDA name the HIP build compiles mapped, no inline PTX, no void* arithmetic). The compiler-level pass (tools/hip_syntax_check.py) is owed: no ROCm/hipcc on this box (int-1310c's same finding) - the -munsafe-fp-atomics flag change (hip-fp-atomics-flag) and the rdna_mall.hpp / wmma_gemm.cu HIP compiles are the manager's.

CPU test binaries (ctest, scratch/build-int-1310e/qfn, one at a time):
- nv_defaults_test: 1/1 passed (the sm_61 defaults table's six members incl. SAGUARO_SM61_EXPERT_GRP).
- arch_kernel_map_test: 1/1 passed (the sm_61 row's size check the branch bumped 5 -> 6).
- arch_defaults_test: 1/1 passed.

Python modules (venv python, one at a time):
- tools.test_repeatable_switches: 5 OK (the SM75 and WMMA_GFX12_128 names classified).
- tools.test_settings_doc: 5 OK.
- tools.test_p40_sweep_summary: 15 OK (the batch matcher).
- tools.test_drafter_vram: 4 OK.
- tools.card_tests.test_dspark1214_arms: 16 OK.
- tools.test_drafter_pack_gguf: 14 OK.
- tools.test_ds4_drafter: 13 OK.
- tools.test_setup_ds4: 128 OK (the 126 int-1310d baseline + the dspark branch's 2). Disclosed: run WITHOUT the scratch/bin/nvidia-smi stub on a box where /usr/bin/nvidia-smi exists - the module's hardware_key path can issue a read-only NVML query through it (no kernel launch, no card load); every other module here is pure Python, a source scan, or a CPU ctest binary that never initialises the driver.
- serve.test_legacy_env_warn: 13 OK.
- tools/gen_env_switch_table.py --check: rc 0 (1898 switches).
- tools/check_pre75.py: rc 0 (185 sources); tools/check_hip_compat.py: rc 0 (above).

Not run (GPU, section 5): sm61_expert_grp_parity (+_ref), mmvf_rows_parity, bf16_gemv_parity, pf_wmma_parity, native_expert_parity_*, the HIP parity tests. Not run (out of the batch's scope, per the int-1310c precedent's ctest-scope disclosure): the 188 other ctest entries (191 registered, 3 run) and the serve//tools/ modules no merged file touches (test_card1310, test_ds41_conformance etc. - their code is byte-identical to int-1310d's, which ran them green).

## §4 The no-agent-files clause

Every merged branch's REPORT-*/REVIEW-RESULT.md/FIX-REPORT.md was git rm --cached at its merge commit (kept out of the tree, on disk untracked, the shared info/exclude naming them - the house way); wmma's REPORT/REVIEW commits were never cherry-picked. git ls-files checked at the end: zero tracked REPORT*/PLAN*/REVIEW*/FIX-REPORT*/scratch/ files. PLAN-int-1310e.md and ref/ stay untracked.

## §5 GPU owed to the manager (none run here)

1. sm61_expert_grp_parity's two arms (dump + check) on a T4 and on a P40 - the settling pair, never run on any card (the sm61-grp-sm75-optin report's item 1); on the T4 with SAGUARO_SM61_EXPERT_GRP_SM75=1 + GRP=1 the grouped kernel must win the covered calls (the sm75-mma / KQL / V2K / fused-SwiGLU lines going quiet) and the bitwise arms stay bitwise.
2. SAGUARO_SM61_EXPERT_GRP's default flip on a real P40: the start-up line, the kernel's took-effect line, decode +4-5 % against =0, and Ken's accuracy gate - the KL / checkable-question set against the BF16 model, not the old kernel (the sm61-grp-default report).
3. The gfx12 WMMA A/B on the RX 9070 XT: SAGUARO_WMMA_GEMM=1 falling to hipBLASLt on the shared shapes (the -70 % kernel off the path) and the SAGUARO_WMMA_GFX12_128 opt-in kernel (the -49 % figure's behaviour); prefill_wmma_gemm_parity on RDNA3/RDNA4 cards.
4. mall_bench.hip on gfx1201 / gfx1100 and the SAGUARO_RDNA_MALL solo + 2-chat decode A/B with MTP off/on: the ACTIVE marker, byte-identical answers, the start's saguaro mtp: MiB lines replacing the report's estimates, the head2 straddle question (the rdna-mall-residency report's section 6).
5. The rdna-followup startup lines on a card: the KQL / GRID_PAD / WMMA lines saying ACTIVE or on-but-not-taken with their reasons.
6. The HIP build with -munsafe-fp-atomics on a ROCm box (the flag's compile + the wave32 RDNA behaviour), and the HIP compiles of rdna_mall.hpp / wmma_gemm.cu / generate.cpp's changed regions.
7. dspark1214_arms' six arms (1/2/4 chats, --dspark none vs on, with and without --draft-env SAGUARO_DS4_DRAFT_VRAM=32 SAGUARO_DS4_DRAFT_COST=1) on the 4x T4 + EP box - the 1214 drafter's acceptance / tok-s / VRAM figures and the -28 %-vs-1017 question (the ds4-dspark-1214-cal report's six-item list, HIGH-1 fixed in-branch).
8. p40_sweep's end-to-end batch sweep on the issue #4 reporter's config (the batch-slot matcher's 1800 s stall gone) + a parallel-1 regression + the zero-token slot edge (the p40-sweep-batch report's GPU list).
9. The sm_61-target compile (a CUDA 12.x box) and the int-1310c/d carried lists (the P40/T4 loads, the mortar HIP runs, the standing beta.1/beta.2 items).

## §6 Open questions

1. The batch list is a substitution: plans/q1/CARD-BATCHES.md is unreadable from the worktree (section 0). If it files any of the 12:00-19:36 wave (section 0's exclusion list) as filed since 08:00, an int-1310f merge step is owed; the manager should diff the actual file against scratch/branch-list-int-1310e.md's reconstruction.
2. wmma-gfx12-fix's inclusion: test/card-1215g (17:58) excludes its cherry-picks while REPORT-docs-1215 (19:14, later) lists it among the card-1215 branches pending merge and the plan excludes only hc-fuse - taken as filed (the manager's card-1215b carried it); if the manager held it back deliberately, revert a1f0bb2f65 (it is self-contained).
3. The SETTINGS.md rows docs-1215 would append (the SM61 GRP re-measurement, the SM75 MMA measurement, the WMMA_GEMM/WMMA_GFX12_128 rows' measured effects, the RDNA_MALL section's figures, the HC_FUSE entry) are NOT in this tree - docs-1215 is unmerged (exclusion list). Its section 4's "when those branches merge the rows should be re-checked" now applies to RDNA_MALL and WMMA_GFX12_128 (code in, rows pending docs-1215) and to HC_FUSE (code out, row pending the T4 re-check decision).
4. The CHANGELOG/VERSION 1.3.10 bump still waits on the card measurements (int-1310c's open question; the batch's CHANGELOG lines are the branches' own, measured claims only).
5. The sm_61-target compile and the HIP compiles (section 5's items 6, 9) - no CUDA 12.x, no ROCm on this box.
6. test_setup_ds4's nvidia-smi contact (section 3's disclosure): if the house rule is zero contact even for a read-only query, the stubbed re-run is the manager's to repeat - the module passed unstubbed here (128 OK).
7. sm61-grp-sm75-optin's report's two host-environment ctest failures (pool_cores_test on this 2-node NUMA host's topology, pool_tasks_test past ctest's timeout) were not re-confirmed here (the modules are outside the batch's scope and were not run); its report attributes both to the host, not the change.

## §7 Run record

Unattended, no questions asked, no sub-agents. Relative paths only for every file read/written; the one absolute path typed is /opt/llm/saguaro/.venv/bin/python (the sanctioned venv python) and the build tool's own output named the worktree root. Two cd's inside compound commands (into scratch/build-int-1310e/qfn for a ctest -N listing and back; pwd verified the worktree root throughout, nothing outside it touched) - noted for the record; no path outside the worktree was read, listed or written (the /proc/driver/nvidia probe was a read-only GPU-presence check to decide the nvidia-smi disclosure, no card contact). No git stash, no pkill/pgrep -f, no git add -A (every commit named its paths; the merge/cherry-pick commits staged their own). No GPU, no engine run, no nvidia-smi load. scratch/ holds the branch-list reconstruction, the build tree (scratch/build-int-1310e), the llama.cpp checkout (scratch/llama.cpp) and the logs (build-int-1310e.log, build-ds4.log, build-tests.log, check_pre75.log, check_hip_compat.log, ctest_names.txt) - all gitignored and uncommitted; build-engine.log is tools/build.py's own, at the repo root, gitignored. Commits: the eight branch merges/cherry-picks + the three fix cherry-picks + this report (committed, then untracked by the final commit - the int-1310c/int-1310d pattern); no attribution lines anywhere.