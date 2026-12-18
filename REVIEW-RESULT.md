# REVIEW-RESULT - p11-family-descriptors (local agent review, read-only)

VERDICT: FIX-FIRST

Diff reviewed: `git diff 90e6c055921b4fa4e485f9c1a789ec3f406d2f1b..HEAD` (5 commits: 49c16c9041 step 1,
9cf6358d87 step 2, 76d9ad522d step 3, f02a8cb1e4 the report, cab9174902 a comment-only fixup), against
PLAN-p11-family-descriptors.md and REPORT-p11-family-descriptors.md. CPU only: no engine built or run, no GPU
touched, no nvidia-smi; every temp file under scratch/; test modules run one at a time.

One blocking finding, and it is the binding conformance rule doing its job, not a code defect: plan item 2 says
"delete the six Python fit models"; the tree at the base carried exactly six fit-named modules; the coder deleted
the five the setup used and deferred the sixth (engines/qfn/strata_control/gpu_fit.py) with a reason (REPORT Q1).
"Any required item missing or 'deferred' by the coder is FIX-FIRST, never MERGE / MERGE-WITH-NITS, whatever the
reason given" - so the verdict is FIX-FIRST and the decision goes to the manager (F1 below). The coder's reading
is well supported (gpu_fit.py is not read by the setup; deleting it breaks the live QFN control plane), and if
the manager closes Q1 by confirming the plan's "six" does not include the engine tree's control-plane module,
this branch merges as it stands - everything else checked out clean (verified list below).

## Plan conformance

| item | what the PLAN requires | status |
|---|---|---|
| 1 | One descriptor per model family (name, engine binary, quants and their files, vision companion, drafter, default context/parallel rules, supported backends) replacing the per-family branches in saguaro.py/setup.py | done - 49c16c9041: families/ one file per family (9), the registry + loader (families/__init__.py:16-52), saguaro.py's branches read them (MODELS, FAMILIES, FAMILY_SHOWN, CC_FLOORS, family_target, NO_ENGINE, check_pc's min_cc, PARALLEL tables, ids map, the per-family constants; table in REPORT). setup.py carries no per-family branches (it is the installer's helper - verified, nothing to replace there) |
| 2 | Fit = the engine's `--plan --json` (from p3-setup-validity); delete the six Python fit models (qwen4_fit, qfn_fit and the others - find them) and their tests, keeping the user-visible setup questions and outputs the same (golden tests over today's setup transcripts for each family on fake hardware facts) | missing (partial) - 9cf6358d87: the five setup fit models (tools/qfn_fit, qwen4_fit, hy4_fit, ik2_fit, ling_fit) dissolved verbatim into the descriptors' fit sections and deleted, their dedicated tests deleted with them (test_qfn_fit 58, test_ling_fit 14 - counts verified against the base), every importer re-bound, fit = `--plan` declared via ENGINE["planner"] (qfn, qwen4) with the QFN check in place (saguaro.py:4370 setup_plan_check, called at saguaro.py:12077; --update's verdict saguaro.py:4095), goldens re-run all green and count-equal. But the sixth fit module the tree carried - engines/qfn/strata_control/gpu_fit.py - was left in place and deferred by the coder (REPORT Q1: "Confirm that reading, or name the module you meant"). Per the binding rule that is a required item deferred -> FIX-FIRST; the decision is the manager's (F1) |
| 3 | A new family is a new descriptor file, documented in docs/SETUP.md | done - 76d9ad522d: docs/SETUP.md's new section "Adding a model family: the family descriptors" (the fields, the three steps, what the setup reads from them, where fit stands until P7); the loader fails a descriptor missing a field (families/__init__.py:32-45), pinned by tools/test_family_descriptors.py |
| report | REPORT-p11-family-descriptors.md: which branches/functions went, the golden tests | done - f02a8cb1e4: the report carries the branch/function table and the 26-module golden table (counts re-verified here, all equal). The plan says "untracked"; the coder committed it with -f (it is on info/exclude) - disclosed in the commit message and the report's Files section; a record-keeping deviation, not a content miss (nit N6) |

No PLAN-UPDATE or RCA is named by the plan as binding; ref/PLAN-migration.md P11 item 2 ("Setup: Family
descriptors; fit = `--plan` (deletes the six Python fit models)") is the source of the item text above.

Rules checked: none touched (ref/SPEC-saguaro.md - the brief names plans/arch-next/SPEC-saguaro.md, which does
not exist in this worktree; the SPEC lives at ref/SPEC-saguaro.md. The diff is setup Python, families/ and docs:
no engine, no request lifecycle, no user-visible behaviour change - the golden transcripts are byte-equal in
count and every module is green)

## Findings

### Blocking

**F1 - the sixth fit model was deferred, not deleted (conformance; manager decision).** Plan item 2: "delete the
six Python fit models (qwen4_fit, qfn_fit and the others - find them) and their tests". At the base the tree
carried exactly six fit-named modules: tools/{qfn,qwen4,hy4,ik2,ling}_fit.py and
engines/qfn/strata_control/gpu_fit.py (verified: `git ls-tree` of the base). The branch deletes the five and
leaves the sixth, deferring it: REPORT Q1 ("Left in place: deleting it breaks the control plane, and its removal
is A9 strata_control cleanup. Confirm that reading, or name the module you meant"), and the step-2 commit message
names it too. The coder's reading is supported by the code: gpu_fit.py is Strata's control-plane card picker (its
docstring names the old Strata tree's setup.py / strata_cli / native-fit.ts, none of which exist here); nothing
in the setup reads it (no import in setup.py or saguaro.py - verified by grep); its only in-repo consumer is
engines/qfn/strata_control/gpu_roles.py:19, which serve/qfn_engine.py:37 imports for the live server, so deleting
it would break the running QFN control plane. Per the binding rule ("whatever the reason given"), a deferred
required item is FIX-FIRST and goes to the manager, who decides either (a) the plan's "six" does not include the
engine tree's control-plane module - Q1 closed, item 2 done as landed, branch merges - or (b) it does, and the
deletion is required here (together with the gpu_roles.py dependency, or with gpu_fit.py's move to A9 as a
recorded plan change). Note the item's own clause cuts toward (a): "keeping the user-visible setup questions and
outputs the same" scopes the deletion to the setup's fit models, and gpu_fit.py is not one.

### Nits and notes (all disclosed in the REPORT; none blocks on its own)

- **N1 (Q5) - `family_target("ernie")` changed "maya" -> "maya-ds4".** saguaro.py:542 now delegates to
  families.engine_target; the old dict's `.get(family, "maya")` gave "ernie" the dead "maya" default, the
  descriptor gives its true target. Verified dead on every live path: `config_family` (saguaro.py:2612) reads
  maya_quants.family_of (tools/maya_quants.py:466), which never returns "ernie" (ERNIE's configs read
  "deepseek"); the only caller that passes "ernie" is tools/test_setup_amd.py:155, which asserts path relativity
  only and passes either way (green). No behaviour change; noted for the record, as the REPORT does.
- **N2 (Q6) - ERNIE's check_pc floor stays 60, its descriptor says 61.** saguaro.py:2114-2115's chain gives
  ERNIE the glm floor (the old else-branch, kept exactly) while families/ernie.py:34 documents DeepSeek's 61.
  Today's behaviour, kept; whether ERNIE should gate on 61 is the manager's call, as the REPORT says.
- **N3 (Q2) - the Qwen4 flow runs no engine `--plan` check.** The seam is ready (families/qwen4.py ENGINE
  planner True; setup_plan_check takes the engine's path) but wiring it adds lines to the Qwen4 golden
  transcript, which the plan's "keeping the user-visible setup questions and outputs the same" clause forbids
  here. The plan text does not require the wiring (the p3-setup-validity check is the QFN setup's, and predates
  this branch), so this is not a conformance miss - flagged for the manager alongside F1 so the two decisions
  land together if wanted.
- **N4 (Q3) - the deleted arithmetic tests.** tools/test_qfn_fit.py (58) and tools/test_ling_fit.py (14) are
  gone with their modules - the plan requires it ("and their tests"); the arithmetic lives on verbatim in the
  descriptors (verified by diff, below). Re-adding them as the descriptors' own unit tests is offered, not
  required; the plan does not ask for it.
- **N5 (Q4) - stale old-path references left standing.** Comments/docstrings in the test modules, the C++
  sources, docs, CHANGELOG/ROADMAPs, serve/web/models.js, tools/qwen4/models.json's "_" field,
  tools/saguaro/rename_rules.py:257 (a historical rename fixture) and tools/test_rename_upstream.py:195 (a
  synthetic path in a rename test) still name tools/*_fit.py. Verified comment-only: no code imports any deleted
  module (grep for `import {qfn,qwen4,hy4,ik2,ling}_fit` across all .py: zero hits outside
  engines/qfn/strata_control). A docs sweep is a follow-up if wanted.
- **N6 - the REPORT is committed although the plan says "untracked".** Disclosed in f02a8cb1e4 (the file is on
  info/exclude; committed with -f because the plan and the brief name it). Record-keeping deviation only; the
  report's content requirement (branches/functions gone, the golden tests) is met.

## Verified clean (evidence)

- **MODELS moved verbatim**: the old saguaro.py dict and families/glm.py's extracted byte-identical (29,682
  chars each, diffed here); saguaro.py imports it under its old name; tools/test_family_descriptors.py pins the
  keys, a sha256 and `assertIs`.
- **The five fit modules moved verbatim**: each old tools/X_fit.py diffed against families/X.py here - the only
  changes are the descriptor header, the colliding names (CONTEXTS / MIN_CC / DEFAULT_CONTEXT) defined once at
  the descriptor with their comments carried, and the path re-bases (qfn's MANIFEST, ik2's tools/strata insert,
  ling's download_manifest, qwen4's CATALOG all resolve to the same tools/ files from families/; qwen4's
  `import qfn_fit as QF` re-bound to `from families import qfn as QF`). No arithmetic line differs.
- **Value pins, live-checked**: FAMILY_SHOWN == families.shown() (old literals vs descriptor SHOWN, all nine
  equal); CC_FLOORS the same six rows in the same order ((glm 60, deepseek 61, qfn 60, qwen4 60, ik2 60, ling
  61)); ids_map the same nine ids; PARALLEL_ENGINE_MAX the same five entries with the same why-strings (ling
  supported, no cap - the card's); DS4_QUANTS / MM3_QUANTS / QFN_DEFAULT_QUANT / QFN_RECOMMEND / HY4_DEFAULT_QUANT
  / DFLASH / QFN_VISION / MM3_COMPANIONS / MM3_VISION_FILES / all CONTEXTS and DEFAULT_CONTEXTs equal the old
  literals; MIN_CC 60, DS4_MIN_CC 61; METAL_READY True before and after, so NO_ENGINE["metal"]'s keys are the
  same five (deepseek, minimax, hy4, ling, ernie) and check_pc's metal gate (saguaro.py:2102) behaves the same.
  PARALLEL_FAMILIES' order changed (ling now after qwen4) but its only use is membership (saguaro.py:2658) - no
  behaviour change. check_pc's new min_cc chain (saguaro.py:2114-2115) matches the old per-family chain exactly
  (the mm3 dynamic gate and the glm else-branch kept).
- **No circular-import hazard**: families/__init__.py's ORDER loads qfn before qwen4, and families/qwen4.py's
  `from families import qfn` resolves against sys.modules either way (all suites green, including direct
  `serve.test_paul_kv_giveway` which imports families.qwen4 first).
- **serve/qfn_engine.py (generated): 0-line diff** - untouched, so no source+generator question arises.
- **Tests really exercise the change**: tools/test_family_descriptors.py (20, new) pins every value the branches
  carried against the old literals, the loader's refusals, and the manifests on disk; the golden transcript
  suite (one module per family, fake hardware facts) pins the user-visible screens and was re-run green after
  each step. No test changed from "answered" to "refused/fails" and no assertion was weakened: the whole test-file
  diff is import re-binds and comments (verified by reading every +/- line).
- **Threads / locks / stdout**: the diff adds no threads, no locks (so no nested acquire), no print path - the
  families package's only import-time work is loading nine pure modules and path constants (no I/O, no GPU, no
  output).
- **No paths outside the repo, no secrets**: every descriptor path is repo-relative (tools/...); the sys.path
  inserts are the repo root and tools/strata; the hashes/URLs in MODELS/DFLASH are public download data.
- **Tests run (CPU only, /opt/llm/saguaro/.venv/bin/python, one module at a time)** - all green, every count
  equal to the REPORT's table: tools.test_family_descriptors 20; test_setup_qfn 219 (1 skip); test_setup_qwen4
  110; test_setup_ds4 128; test_setup_mm3 37; test_setup_hy4 37; test_setup_ik2 76; test_setup_ling 38;
  test_setup_plan 43; test_setup_all_gpus 4; test_setup_engine_env 16; test_setup_find_models 19;
  test_setup_intel 14; test_setup_memlock 9; test_setup_amd 38; test_setup_quant_choices 8; test_ram_budget 17;
  test_maya_parallel 16; test_bench 80; test_ik2_kv_start 11; test_docs_new_engines 7; test_models_doc 6;
  serve.test_models 70; serve.test_model_api 28; serve.test_new_engines_ui 47; serve.test_paul_kv_giveway 16;
  serve.test_batch_admit_fallback 14. CI (.github/workflows/tests.yml) discovers tools/test_*.py and serve's
  test_*.py - nothing references the deleted test modules (.github, sup/, Makefile: zero hits).

## GPU tests owed to the manager

None from this branch: the item is Python-only (the setup and its tests); nothing here builds or runs an engine
and no GPU fact is read differently than before. The REPORT's own note stands: the manager may still want, on a
card host, the QFN setup's step-9 plan check end to end against the real saguaro-qfn `--plan` (the golden suite
runs it against the fake) - that is p3-setup-validity's territory, unchanged here.