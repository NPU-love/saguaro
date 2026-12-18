# FIX-REPORT - p11-family-descriptors re-review fixes

The second review-fix run, against REVIEW-RESULT.md (2a64172b74, VERDICT: FIX-FIRST; one blocking finding
F1 - the enumerated sixth fit model `tools/mem_vs_ctx.py` was missed - and nits N1-N7) and
PLAN-p11-family-descriptors.md. Each finding maps to what changed or why not. This file replaces the first
fix run's report, which stands in git history at 88ffae720f (its gpu_fit.py decision is confirmed by the
re-review and carried into REPORT's Q1).

Constraints observed: CPU only - no engine built or run, no GPU touched, no nvidia-smi; every temp file and
command output under scratch/; relative paths only; one test module per run; no sub-agents; named-path adds
only (never `git add -A`); no attribution lines.

## F1 (blocking) - `tools/mem_vs_ctx.py`, the enumerated sixth fit model, was missed

**Decision: option (b) - record the scope decision; the module stays. Nothing deleted.** The review names
the decision the manager's; this brief delegates it ("decide and carry on"), the grounds taken are the
re-review's own (listed under its option (b) as "real"), and the manager's override path (a) is spelled out
below, ready to execute.

What the plan and ARCH say, re-verified: plan item 2 - "delete the six Python fit models (qwen4_fit, qfn_fit
and the others - find them) and their tests, keeping the user-visible setup questions and outputs the same";
the plan names ref/ARCH-saguaro.md as a source, and ARCH-saguaro.md:332 - the only explicit enumeration
anywhere - reads: "That deletes the six Python fit models (tools/{qfn,hy4,ik2,ling,qwen4}_fit.py,
mem_vs_ctx.py) and the duplicated defaults in serve/models.py (A9 2.9). One planner decides for setup, load
and `--update` (CTX-3, CTX-8)." The branch deleted the five `_fit.py` modules (9cf6358d87) and their
dedicated tests; `tools/mem_vs_ctx.py` (694 lines) and `tools/test_mem_vs_ctx.py` (594) are still in the
tree, and the first pass never examined the enumerated sixth - the review is right that it was missed, not
deferred. The decision, on the re-review's own grounds:

1. **It is not a fit model in function.** Its docstring (tools/mem_vs_ctx.py:1-5): it builds P124n's
   memory-vs-context CHECK - "It builds the CHECK for every engine; it does not fix engines" - starting
   servers at two context sizes and measuring pinned RAM; it decides nothing about fit. The plan's item names
   "qwen4_fit, qfn_fit and the others" - the setup's fit models - and ties the deletion to the setup
   ("keeping the user-visible setup questions and outputs the same"). The five setup fit models are all
   dissolved into the descriptors and deleted; mem_vs_ctx.py carries no fit arithmetic to dissolve.
2. **The setup reads it zero times.** Zero Python references repo-wide (grep, this run -
   scratch/f1_mem_vs_ctx_refs.txt); its only consumers are its own CPU test and non-Python references (card
   tests, docs). Deletion could not change any setup question or output either way - the item's
   kept-outputs clause is unaffected by either resolution.
3. **It is the manager's live card tool - deletion would take a GPU test away from the manager.** The ERNIE
   32K-vs-1M check was added to it "as the manager's card test" (324d70a054, 2026-12-01); docs/ERNIE55.md:59
   names the exact command; the manager's card test tools/card_tests/ik2_kv_start.sh builds on its rule
   (:29, the PASS criterion "the tools/mem_vs_ctx.py rule"; :260, the FAIL note "run tools/mem_vs_ctx.py for
   the rest") and is still live (last touched 25a3f254f6, 12-09); it is a documented release check
   (docs/RELEASE-CHECKS.md:13 - "does the model hold the same memory at load whatever --max-context says",
   "yes (two loads)" - :313-314, :390) and the DIVERGENCE.md:427 gain measurement; recent commits still
   touch it (1b702f6d22, 12-05). The brief puts GPU tests with the manager; removing the manager's own card
   tool on the coder's assumption is the riskier of the two errors, and the review notes that under (a) those
   card checks lose the tool.
4. **ARCH's deletion sentence is conditional and tied to the planner item.** It follows "describe() is also
   the setup's fit" and ends "One planner decides for setup, load and `--update` (CTX-3, CTX-8)" with
   "(A9 2.9)". The full planner landing is P7 - only qfn and qwen4 carry `ENGINE["planner"] = True`
   (re-verified) - and the serve/models.py "duplicated defaults" half of the sentence stays A9 2.9's, as it
   is today. The enumerated deletion lands with the planner item; item 2's own words scope this item to the
   setup's fit models.

**What changed:** REPORT-p11-family-descriptors.md's Step 2 paragraph and Q1 re-recorded (0f706e0772) - the
conformance record now names mem_vs_ctx.py per ARCH-saguaro.md:332 with these grounds, records the first fix
run's "six fit-named modules" criterion as the wrong list that let the enumerated sixth fall through, and
keeps the gpu_fit.py record the re-review confirmed (not in ARCH's list; gpu_roles.py:19 reads it;
serve/qfn_engine.py:37 imports gpu_roles for the live server - deleting it breaks the running QFN control
plane; A9 strata_control cleanup owns its removal). No code changed; nothing deleted; item 2's setup-side
deletion clause is done as landed (9cf6358d87).

**The manager's override (a), ready to execute:** delete tools/mem_vs_ctx.py + tools/test_mem_vs_ctx.py and
dispose of the references - tools/card_tests/ik2_kv_start.sh:29,260, docs/RELEASE-CHECKS.md:13,313-314,390,
docs/ERNIE55.md:59, docs/DIVERGENCE.md:427 (the re-review's own list); the ERNIE 32K-vs-1M card check and
the RELEASE-CHECKS load-memory check then lose their tool. The deletion itself owes no GPU work (the test
module is CPU - a mock-server cycle), but it removes a tool the manager's card runs use.

## N1 - `family_target("ernie")` "maya" -> "maya-ds4"

No action. Dead path, no behaviour change (re-verified by the review): `maya_quants.family_of`
(tools/maya_quants.py:466) returns hy4/ik2/ling/minimax/qfn/deepseek, never "ernie"; the only caller
passing "ernie" is tools/test_setup_amd.py:154-156, which asserts the exe's path relativity only and passes
either way (green). The descriptor gives ERNIE's true target; reverting to the old dead default would
contradict the descriptor's data and change nothing on any live path. Recorded in REPORT's Q5.

## N2 - ERNIE's check_pc floor stays 60, its descriptor says 61

No action - decided: keep today's 60 in this item. check_pc's chain (saguaro.py:2114-2115) gives ERNIE the
glm else-branch `MIN_CC` (60) exactly as the old chain did (base saguaro.py:2527-2530 - re-verified by the
review); families/ernie.py:34's 61 documents DeepSeek's kernel floor, not the gate. Gating on 61 would be a
user-visible change (a cc-60 PC would stop being offered ERNIE) which the plan's "keeping the user-visible
setup questions and outputs the same" clause forbids here and the goldens pin against. A behaviour change to
61 is a separate item with its own golden re-recording, if the manager wants it (REPORT's Q6).

## N3 - the Qwen4 flow runs no engine `--plan` check

No action - decided: leave unwired here. The plan text does not require the wiring (the p3-setup-validity
check is the QFN setup's - saguaro.py:4370's `setup_plan_check` - and predates this branch), and wiring it
adds lines to the Qwen4 golden transcript (its tests' fake engine cannot answer `--plan`), which the
kept-outputs clause forbids. The seam is ready (families/qwen4.py's `ENGINE["planner"]` = True). Lands with
P7 or a dedicated item that re-records the goldens (REPORT's Q2).

## N4 - the deleted arithmetic tests (test_qfn_fit 58, test_ling_fit 14)

No action - decided: not re-added. The plan requires their deletion with the modules ("and their tests");
the arithmetic lives on verbatim in the descriptors (the review AST-diffed every top-level constant - the
only differences the two path re-bases, both resolving to the same existing tools/ files); the values stay
pinned by tools/test_family_descriptors.py (20 green) and the screens by the goldens. Re-adding 72 tests is
not a cheap nit - it would re-pin what those two already pin - and the review offers it, not requires it
(REPORT's Q3). If the manager wants direct arithmetic pins anyway, that is one decision either way.

## N5 - stale old-path references left standing

No action - decided: the docs sweep stays the recorded follow-up, as the REPORT (Q4) established and the
re-review accepts ("A docs sweep is a recorded follow-up"). Re-verified comment-only: no code imports any
deleted module (the deleted names' only importers were re-bound). The sweep is its own project, not a path
substitution: history and fixtures would be falsified (CHANGELOG.md, the ROADMAP-*'s,
tests/fixtures/mem_planner/*.txt, tools/saguaro/rename_rules.py:257's historical rename fixture,
tools/test_rename_upstream.py:195's synthetic path); line-pinned provenance needs re-pinning against the
descriptors' new layout (docs/FEATURES.md's `tools/qfn_fit.py:85-134`/`:279`, docs/DIVERGENCE.md's
`:33`/`:146`/`ik2_fit.py`'s `pascal()` `:364`/`layout()` `:373`); a dead CLI needs wording judgement
(docs/MODELS.md:411's `python tools/qwen4_fit.py --table` has no drop-in replacement); the doc tests pin
the files a sweep would touch (test_models_doc, test_docs_new_engines - they would have to be
re-run/re-recorded); and the C++ provenance comments are the engine tree's, built by the manager. The one
comment this branch had made historically inaccurate - N7's - is restored this run; the rest stands open.

## N6 - the REPORT is committed although the plan says "untracked"

No action - house pattern, disclosed: task files stay tracked and drop at merge (tools/test_repo_tidy.py's
own rule; the int-p3b precedent accepted with the identical nit; this brief names FIX-REPORT.md and says
commit it). FIX-REPORT.md stays tracked as before (88ffae720f); this run overwrites it, the previous report
kept in history. The plan file itself stays untracked and ignored.

## N7 - a comment rewrite of a historical reference (tools/maya_quants.py:448)

Fixed (d61d7591ce). The comment reads "the entry needs upstream's ik2_fit sizes and catalog fields our
one-server serve/models.py does not have" again - verbatim the wording 33380921cf added and
REPORT-u85-merge.md still uses for the upstream tree's `ik2_fit` module (git show
9291f66ac9:REPORT-u85-merge.md:108: "the entry itself needs upstream's `ik2_fit` model=/`plan_gpus`/...");
step 2's sweep had rewritten it to "upstream's families.ik2 sizes", conflating upstream's module with this
repo's new descriptor package (upstream has no families/). Comment-only, one line; the restored line diffs
clean against the original (scratch/n7_original_line.txt vs scratch/n7_restored_line.txt). It was the one
nit carrying an actual defect introduced by the branch - cheap and safe to fix - so it is done; the rest of
N5's territory stays the follow-up, and the sweep no longer has this one to restore.

## Tests run

- `tools.test_maya_quants` - the module covering the file N7's edit touched (its own header: "No GPU, no
  network"): 26 OK (scratch/n7_test_maya_quants.txt); `py_compile` clean. One module per run, CPU only.
- No golden/setup module re-run: this run changes one comment and two markdown files - no Python semantics -
  so the re-review's 27-module green run stands at this tree (its own evidence list); the brief's "run ONLY
  the test modules the plan names" is honoured.

## GPU tests owed to the manager

None from this fix run: one comment and two markdown files - nothing built or run, no engine, no
nvidia-smi, no GPU fact read differently than before. Two standing notes:

- The card checks that use mem_vs_ctx.py as their tool - the ERNIE 32K-vs-1M check
  (tools/card_tests/ik2_kv_start.sh; docs/ERNIE55.md:59) and the RELEASE-CHECKS load-memory check - remain
  runnable because F1 kept the module; had F1 landed on (a), they would have lost it (the review's own
  note; the deletion itself would owe no GPU work - its test module is CPU).
- The optional run the REPORT notes stands unchanged: on a card host, the QFN setup's step-9 plan check end
  to end against the real saguaro-qfn `--plan` (the golden suite runs it against the fake) -
  p3-setup-validity's own territory.

## Files and commits

- changed: `tools/maya_quants.py` (N7 - the historical comment restored) - d61d7591ce.
- changed: `REPORT-p11-family-descriptors.md` (F1 - Step 2 paragraph and Q1 re-recorded naming
  mem_vs_ctx.py per ARCH-saguaro.md:332 with the decision and grounds; the commits line) - 0f706e0772.
- changed: this file (replaces the first fix run's report, in history at 88ffae720f) - this commit.
- scratch/ (untracked; ignored): `f1_mem_vs_ctx_refs.txt` (the ARCH enumeration, the module's docstring,
  every reference repo-wide, the zero-import grep, the recent history, the planner flags),
  `n7_maya_quants_diff.txt`, `n7_original_line.txt`, `n7_restored_line.txt`, `n7_test_maya_quants.txt`.
- No other file touched; `serve/qfn_engine.py` untouched (its 0-line diff stands); no sub-agents; no
  attribution lines.