# REVIEW-RESULT-int-1310e

MERGE

Second pass. The first (4e5233ad74) was FIX-FIRST with one MEDIUM (docs-only) and three INFOs; the two fixes it asked for are verified correct here and INFO-2/INFO-3 are correctly no-action per the first review's own calls. No new findings - no correctness bug, no feature-OFF regression, no nit. The merge is sound.

## The two fixes, verified

MEDIUM-1 (docs/SETTINGS.md): the SAGUARO_RDNA_MALL section now sits at :2781-2793, between the SAGUARO_Q8_PACKED row and "## Ling-3.2-air" (:2795), and is byte-identical to 2eaf33c516:docs/SETTINGS.md:2780-2792 (scripted cmp, 13 lines). The section the rdna-mall-residency branch merged at step 4 and step 6's resolution dropped is back, on the plan's "keep docs/SETTINGS.md rows from both sides" clause - the same tie-break as the SM75 row's 8d7f48128c.

INFO-1 (engines/qfn/include/strata/kernels/rdna_mall.hpp): the file ends with a newline (tail bytes 6c 0a).

INFO-2 (the unsynchronised hot_set registry) and INFO-3 (the stubbed test_setup_ds4 run) are left as the first review called them: no action owed, the marks all happen at load before any dispatch, and the stubbed run stands.

## Merge fidelity, re-verified

Step 6's tree (a4a758bce0) is byte-identical to the manager's d295b7931e except the +1 SM75 SETTINGS row; the whole tree vs fc6e9fda7d differs only by the excluded hc-fuse content, the agent files, and the two fixes. Every file each of the eight merged tips changed is present at HEAD. The wmma-gfx12-fix branch (the eighth) came in via step 8's cherry-pick (a1f0bb2f65, single parent, ancestor of HEAD, patch-id-verified to the manager's card-1215b tip); HEAD's wmma_gemm.cu is the branch tip e5d69776f1 plus rdna-followup's strata_wmma_gemm_status. The commit structure matches the report: seven merge commits (steps 1-7, one per branch) + step 8's cherry-pick + the three merge fixes (ff0092068e rdna_mall.hpp host pass, b5aba12ee0 generate.cpp brace, 27e2a3f0a2 CMake OBJECT_DEPENDS) + the report. The SM75 row count is 1, the SM61 GRP row reads "on on sm_61", the RDNA_MALL section is present.

## Correctness

The CPU test binaries and the plan's named modules re-run one at a time, CPU-only, TMPDIR=scratch, the nvidia-smi stubbed for test_setup_ds4: nv_defaults_test / arch_kernel_map_test / arch_defaults_test OK (the sm_61 row prints the six members incl. SAGUARO_SM61_EXPERT_GRP), gen_env_switch_table --check rc 0 (1898 switches), check_pre75 rc 0 (185 sources), check_hip_compat rc 0 (its SyntaxWarning is pre-existing - the file is untouched by this merge), test_repeatable_switches 5, test_settings_doc 5, test_p40_sweep_summary 15, test_drafter_vram 4, test_dspark1214_arms 16, test_drafter_pack_gguf 14, test_ds4_drafter 13, test_setup_ds4 128, serve.test_legacy_env_warn 13 - every count matching REPORT section 3. The first review's correctness spot-checks stand: sm61_grp_precedence's type set {8,12,13,14} is the kernel's compiled branches (Q5_1 excluded as the comment says), the rdna_mall load swaps are value-identical to the get_int_b2 / get_int_b4 / load_int_b2 reads, grp_wins gates exactly the four named branches and is false on HIP / P40 / either switch off, the WMMA gfx12 gate declines to hipBLASLt with GFX12_128 off and the 128x128 kernel's index ranges and 36,864 B LDS check out, dspark1214_arms' parse_facts reads the stderr serve lines with no KEPT/REQ double count and grade() walks --drafting-list's own modes.

## Hygiene

serve/qfn_engine.py, serve/server.py, saguaro.py and serve/qfn_config.py are byte-identical to int-1310d (empty diff; the no-hand-edit rule owed nothing); serve/env_switches.py is the only serve/ change (+3 names in sort order). git diff --check clean. No secrets; the only absolute path in the diff is the sanctioned venv python in a test docstring. Tracked agent files: only FIX-REPORT.md and REVIEW-RESULT.md (the house pattern); REPORT-int-1310e.md and PLAN-int-1310e.md stay untracked past the shared exclude.

## GPU owed to the manager

REPORT section 5's nine items stand verbatim, nothing added - both fixes are docs/whitespace-only, no card run owed.

REVIEW-RESULT.md the only file written and committed (force-added past the shared info/exclude that names it, the house way); no code edited, nothing else staged; no GPU, no engine, no nvidia-smi but the stub; no sub-agents; no questions asked; relative paths only; no git stash, no git add -A; no attribution lines.