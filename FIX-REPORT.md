# FIX-REPORT - p3-setup-validity: the REVIEW-RESULT.md findings, fixed or answered

Fixes to REVIEW-RESULT.md (this branch vs PLAN-p3-setup-validity.md), one commit per finding, CPU only: no GPU,
no engine build, no nvidia-smi. The plan's two test modules re-run after every commit, one at a time:
`tools.test_setup_plan` (now 43 OK, up from 40 - three tests added) and `tools.test_setup_qfn` (219 OK,
skipped=1, unchanged); `tools/review_lint.py` OK after the last code commit. The reviewer's own end-to-end
reproduction (scratch/repro_par.py, re-run here) now reports `config parallel: 1 (the pair's G said 1)` and
`planner on the written cfg: valid=True` - its bug detector fires with "BUG NOT REPRODUCED", which is the fix.

## F1 - critical: the planner's pair G never reached the written config - FIXED (`c05dec0c76`)

- saguaro.py: the rewrite handed to `setup_plan_check` is no longer a lambda that drops `par`; it is a named
  `qfn_rewrite(par, ctx)` that sets `a.parallel = par` before calling `write_config_qfn` - the same parameter
  step 2's choice feeds (`write_config_qfn` derives the answers at once from `a.parallel` at saguaro.py:12108,
  now shifted), so the pair's G is written exactly as the user's step-2 answer would be (and "parallel" stays
  out of the config at 1, as everywhere else).
- saguaro.py: `qfn_reask` now sets `a.parallel = new_par` as step 2 does (saguaro.py:12433's line), so the
  go-back path carries the new G through the same parameter instead of dropping it.
- tools/test_setup_plan.py: the missing case - `SetupRunsIt.test_the_rewrite_follows_the_pairs_answers_at_once`:
  the real flow with `--parallel 4` and a 1M context on the fake box (room 262144), `--yes` takes the planner's
  1 x 262144 pair, and the written config's `--max-context` follows AND its "parallel" does not (the pair said
  1; `write_config_qfn` writes "parallel" only above 1). The old tests missed it exactly as the review said:
  the Check class's fake rewrite wrote `par` itself, and every flow test ran at parallel 1 with the fake
  planner's pair G of 1.

## F2 - medium: an invalid verdict with no `suggestions` was a hard refusal - FIXED (`d4b08944c7`)

- saguaro.py `plan_nearest_pair`: now distinguishes the two "None"s. No `suggestions` key at all (absent, not
  a dict, or a dict with none of the four keys) -> `None`: the planner offered no fix, which is NOT a verdict
  that no size fits - support-everyone-viable and Ken 12-16's CHANGE forbid refusing a machine that might run
  the model at some size. Suggestions carried but every one zero or unusable -> `False`: the planner says no
  size fits at any - PLAT-5's one refusal, unchanged.
- saguaro.py `setup_plan_check`: `fail()` only on `False`. On `None` the setup says plainly that the planner
  offers no sizes of its own and nothing is refused, then offers keep (writes nothing, no force_config - Ken
  12-16) or go back, renumbered (1)/(2); unattended (`--yes`) keeps the config with the keep line, since there
  is no suggestion to take. This is the edge the report's GPU item 1 flags (the P2 planner's `to_json` at
  runtime/mem/include/saguaro/mem/planner.hpp:594 differs) - until the real engine's field names are settled
  (still manager item 1 below), a differently-shaped invalid verdict degrades to keep/go-back, never a refusal.
- tools/test_setup_plan.py: the zero-case pin becomes `assertFalse` (explicit zeros are the refusal); the
  no-suggestions pins stay `assertIsNone` and gain `{}` / `None` suggestions cases; the fake engine gains a
  "bare" mode (invalid, no suggestions key); two flow tests pin the new behaviour - at `--yes` the config is
  kept and never refused, and interactively the offer renumbers to keep / go back with no "write the pair".

## N1 - nit: one extra line and one subprocess on every QFN setup today - NOT CHANGED (recorded)

The review itself records it as "acceptable; not a blocker": the plan's item 2 asks for a spoken line in the
not-built case, the wording matches the `--update` precedent (saguaro.py:5081), and the engine-less path must
say something. Removing the line would break the plan's own item; removing the subprocess would skip the check
the plan exists for. No cheap fix exists that keeps both.

## N2 - nit: the rewrite re-runs all of step 9 - NOT CHANGED (deliberate)

Cosmetic, as the review says: the second `step(9, ...)` header and its ok lines print again and
`write_run_script` rewrites. The cheap-looking fixes are not cheap: suppressing the lines needs a flag or
global threaded into `write_config_qfn` - the shared writer the FIRST config write also uses - for output
that prints twice, and the review verified the rewrite's semantics (the kept keys) as plausible as they stand.
The report's open question 3 covers the semantics; left as the review left it.

## N3 - nit: go-back skips two step-2 lines - FIXED (`6d51a7f08e`)

- saguaro.py `qfn_reask`: repeats the hip `par > 1` warning (byte-identical to step 2's, saguaro.py:12434-12437's
  text) and the `qfn_context_cost` line for the new answers, so going back says what step 2 said. The C18 YaRN
  step validation is not repeated, as the review notes it need not be (`choose_context`'s menu offers only valid
  steps; a `--context N` was validated at step 2).

## Checks and rules

- `serve/qfn_engine.py` untouched (this tree has no engines/qfn/serve/server.py nor
  tools/saguaro/extract_qfn_engine.py - the review verified the extract rule has nothing to bite on here); no
  fit model touched; no test weakened - the zero-case pin changed with the semantics the review asked for, and
  every previous test still passes unchanged.
- The plan's two test modules only, one at a time, CPU only (TMPDIR=scratch): 43 OK + 219 OK (skipped=1) after
  each commit; review_lint OK. No GPU, no engine, no nvidia-smi; relative paths only; scratch/ for temp and
  output; named-path commits, never `git add -A`; no attribution lines.
- REVIEW-RESULT.md in the worktree is the reviewer's replacement of the committed int-p3a review; it is left
  uncommitted for the manager (not a file this fix run wrote).

## GPU work left for the manager (none run here)

1. The real engine's `--plan` (p3-plan-at-load has not landed): confirm the verdict's field names against
   saguaro.py's readers (`need`/`have`/`shortfall`/`largest`, `suggestions.{max_g, max_context, pair_g,
   pair_context}`) - now load-bearing twice over: the offer needs the names, and F2's keep/go-back fallback is
   what a differently-shaped verdict gets until they are settled (the P2 planner's `to_json` differs).
2. The Qwen4 setup (`set_up_qwen4`) is not wired - outside this plan's text ("QFN config"); the manager decides.
3. The Mac QFN setup (`set_up_qfn_metal`) is not wired - same.
4. A real card run of a whole QFN setup end to end, once 1 lands.
5. Review item 5's second half: a card run of the REWRITTEN config loading with the pair's G and context - the
   CPU half (both test modules re-run) is done here; the card run is the manager's.