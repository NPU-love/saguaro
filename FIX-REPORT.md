# FIX-REPORT-int-1310e

The fix pass over REVIEW-RESULT.md (HEAD 4e5233ad74): every FIX-FIRST finding fixed and committed, both cheap INFOs' dispositions stated, nothing else touched. Two commits, one per fix, each docs/whitespace-only - no code, no GPU, no engine, no nvidia-smi (the scratch/bin stub only).

## MEDIUM-1 - the RDNA_MALL SETTINGS section lost in the step-6 merge: FIXED, 190cd47cf4

- What changed: docs/SETTINGS.md +14 lines - the 13-line "**The Infinity Cache (MALL) residency policy** (`SAGUARO_RDNA_MALL`, opt-in - load hints only, the tokens never change)" section plus its trailing blank line, restored verbatim at the review's fix direction: 2eaf33c516:docs/SETTINGS.md:2780-2792 inserted after HEAD's blank line at :2780 (between the SAGUARO_Q8_PACKED row at :2779 and "## Ling-3.2-air", now at :2795), matching 2eaf33c516's own layout (Q8_PACKED row, blank, section, blank, "## Ling-3.2-air"). Verified byte-identical to 2eaf33c516:2780-2792 by a scripted line-compare before committing (script in the session, output "section byte-identical").
- Why the restore and not the manager's byte-parity alternative: the review's own tie-break - the plan's "keep docs/SETTINGS.md rows from both sides" clause, which the run invoked for the SM75 row (8d7f48128c) - cuts identically here; the section is the switch's only user-facing documentation in the tree (rdna_mall.hpp, generate.cpp's "saguaro rdna-mall: ACTIVE" line and serve/env_switches.py all reference it, and test_settings_doc's ENGINE_CHECKED does not cover engine dev-switches). The REPORT-rdna-mall-residency.md reference stays as written - the house pattern for the excluded agent files (the file lives on disk untracked, as the other sections' references do).
- Test: the review says no test owed (docs-only). Ran the one module that reads docs/SETTINGS.md anyway as a sanity check, CPU-only, nvidia-smi stubbed on PATH (scratch/bin/nvidia-smi, per INFO-3), TMPDIR=scratch: tools.test_settings_doc - Ran 5 tests, OK (the review's exact count). No other module touched: the diff is 14 added doc lines.

## INFO-1 - rdna_mall.hpp ends without a newline: FIXED, 434c4229d8

- What changed: one byte - a trailing newline appended to engines/qfn/include/strata/kernels/rdna_mall.hpp (the last line, `}  // namespace strata::kernels::rdna_mall`, now ends with one; the review confirmed "every other new file in the tree ends with one"). Its own commit as the review allowed ("rides with MEDIUM-1's commit or is left" - committed alongside, separately, so each fix is one commit).
- Test: whitespace-only, no content change; nothing to re-run (no preprocessor or compiler token changes).

## INFO-2 - the unsynchronised hot-set registry: NOT CHANGED, by the review's own call

- The review states "Not a bug as wired ... No action owed": all mark_hot calls (mtp.cpp:409-411/:451-453, dmtp.cpp:560-561) happen during model load, before any inference thread dispatches, the header states the contract ("resolved by init() before any engine thread reads it", rdna_mall.hpp:73), and the shape matches native_mmvq's packed registry that the comment cites. Adding a lock or atomics would change shipped engine code beyond any FIX-FIRST item the review names - left alone deliberately; the note stands for a future load path that marks hot pointers while a chat decodes.

## INFO-3 - test_setup_ds4 passes stubbed: NO CHANGE NEEDED (informational)

- The review closes the report's open question 6: tools.test_setup_ds4 with the scratch/bin/nvidia-smi stub (exit 1, no output) first on PATH passes 128 OK, the module's hardware_key/busy_gpus paths handle the subprocess failure, so the stubbed run can stand as the canonical one. There is nothing to fix; this report records the closure. (This fix pass reused the same stub for its one test run.)

## GPU owed to the manager (none run in this fix pass)

Nothing in the review adds to REPORT §5's nine items and neither fix here owes a card run (MEDIUM-1 docs-only, INFO-1 whitespace-only), so the list stands verbatim:

1. sm61_expert_grp_parity's two arms (dump + check) on a T4 and on a P40 - the settling pair; on the T4 with SAGUARO_SM61_EXPERT_GRP_SM75=1 + GRP=1 the grouped kernel must win the covered calls and the bitwise arms stay bitwise.
2. SAGUARO_SM61_EXPERT_GRP's default flip on a real P40: the start-up line, the kernel's took-effect line, decode +4-5 % against =0, and Ken's accuracy gate.
3. The gfx12 WMMA A/B on the RX 9070 XT (SAGUARO_WMMA_GEMM=1 falling to hipBLASLt, the SAGUARO_WMMA_GFX12_128 opt-in kernel); prefill_wmma_gemm_parity on RDNA3/RDNA4.
4. mall_bench.hip on gfx1201 / gfx1100 and the SAGUARO_RDNA_MALL solo + 2-chat decode A/B with MTP off/on.
5. The rdna-followup startup lines on a card (KQL / GRID_PAD / WMMA).
6. The HIP build with -munsafe-fp-atomics on a ROCm box, and the HIP compiles of rdna_mall.hpp / wmma_gemm.cu / generate.cpp's changed regions.
7. dspark1214_arms' six arms on the 4x T4 + EP box.
8. p40_sweep's end-to-end batch sweep on the issue #4 reporter's config + a parallel-1 regression + the zero-token slot edge.
9. The sm_61-target compile (a CUDA 12.x box) and the int-1310c/d carried lists.

## Run record

Unattended, no questions asked, no sub-agents. Relative paths only for every file read/written; the only absolute path used is /opt/llm/saguaro/.venv/bin/python (the sanctioned venv python). No cd, no path outside the worktree read, listed or written; no git stash, no pkill/pgrep -f, no git add -A (both fix commits named their paths; this report force-added past the shared info/exclude that names FIX-REPORT.md, the house way). No GPU, no engine, no CUDA/HIP test binary, no nvidia-smi but the scratch/bin stub; the one test run (tools.test_settings_doc, 5 OK) is CPU-only. scratch/ untouched by any commit (the stub and the report's build tree/logs were already there, gitignored). Commits: 190cd47cf4 (MEDIUM-1, docs/SETTINGS.md), 434c4229d8 (INFO-1, rdna_mall.hpp), this report; no attribution lines.