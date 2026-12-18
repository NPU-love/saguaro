# REVIEW-RESULT - p11-family-descriptors (local agent re-review, read-only)

VERDICT: MERGE-WITH-NITS

Reviewed `git diff 90e6c055921b4fa4e485f9c1a789ec3f406d2f1b..HEAD` (12 commits: 49c16c9041 step 1, 9cf6358d87
step 2, 76d9ad522d step 3, f02a8cb1e4 the report, cab9174902 the comment fixup, 7b343afa85 the previous
review, 493b0214be + 88ffae720f the first fix run, 2a64172b74 the re-review, 0f706e0772 + d61d7591ce +
407eb4a477 the re-review-fix run) against PLAN-p11-family-descriptors.md, REPORT-p11-family-descriptors.md
and FIX-REPORT.md. This is the third review of the branch; the previous two were FIX-FIRST, each on one
conformance finding (gpu_fit.py, then mem_vs_ctx.py), each closed by a recorded decision this review
re-verifies below. The code checked out clean again, independently.

## Independent verification (this run, CPU only)

- GLM's catalogue: `MODELS` ast-extracted from the base saguaro.py and from families/glm.py - byte-identical
  (29673 chars each).
- The five fit modules: every top-level def of the base `tools/{qfn,qwen4,hy4,ik2,ling}_fit.py` ast-compared
  against `families/{qfn,qwen4,hy4,ik2,ling}.py` - all present, all identical except four path re-bases, each
  verified correct and its target existing on disk: qfn's MANIFEST (families/qfn.py:61 -> tools/qfn/download.json),
  qwen4's CATALOG (families/qwen4.py:55 -> tools/qwen4/models.json), ik2's experts_gib_of strata-pack path
  (-> tools/strata/), ling's download_manifest (-> tools/ling/download.json). qwen4's old `import qfn_fit as QF`
  re-bound to families.qfn (families/qwen4.py:15).
- Every value saguaro.py's branches now read from the descriptors, live-checked equal to the old literals:
  FAMILIES and its order, FAMILY_SHOWN (values and order), ids_map (against the nine old --model ids resolved
  through maya_quants), CC_FLOORS (same six rows, same order), each family's MIN_CC (glm 60, deepseek 61,
  qfn/qwen4 = QF.MIN_CC, ik2, ling), the engine targets and exe stems, the Metal set (NO_ENGINE["metal"]'s keys
  and check_pc's gate at saguaro.py:2102 over metal_engine - families/ik2.py's METAL_READY switch kept),
  PARALLEL_ENGINE_MAX (values), PARALLEL_FAMILIES (membership equal; the order changed - the sole consumer is
  the membership test at saguaro.py:2658, so benign), every CONTEXTS / DEFAULT_CONTEXT (glm, glm-metal, ds4,
  mm3, qfn, ernie), DS4_QUANTS, MM3_QUANTS, MM3_COMPANIONS, MM3_VISION_FILES, QFN_VISION, QFN_DEFAULT_QUANT,
  QFN_RECOMMEND (through Q.GSQ_IQ3_S / Q.GSQ_CODER_IQ1_M), DFLASH, HY4_DEFAULT_QUANT.
- check_pc's min_cc chain (saguaro.py:2114-2115) matches the old exactly - same conditions, same values,
  ERNIE falling to MIN_CC (60) in both; the fail message text unchanged.
- family_target: equal for every family the old dict carried and for "glm"; "ernie" now reads its true target
  "maya-ds4" where the old .get default was "maya" - a dead path, re-verified (N2 below).
- serve/qfn_engine.py: 0-line diff (the generated file untouched; nothing here changes its source).
- The whole test diff read line by line: every +/- line of the 16 modified test modules is an import re-bind
  or a comment - no assertion changed, no test changed from answered to refused, nothing references the
  deleted test modules (grep, repo-wide); no CI config names them either.
- No circular-import hazard: families/__init__.py:49-52 loads the descriptors in ORDER's order, qfn (4th)
  before qwen4 (5th), so qwen4's `from families import qfn` always resolves.
- No threads, locks or stdout writes added; the sys.path inserts are repo-relative (serve/model_pull.py:167
  follows the file's own pre-existing per-call pattern at its base :46, :84, :197, :230); no paths outside
  the repo, no secrets (whole-diff grep).
- 28 test modules re-run one at a time, all green, every count equal to the report's table (list at the end).
- tools.test_rename_upstream (an extra run, not in the plan's suite, after a fixture reference surfaced):
  2 failures, both pre-existing on the base tree - the flagged content ("strata" in
  docs/design/arch14/D-handshake.md, "maya" in .github/workflows/tests.yml, docs/*, serve/server.py and the
  rest) is byte-identical base-vs-HEAD in every file the tool flags, and the branch touches none of those
  files nor the rename tool itself. Not this branch's; recorded so the manager is not surprised by it.

## Plan conformance

| Item (PLAN-p11-family-descriptors.md) | State | Commit / evidence |
|---|---|---|
| 1. One descriptor per model family (name, engine binary, quants and their files, vision companion, drafter, default context/parallel rules, supported backends) replacing the per-family branches in saguaro.py/setup.py | done | 49c16c9041 - families/ (9 descriptor files + the registry families/__init__.py, ORDER at :16, the loader's field check at :25-52); saguaro.py's branches read them with every value equal (above); setup.py carries no per-family branches (grep: none ever did - its only engine references are build paths) |
| 2. Fit = the engine's --plan --json (from p3-setup-validity); delete the six Python fit models and their tests, keeping the user-visible setup questions and outputs the same (golden tests) | done | 9cf6358d87 - the five fit models the setup carried dissolved verbatim into the descriptors and deleted with their dedicated tests (test_qfn_fit 58, test_ling_fit 14); ENGINE["planner"] (families/qfn.py:20, families/qwen4.py:24) declares qfn and qwen4 as the engines that answer --plan; setup_plan_check / plan_verdict unchanged (p3-setup-validity's); every importer re-bound; the goldens re-run, every count equal. The two kept fit-NAMED modules are recorded scope decisions on the plan's own "find them" delegation - the manager's to override, see the section below |
| 3. A new family is a new descriptor file, documented in docs/SETUP.md | done | 76d9ad522d - docs/SETUP.md:478-508, "Adding a model family: the family descriptors": the fields, the three steps (the file, ORDER's line, the engine's build target), what the setup reads from them, where fit stands until P7 |
| REPORT-p11-family-descriptors.md: which branches/functions went, the golden tests | done | f02a8cb1e4 (+ the Q1 re-record 0f706e0772, FIX-REPORT.md 407eb4a477) - the branch/function table and the 27-module golden table are there and accurate (every count re-verified this run); committed with -f although the plan says "untracked" - disclosed, the house pattern (this file is itself tracked and committed each cycle; test_repo_tidy's drop-at-merge rule) |

No PLAN-UPDATE or RCA is named binding by the plan; its reading list (ref/PLAN-migration.md's P11 item 2,
ref/ARCH-saguaro.md) is source material - both checked, ARCH-saguaro.md:332 quoted and weighed below.

Rules checked: none touched (ref/SPEC-saguaro.md - plans/arch-next/ is absent from this worktree; CTX-3,
CTX-8 and MEM-4 considered: the --plan check's code is p3-setup-validity's and carries no diff here, and
every golden count is equal, so no user-visible behaviour moved).

## The one decision the manager owns - item 2's "six"

The re-review (2a64172b74) was FIX-FIRST on exactly one point, and named its own two ways out: (a) delete
tools/mem_vs_ctx.py here and dispose of its references, or (b) record the scope decision, with the grounds
for (b) written into the review itself. The fix run took (b) (0f706e0772, 407eb4a477, FIX-REPORT.md, REPORT's
Q1). Every factual ground is re-verified this run, independently:

1. It is not a fit model in function: tools/mem_vs_ctx.py:1-5 - "It builds the CHECK for every engine; it
   does not fix engines" (P124n's memory-vs-context check harness); it carries no fit arithmetic to dissolve.
2. The setup reads it zero times: zero Python references from saguaro.py or setup.py (grep-verified); its
   only in-repo consumers are its own CPU test and non-Python references.
3. It is the manager's live card tool: the documented release check (docs/RELEASE-CHECKS.md:13,313-314,390),
   the card script the operator is told to run (tools/card_tests/ik2_kv_start.sh:29,260), the ERNIE card test
   (docs/ERNIE55.md:59), the DIVERGENCE gain measurement (docs/DIVERGENCE.md:427).
4. ARCH's deletion sentence is a future-state clause: it deletes "the six Python fit models ... and the
   duplicated defaults in serve/models.py (A9 2.9)" under "One planner decides for setup, load and --update"
   (ref/ARCH-saguaro.md:332-333) - the full planner's landing, P7. This item does not delete serve/models.py's
   duplicated context defaults either (HY4_CONTEXTS / IK2_CONTEXTS / LING_CONTEXTS stand, as the plan's
   kept-outputs clause requires), so the plan's item is plainly the setup-scoped adaptation of that sentence:
   its operative words are "qwen4_fit, qfn_fit and the others - find them" plus the kept-outputs clause. The
   fit models the setup carried were five; all five are gone, with their tests.
5. The base tree's other fit-NAMED module, engines/qfn/strata_control/gpu_fit.py, is not in ARCH's list and
   is the engine tree's live control-plane card picker (gpu_roles.py:19 imports it; serve/qfn_engine.py:37
   imports gpu_roles for the live server, used at :4042-4045) - deleting it here would break the running QFN
   control plane, outside any setup item.

On this record I judge item 2 done as scoped, and the verdict a merge verdict on that finding. This is a
scope reading, not a waiver: the manager may still exercise (a) at merge - FIX-REPORT.md has it spelled out
and ready (delete tools/mem_vs_ctx.py and tools/test_mem_vs_ctx.py; dispose of ik2_kv_start.sh:29,260,
RELEASE-CHECKS.md:13,313-314,390, ERNIE55.md:59, DIVERGENCE.md:427) - with the consequence that the card
checks naming it (the ERNIE 32K-vs-1M check, ik2_kv_start) lose their tool. Deleting the manager's own card
test tool on a reviewer's assumption is the riskier error, and the decision is the manager's with its tooling
in hand; nothing in the branch's code depends on either choice.

## Findings by severity

Blocking: none.

Nits - all carried disclosures or cosmetic; none affects correctness:

- N1 families/ling.py:10-12 and :55-57 - json, math and Path are imported twice (the descriptor header and
  the verbatim fit section each carry the old module's imports). Harmless duplication from the verbatim move;
  cosmetic, a follow-up sweep can drop the second set.
- N2 family_target("ernie") returns "maya-ds4" where the old .get's default was "maya" (REPORT's Q5). Dead
  path re-verified: config_family (saguaro.py:2612-2615) is maya_quants.family_of, which never returns
  "ernie" (tools/maya_quants.py:466-497); the only caller that passes "ernie" is tools/test_setup_amd.py:155,
  which asserts exe-path relativity only. No user-visible change; the new value is the truer one.
- N3 ERNIE's check_pc floor stays at 60 (glm's) while its descriptor documents 61 (REPORT's Q6) - today's
  behaviour kept exactly; a 61 gate is a user-visible change the plan's kept-outputs clause forbids here.
- N4 The Qwen4 flow's --plan check stays unwired (REPORT's Q2): the seam is ready (ENGINE["planner"] true,
  setup_plan_check takes the engine's path) but wiring adds lines to the golden transcript its tests pin, and
  the plan does not require it. P7 / a dedicated item.
- N5 The deleted arithmetic tests (test_qfn_fit's 58, test_ling_fit's 14) are the plan's own instruction
  ("and their tests"); the arithmetic lives on verbatim in the descriptors (ast-identical, above) and
  test_family_descriptors pins the values (REPORT's Q3 offers them back as the descriptors' unit tests if
  the manager wants).
- N6 Stale old-path references in comments, docs, fixtures and the C++ sources (REPORT's Q4) - recorded
  follow-up. No code imports a deleted module (grep-verified); the remaining hits are docstrings and
  test_rename_upstream's fixture strings (a skip-list test on path strings, not file existence - its 35
  other tests pass, the 2 failures pre-existing as recorded above).
- N7 The REPORT is committed although the plan says "untracked" - disclosed by the coder, the house pattern
  (REVIEW-RESULT.md is itself tracked and committed each cycle; the brief names both files).

## GPU tests owed to the manager

None from this branch: the item is Python-only (the setup, its tests, the descriptors, docs), nothing here
builds or runs an engine, and no GPU fact is read differently than before. The manager may still want, on a
card host: the QFN setup's step-9 plan check end to end against the real saguaro-qfn --plan (the golden suite
runs it against the fake) - p3-setup-validity's own territory, unchanged here. If the manager chooses option
(a) on mem_vs_ctx.py above, the card checks that name it lose their tool - part of that decision.

## Tests run (one at a time, CPU only, all green, counts equal to the report's table)

tools.test_family_descriptors 20, tools.test_setup_qfn 219 (1 skip), tools.test_setup_qwen4 110,
tools.test_setup_ds4 128, tools.test_setup_mm3 37, tools.test_setup_hy4 37, tools.test_setup_ik2 76,
tools.test_setup_ling 38, tools.test_setup_plan 43, tools.test_setup_all_gpus 4, tools.test_setup_engine_env 16,
tools.test_setup_find_models 19, tools.test_setup_intel 14, tools.test_setup_memlock 9, tools.test_setup_amd 38,
tools.test_setup_quant_choices 8, tools.test_maya_parallel 16, tools.test_ram_budget 17, tools.test_bench 80,
tools.test_ik2_kv_start 11, tools.test_docs_new_engines 7, tools.test_models_doc 6, tools.test_maya_quants 26,
serve.test_models 70, serve.test_model_api 28, serve.test_new_engines_ui 47, serve.test_paul_kv_giveway 16,
serve.test_batch_admit_fallback 14. Plus tools.test_rename_upstream (the extra run above): 2 failures, both
pre-existing on the base tree.

Review constraints observed: read-only on code - REVIEW-RESULT.md is the only file written and committed
(named-path add, never git add -A); CPU only - no engine built or run, no GPU, no nvidia-smi; relative paths
only; my dumps under scratch/ (rev_old_saguaro.py, rev_old_*_fit.py, rev_saguaro_diff.txt); no sub-agents; no
questions asked; no cd / cd ..; no git stash; no attribution lines.