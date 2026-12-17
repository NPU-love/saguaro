# REPORT-p3-setup-validity - 1.4 P3 item 1 (setup half): setup checks the config with the engine's --plan and offers the fix

Base: `int-p3a` (manager 12-16), branch `saguaro/q1-p3-setup-validity`. CPU only - no GPU, no engine build, no
`nvidia-smi`. Every command below ran inside this worktree with relative paths; temp files and logs under `scratch/`.

## What the plan asked for, and what landed

The setup now asks the engine it just built whether the config it just wrote fits this machine, and offers the fix
when it does not. Nothing is refused for an over-allocated context (Ken 12-16's CHANGE, `ref/DECISIONS-ken-p3.md`).

### Step 1 - the check and the offer (commit `5c37aa8422`)

`saguaro.py`, beside the CTX-8 helpers `--update` already uses (`plan_verdict`, `_plan_json`,
`plan_shortfall_text`):

| what | where | what it does |
| --- | --- | --- |
| `SETUP_PLAN_CHOICES` | saguaro.py:4696 | the three choices the offer shows, printed before the question exactly as `UPDATE_BLOCKED_CHOICES` does |
| `plan_suggestion_lines` | saguaro.py:4704 | CTX-3's three suggestions as lines: largest G at this context, largest context at this G, nearest pair |
| `_plan_pos` | saguaro.py:4722 | a suggestion's positive value or `None` - a `0` is the planner saying "none", never a size |
| `plan_nearest_pair` | saguaro.py:4729 | the nearest valid `(answers at once, context)`: the pair when offered, else the largest G at this context, else the largest context at this G; `None` when the planner offers no size at all |
| `config_context_parallel` | saguaro.py:4745 | `(context, answers at once)` read back from a written config (`--max-context`, `"parallel"`, 1 when absent) |
| `config_is_forced` | saguaro.py:4761 | whether the config already carries `"settings": {"force_config": true}` (CTX-7) |
| `setup_plan_keep_said` | saguaro.py:4769 | the line for a config kept as it is: it loads, the load line warns, `/metrics` and `/health` carry it, the Monitor page shows it |
| `setup_plan_check` | saguaro.py:4790 | the check itself: run `--plan`, valid / no planner -> as today; invalid -> numbers, suggestions, the offer |
| `QFN_CONTEXT_INTRO` | saguaro.py:820 | step 2's context question's words hoisted to one place, so the "go back" question is the same question |

`setup_plan_check(a, cfg_path, exe, shown, reask, rewrite)` runs `exe --plan --settings-file <config> --json`
through the existing `plan_verdict` (the p3-plan-at-load format, the same one `--update`'s CTX-8 check reads) and:

- **valid** -> `[ok] <config>: the planner says this config fits this machine`, nothing written;
- **no planner to ask** (an engine from before `--plan`, one that cannot be run, one not built) -> one spoken line,
  the setup goes on as it did. An engine without `--plan` exits "unknown argument" before any device work (the
  strata-device main's rule), so this is the everyday case until p3-plan-at-load lands;
- **already forced** -> spoken, left alone: the shortfall is known and accepted;
- **invalid** -> the need against the have (`plan_shortfall_text`) and the planner's three suggestions, then:
  1. write the nearest valid pair - the setup's own writer re-runs, so `--max-context`, `--kv-resident` and the
     YaRN args all follow it (a patch of one flag would leave the config incoherent);
  2. keep this config as it is - written exactly as it was, and **no `force_config`**;
  3. go back - the context and the answers-at-once questions again, the new config checked again. Going back to the
     same pair keeps it, so `--context N` on the command line can never loop.
- **unattended** (`--yes`, no terminal, a systemd unit - `unattended_start`) -> choice 1, nobody is asked;
- **the planner offers no size at all** -> the one refusal: `fail(...)` with the numbers, "a PC with more RAM /
  VRAM, a smaller quant, or another model". That is PLAT-5's "refuse only what physically cannot run", and it is
  the only refusal the setup adds.

Wired into `set_up_qfn` at saguaro.py:12474, right after `write_config_qfn` (step 9) and before the drafting
question, so a rewrite cannot lose the `keep_drafting` change that follows it.

### Step 2 - the engine not built yet (commit `f84569134e`)

`setup_plan_engine_ready(exe, cfg_path)` (saguaro.py:4776) is the guard, on its own: an engine that is not there at
the check point is a spoken skip that **says where the planner runs** - after the build, setup step 9 - and never a
refusal.

**Where the check runs, and why.** The fit tools (`qfn_fit.plan`, and `qwen4_fit` for the Qwen4 family) choose
`--max-context` and the answers at once in **step 2** of the setup. At that point no engine is built yet (the build
is **step 4**) and no config exists - and the planner reads a config (`--settings-file <config>`). So the check runs
after the build step and the config write: **step 9**, the first point in the setup where both the engine and the
config it reads are there. In `set_up_qfn` the engine is always built by then (step 4 `fail()`s without it), so the
guard is for any other caller and for the day a setup can write a config before it builds.

### Step 3 - the test (commit `ffeba5b4f4`, then `6c2a238149`)

`tools/test_setup_plan.py`, 40 tests, against a **fake `--plan`** (P3-BREAKDOWN's "test with a fake `--plan`"): a
script the test writes and `chmod +x`s, which reads the config the setup wrote and answers the verdict a box with a
fixed room for K/V (262144 tokens) would give - valid at or under it, invalid past it with CTX-3's three suggestions,
and no suggestions at all in `FAKE_PLAN_MODE=none`.

| case (the plan's list) | test |
| --- | --- |
| valid | `test_a_valid_config_is_left_alone` |
| invalid + `--yes` | `test_an_invalid_config_at_yes_takes_the_nearest_pair` |
| invalid + force -> **invalid + keep** (see below) | `test_an_invalid_config_kept_is_written_as_it_was_and_forces_nothing` |
| no engine yet | `test_no_engine_yet_says_where_the_planner_runs` |
| go back | `test_go_back_asks_again_and_the_new_config_is_checked`, `test_go_back_to_the_same_config_keeps_it` |
| no `--plan` in the engine | `test_an_engine_with_no_plan_goes_on_as_before` |
| already forced | `test_a_config_already_forced_is_left_alone` |
| the one refusal | `test_a_model_that_cannot_run_at_any_size_is_refused` |
| the verdict's own reading | `test_the_room_a_config_asks_for_is_read_back`, `test_the_suggestions_are_the_planners_own_three`, `test_the_nearest_pair_follows_the_planner` |
| the setup's own flow | `SetupRunsIt.test_the_setup_checks_the_config_it_just_wrote`, `SetupRunsIt.test_at_yes_an_over_allocated_config_is_written_at_the_pairs_size` |

The last two run `set_up_qfn` end to end (its steps 3-8 stepped around, as `tools/test_setup_qfn.py`'s `SetupFlow`
does) with the fake engine at `build/qfn/saguaro-qfn`, and check the config the setup really wrote: `--max-context`
and `--kv-resident` both following the rewritten pair, `--yarn-orig-ctx` still there, no duplicated flag.

## The one place this departs from the plan's text, and why

The plan's step 1 says the user "may also keep it with `force_config: true`", and its step 3 lists an
"invalid + force" case. **Ken 12-16's MANAGER NOTE overrides that text**, and `ref/DECISIONS-ken-p3.md` says the
force flag "is no longer needed for over-allocation; keep it only if a physical-fit refusal ever needs an override,
else drop it from P3 (p3-force)". So:

- an over-allocated config is **never refused** here or at load;
- "keep" (choice 2) accepts the user's config **exactly as it is** and writes **no `force_config`** - the test
  asserts the file is byte-identical afterwards and carries no such key;
- the force flag is still **read**: a config that already carries `"settings": {"force_config": true}` is left alone
  and its shortfall is called known and accepted;
- whether a physical-fit refusal ever needs an override is p3-force's decision, not this job's.

If the manager would rather the setup wrote `force_config` on "keep" anyway, it is one line in
`setup_plan_check`'s answer == "2" branch (the CTX-8 path at saguaro.py:4664 already does exactly that).

## Files

- `saguaro.py` - the helpers above, `QFN_CONTEXT_INTRO`, and the call in `set_up_qfn`.
- `tools/test_setup_plan.py` - new, 40 tests.

Nothing else. `serve/qfn_engine.py` untouched (0 lines), and there is no `engines/qfn/serve/server.py` or
`tools/saguaro/extract_qfn_engine.py` in this tree - `serve/qfn_engine.py` is the source here (3b064de7d9).
The Python fit models (`tools/qfn_fit.py`, `tools/qwen4_fit.py`) are untouched, as the plan says (P11 deletes them).

## Tests run (only the two modules the plan names, one at a time)

```
TMPDIR=scratch python -m unittest tools.test_setup_plan     -> Ran 40 tests ... OK
TMPDIR=scratch python -m unittest tools.test_setup_qfn      -> Ran 219 tests ... OK (skipped=1)
TMPDIR=scratch python tools/review_lint.py                  -> OK
```

`tools.test_setup_qfn` was run before and after every change: 219 OK throughout. The existing `SetupFlow` tests
still pass with the check in place - their engine is an empty, non-executable file, so `plan_verdict` gets a
`PermissionError` and the setup goes on as before, which is the intended "no planner to ask" path.

## GPU work left for the manager

None of this job's own work needs a card: `--plan` is pure arithmetic over the config and the machine's facts (the
strata-plan precedent), and every test here is off-card. What is owed:

1. **The real engine's `--plan`.** p3-plan-at-load has not landed in this tree (`engines/qfn` has no `--plan`), so
   the check has only ever met a fake. Once it lands, run one QFN setup on a real box and confirm the real verdict's
   field names are the ones read here: `valid`, `need` / `have` / `shortfall` / `largest` (through
   `plan_shortfall_text`) and `suggestions.{max_g, max_context, pair_g, pair_context}`. Note the P2 planner's own
   `to_json` (runtime/mem/include/saguaro/mem/planner.hpp:594) spells the numbers `need_bytes` / `have_bytes` /
   `shortfall_bytes` and has no `need` / `have` / `shortfall` - if the engine emits that form, `plan_shortfall_text`
   prints its fallback ("the planner's verdict is invalid") and `plan_nearest_pair` still works (it reads only
   `suggestions`). One place to reconcile, and it is the engine side's call.
2. **The Qwen4 setup** (`set_up_qwen4`, saguaro.py:13023) writes a QFN-engine config too and is **not wired** -
   see open question 1.
3. **The Mac QFN setup** (`set_up_qfn_metal`) is **not wired** - see open question 2.
4. A real card run of a whole QFN setup end to end, once 1 lands (the setup's own steps, not this check).

## Open questions

1. **Qwen4's setup is not wired.** `set_up_qwen4` writes a QFN config and `qwen4_fit` chooses its context, so it is
   the obvious second caller - one `setup_plan_check(...)` after `write_config_qwen4`. It is left out because the
   plan says to run only `tools.test_setup_qfn` and the new test, and **no test in the tree runs `set_up_qwen4`
   end to end** (`tools/test_setup_qwen4.py` covers `set_up_qwen4_mac` only), so wiring it would add uncovered code
   I was not allowed to verify. The Mac path (`set_up_qfn_metal`) has the same shape - its config writer is inline,
   and its rewrite would be a `--max-context` patch, which is safe there because that writer writes no
   `--kv-resident` and no YaRN args.
2. **`--parallel` in the suggestion.** The planner's `pair_g` is the number of conversations; the setup maps it to
   the config's `"parallel"` key. On a one-card layout `write_config_qfn` forces lean slots and `qfn_parallel_slot_check`
   may then refuse a context whose K/V outgrows the slot budget - a refusal that predates this job and is unchanged.
3. **The rewrite re-runs `write_config_qfn`,** so its `old` is the config the setup has just written rather than the
   user's previous one. Checked: no duplicated flag, the same key set, and the "kept from the config before" lines
   (host, api_key, cors_origins, mcp_servers, `--ple-io`, the env) are all values the first write took from `old` or
   from `a` anyway. A re-setup over an existing config behaves the same way today.
4. **The verdict's field names** - see GPU item 1.
5. **`--check` does not run the planner.** `qfn_check_line` reports what the setup would write; it has no config to
   check, so it is untouched.

## Rules checked

- **CTX-3's setup clause** ("Setup offers the suggestion (`--yes` accepts it)"): the setup runs the engine's `--plan`
  on the config, shows need vs have and the suggestions, offers the nearest valid pair, and `--yes` takes it.
  Suggestion = lower G, lower context, or both, as CTX-3 names them (`plan_nearest_pair` tries the pair, then the
  largest G at this context, then the largest context at this G).
- **CTX-3's "An invalid config is rejected with the numbers"** - honoured with Ken 12-16's CHANGE over it: rejected
  nowhere for over-allocation. The numbers are shown (need / have / short / largest term) and the config loads.
- **CTX-7** (`force_config`, config-file only, never env, never the command line): read, never written by this job;
  a config that carries it is left alone. The plan's "invalid + force" case became "invalid + keep" for the reason
  above.
- **PLAT-5** ("Refuse only what physically cannot run; otherwise warn, suggest, confirm"): the setup warns, suggests
  and confirms; the only refusal is the planner offering no size at all.
- **Support-everyone-viable**: a box that can run the model at some size is never refused - the offer always names a
  size when the planner has one, and "keep" accepts the user's own.
- **Ken 12-16's CHANGE** (`ref/DECISIONS-ken-p3.md`): over-allocated context is never refused at load or in setup;
  setup offers a fitting value and accepts the user's; the force flag is not written for over-allocation.
- **The brief**: no GPU, no engine, no `nvidia-smi`; only relative paths, nothing outside the worktree; `scratch/`
  for temp files; the plan's two test modules and nothing else, one at a time; `serve/qfn_engine.py` untouched;
  no sub-agents; no questions asked; no `cd`, no `git stash`, no `pkill -f` / `pgrep -f`; a named-path commit after
  each numbered step, never `git add -A`; no Co-Authored-By / Claude-Session / Assisted-by lines.

## Commits

| commit | step |
| --- | --- |
| `5c37aa8422` | 1 - the check and the offer, wired into `set_up_qfn` |
| `f84569134e` | 2 - `setup_plan_engine_ready`, the engine-not-built skip that says where |
| `ffeba5b4f4` | 3 - `tools/test_setup_plan.py`, 40 tests |
| `6c2a238149` | 3 - the three choices shown before the question, pinned in the test |