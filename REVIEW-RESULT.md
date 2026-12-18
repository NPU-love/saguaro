# REVIEW-RESULT - p11-family-descriptors (local agent re-review, read-only)

VERDICT: FIX-FIRST

Diff reviewed: `git diff 90e6c055921b4fa4e485f9c1a789ec3f406d2f1b..HEAD` (8 commits: 49c16c9041 step 1,
9cf6358d87 step 2, 76d9ad522d step 3, f02a8cb1e4 the report, cab9174902 a comment-only fixup, 7b343afa85 the
previous review, 493b0214be + 88ffae720f the review-fix run), against PLAN-p11-family-descriptors.md,
REPORT-p11-family-descriptors.md and FIX-REPORT.md. This is the re-review after the fix run closed the previous
review's F1 (gpu_fit.py) by decision. CPU only: no engine built or run, no GPU touched, no nvidia-smi; every
temp file under scratch/; test modules run one at a time.

The code itself checked out clean again (verified list below - MODELS byte-identical, every fit constant
AST-identical, every value pin equal, all 27 golden modules green with the report's counts, the test diff
imports-and-comments only, no threads/locks/stdout, serve/qfn_engine.py 0-line diff, no paths outside the repo,
no secrets). The verdict is FIX-FIRST on one conformance finding the previous cycle never asked: plan item 2
says "delete the six Python fit models (qwen4_fit, qfn_fit and the others - find them)", the plan names
ref/ARCH-saguaro.md as a source, and ARCH-saguaro.md:332 - the only explicit enumeration of "the six Python fit
models" anywhere in the docs - lists `tools/{qfn,hy4,ik2,ling,qwen4}_fit.py, mem_vs_ctx.py`. The branch deleted
the five `_fit.py` modules; `tools/mem_vs_ctx.py` and its test `tools/test_mem_vs_ctx.py` are still in the tree,
and neither REPORT nor FIX-REPORT mentions mem_vs_ctx at all (grep-verified). The fix run's decision on
gpu_fit.py stands - gpu_fit.py is NOT one of ARCH's six, and keeping it is correct (resolution below) - but the
cycle's criterion ("six fit-named modules") was the wrong list, and the enumerated sixth was never examined.
Per the binding rule ("any required item missing or 'deferred' by the coder is FIX-FIRST ... whatever the reason
given"), and because no reason is recorded for mem_vs_ctx.py (it was missed, not deferred), the verdict is
FIX-FIRST; the decision is the manager's: require the deletion, or record the scope decision (F1 below).

## Plan conformance

| item | what the PLAN requires | status |
|---|---|---|
| 1 | One descriptor per model family (name, engine binary, quants and their files, vision companion, drafter, default context/parallel rules, supported backends) replacing the per-family branches in saguaro.py/setup.py | done - 49c16c9041: families/ one file per family (9), registry + loader (families/__init__.py:16-52, a descriptor missing a field fails to load), saguaro.py's branches read them (MODELS, FAMILIES, FAMILY_SHOWN, CC_FLOORS, family_target, NO_ENGINE/metal_engine, check_pc's min_cc, PARALLEL tables, the --model id map, the per-family constants - every value live-checked equal to the old literals, below). setup.py carries no per-family branches (grep-verified: the installer's helper, nothing to replace there) |
| 2 | Fit = the engine's `--plan --json` (from p3-setup-validity); delete the six Python fit models (qwen4_fit, qfn_fit and the others - find them) and their tests, keeping the user-visible setup questions and outputs the same (golden tests over today's setup transcripts for each family on fake hardware facts) | missing - 9cf6358d87 dissolved and deleted the five setup fit models (tools/{qfn,qwen4,hy4,ik2,ling}_fit.py) with their dedicated tests (test_qfn_fit 58, test_ling_fit 14), re-bound every importer, declared fit = `--plan` via ENGINE["planner"] (qfn, qwen4), and the goldens are green and count-equal. But the plan says "the six ... - find them" and names ref/ARCH-saguaro.md as a source; ARCH-saguaro.md:332 enumerates the six: "(tools/{qfn,hy4,ik2,ling,qwen4}_fit.py, mem_vs_ctx.py)". tools/mem_vs_ctx.py (694 lines) and tools/test_mem_vs_ctx.py are still in the tree at HEAD, and neither REPORT nor FIX-REPORT mentions mem_vs_ctx anywhere. The previous cycle's F1 argued about engines/qfn/strata_control/gpu_fit.py - which is not in ARCH's list at all - so the enumerated sixth was never examined. A required item missing is FIX-FIRST (F1); the manager decides delete vs. recorded scope decision |
| 3 | A new family is a new descriptor file, documented in docs/SETUP.md | done - 76d9ad522d: docs/SETUP.md's new section "Adding a model family: the family descriptors" (the fields, the three steps - the file, families.ORDER's line, the engine's build target - what the setup reads from them, where fit stands until P7); the loader's refusal is pinned by tools/test_family_descriptors.py |
| report | REPORT-p11-family-descriptors.md untracked: which branches/functions went, the golden tests | done (content) - f02a8cb1e4: the branch/function table and the 26-module golden table (counts re-verified here, all equal). Two deviations, both disclosed: the plan says "untracked" and the coder committed it with -f (house pattern, nit N6); and the report's Q1 identified the wrong sixth fit model - the conformance record should name mem_vs_ctx.py per ARCH-saguaro.md:332 (F1) |

No PLAN-UPDATE or RCA is named by the plan as binding. The plan's named sources: ref/PLAN-migration.md:318
("2. Setup: Family descriptors; fit = `--plan` (deletes the six Python fit models) (L)") - no enumeration;
ref/ARCH-saguaro.md:332 - the enumeration quoted in F1.

Rules checked: none touched (ref/SPEC-saguaro.md - the brief names plans/arch-next/SPEC-saguaro.md, which does
not exist in this worktree; the SPEC lives at ref/SPEC-saguaro.md. CTX-3/CTX-8/MEM-4 - the planner-check rules
this item's `--plan` clause refers to - were considered and are unchanged: the check is p3-setup-validity's,
predates this branch, and every golden transcript is green and count-equal. The diff is setup Python, families/
and docs: no engine, no request lifecycle, no user-visible behaviour change)

## Findings

### Blocking

**F1 - item 2's deletion clause: the enumerated sixth fit model, tools/mem_vs_ctx.py, was missed (conformance;
manager decision).** Plan item 2: "delete the six Python fit models (qwen4_fit, qfn_fit and the others - find
them) and their tests". The plan's own reading list includes ref/ARCH-saguaro.md, and ref/ARCH-saguaro.md:332 -
the only explicit enumeration of "the six Python fit models" in any document (ref/PLAN-migration.md:318 names
the count only) - reads: "That deletes the six Python fit models (tools/{qfn,hy4,ik2,ling,qwen4}_fit.py,
mem_vs_ctx.py) and the duplicated defaults in serve/models.py (A9 2.9)." The branch deleted the five `_fit.py`
modules; `tools/mem_vs_ctx.py` and `tools/test_mem_vs_ctx.py` ("and their tests") are still in the tree, and
neither REPORT-p11-family-descriptors.md nor FIX-REPORT.md mentions mem_vs_ctx at all (grep-verified) - it was
missed, not deferred, so no reason is on record. Per the binding rule that is FIX-FIRST whatever the reason
would be. The manager decides either:

- **(a) the deletion is required here**: delete tools/mem_vs_ctx.py + tools/test_mem_vs_ctx.py, and dispose of
  the references - tools/card_tests/ik2_kv_start.sh:29,260, docs/RELEASE-CHECKS.md:13,313-314,390,
  docs/ERNIE55.md:59, docs/DIVERGENCE.md:427 (delete or a recorded follow-up; the serve/models.py "duplicated
  defaults" half of ARCH's sentence stays A9 2.9's, as it is today); or
- **(b) record the scope decision** - the plan's "six" does not include mem_vs_ctx.py - the way FIX-REPORT
  recorded the gpu_fit.py one, citing ARCH-saguaro.md:332 and the reason.

The grounds for (b), for the manager to weigh (they are real, but they are the manager's to record, not the
coder's to assume - the plan's "find them" + "read ref/ARCH-saguaro.md" is what points at the enumeration):
mem_vs_ctx.py is not a fit model in function (its docstring, tools/mem_vs_ctx.py:1-5: "It builds the CHECK for
every engine; it does not fix engines" - it measures, it decides nothing); it is a documented release check
(docs/RELEASE-CHECKS.md:13) and the manager's own card test - the ERNIE 32K-vs-1M check was added to it "as the
manager's card test" (324d70a054, 12-01; docs/ERNIE55.md:59), and recent engine commits still run it on cards;
ARCH's deletion sentence is tied to A9 2.9 and to "One planner decides for setup, load and `--update`" - the
full planner landing is P7, and only qfn/qwen4 plan today (families' ENGINE["planner"]). Nothing in the setup
reads mem_vs_ctx.py (zero Python references repo-wide - grep-verified), so deleting it could not change any
setup question or output either way.

**Resolution of the previous review's F1 (gpu_fit.py) - no action, the fix run's decision stands.** The fix run
(493b0214be) decided the plan's "six" does not include engines/qfn/strata_control/gpu_fit.py; that conclusion is
correct and its grounds re-verified here: gpu_fit.py is not in ARCH-saguaro.md:332's list; the setup reads it
zero times (0 hits in saguaro.py and setup.py); it is Strata's control-plane card picker (its docstring names
the old Strata tree's setup.py / strata_cli / native-fit.ts, none of which exist here); its only in-repo
consumer is engines/qfn/strata_control/gpu_roles.py:19 (`from strata_control import gpu_fit`), which
serve/qfn_engine.py:37 imports for the live server (used at serve/qfn_engine.py:4042-4045) - deleting it here
would break the running QFN control plane. The fix run's reasoning point 3 ("the base tree carried exactly six
fit-named modules") used the wrong criterion - fit-named, not ARCH's enumerated list - and that is exactly how
mem_vs_ctx.py fell through (F1 above); the decision on gpu_fit.py itself stands.

### Nits and notes (all disclosed in the REPORT/FIX-REPORT; none blocks on its own)

- **N1 (Q5) - `family_target("ernie")` changed "maya" -> "maya-ds4".** The old dict's `.get(family, "maya")`
  gave "ernie" the dead default (saguaro.py base:2503-2505 - no "ernie" key); the descriptor gives its true
  target. Dead on every live path, re-verified: maya_quants.family_of (tools/maya_quants.py:466) returns
  hy4/ik2/ling/minimax/qfn/deepseek, never "ernie"; the only caller passing "ernie" is
  tools/test_setup_amd.py:154-156, which asserts the exe's path relativity only and passes either way (green).
- **N2 (Q6) - ERNIE's check_pc floor stays 60, its descriptor says 61.** check_pc's chain (saguaro.py:2114-2115)
  gives ERNIE the glm else-branch `MIN_CC` (60) exactly as the old chain did (base saguaro.py:2527-2530 -
  "ernie" is in neither the old `QF.MIN_CC` tuple nor the new `("hy4","ik2","ling","qfn","qwen4")` tuple);
  families/ernie.py:34's 61 documents DeepSeek's kernel floor, not the gate. Gating on 61 would be a
  user-visible change the kept-outputs clause forbids here.
- **N3 (Q2) - the Qwen4 flow runs no engine `--plan` check.** The plan text does not require the wiring (the
  p3-setup-validity check is the QFN setup's, saguaro.py:4370's `setup_plan_check`, and predates this branch);
  wiring it would add lines to the Qwen4 golden transcript. The seam is ready (families/qwen4.py
  ENGINE["planner"] = True). Lands with P7 or a dedicated item, if wanted.
- **N4 (Q3) - the deleted arithmetic tests.** tools/test_qfn_fit.py (58) and tools/test_ling_fit.py (14) are
  gone with their modules - the plan requires it ("and their tests"); the arithmetic lives on verbatim in the
  descriptors (verified below: every top-level constant AST-identical). Re-adding them as the descriptors' own
  unit tests is offered (REPORT Q3), not required.
- **N5 (Q4) - stale old-path references left standing.** Comments/docstrings in the C++ sources, docs,
  CHANGELOG/ROADMAPs, serve/web/models.js, tools/qwen4/models.json's "_" field, tools/saguaro/rename_rules.py's
  fixture and some test docstrings still name tools/*_fit.py. Verified comment-only: no code imports any
  deleted module (the deleted names' only importers were re-bound). A docs sweep is a recorded follow-up.
- **N6 - the REPORT is committed although the plan says "untracked".** Disclosed (info/exclude; committed -f
  because the plan and the brief name it); the house pattern (the int-p3b precedent was accepted with the same
  nit). Record-keeping only; the content requirement is met.
- **N7 - a comment rewrite of a historical reference.** tools/maya_quants.py:448 now reads "upstream's
  families.ik2 sizes" where it named upstream's module (REPORT-u85-merge.md described ik2_fit under its old
  name); comment-only, within N5's sweep territory - noted so the sweep restores the historical wording.

## Verified clean (evidence, this run)

- **MODELS moved verbatim**: the old saguaro.py dict and families/glm.py's extracted via ast from source -
  byte-identical (29,682 chars each); saguaro.py imports it under its old name; test_family_descriptors pins
  the keys, a sha256 and `assertIs` (green).
- **The five fit modules moved verbatim**: every top-level uppercase constant of each old tools/X_fit.py
  (41/33/11/51/34 for qfn/qwen4/hy4/ik2/ling) is present in families/X.py with an AST-identical value - the
  only two differences are the path re-bases: qfn's MANIFEST (families/qfn.py:61) and qwen4's CATALOG
  (families/qwen4.py:55) resolve from families/ to the same tools/ files as before (both exist on disk);
  qwen4's `import qfn_fit as QF` re-bound to `from families import qfn as QF`.
- **Value pins, live-checked**: FAMILIES the same nine in the same order; FAMILY_SHOWN the same nine shown
  names; ids_map the same nine ids; CC_FLOORS the same six rows in the same order ((glm 60, deepseek 61, qfn
  60, qwen4 60, ik2 60, ling 61)); engine targets equal the old literals (saguaro-qfn, maya-ds4, maya-mm3,
  maya-hy4, saguaro-ling, saguaro-ik2, "maya" default); MIN_CC per family equal (60/61/60/60/70/61/60, glm 60,
  deepseek 61, ernie 61 documentation-only); PARALLEL_FAMILIES the same six members (order changed - ling last
  - but its only use is the membership test at saguaro.py:2658); PARALLEL_ENGINE_MAX the same five entries
  with the same caps and why-strings; planner_families (qfn, qwen4); the Metal set the same five
  (NO_ENGINE["metal"]'s keys: deepseek, minimax, hy4, ling, ernie - metal_engine over BACKENDS with METAL_READY
  True, saguaro.py:509-525, equals the old tuple membership; check_pc's metal gate (saguaro.py:2102) and its
  fail message are text-identical to the old); all CONTEXTS / DEFAULT_CONTEXTs / quant tables / DFLASH /
  QFN_VISION / MM3_COMPANIONS / MM3_VISION_FILES equal the old literals (test_family_descriptors pins them
  against the old literals - green).
- **check_pc's min_cc chain** (saguaro.py:2114-2115) matches the old (base saguaro.py:2527-2530) exactly: the
  ds4/mm3/gguf branches untouched, the per-family reads collapsed to `families.min_cc(family)` over the same
  family set, the mm3 dynamic gate and the glm else-branch kept; ERNIE falls to 60 in both.
- **serve/qfn_engine.py (generated): 0-line diff** - untouched, so no source+generator question arises.
- **Tests really exercise the change, none weakened**: the whole test-file diff is import re-binds and comments
  - every +/- line of the 16 modified test modules read (the two deleted modules went with their code per the
  plan; the new test_family_descriptors.py adds 20 pins). No test changed from "answered" to "refused/fails",
  no assertion weakened, no test skipped that ran before. Nothing in .github/, sup/ or the Makefile references
  the deleted test modules.
- **Threads / locks / stdout**: the diff adds no threads, no locks (so no nested acquire), no print path - the
  families package's only import-time work is loading nine pure modules and path constants (no I/O, no GPU, no
  output). The one sys.path work (serve/models.py:41-42, serve/model_pull.py, tools/qwen4_dayone.py:30,
  families/ik2.py:105) is repo-relative (root and tools/strata via __file__).
- **No paths outside the repo, no secrets**: every descriptor path is repo-relative (tools/...); the hashes and
  URLs in MODELS/DFLASH are public download data; the diff's only absolute-path-looking strings are the venv
  python path quoted in task markdown.
- **Circular imports**: families/__init__.py's ORDER loads qfn before qwen4, and families/qwen4.py's
  `from families import qfn` resolves against sys.modules either way (all suites green, including
  serve.test_paul_kv_giveway which imports families.qwen4 first).
- **Tests run (CPU only, /opt/llm/saguaro/.venv/bin/python, one module at a time)** - all green, every count
  equal to the REPORT's table: tools.test_family_descriptors 20; test_setup_qfn 219 (1 skip); test_setup_qwen4
  110; test_setup_ds4 128; test_setup_mm3 37; test_setup_hy4 37; test_setup_ik2 76; test_setup_ling 38;
  test_setup_plan 43; test_setup_all_gpus 4; test_setup_engine_env 16; test_setup_find_models 19;
  test_setup_intel 14; test_setup_memlock 9; test_setup_amd 38; test_setup_quant_choices 8; test_ram_budget 17;
  test_maya_parallel 16; test_bench 80; test_ik2_kv_start 11; test_docs_new_engines 7; test_models_doc 6;
  serve.test_models 70; serve.test_model_api 28; serve.test_new_engines_ui 47; serve.test_paul_kv_giveway 16;
  serve.test_batch_admit_fallback 14.

## GPU tests owed to the manager

None from this branch: the item is Python-only (the setup and its tests); nothing here builds or runs an engine
and no GPU fact is read differently than before. The REPORT's own note stands: the manager may still want, on a
card host, the QFN setup's step-9 plan check end to end against the real saguaro-qfn `--plan` (the golden suite
runs it against the fake) - that is p3-setup-validity's territory, unchanged here. If F1 lands on deletion
(a), note the card checks that use mem_vs_ctx.py as their tool (the ERNIE 32K-vs-1M check,
tools/card_tests/ik2_kv_start.sh) lose it - part of the manager's (a)/(b) decision; its own test module is
CPU (a mock server cycle), so deleting it owes no GPU work.