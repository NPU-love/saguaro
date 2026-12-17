# REPORT-p3-update-check - 1.4 P3 item 12: CTX-8 - plan every installed config with the NEW release before switching

PLAN-p3-update-check.md; ref: arch-next/SPEC-saguaro.md (CTX-8), arch-next/ARCH-saguaro.md (5.2b),
arch-next/DECISIONS.md (D-033), arch-next/DECISIONS-ken-p3.md (the 12-16 CHANGE), arch-next/P3-BREAKDOWN.md
(item 12), arch-next/PLAN-migration.md (item 12), ref/REPORT-p2-planner.md (the `--plan` format's origin).
Base: int-14a (`ec13d46d15`). Branch: `saguaro/q1-p3-update-check`. Unattended, one agent, no sub-agents.
**No GPU anywhere in this run**: no CUDA/HIP binary built or run, no engine, no nvidia-smi; the check is the
consumer side of a `--plan` verdict the engine side (p3-plan-at-load) adds, and every test drives `do_update`
against a throwaway git install with fake `--plan` scripts and a replaced cmake. The plan's own words: "off-card".

## 1. What the plan asked for, and what landed

| Ask | Landed |
|---|---|
| After the new engines build (before the update reports success), run each config's engine `--plan --settings-file <config> --json` (the format p3-plan-at-load adds) | `saguaro.py` `plan_verdict(exe, cfg_path)` (SG:4510) runs `<engine> --plan --settings-file <config> --json` and parses the JSON verdict off the engine's stdout; `do_update` calls it per config after the build and the aside fix-ups, before the run's summary (SG:4893). `_plan_json` (SG:4489) takes the whole stdout or the first JSON object carrying a `valid` key (an engine may say other things beside the verdict). |
| valid -> as today | `do_update`: `verdict.get("valid")` truthy falls through to the run's existing per-config completion and summary - nothing changes for a valid config. |
| invalid + terminal -> print the shortfall and offer (1) write the suggested valid context to the config (backup first), (2) set `"settings": {"force_config": true}`, (3) cancel: restore the previous checkout + engines + stamps, exit non-zero | `offer_invalid_plan` (SG:4628) shows the shortfall (`plan_shortfall_text`, SG:4476: need / have / short / largest term) and the three choices; (1) writes `suggestions.max_context` via `--max-context` (`set_arg`), (2) sets `settings.force_config = true`, (3) returns cancel. Both fixes back the config up first (`backup_config_before_fix`, SG:4621: `<config>.bak-<date>-pre-update-plan`, the migrations' rule). Cancel restores and returns 1 (below). |
| invalid + unattended (`--yes`, supervised, no tty) -> (3) without asking, plus `update_blocked{config, shortfall, choices}` in the log and in a state file the server shows under /health | `do_update` asks `unattended_start(a)` (SG:6933: `--yes`, a systemd unit, or no tty); unattended -> cancel without offering. The block is logged (`update_blocked: ...` warn line) and noted in `.saguaro-update-blocked.json` (`write_update_blocked_note`, SG:4604: `{config, shortfall, choices, time, why}`); `serve/server.py` `read_update_blocked` (SRV:11613) reads it and `LoadState.health` (SRV:11535; the field at SRV:11550) shows it as `update_blocked{config, shortfall, choices}` until a completed `--update` removes it. |
| Restore the previous checkout + engines + stamps on cancel; never leave the old release unable to start | The cancel reuses the failed build's own restore path: `restore_engine_prev` (SG:4534) and `restore_reader_prev` (SG:4585), extracted verbatim from `do_update`'s broken-build block so both share it - the engine from before with its runtime libraries and the build stamp (UPDATE_PREV_DIR's `stage_update_prev` copies), the picture reader from before, and the checkout back at the ref the run moved it from (`SAGUARO_UPDATE_FROM`, noted by the pre-reexec parent for the re-exec'd run). The run exits non-zero before the next config. |
| tools/test_update_check.py: the three branches, the restore leaves the old checkout + binaries + stamps untouched, the backup written before (1), the /health field | `tools/test_update_check.py` (new, 8 tests): the three branches on a fake install, the cancel's restore (engine + stamp + checkout untouched), choice (1)'s backup written before the config is rewritten, choice (2)'s force with its backup, a completed update clearing a stale note, an engine without the planner a spoken skip, and the /health field. |

The plan's three numbered steps are one commit each (below), the report last.

## 2. Files and commits

| Commit | Files | What |
|---|---|---|
| `295102321a` | `saguaro.py` | Step 1: the check itself - `plan_verdict` / `_plan_json` / `plan_shortfall_text`, the `UPDATE_BLOCKED_CHOICES` tuple, and `do_update` running the check per config after the build and before the summary; an engine that cannot answer (or does not in 120 s) is said and the update goes on as before. |
| `399ee60393` | `saguaro.py`, `serve/models.py`, `serve/server.py`, `.gitignore` | Step 2: the branches - `offer_invalid_plan`, `write_update_blocked_note`, `backup_config_before_fix`; `restore_engine_prev` / `restore_reader_aside` / `restore_reader_prev` extracted from the broken-build block (shared, same logic); the cancel path (restore + checkout back + non-zero exit); the `prev_ref` / `SAGUARO_UPDATE_FROM` plumbing for the re-exec'd run; a completed update clearing a stale note; `UPDATE_BLOCKED` in `serve/models.py`; `read_update_blocked` + `LoadState.health`'s `update_blocked` field in `serve/server.py`; `.gitignore` for the note. |
| `60f263465c` | `tools/test_update_check.py` | Step 3: the test module (8 tests). |
| this commit | `REPORT-p3-update-check.md` | Step 4: this report. |

`serve/qfn_engine.py` is untouched (nothing generated from it changed). The build rules are untouched (section 6,
BLD-3): `engine_stamp_verdict`, `stamp_clean_rebuild`, `refresh_engine` and `compile_engine` are as they were; the
check is inserted after the build, and the extracted restore helpers carry the broken-build block's logic verbatim.

## 3. The `--plan` verdict the check consumes

The engine side (p3-plan-at-load, item 1 - a dependency this tree does not carry yet; `src/mem/` is absent) adds
`--plan` to the engines. The contract this check codes against, from the plan ("valid, invalid with
need/have/largest term/suggestions") and REPORT-p2-planner's `to_json`:

- `{"valid": true, ...}` - the update goes on as before.
- `{"valid": false, "need": ..., "have": ..., "shortfall": ..., "largest": ..., "suggestions": {"max_context": N, ...}}`
  - the shortfall is shown and the three D-033 choices offered; `suggestions.max_context` (or `suggestions.context`,
    accepted as an alias) is what choice (1) writes. `shortfall` falls back to `plan_shortfall_text` when absent.

The check is the consumer side; the producer's exact field names are p3-plan-at-load's to fix (open question 1).
An engine from before the planner - the `strata-device` main exits 2 on an unknown argument before any device work
(`engines/qfn/src/core/device_main.cpp:38`) - answers no verdict, and the update goes on: a spoken skip, never a
refusal, and nothing here loads weights (the planner is pure arithmetic over the config and the machine's facts,
the `strata-plan` precedent).

## 4. The 12-16 CHANGE (over-allocated = flagged, stop only for physically-impossible)

DECISIONS-ken-p3.md's CHANGE (Ken 12-16) supersedes "refuse at load unless forced": 1.4 does NOT refuse a config
for over-allocated context (K/V at full context x conversations beyond what RAM/VRAM really backs) - it loads,
warns and flags it (`over_allocated`: the red bar segment, the Monitor notice, the load-time warning, /metrics,
/health). Refusal at load stays ONLY where the model physically cannot run (weights + the minimum working set do
not fit). The force flag is no longer needed for over-allocation.

The plan's MANAGER NOTE applies this to CTX-8: "treat over-allocation as 'flagged' (warning + the over_allocated
/health field), and keep a stop only for a model that physically cannot run."

**How this item honours it.** The update check stops on a `valid: false` verdict - that is the CTX-8 / D-033 flow
the plan specifies, and it is correct under the interface the CHANGE implies: the over-allocated-vs-physically-
impossible distinction is the planner's (p3-plan-at-load), so the planner returns `valid` (with its over-allocation
warning / `over_allocated` flag) for an over-allocated config and reserves `invalid` for a model that physically
cannot run. Under that interface an over-allocated config never reaches the update check's stop - it is flagged at
load and its `--plan` stays valid - and the update's stop fires only for the physically-impossible case, exactly as
the CHANGE asks. The fake `--plan` in the tests uses a plain valid/invalid (the format p3-plan-at-load finalises);
this item codes the consumer, not the distinction.

Two consequences the manager should confirm (open questions 1 and 2): the `--plan` verdict must reserve `invalid`
for the physically-impossible case (or carry a field this check keys on), else an over-allocated config would stop
the update against the CHANGE; and choice (2)'s `force_config` is kept because this brief still offers it (D-033),
though the CHANGE says the force flag may be dropped from P3 if a physical-fit refusal never needs an override.

## 5. Tests run and their results

CPU-only, the plan's named modules, run one at a time, `TMPDIR=scratch`, no GPU:

- **`tools.test_update_check`: 8 tests OK** (`python -m unittest tools.test_update_check -v`). The new module: the
  three branches (valid -> the update goes on and the engine was asked `--plan --settings-file <config> --json`;
  invalid + terminal -> the shortfall shown, the three choices offered, (1)/(2) fix with the backup kept first,
  (3) cancels; invalid + unattended via the real `unattended_start` with `--yes` -> the same without asking), the
  cancel's restore leaving the old checkout + the engine + the stamp untouched (`head_sha` back at the ref the run
  moved it from, `VERSION` back at 1.0.0, the stamp's `src` back at "old", the engine byte-identical), choice (1)'s
  backup written before the config is rewritten (the `.bak` holds the old `--max-context`, the config the new one),
  choice (2)'s `force_config` with its backup, a completed update clearing a stale note, an engine without the
  planner a spoken skip, and the /health field (`LoadState.health`'s `update_blocked{config, shortfall, choices}`
  over the note the stopped update wrote, absent when there is none). The engines are fake `--plan` scripts (the
  verdict file's JSON, exit 0 valid / 1 invalid like `mem-plan`); cmake is replaced; no GPU, no real compile.
- **`tools.test_update_cli`: 54 tests OK** (`python -m unittest tools.test_update_cli`) - the existing update test
  this item touches: `do_update`'s restore path is now shared with the cancel (`restore_engine_prev` /
  `restore_reader_prev`), and the check runs on every config (the fake install's engines are non-executable text
  files, so `plan_verdict` returns "cannot answer" and the update goes on - the existing tests' behaviour is
  unchanged). Re-run against the final code: 54 OK.

No other test module was run (the plan names none). The p2 planner's `mem_planner_test` / `mem-plan` are a
dependency's (p3-plan-at-load / P2), not this tree's.

## 6. Rules checked

- **CTX-8** (SPEC:43 - an update that makes a config invalid: `--update` checks each config against the NEW
  release's planner BEFORE switching; valid -> normal; invalid + terminal -> show the shortfall and offer (1) the
  suggested valid context, (2) `force_config: true`, (3) cancel and stay; invalid + unattended -> stop before
  switching, the old release keeps running, the log and /health name the choice; never silently shrink, never
  silently force, never leave the service down) - implemented as the three branches (section 1); the test pins each
  branch, the restore, the backup-before-(1) and the /health field. "Never leave the old release unable to start"
  is the cancel's restore: the engine + its libraries + the stamp + the reader + the checkout all go back through
  the failed build's own path.
- **D-033** (DECISIONS:47 - rv-Q4/P2 exit: the planner reports valid/invalid with numbers; `--update` checks each
  config BEFORE switching: valid -> normal; invalid + terminal -> offer the three; invalid + unattended -> stop
  before switching, the old release keeps running, log + /health name the choice) - the `update_blocked` log line
  and the `.saguaro-update-blocked.json` note -> `/health`'s `update_blocked{config, shortfall, choices}` name the
  choice; the unattended stop keeps the old release running (the restore puts it back).
- **BLD-3** (SPEC:272 - clean rebuild on any tree change; `--update` recomputes the tree stamp, a differing or
  missing one rebuilds from a CLEAN build dir, never incrementally) - **untouched**: `engine_stamp_verdict`,
  `stamp_clean_rebuild`, `refresh_engine` and `compile_engine` are as they were; the check is inserted after the
  build, and the extracted restore helpers carry the broken-build block's logic verbatim (including the H2 stamp
  rollback - a new stamp over the old engine, or the old over a new, would call the install up to date for ever).
- **The 12-16 CHANGE** (DECISIONS-ken-p3.md - over-allocated = flagged, stop only for physically-impossible) -
  honoured through the interface the check codes against (section 4); the confirmation the manager owes is open
  question 1.
- **The process rules**: worktree-only (relative paths; nothing outside the worktree read, listed or written;
  `scratch/` for temp files and command output); no GPU (no CUDA/HIP binary, no engine, no nvidia-smi); one commit
  per numbered step with named-path adds (no `git add -A`); no `git stash`; no sub-agents; no questions asked; the
  plan's named test modules run one at a time; no attribution lines; `serve/qfn_engine.py` untouched.

## 7. GPU tests owed to the manager

None owed to merge - this item is off-card by construction (the plan: "off-card"; the check consumes a `--plan`
verdict and drives `do_update` against a fake install). Listed for the record, in the order they fall due:

1. **The final check with p3-plan-at-load's real engine binary** (P3-BREAKDOWN item 12: "real one from
   p3-plan-at-load"): once the engines carry `--plan --settings-file <config> --json`, run `--update` on each host's
   production config against a build whose planner verdict differs, and confirm the branch taken (valid -> switch;
   invalid + terminal -> the offer; invalid + unattended -> the stop + the /health note). A card run per host.
2. **The over-allocation interface** (section 4 / open question 1): confirm p3-plan-at-load's `--plan` returns
   `valid` (with its `over_allocated` flag) for an over-allocated config and `invalid` only for a physically-
   impossible one, so the update's stop fires only for the latter (the 12-16 CHANGE).
3. **The Mac's live config** (REPORT-p2-planner open question 1 / P3-BREAKDOWN Q15): the Mac fixture is INVALID
   (2 x 1M, short 5.87 GiB) - if the live Mac config is 2 x 1M, the CTX-8 offer text goes to Ken (rv-Q4) before
   1.4.0 reaches the Mac. The manager confirms the live config's context first.

## 8. Open questions

1. **The `--plan` verdict's exact field names, and the over-allocation distinction.** This check codes against the
   plan's "valid, invalid with need/have/largest term/suggestions" and accepts `suggestions.max_context` (or
   `.context`) for choice (1) and `shortfall` (falling back to the computed text). p3-plan-at-load owns the
   producer's spelling; the manager should confirm the fields, and - per the 12-16 CHANGE - that `invalid` is
   reserved for the physically-impossible case (an over-allocated config stays `valid` + flagged, so it does not
   stop the update). If p3-plan-at-load instead returns `invalid` for over-allocation, the update would stop on it,
   against the CHANGE, and the verdict would need a field this check keys on (e.g. `over_allocated`) to flag-and-
   continue instead.
2. **Choice (2)'s `force_config`.** Kept because this brief (and D-033) still offers it. The 12-16 CHANGE says the
   force flag is no longer needed for over-allocation and "keep it only if a physical-fit refusal ever needs an
   override, else drop it from P3 (p3-force) - the manager adjusts the P3 briefs." If a physical-fit refusal never
   needs an override, choice (2) (and the `force_config` key) come out with p3-force; the cancel and the suggested-
   context fix are unaffected.
3. **Configs rebuilt before a blocked config in the same run.** A cancel restores the blocked config's engine +
   stamp + reader and the checkout, and stops the run before the next config - but configs already rebuilt earlier
   in the same run keep their new engines (the build dirs are not part of the checkout). The old release's checkout
   comes back, and the next `--update` re-checks and re-stamps them; the blocked config and the release the install
   runs are the ones the cancel restores. Stated here so the manager can weigh whether a blocked run should instead
   roll the whole run back (a larger change than the plan's "use that same restore path").
4. **The terminal's default choice.** The offer's default is (3) cancel (`ask(..., "3", ...)`) - the safe choice if
   the answer is empty or the terminal is dumb. The plan names the three choices but no default; cancel-and-stay is
   the one that never leaves the install half-updated.