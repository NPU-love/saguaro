# REPORT-p11-family-descriptors - P11 item 2: setup's model families as descriptors; fit = the engine's --plan

Branch `saguaro/q1-p11-family-descriptors`, base int-p3b (90e6c05592). CPU only: no engine built or run, no GPU
touched, no nvidia-smi; relative paths only; scratch/ for every temp file; one commit per numbered plan step;
serve/qfn_engine.py 0-line diff (never touched); no sub-agents.

The plan's three items, as landed:

1. **One descriptor per model family** - `families/`, one file per family (commit 49c16c9041).
2. **Fit = the engine's `--plan --json`; the Python fit models and their tests deleted** - commit 9cf6358d87.
3. **A new family is a new descriptor file, documented** - docs/SETUP.md (commit 76d9ad522d).

## What changed

### Step 1 - the descriptors (49c16c9041)

`families/__init__.py`: the registry - `ORDER` (the model question's order), `CC_FLOOR_ORDER` (the bl26
table's order, the alternatives sentence's own), a loader that fails on a descriptor missing a required
field, and the read API (`describe`, `shown`, `ids_map`, `engine_target`, `engine_exe`, `planner`,
`supports_backend`, `cc_floors`, `min_cc`, `contexts`, `default_context`, `parallel_families`,
`parallel_engine_max`). One file per family - `families/glm.py`, `deepseek.py`, `minimax.py`, `qfn.py`,
`qwen4.py`, `hy4.py`, `ling.py`, `ik2.py`, `ernie.py` - each carrying the plan's fields: name (`NAME`,
`SHOWN`), `--model` ids (`IDS`), engine binary (`ENGINE`: build target, exe stem, and `planner`: whether the
engine answers `--plan --json`), quants and their files (`QUANTS`: manifest / catalog paths under `tools/`,
the shown-name table where saguaro.py carried one), vision companion (`VISION`), drafter (`DRAFTER`),
default context/parallel rules (`CONTEXTS`, `DEFAULT_CONTEXT`, `PARALLEL`), supported backends (`BACKENDS`)
and the compute-capability floor (`MIN_CC`).

The per-family branches in saguaro.py that these fields describe now read the descriptors (the module-level
names the rest of the file - and the tests - use are kept as aliases):

| went (saguaro.py) | replaced by |
|---|---|
| `MODELS` - GLM's whole quant catalogue, 407 lines | `families/glm.py`'s `MODELS`, moved verbatim (diffed against HEAD: identical), imported under its old name |
| `DFLASH` dict | `families/glm.py`'s `DRAFTER["dflash2"]` |
| `FAMILIES` tuple | `families.FAMILIES` |
| `FAMILY_SHOWN` dict | `families.shown()` |
| `CC_FLOORS` tuple | `families.cc_floors()` (same six rows, same order) |
| `family_target()`'s dict | `families.engine_target()` |
| `NO_ENGINE["metal"]`'s tuple membership + check_pc's metal gate | `metal_engine()` over the descriptors' `BACKENDS` (Inkling 2 Mini's `METAL_READY` switch kept for step 2) |
| check_pc's `min_cc` chain's per-family reads (`HY4F.MIN_CC`, `IK2F.MIN_CC`, `LINGF.MIN_CC`, `QF.MIN_CC`) | `families.min_cc(family)` (the mm3 dynamic gate `mm3_min_cc()` and the glm `MIN_CC` else-branch kept exactly) |
| `PARALLEL_FAMILIES` tuple, `PARALLEL_ENGINE_MAX` dict | `families.parallel_families()` / `parallel_engine_max()` |
| `choose_family`'s `--model` id dict | `families.ids_map()` |
| the per-family context/quant constants: `CONTEXTS`, `GLM_METAL_CONTEXTS`, `DEFAULT_CONTEXT`, `DS4_CONTEXTS`, `DS4_DEFAULT_CONTEXT`, `DS4_MIN_CC`, `DS4_QUANTS`, `MM3_CONTEXTS`, `MM3_DEFAULT_CONTEXT`, `MM3_QUANTS`, `MM3_COMPANIONS`, `MM3_VISION_FILES`, `QFN_CONTEXTS`, `QFN_DEFAULT_CONTEXT`, `QFN_DEFAULT_QUANT`, `QFN_RECOMMEND`, `QFN_VISION`, `ERNIE_CONTEXTS`, `ERNIE_DEFAULT_CONTEXT`, `HY4_DEFAULT_QUANT`, `MIN_CC` | the descriptors' fields (same values, pinned by the new test) |

`tools/test_family_descriptors.py` (new, 20 tests): every registered family has a file and back, every
field present, the loader refuses a bad descriptor, and every value the branches carried pinned against the
old literals (the family list and order, the shown names, the id map, the targets and exe stems, the planner
flags - qfn and qwen4 only - the backends and the Metal set, CC_FLOORS, the parallel families and caps, the
context menus and defaults, the quant tables, the manifests on disk, GLM's catalogue keys and a sha256,
DFLASH, the QFN vision config).

### Step 2 - fit = `--plan`; the fit models dissolved and deleted (9cf6358d87)

**Deleted** (the plan's "six Python fit models ... and their tests"): `tools/qfn_fit.py` (692 lines),
`tools/qwen4_fit.py` (681), `tools/ik2_fit.py` (544), `tools/ling_fit.py` (479), `tools/hy4_fit.py` (98),
and their dedicated test modules `tools/test_qfn_fit.py` (58 tests) and `tools/test_ling_fit.py` (14).
The plan's "six" resolves through its own reading list: ref/ARCH-saguaro.md:332 - the only explicit
enumeration anywhere - names `tools/mem_vs_ctx.py` as the sixth (with the five `_fit.py` modules), and
neither it nor the base tree's other fit-named module is a setup fit model. `tools/mem_vs_ctx.py` is kept
by recorded scope decision (Q1, the re-review's F1): it is not a fit model in function (P124n's
memory-vs-context CHECK harness - "It builds the CHECK for every engine; it does not fix engines"), the
setup reads it zero times (deletion would change no setup question or output either way), it is the
manager's live card tool (its ERNIE 32K-vs-1M check, 324d70a054; `tools/card_tests/ik2_kv_start.sh` tells
the operator to run it; a documented release check, docs/RELEASE-CHECKS.md:13), and ARCH's deletion sentence
is tied to A9 2.9 and to "One planner decides for setup, load and `--update`" - the full planner landing is
P7, and only qfn and qwen4 plan today. The base tree's sixth fit-NAMED module,
`engines/qfn/strata_control/gpu_fit.py`, is not in ARCH's list: it is Strata's legacy control-plane fit
(`gpu_roles.py` reads it; its docstring names the old Strata tree's setup.py, not this repo's), and
deleting it would break the running control plane; its removal belongs to the A9 strata_control cleanup, not
to this item (Q1).

**Dissolved into the descriptors**: the five fit modules' code moved verbatim into the fit sections of
`families/qfn.py`, `qwen4.py`, `hy4.py`, `ik2.py`, `ling.py` (each constant diffed against the old module
before the move; the colliding names - `CONTEXTS`, `MIN_CC`, `DEFAULT_CONTEXT` - defined once, at the
descriptor, with the fit module's own comments carried; the manifest/catalog/strata-pack paths re-based from
`__file__` to `tools/` from the new location; `qwen4_fit`'s `import qfn_fit as QF` re-bound to
`families.qfn`). So the functions the setup calls - `QF.plan`, `QF.best_gpus`, `Q4F.fit`, `Q4F.catalog`,
`HY4F.layout`, `IK2F.layout`, `LINGF.max_parallel`, `IK2F.METAL_READY` ... - live on, in the family's
descriptor file; the per-family fit *modules* are gone.

**Fit = `--plan`**: the engine's `--plan --json` (p3-plan-at-load) stays the fit authority the setup asks -
`setup_plan_check` on the config the QFN setup writes (p3-setup-validity, saguaro.py:4371), the same verdict
`--update`'s CTX-8 check reads (`plan_verdict`, saguaro.py:4096) - and the descriptor's `ENGINE["planner"]`
now declares which engines answer it: `qfn` and `qwen4` on saguaro-qfn; the rest until their engines'
planners land (P7). Wiring the check into the Qwen4 flow would add lines to its golden transcript (its tests
build a fake engine that cannot answer `--plan`), which the plan's "keeping the user-visible setup questions
and outputs the same" clause forbids here - open question Q2.

**Every importer reads the descriptors now** (imports re-bound, no assertion touched): saguaro.py
(`QF`/`Q4F`/`HY4F`/`IK2F`/`LINGF`), serve/models.py (+ the root on sys.path), serve/model_pull.py
(`fit_notes`), serve/test_paul_kv_giveway.py, tools/qwen4_dayone.py (+ the root on sys.path), and the golden
tests' own imports (test_setup_qwen4/ik2/hy4/ling, test_setup_all_gpus, test_setup_engine_env,
test_setup_find_models, test_setup_intel, test_ik2_kv_start, test_docs_new_engines, test_models_doc,
test_ram_budget, test_family_descriptors). The comment references swept (`qfn_fit` -> `families.qfn`,
`tools/ik2_fit.py` -> `families/ik2.py`, ...) in saguaro.py, maya_quants.py, check_pre75.py,
test_setup_memlock.py, serve/test_models.py, serve/test_batch_admit_fallback.py; the other names that only
look alike (`ik2_fit_size`, `ik2_fit_user_flags`, `qfn_quant_fit`, setup_dash's `gpu_fit`) untouched.

### Step 3 - docs (76d9ad522d)

docs/SETUP.md, new section "Adding a model family: the family descriptors": what a descriptor carries, the
three steps to add a family (the file, `families.ORDER`'s line, the engine's build target), what the setup
reads from them instead of per-family branches, and where fit stands (the engine's `--plan` where there is a
planner, the descriptor's fit rules until P7).

## Golden tests - today's setup transcripts on fake hardware facts

The plan's golden tests are the setup's own transcript suite, re-run one at a time after each step (fake
hardware facts throughout; `test_setup_plan`'s fake `--plan` engine included). Every module green, every
count equal to the pre-change runs - no user-visible question or output changed:

| module | tests | step 1 | step 2 |
|---|---|---|---|
| tools.test_family_descriptors (new) | 20 | OK | OK |
| tools.test_setup_qfn | 219 (1 skip) | OK | OK |
| tools.test_setup_qwen4 | 110 | OK | OK |
| tools.test_setup_ds4 | 128 | OK | OK |
| tools.test_setup_mm3 | 37 | OK | OK |
| tools.test_setup_hy4 | 37 | OK | OK |
| tools.test_setup_ik2 | 76 | OK | OK |
| tools.test_setup_ling | 38 | OK | OK |
| tools.test_setup_plan (the `--plan` check's own) | 43 | OK | OK |
| tools.test_setup_all_gpus | 4 | OK | OK |
| tools.test_setup_engine_env | 16 | OK | OK |
| tools.test_setup_find_models | 19 | OK | OK |
| tools.test_setup_intel | 14 | OK | OK |
| tools.test_setup_memlock | 9 | - | OK |
| tools.test_setup_amd | 38 | OK | OK |
| tools.test_setup_quant_choices | 8 | OK | OK |
| tools.test_ram_budget | 17 | OK | OK |
| tools.test_maya_parallel | 16 | OK | OK |
| tools.test_bench | 80 | OK | OK |
| tools.test_ik2_kv_start | 11 | - | OK |
| tools.test_docs_new_engines | 7 | - | OK |
| tools.test_models_doc | 6 | - | OK |
| serve.test_models | 70 | - | OK |
| serve.test_model_api | 28 | - | OK |
| serve.test_new_engines_ui | OK | - | OK |
| serve.test_paul_kv_giveway | 16 | - | OK |

Deleted with the fit models (the plan: "and their tests"): tools.test_qfn_fit (58) and tools.test_ling_fit
(14). Their arithmetic pins went with the code they pinned (the fit sections are the same functions, diffed
constant by constant); the user-visible surface stays pinned by the goldens above. See Q3.

## GPU tests owed to the manager

None from this branch: the item is Python-only (the setup and its tests), nothing here builds or runs an
engine, and no GPU fact is read differently than before. The manager may still want, on a card host: the
QFN setup's step-9 plan check end to end against the real saguaro-qfn `--plan` (the golden suite runs it
against the fake), which is p3-setup-validity's own territory and unchanged here.

## Open questions

- **Q1 - the plan's "six Python fit models" - CLOSED by decision (the review-fix run, then the re-review-fix
  run; the records are each run's FIX-REPORT.md, the second written with this amendment).** The plan says
  "the six Python fit models (qwen4_fit, qfn_fit and the others - find them)"; ref/ARCH-saguaro.md:332 - the
  only explicit enumeration anywhere - lists "tools/{qfn,hy4,ik2,ling,qwen4}_fit.py, mem_vs_ctx.py". The
  setup's five fit models are dissolved into the descriptors and deleted, with their dedicated tests
  (test_qfn_fit's 58, test_ling_fit's 14). Two modules stay, both recorded scope decisions, neither a miss
  any more:
  (1) `tools/mem_vs_ctx.py` - ARCH's enumerated sixth, which the first pass missed entirely (the re-review's
  F1: neither report named it) - is kept. It is not a fit model in function (its docstring: "It builds the
  CHECK for every engine; it does not fix engines" - P124n's memory-vs-context check harness); the setup
  reads it zero times (zero Python references repo-wide, grep-verified - deletion changes no setup question
  or output either way); it is the manager's live card tool (the ERNIE 32K-vs-1M check was added to it "as
  the manager's card test", 324d70a054 12-01, docs/ERNIE55.md:59; `tools/card_tests/ik2_kv_start.sh:29,260`
  - a script the manager still runs - tells the operator to run it; a documented release check,
  docs/RELEASE-CHECKS.md:13,313-314,390; a DIVERGENCE.md:427 gain measurement); and ARCH's deletion sentence
  is tied to A9 2.9 and to "One planner decides for setup, load and `--update`" - the full planner landing
  is P7, and only qfn and qwen4 plan today (`ENGINE["planner"]`). The manager may still require its deletion
  here - then its references (ik2_kv_start.sh:29,260; RELEASE-CHECKS.md:13,313-314,390; ERNIE55.md:59;
  DIVERGENCE.md:427) go with the module and its CPU test - but deleting the manager's own card tool on the
  coder's assumption is the riskier error, and item 2's kept-outputs clause is unaffected either way.
  (2) `engines/qfn/strata_control/gpu_fit.py` - the base tree's sixth fit-NAMED module, which the first
  fix run's criterion consulted - is not in ARCH's list, and the re-review confirms that decision stands:
  zero setup references (saguaro.py, setup.py), and it is the engine tree's live control-plane card picker
  (gpu_roles.py:19 reads it; serve/qfn_engine.py:37 imports gpu_roles for the live server): deleting it
  here would break the running QFN control plane - plainly outside a setup-descriptor item. Its own test was
  pruned earlier (f5ec61040b); if the A9 strata_control cleanup ever removes the module, it goes together
  with the gpu_roles.py dependency. Item 2 is done as landed: every fit model the setup carried is deleted,
  and the two kept modules are decisions on record with their grounds - the first fix run's "six fit-named
  modules" criterion was the wrong list (fit-named, not ARCH's enumeration), which is how mem_vs_ctx.py was
  missed; this record replaces it.
- **Q2 - the Qwen4 flow's plan check.** `set_up_qwen4` writes its config without an engine `--plan` check
  (today's behavior, pinned by its golden transcript; its tests' fake engine cannot answer `--plan`). The
  seam is ready - the descriptor says `planner: True` and `setup_plan_check` takes the engine's path - but
  wiring it adds lines to the Qwen4 transcript. Wire it and re-record the goldens, or leave it until P7?
- **Q3 - the deleted arithmetic tests.** test_qfn_fit's 58 and test_ling_fit's 14 tests pinned the fit
  arithmetic directly; the plan deletes them with the modules. The arithmetic lives on in the descriptors
  (diffed verbatim), and the goldens pin the screens, but the direct arithmetic pins are gone. If the
  manager wants them back, they move to `families/` as the descriptors' own unit tests (the migration
  plan's "new code lands as libraries with their own unit tests" rule) - one decision either way.
- **Q4 - stale path references outside the Python setup.** Comments and provenance notes in the C++ engine
  sources (engines/qfn/src, src/ik2, runtime/mem), docs (MODELS.md, LING.md, INKLING2.md, FEATURES.md,
  SETTINGS.md, DIVERGENCE.md), CHANGELOG/ROADMAPs, serve/web/models.js, tools/qwen4/models.json's `"_"`
  field, tools/saguaro/rename_rules.py (a historical rename fixture), saguaro.sh and the card tests still
  name the old `tools/*_fit.py` paths, and so do a few test modules' docstrings/comments that this branch
  did not otherwise touch (test_setup_qfn's "test_qfn_fit's matrix" notes, test_setup_all_gpus,
  test_docs_new_engines, test_ik2_kv_start, test_models_doc, test_setup_hy4/ik2/ling/qwen4,
  serve/test_paul_kv_giveway - left alone to keep the golden test files' diffs to their re-bound imports).
  The non-test Python files this branch touched had their references swept (saguaro.py, maya_quants.py,
  check_pre75.py, test_setup_memlock.py, serve/models.py, serve/test_models.py,
  serve/test_batch_admit_fallback.py, serve/model_pull.py's fit_notes docstring). Left as they are
  (history and provenance, not code); a docs sweep is a follow-up if wanted.
- **Q5 - `family_target("ernie")`.** Was the `.get`'s `"maya"` default (a dead path: `config_family` never
  returns "ernie"; ERNIE's configs read "deepseek"); the descriptor now says its true target, "maya-ds4".
  No caller takes it differently today; noted for the record.
- **Q6 - ERNIE's floor in check_pc.** check_pc's `min_cc` chain gives ERNIE the glm floor (60) - today's
  behavior, kept exactly - while the descriptor documents ERNIE's engine floor as 61 (DeepSeek's kernels).
  Left as today; say the word if ERNIE should gate on 61.

## Files

- new: `families/__init__.py`, `families/{glm,deepseek,minimax,qfn,qwen4,hy4,ling,ik2,ernie}.py`,
  `tools/test_family_descriptors.py`
- deleted: `tools/{qfn,qwen4,hy4,ik2,ling}_fit.py`, `tools/test_qfn_fit.py`, `tools/test_ling_fit.py`
- changed: `saguaro.py`, `docs/SETUP.md`, `serve/{models,model_pull,test_paul_kv_giveway,test_models,
  test_batch_admit_fallback}.py`, `tools/{maya_quants,check_pre75,qwen4_dayone,test_docs_new_engines,
  test_family_descriptors,test_ik2_kv_start,test_models_doc,test_ram_budget,test_setup_all_gpus,
  test_setup_engine_env,test_setup_find_models,test_setup_hy4,test_setup_ik2,test_setup_intel,
  test_setup_ling,test_setup_memlock,test_setup_qwen4}.py`
- commits: 49c16c9041 (step 1), 9cf6358d87 (step 2), 76d9ad522d (step 3), this report, the review-fix run's
  Q1 close (493b0214be + 88ffae720f, its full record is FIX-REPORT.md), the re-review-fix run's N7 comment
  restore (d61d7591ce) and Q1 re-record (the next commit; its full record is FIX-REPORT.md again)