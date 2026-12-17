# FIX-REPORT.md - the REVIEW-RESULT.md fixes (docs only)

Address of REVIEW-RESULT.md (verdict FIX-FIRST) against branch saguaro/q1-doc-settings-toml. Every finding is fixed;
none is declined. One commit per fix, named paths, no `git add -A`. Docs only: no code, no engine, no GPU. The plan
(PLAN-doc-settings-toml.md) names no test module, so none was run; the report's two read-only CPU checks were re-run
after the fixes (below), one at a time, both green.

## F1 - the start-time validation claim (docs/SETTINGS-TOML.md:12-13) - FIXED

Finding: the page said "A start validates your `"settings"` block against the schema. An unknown or invalid key stops
the load and names the key and the rule it serves", but no such caller exists: `tools/settings_schema.py` is wired at a
start only for the two deprecation notes (serve/server.py:12737, saguaro.py:15562), and the schema itself discloses
"the stop is the caller's, P3" (config/settings.toml:60).

Change (commit fe66287108): the sentence is replaced with the disclosure the review asked for, in both of its forms:
the unknown/invalid-key stop is the schema's contract (rule CFG-1, error ERR-12; the stop is the caller's, P3), the
start does not run the check yet, and today the enforcement point is the self-check (`python3
tools/settings_schema.py <config.json>`), which the page keeps and which is real. I did not take the manager's
possible downgrade of F1 to a disclosed nit: the review's own reading is that the page stated this as present
behaviour, and the contract wording costs one sentence and is true under every reading.

## F2 - the configs/ location (docs/SETTINGS-TOML.md:11-12) - FIXED

Finding: "The setup writes these configs and they live in `configs/`" is wrong under any reading: the setup writes
`saguaro-<model>.json` beside `saguaro.py`, in the Saguaro folder (tools/config_names.py:1-2; saguaro.py:1080 listing
via `config_names.list_configs`; docs/SETUP.md:213 and :268), and the repo's `configs/` folder holds sample/fixture
configs matching neither name family (GLOBS `saguaro-*`/`maya-*`, tools/config_names.py:36) that no lister shows.

Change (commit 1792895d74): the page now says the setup writes the configs as `saguaro-<model>.json` beside
`saguaro.py`, in the Saguaro folder; the Models-page-edits-the-same-files claim stays (serve/models.py `save()` writes
the run configs beside `saguaro.py`); and one new sentence says the repo's `configs/` folder holds sample configs, not
the user's run configs, so a user does not look there and find nothing.

## F3 - the over-allocation section's unlanded mechanisms (docs/SETTINGS-TOML.md:79-90) - FIXED

Finding: the section stated as present behaviour three mechanisms this tree has not landed: the CTX-3 planner stop,
`force_config` FORCED in the load line and `/metrics`, and "memory pressure never refuses a request". The tree's own
release gate says "Neither the CTX-3 planner nor force_config is in this tree yet" and prints a skip line naming them
(tools/release_gate.py:1202-1211, predating the base, f0e1298366); the only `force_config` reader is the gate's
refusal, whose docstring says the key "lands with P3" (tools/gate/run.py:145-149); `saguaro_forced` appears nowhere in
serve/, saguaro.py, setup.py or the engine; and the engine still carries the memory-refusal 503 paths the SPEC marks
removed (EngineOutOfVram/EngineOutOfRam serve/qfn_engine.py:350-391, GpuBusy :413, vs ref/SPEC-saguaro.md:179 and
:186-187).

Change (commit a60afa79a4): the section now frames the CTX-3 planner, `force_config` and the never-refuse rule as the
schema's contract (rules CTX-3, CTX-7, CTX-1, CTX-2, ERR-8, ERR-12) whose runtime lands with the migration, exactly as
the review's minimum fix asks. It names today's guards: the self-check and the start's `RAM is tight` line (the real
`warn_tight_ram`, serve/server.py:11320-11337). Per bullet: the planner bullet says the planner is not in the current
build yet and the stop is owed when it lands; the `force_config` bullet says no runtime code acts on the key yet and
the release gate already refuses such a config; the memory-pressure bullet keeps ContextTooLong as the one size refusal
that exists today (serve/qfn_engine.py:377) and discloses that the current engine still answers a VRAM or RAM
exhaustion with a 503 "try it again", the removal being an owed migration item (ERR-8). The intro keeps the plan's
"never a refusal" concept as the promise, then states what works today. As with F1, I did not rely on the possible
downgrade: the disclosure is in the page itself.

## N1 - the report's ERR-8 cite (REPORT-doc-settings-toml.md:66) - FIXED

Finding: the source table cited "ref/SPEC-saguaro.md:187 (ERR-8 removed)"; the ERR-8 row is at :179 and :186-187 is
the "Removed" note that follows the error table, so the :187 cite alone is imprecise.

Change (commit bff2cf22e8): the cite now reads ":179 with :186-187 (the ERR-8 row and the Removed note)". Verified by
grep: ref/SPEC-saguaro.md:179 is the ERR-8 row, :186-187 the Removed note. Wording only; the claim is unchanged.

## N2 - the loose Flash-family cap (docs/SETTINGS-TOML.md:39-40) - FIXED

Finding: "The family caps it: 8 for the Flash models, 32 for Qwen3.8-Flash-Next" is loose: the schema names three
families capped at 8 (GLM-5.3-Flash, DeepSeek-V4.1-Flash, MiniMax-M3.1-Flash, config/settings.toml:171;
saguaro.py:3052-3061 PARALLEL_ENGINE_MAX), Ling-3.2-air has no fixed cap, and Qwen3.8-Flash-Next is itself a "Flash"
model named next to them.

Change (commit 9fa0206daa): the bullet now reads "GLM-5.3-Flash, DeepSeek-V4.1-Flash and MiniMax-M3.1-Flash at most
8; Qwen3.8-Flash-Next up to 32", matching the schema's own doc.

## N3 - the dropped HIP half (docs/SETTINGS-TOML.md:41) - FIXED

Finding: "gpus: ... as nvidia-smi numbers them" drops the schema's "KFD topology (HIP)" half (config/settings.toml:181)
on a tree whose backend choices include `hip` (config/settings.toml:185).

Change (commit 1f1674401c): the bullet now reads "as nvidia-smi (CUDA) or the KFD topology (HIP) numbers them".

## Checks run (CPU-only, one at a time, output under scratch/)

- `tools/settings_schema.py` on the three configs in the tree (configs/Inkling-2-Mini-UD-Q4_K_XL.json,
  configs/Inkling-2-Mini-UD-Q4_K_XL.1card.json, configs/Hy4-Flash-Maya-S-IQ2_S.json): exit 0, no output (scratch/check_validator.txt).
- `tools/gen_settings_doc.py --check`: exit 0 (scratch/check_gendoc.txt). The generated table at docs/SETTINGS.md's
  end stays in sync with the schema; the fixes touch only prose in docs/SETTINGS-TOML.md and one cite in the report.

No test module was run: the plan names none (as the review confirms, correctly). No em dashes in the page (grep: zero
matches); the page keeps its plain short-sentence style.

## GPU tests left to the manager

None owed by this change: docs only, no GPU code, no engine, no build, no card-side behaviour. Nothing run here
touches a GPU: no CUDA/HIP test binary, no engine, no nvidia-smi. For the manager's awareness (as the review notes),
the mechanisms the page now discloses as contract are the migration's owed items: a settings-block reader at start
(F1), the CTX-3 planner and force_config runtime (F3, the release gate skips the impossible-config check for their
absence, tools/release_gate.py:1205-1211, and tools/gate/run.py:145-149 reads force_config ahead of its landing), and
the ERR-8 memory-refusal removal from the engine. When they land, the page's contract descriptions become true as
written and no further doc change is owed for them.

## Note on REPORT-doc-settings-toml.md

That report is the original run's record; it is left as written except for the N1 cite fix. Its description of the
page ("the `configs/` the setup writes", "the load-time validation", "memory pressure never refuses") reflects the
pre-fix page. This FIX-REPORT.md is the record of the current, fixed state.

## Operational rules

Docs only; one commit per fix with named paths (never `git add -A`); no `git stash`, no `pkill`/`pgrep`, no `cd ..`;
relative paths only; no path outside the worktree read, listed or written; temp files and check output under
scratch/; no sub-agents; no questions asked; serve/qfn_engine.py untouched (never edited by hand); no
Co-Authored-By / Claude-Session / Assisted-by lines.