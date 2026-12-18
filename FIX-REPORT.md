# FIX-REPORT - p11-family-descriptors review fixes

The review-fix run against REVIEW-RESULT.md (VERDICT: FIX-FIRST; one blocking finding, F1; nits N1-N6) and
PLAN-p11-family-descriptors.md. Each finding maps to what changed or why not.

Constraints observed: CPU only - no engine built or run, no GPU touched, no nvidia-smi; every temp file and
command output under scratch/; relative paths only; one test module per run; no sub-agents; named-path adds
only (never `git add -A`); no attribution lines.

## F1 (blocking) - the sixth fit model was deferred, not deleted

**Decision: the plan item 2's "six Python fit models" does not include
`engines/qfn/strata_control/gpu_fit.py`. Q1 is closed; item 2 is done as landed.** Recorded in
REPORT-p11-family-descriptors.md's Q1 (commit 493b0214be); no code changed.

What the base carried (re-verified here, `git ls-tree` of 90e6c05592): exactly six fit-named modules -
`tools/{qfn,qwen4,hy4,ik2,ling}_fit.py` (the five the setup carried; dissolved into the descriptors and
deleted, with their tests `tools/test_qfn_fit.py`/`tools/test_ling_fit.py`, per the plan) and
`engines/qfn/strata_control/gpu_fit.py`. The branch deleted the five and left the sixth; the review's
binding rule made that deferral FIX-FIRST and the decision the manager's. This run decides it, on the
review's own leaning ("the item's own clause cuts toward (a)"):

1. **Item 2 scopes itself to the setup.** Its words: "delete the six Python fit models (qwen4_fit, qfn_fit
   and the others - find them) and their tests, keeping the user-visible setup questions and outputs the
   same". The named models are the setup's; "their tests" are the fit modules' own test modules (both
   deleted); the kept-outputs clause binds the deletion to what the setup shows. `gpu_fit.py` is not read
   by the setup - zero references in `saguaro.py` and `setup.py` (grep, re-verified) - so its deletion
   could not change any setup question or output.
2. **It is the engine tree's live control plane.** `gpu_fit.py` is Strata's control-plane card picker (its
   docstring names the old Strata tree's `setup.py`, `strata_cli`, `native-fit.ts` - none exist in this
   repo). Its only in-repo consumer is `engines/qfn/strata_control/gpu_roles.py:19`, and
   `serve/qfn_engine.py:37` imports `gpu_roles` for the live server: deleting it here would break the
   running QFN control plane - plainly not the intent of a setup-descriptor item. Its own test was already
   pruned earlier (f5ec61040b deleted `engines/qfn/tests/terminal/test_gpu_fit.py`): the engine tree's fit
   modules were handled by the engine prune, not by setup items.
3. **The count "six" is not a binding module list.** The base tree carried exactly six fit-named modules
   only when `gpu_fit.py` is counted - but the tree also once carried a sixth *setup* fit module,
   `tools/qwen4moe_fit.py` (added 3776b22725, 2026-12-04), which only ever lived on branches never merged
   into mainline (not an ancestor of the base): mainline never carried six setup fit models at once (the
   base carried five). Whatever tree the plan's count was taken against, the binding scope is the item's
   own words - the setup's fit models and their tests - and those are all gone.

Under this decision the review's stated merge condition holds ("if the manager closes Q1 ... the branch
merges as it stands"). The decision adds no engine work: the engine tree is untouched.

The alternative (b) the review named (delete it here, together with the `gpu_roles.py` dependency) is
rejected: it is live control-plane surgery outside the item's scope, it breaks the running server the
review itself documents, and it buys nothing for the setup's conformance. If the A9 strata_control cleanup
ever removes `gpu_fit.py`, it goes together with the `gpu_roles.py` dependency - noticed in REPORT's Q1.

## N1 - `family_target("ernie")` "maya" -> "maya-ds4"

No action. Dead path, no behaviour change: `config_family` (saguaro.py:2612) reads `maya_quants.family_of`,
whose body returns "hy4"/"ik2"/"ling"/"minimax"/"qfn"/"deepseek"/"glm" - never "ernie" (re-verified here
against the body); the only caller that passes "ernie" is `tools/test_setup_amd.py:154-156`, which asserts
the exe's path relativity only and passes either way (EXE and DS4_EXE both resolve under the build folder -
the review ran it green). The descriptor's "maya-ds4" is ERNIE's true target; noted for the record, as the
REPORT does.

## N2 - ERNIE's check_pc floor stays 60, its descriptor says 61

No action - decided: keep today's 60 in this item. `check_pc`'s `min_cc` chain (saguaro.py:2113-2115) gives
ERNIE the glm else-branch `MIN_CC` (60) exactly as the old code did; `families/ernie.py`'s `MIN_CC` = 61
documents the engine's kernel floor (DeepSeek's kernels), not the gate. Gating ERNIE on 61 would change
user-visible behaviour (a cc-60 PC would stop being offered ERNIE) - which the plan's "keeping the
user-visible setup questions and outputs the same" clause forbids here, and which the goldens pin against.
A behaviour change to 61 is a separate item with its own golden re-recording, if the manager wants it.

## N3 - the Qwen4 flow runs no engine `--plan` check

No action - decided: leave unwired here. The seam is ready (`families/qwen4.py`'s `ENGINE["planner"]` is
True; `setup_plan_check` takes the engine's path - the QFN flow uses it at saguaro.py:4370, called at
saguaro.py:12077, and `--update`'s verdict reads it at saguaro.py:4095), but wiring it into the Qwen4 flow
adds lines to its golden transcript (its tests' fake engine cannot answer `--plan`), which the plan's
kept-outputs clause forbids here; the plan text does not require the wiring (the p3-setup-validity check is
the QFN setup's, and predates this branch). It lands with P7 or a dedicated item that re-records the
goldens.

## N4 - the deleted arithmetic tests (test_qfn_fit 58, test_ling_fit 14)

No action - decided: not re-added. The plan requires their deletion with the modules; the arithmetic lives
on verbatim in the descriptors (the review diffed every line); the user-visible surface stays pinned by the
goldens and the values by `tools/test_family_descriptors.py`. Re-adding 72 tests would re-pin what those
two already pin. The migration rule "new code lands as libraries with their own unit tests" targets new
code - the descriptor code is a verbatim move. If the manager wants direct arithmetic pins anyway, that is
one decision either way (REPORT's Q3 offers it); until then, not done.

## N5 - stale old-path references left standing

No action - decided: the docs sweep is a recorded follow-up, not a cheap nit. Re-verified comment-only: no
code imports any deleted module (repo-wide grep: `gpu_fit`'s only importer is `gpu_roles.py`; the `gpu_fit`
hits in `tools/setup_dash.py`/`tools/test_setup_dash.py` are that module's own unrelated function). What is
left, and why a sweep is its own project:

- **History and fixtures** - CHANGELOG.md, the ROADMAP-*'s, `tests/fixtures/mem_planner/*.txt` (measured
  card data), `tools/saguaro/rename_rules.py:257` (a historical rename fixture),
  `tools/test_rename_upstream.py:195` (a synthetic path): rewriting them would falsify the record.
- **Line-pinned provenance** - `docs/FEATURES.md` (a dozen references, several pinning line numbers:
  `tools/qfn_fit.py:85-134`, `:279`) and `docs/DIVERGENCE.md` (`:33`, `:146`, `ik2_fit.py`'s `pascal()`
  `:364` / `layout()` `:373`): a sweep must re-pin every line number against the descriptors' new layout -
  doc work with its own verification, not a path substitution.
- **A dead CLI** - `docs/MODELS.md:411`'s `python tools/qwen4_fit.py --table` has no drop-in replacement
  (the fit is a descriptor module now); the fix needs wording judgement.
- **Doc tests pin the files** - `tools/test_models_doc.py`/`tools/test_docs_new_engines.py` pin the docs a
  sweep would touch; they would have to be re-run/re-recorded.
- **Engine sources** - the C++ provenance comments (engines/qfn/src, src/ik2, runtime/mem) are the engine
  tree's, comment-only, built by the manager; nothing here needs them.

Both the review ("a docs sweep is a follow-up if wanted") and the REPORT (Q4: "left as they are (history
and provenance, not code)") scope it out; it stands as an open follow-up for the manager.

## N6 - the REPORT is committed although the plan says "untracked"

No action - decided: the task files stay tracked, per the house pattern; FIX-REPORT.md joins them.
`tools/test_repo_tidy.py`'s own rule is "agent task files in the tree - drop them at the merge": task
reports live on the task branch and drop at merge (win2-ik2's precedent: "The task's FIX-REPORT.md is
dropped from the merge"). This branch already carries the brief-named `REPORT-p11-family-descriptors.md`
(f02a8cb1e4, committed -f, disclosed) and the reviewer's `REVIEW-RESULT.md` the same way; int-p3b had the
identical "REPORT untracked overridden by the run brief" nit and was accepted (MERGE-WITH-NITS). This
run's brief names `FIX-REPORT.md` and says commit it, so it is committed the same way (-f; the name is on
the main repo's shared info/exclude, line 43; named-path add, never `git add -A`). The state is measured,
not assumed:

- before the fix: `tools.test_repo_tidy` FAILS at HEAD - six tracked task files (REPORT-int-14b.md,
  REPORT-int-p3a.md, REPORT-int-p3b.md, REPORT-p11-family-descriptors.md, REVIEW-RESULT.md,
  docs/REVIEW-LINT.md) - scratch/repo_tidy_baseline.txt. Pre-existing, disclosed.
- after: the same list plus `FIX-REPORT.md` itself (seven) - scratch/repo_tidy_after.txt. The same
  pre-existing, disclosed state, one file added per the brief. (PLAN-p11-family-descriptors.md is
  untracked and ignored - line 1694 of the same exclude file - the plan file itself never entered the
  tree.)

## Tests run

- `tools.test_repo_tidy` - the one module the fix's changes can touch (the fix commits two markdown files;
  nothing else reads them): run before the fix (FAIL, pre-existing, six files) and after staging the
  FIX-REPORT (FAIL, seven files, the disclosed state above). One module per run, CPU only.
- No golden/setup module re-run: the fix changes no Python, so the review's 27-module green run stands at
  this HEAD (its own evidence list); the brief's "run ONLY the test modules the plan names" is honoured -
  nothing else needed or named.

## GPU tests owed to the manager

None from this branch and none from the fix run: the item is Python-only and the fix is markdown-only -
nothing was built or run, no GPU fact is read differently than before, no engine, no nvidia-smi. The
optional run the REPORT already notes stands unchanged: on a card host, the QFN setup's step-9 plan check
end to end against the real saguaro-qfn `--plan` (the golden suite runs it against the fake) -
p3-setup-validity's own territory. The F1 decision adds no engine work: the engine tree is untouched.

## Files and commits

- changed: `REPORT-p11-family-descriptors.md` (Q1 closed by decision; the Files line notes the fix) -
  commit 493b0214be.
- new: this file - the run's second commit (named-path add with -f; the name is on the repo's exclude
  list, as N6 records).
- scratch/: `repo_tidy_baseline.txt`, `repo_tidy_after.txt` (untracked; scratch/ is ignored).
- No other file touched; `serve/qfn_engine.py` untouched (its 0-line diff stands); no sub-agents; no
  attribution lines.