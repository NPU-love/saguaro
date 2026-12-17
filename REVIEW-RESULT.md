# REVIEW-RESULT.md - doc-settings-toml review (read-only; this file is the only one written)

VERDICT: FIX-FIRST

Review of `git diff a8e63bb182ca30ac04c569d1a3a820324bd797f2..HEAD` (branch saguaro/q1-doc-settings-toml; two
commits on the base: the page 5d7180fdf2 and the report 3a404c8204; two new Markdown files, +193 lines, no code)
against PLAN-doc-settings-toml.md and REPORT-doc-settings-toml.md. Working tree clean. Docs-only change: no code,
no engine, no GPU. The plan names no test module and the coder ran none, correctly; the report's two read-only
CPU checks were re-run here, one at a time, both green (the validator on the three configs in the tree, exit 0;
gen_settings_doc --check, exit 0). No GPU: nothing in the diff touches GPU code; nothing run that touches a card -
no CUDA/HIP binary, no engine, no nvidia-smi. No path outside the worktree read, listed or written (the shared
info/exclude lives in the common git dir, outside it, and was not read; the report's exclude-line cites 1584/1585
are therefore taken on trust - the force-added commits exist). Command output went to scratch/ where needed.

## Verdict

**FIX-FIRST - on correctness, not on plan conformance.** Every plan clause is delivered (the table below: all
done; no required item missing or deferred; no test touched or weakened), and the page is otherwise a faithful,
well-sourced user page: the 20 settings check out one by one against config/settings.toml, the precedence model
matches the schema and the validator, the env ban holds (68/68 entries `env = false`), the generated-table and
deprecation claims are real, there are no em dashes, and the report's source table is line-accurate. But the page
states three things as present behaviour that this tree does not do (F1-F3 below), one of them - F2, where the
user's config lives - flatly wrong under any reading and contradicted by the product's own setup docs. The fix is
a short doc pass (a sentence or two each); after it the page can merge. If the manager rules that the page should
document the shipped schema/SPEC contract regardless of the tree's wiring state, F1 and F3 may be downgraded to
disclosed nits - the evidence and the counter-reading are given per finding - but F2 must be fixed in every
reading.

## Findings

### Blocking (correctness; fix before merge)

**F1 - "A start validates your `\"settings\"` block against the schema. An unknown or invalid key stops the load
and names the key and the rule it serves" (docs/SETTINGS-TOML.md:12-13) - no such caller exists in this tree.**
The only uses of tools/settings_schema.py at a start are the two deprecation-note lines (serve/server.py:211
import, :12737 call; saguaro.py:100 import, :15562 call). validate_config / resolve have no caller outside
tools/ (the validator itself, its tests, the doc generator). Nothing reads a config's `"settings"` block at
runtime at all: the `"settings"` hits in serve/ are the Models page's own dict (serve/model_api.py:112,
serve/models.py:1220) and saguaro.py's calibration store (:6201-6208). The schema itself discloses the gap:
"CFG-1: an unknown or invalid key stops the load - the stop is the caller's, P3" (config/settings.toml:60) - the
stop is not wired, and the page drops that disclosure. The report's source table (REPORT:35) cites
settings.toml:58-60 for this claim, but that line describes the validator tool and the caller's stop, not a
start-time validation. The self-check the page gives at :16-20 (`python3 tools/settings_schema.py <config.json>`)
is real and works (exit 0 here on the three configs); the claim that a start does the validating is not.
Counter-reading for the manager: CFG-1/ERR-12 are binding spec rules (ref/SPEC-saguaro.md:250, :183) and the page
could be read as documenting the contract; but the page states it as present behaviour ("A start validates"), the
report's OQ1 shows the coder applied exactly this scrutiny to the WARNING wording, and the fix (say the self-check
is today's enforcement point, or mark the stop as the schema's contract per P3) is one sentence.

**F2 - "The setup writes these configs and they live in `configs/`" (docs/SETTINGS-TOML.md:11-12) - wrong: the
setup writes saguaro-<model>.json beside saguaro.py.** tools/config_names.py is the one module every lister,
namer and lookup goes through, and it says "a setup writes saguaro-<model>.json beside saguaro.py" (:1-2);
saguaro.py lists the configs with ROOT.glob("saguaro-*.json") (saguaro.py:1080; configs() at :982-990 =
config_names.list_configs(ROOT)); the product's own setup doc says the same (docs/SETUP.md:213 "writes
`saguaro-<model>.json` and `run-saguaro-<model>.sh`", :268 "in the Saguaro folder"). The repo's `configs/` folder
is not where run configs live: its files (Inkling-2-Mini-UD-Q4_K_XL.json, Hy4-Flash-Maya-S-IQ2_S.json, ...) match
neither name family (GLOBS = saguaro-*/maya-*, tools/config_names.py:36), so neither the Models page nor
saguaro.py's configs() lists them; they are the repo's sample/fixture configs (e.g. the dev tool default in
tools/ik2_check.py:261). A user following the page looks in `configs/` and finds no run config. "The Models page
edits the same files" (:12) is true of the run configs (serve/models.py's save(), :1266-1272, writes them beside
saguaro.py) but inherits the wrong folder from this sentence. No reading makes "configs/" correct; fix in every
verdict.

**F3 - the over-allocation section (docs/SETTINGS-TOML.md:79-88) states as present behaviour mechanisms this tree
has not landed: the CTX-3 planner stop, force_config FORCED, and "memory pressure never refuses a request".**

- "At setup and at load the planner checks that the guarantee physically exists... A config that fails stops the
  load with the numbers... It also gives a suggested valid config" (:81-83): no CTX-3 planner exists in serve/ or
  tools/ (the only "planner" in saguaro.py is Ling's fit planner, :116), and the tree's own release gate says so
  in the present tense: "Neither the CTX-3 planner nor force_config is in this tree yet, so the step prints this
  skip line naming them... and the check is owed when they land" (tools/release_gate.py:1202-1204; the skip line
  at :1205-1211; the comment predates the base - commit f0e1298366 - and this docs-only diff does not change it).
- "force_config: true is the way past... The load runs shared and is labelled FORCED in the load line and in
  /metrics... a shortfall uses the pause and wait path and may stall" (:84-86): no runtime code reads
  force_config - the tree's only reader is the release gate's refusal to run such a config
  (tools/gate/run.py:147-149), whose docstring says the key "lands with P3" (:145) - and "saguaro_forced"
  appears nowhere in serve/, saguaro.py, setup.py or the engine's server (grep). The key exists in the schema
  (config/settings.toml:68-73) with its FORCED doc, but nothing acts on it.
- "While running, memory pressure never refuses a request" (:87): the QFN engine still carries the memory-refusal
  exceptions the SPEC marks removed - EngineOutOfVram / EngineOutOfRam with the very "the GPU had no free memory
  for this request (the engine goes on); try it again" message (serve/qfn_engine.py:350-391, raised at :372,
  :374, :389, :391; GpuBusy at :413) - against ref/SPEC-saguaro.md:179 (ERR-8 "(removed)") and :186-187 ("Removed:
  EngineOutOfVram, EngineOutOfRam and 'the GPU had no free memory ... try it again'... A test pins that no memory
  refusal exists"). A 503 on exhaustion is an error response to the request, not a wait.

What the section gets right and the tree backs: ContextTooLong exists (serve/qfn_engine.py:377) and the
RAM-is-tight start line is a real warning, print-only (:89-90; serve/server.py:11320-11337, with the
close-programs / smaller-quant suggestion). The report (REPORT:22-24, :64-66) presents CTX-3/CTX-7/never-refuse
as the page's claims sourced to the SPEC lines, and its OQ1 discloses that the literal "over-allocation WARNING"
string is not in the code - but nowhere discloses that the gate says the planner and force_config are not in the
tree yet, which is the fact a user page most needs. Counter-reading for the manager: the shipped schema itself
documents force_config's FORCED behaviour (config/settings.toml:73) and CTX-3/CTX-7 are binding spec rules, so
the page could be read as rendering the schema's contract (the p6 review passed that schema text). If the manager
accepts that reading for a user page mid-migration, F3's middle two bullets may ride as a disclosed note; but
"You get a WARNING. You never get a silent refusal" (:79) and "memory pressure never refuses a request" (:87) are
user-safety promises the tree does not keep today, and at minimum the page should say the CTX-3/force_config
behaviour is the schema's contract whose runtime lands per the migration plan, with the self-check and the
RAM-is-tight line as today's guards.

### Nits

N1 - REPORT:66 cites "ref/SPEC-saguaro.md:187 (ERR-8 removed)": the ERR-8 row is at ref/SPEC-saguaro.md:179;
:186-187 is the "Removed" note that follows the error table. The claim is supported by :179 plus :186-187; the
:187 cite alone is imprecise. Wording only.

N2 - docs/SETTINGS-TOML.md:39-40 "The family caps it: 8 for the Flash models, 32 for Qwen3.8-Flash-Next": the
schema names the three families capped at 8 - GLM-5.3-Flash, DeepSeek-V4.1-Flash, MiniMax-M3.1-Flash
(config/settings.toml:171; saguaro.py:3052-3061 PARALLEL_ENGINE_MAX: glm/deepseek/minimax 8, qfn/qwen4 32) - and
Ling-3.2-air has no fixed cap (the card's memory, saguaro.py:3049-3051). "8 for the Flash models" is loose, and
Qwen3.8-Flash-Next is itself a "Flash" model named next to it. Simplification; naming the three families would be
exact.

N3 - docs/SETTINGS-TOML.md:41 "gpus: ... as nvidia-smi numbers them": the schema says "as nvidia-smi (CUDA) / KFD
topology (HIP) numbers them" (config/settings.toml:181); the page drops the HIP half on a tree whose backend
choices include hip (config/settings.toml:185). Simplification; one clause would restore it.

## Plan conformance

The PLAN carries no numbered items and names no PLAN-UPDATE or RCA as binding (none exists in the tree; nothing
references this plan besides the report). Its clauses, one row each. The brief's SPEC path plans/arch-next/
SPEC-saguaro.md does not exist in this worktree; the spec is ref/SPEC-saguaro.md, as the report cites it.

| Item | Plan requirement | Status |
|---|---|---|
| P1 | Base p6-settings-complete; read config/settings.toml and ref/DECISIONS.md | done - 5d7180fdf2's parent is a8e63bb182 (verified); the report's table cites settings.toml line by line (28 rows, spot-checked, line-accurate) and DECISIONS D-001/D-019/D-038 (all exist: ref/DECISIONS.md:15, :33, :52) |
| P2 | Write docs/SETTINGS-TOML.md for users | done (5d7180fdf2) - 90 lines, the page the plan names |
| P3 | where the file lives | done (5d7180fdf2), with accuracy finding F2 - the schema's location is right (:9-10: config/settings.toml, read-only reference); the user-values location misstates the folder (the run configs live beside saguaro.py, not in configs/) |
| P4 | precedence (settings.toml vs config JSON vs env) | done (5d7180fdf2) - schema defaults (resolve/_merge, tools/settings_schema.py:340-383), the config block, a request's sampling fields winning (config/settings.toml:506), the old forms plus the one-line note (deprecation_note :443-453; wiring serve/server.py:12737, saguaro.py:15562), no key from env (68/68 entries env = false, zero env = true), force_config config-file only (config/settings.toml:73) - all verified against the code; the runtime-wiring caveat is F1/F3, not a plan miss (the plan asks the page to document this model) |
| P5 | the 20 settings people change most, one plain line each | done (5d7180fdf2) - exactly 20 bullets (docs/SETTINGS-TOML.md:37-64), every one checked against its schema entry, all accurate: max_context 32768 (:157), parallel 1-32 (:165-166), gpus [0] (:177), host 127.0.0.1 (:359), port 8080 (:369), api_key "" (:386), allow (:378), ram_budget_gib auto (:329), vram_reserve_mib auto (:339), idle_unload_s 0 (:310), session_saves on/evict/off (:300), drafting auto/measure/on/off (:213), reasoning_effort auto + 1-100 (:581-584), thinking_budget model/0 (:593), sampling (:501-506), open_browser (:402), turn_log (:492), aliases (:603), loop_guard (:466), force_config (:69) |
| P6 | how to find any other one | done (5d7180fdf2) - the generated table at docs/SETTINGS.md's end (:2844-2921, markers verified; --check exit 0 re-run here), the schema's per-key entries, the validator CLI (exit 0 re-run on the three configs), the deprecation line |
| P7 | what the over-allocation WARNING means (never a refusal) | done (5d7180fdf2), with accuracy finding F3 - the section exists and maps the manager's phrase to four behaviours (REPORT OQ1 discloses the literal string is not in the code); three of the four mechanisms are not landed in this tree (the gate says so, tools/release_gate.py:1202-1204) yet the page states them as present; only the RAM-is-tight warning (:89-90) and ContextTooLong's existence are tree-backed |
| P8 | Plain short sentences, no em dashes | done - no em dashes in the page (grep: zero matches); sentences short and plain throughout |
| P9 | REPORT lists each claim's source line in settings.toml | done (3a404c8204) - the 28-row table (REPORT:31-67); the settings.toml cites are line-accurate (all 20 settings' rows plus the header/field cites verified); non-settings.toml sources are marked with their file; citation nit N1 (SPEC:187 vs :179) |

No required item is missing or deferred by the coder; no test was changed from "answered" to "refused/fails" and
no assertion weakened (no test touched - the diff adds two Markdown files).

## Checks performed (file:line)

- The page's 20 settings: each bullet against its [settings.name] entry (the P5 row's cites) - all accurate,
  including the sentinel defaults (ram_budget_gib/vram_reserve_mib "auto", thinking_budget "model") and the
  DeepSeek budget 1-100 union on reasoning_effort (config/settings.toml:581-583).
- The precedence bullets: resolve/_merge (tools/settings_schema.py:340-383) matches "a table merges over its
  fields' defaults"; the request-wins claim is the schema's own sampling doc (config/settings.toml:506); the old
  forms - --port, --gpu, --context and gpu, port, sampling - all appear in the entries' replaces lists
  (config/settings.toml:371, :179, :159, :371, :371, :504) and deprecation_note is message-only, one line, None
  when nothing is in use (tools/settings_schema.py:443-453; wiring serve/server.py:12737-12738 with the
  --parent-pipe flags=False, saguaro.py:15562-15563 after the re-exec guard); the env ban: 68 entries, 68
  `env = false`, zero `env = true` (grep); force_config config-file-only is the schema's doc (:73) and CTX-7
  (ref/SPEC-saguaro.md:42).
- The generated-table claims: docs/SETTINGS.md's marked section (:2844-2921) is what the schema gives
  (tools/gen_settings_doc.py --check exit 0, re-run here); the hand-written SAGUARO_* table above it is untouched
  (0 deleted lines in the diff) and the page links to it as the engine's older layer (:31), as the report's OQ3
  says.
- The over-allocation section's tree-backed parts: warn_tight_ram (serve/server.py:11320-11337) prints the
  RAM-is-tight WARNING with the close-programs / smaller-quant suggestion and refuses nothing; ContextTooLong
  exists (serve/qfn_engine.py:377). The unwired parts are F3.
- The report's two checks re-run, one at a time, CPU-only, with the venv Python: tools/settings_schema.py on the
  three configs in the tree - exit 0; tools/gen_settings_doc.py --check - exit 0. Both match the report. The plan
  names no test module; none was run (correctly - the report says so, REPORT:4-5, :71).
- Feature OFF / byte-identical paths: N/A - the diff adds two Markdown files; there is no code path to change
  (diff stat: docs/SETTINGS-TOML.md +90, REPORT-doc-settings-toml.md +103; serve/qfn_engine.py 0-line diff,
  untouched; no other file touched).
- Locks / threads / stdout: N/A - no code; the only stdout behaviour the page describes is existing (the
  deprecation note, warn_tight_ram).
- Tests really exercise the change: none exist for a docs page and the plan names none; the report's two
  read-only checks (re-run, green) back the page's tool claims. The validator CLI and the generator's --check
  were verified directly here.
- Paths / secrets: the diff's added lines scanned - no absolute path outside the repo, no secret (the page's
  paths are all repo-relative: config/settings.toml, configs/, docs/SETTINGS.md, tools/settings_schema.py;
  /metrics is an endpoint). The page's one misleading path, configs/, is the F2 finding.
- spec.lock: nothing owed - no test file touched, no @rule tag added.
- Commit hygiene: two commits, one file each, named paths (5d7180fdf2 docs/SETTINGS-TOML.md; 3a404c8204
  REPORT-doc-settings-toml.md); the tree is clean; no Co-Authored-By / Claude-Session / Assisted-by lines in
  either message (scanned); the report was force-added past the shared info/exclude (its line cites 1584/1585 are
  outside the worktree - the common git dir - and were not read here; the commits' existence shows the force-add
  worked).

## GPU tests left to the manager

None owed by this diff: two new Markdown files, no GPU code, no engine, no build, no card-side behaviour. Nothing
run here touches a GPU: no CUDA/HIP test binary, no engine, no nvidia-smi; the only runs were the two read-only
CPU checks above. What the box owes beyond that is the manager's usual full-tree pass. Note for it: F1/F3's
unwired mechanisms (a settings-block reader at start, the CTX-3 planner, force_config, the ERR-8 memory-refusal
removal) are the migration's owed items - the release gate already skips the impossible-config check for their
absence (tools/release_gate.py:1205-1211) and the gate's own check reads force_config ahead of its landing
(tools/gate/run.py:145-149) - and when they land, this page's F1/F3 claims become true as written and those
findings close without a doc change (F2 is wrong today regardless and needs the doc fix either way).

Rules checked: CFG-1, CFG-2, CTX-1, CTX-2, CTX-3, CTX-7, ERR-8, ERR-12, VER-6/R24 (the page's claims traced to
each: CFG-1/ERR-12 the validation claim - F1; CFG-2 the env = false claim - verified; CTX-1/CTX-2 the
ContextTooLong and never-refuse claims; CTX-3/CTX-7 the planner and force_config claims - F3; ERR-8 the
memory-refusal removal against the tree - F3; VER-6/R24 this conformance review - no test weakened, every plan
clause mapped above)