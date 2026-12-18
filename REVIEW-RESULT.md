# REVIEW-RESULT.md - doc-p6-settings-guide review (read-only; this file is the only one written)

VERDICT: MERGE-WITH-NITS

Review of `git diff 3a4977c09b385f100e6e3a71b7340fd1a3312718..HEAD` (two commits, `54ff688d44` the doc and
`fff8cfcfe8` the report; two new files, +390/-0: `docs/SETTINGS-1.4.md` 297 lines and
`REPORT-doc-p6-settings-guide.md` 93 lines) against PLAN-doc-p6-settings-guide.md and
REPORT-doc-p6-settings-guide.md. The diff is docs-only: no code, no test, no generated file, no build file
moves. Working tree clean at review start. All work CPU-only, inside the worktree, relative paths only;
outputs under `scratch/` only. No GPU, no engine, no nvidia-smi. The plan names no test module (it is a docs
task) and names nothing to run, so no test module was run; `tools/review_lint.py` was run against this review
(OK). Every name and claim in the doc was re-checked against the code by grep (the findings below record what
held and the few imprecisions found).

## Verdict

**MERGE-WITH-NITS.** Every required plan item is carried (table below). The doc is accurate on every
substantive point I could check: the three-layer settings model and precedence (serve/server.py:11047
`{**svc.sampling_defaults, **svc.shared, **sampling}` - the request wins), `env = false` on all 79 schema
entries and none `env = true` (CFG-2), `force_config` config-file-only (config/settings.toml:80-85), the
whole class tree and the twelve capabilities (ref/SPEC-saguaro.md:254 CFG-5 and tuning/qfn.toml agree
line-for-line, incl. `nv.c61` cutting `fp16` at 1/64 rate - tuning/*.toml:37 and CFG-5 both carry it), the
seven-step resolve order (CFG-4, ref/SPEC-saguaro.md:253), the calibrate driver's CLI, seven families,
options, 3% keep-rule (`MIN_GAIN = 0.03`) and guardrails (tools/calibrate_driver/__init__.py, profile.py,
mm3_prefill.py:23-24), the 40-row migration table (one row per `replaces` entry, config/settings.toml
lines 171-708 - complete and one-for-one), the "since 1.3.2 / engines read only SAGUARO_*" layer
(serve/server.py:3683, serve/test_legacy_env_warn.py:2, tools/check_env_ban.py:20), the `migrate_env_names.py`
tool and the server's loud start line (serve/server.py:3657-3667), and all four start lines that do exist
(load table serve/mem_ledger.py:92 + serve/server.py:12355; deprecation note tools/settings_schema.py:443 +
serve/server.py:12737 + saguaro.py:15562; GLM env report src/program/generate.cpp:5909-5919 with exactly the
four named `kRanges`; arch defaults engines/qfn/src/program/generate.cpp:3876). The doc's two honest
"names not found" (the row-pick start line; the tuning ABI value) are both genuinely absent - verified:
nothing includes `include/saguaro/config/tuning_table_generated.hpp` and no engine code reads `var/tuning`,
and `tools/gen_tuning_table.py` mints no `tuning_abi` (it "waits", :133/:290) so `current_tuning_abi` returns
"pending". Feature-OFF behaviour is byte-identical by non-touch (the diff adds two files and changes no
runtime code). `serve/qfn_engine.py` 0-line diff. No test weakened (no test changed). No lock/thread/stdout
change (no code). No out-of-repo path or secret in the doc. The findings are nits: a few imprecise sentences
and cross-references, none affecting a user's ability to use the product or any shipped behaviour.

## Plan conformance

PLAN-doc-p6-settings-guide.md is one paragraph; its required items, each against its commit:

| # | Plan item | Status |
|---|-----------|--------|
| 1 | Write `docs/SETTINGS-1.4.md` | done - `54ff688d44`, 297 lines, the only non-report file in the diff |
| 2 | Doc: what a user sets where (settings.toml vs a model config vs a per-request field) | done - section a; verified against config/settings.toml (79 `env = false`, 0 `env = true`), the precedence at serve/server.py:11047, `force_config` at config/settings.toml:80-85, the self-check CLI at tools/settings_schema.py:471-474 |
| 3 | Doc: the capability classes and how an untested card gets its class's defaults | done - section b; the class tree, the twelve capabilities, `tuning_cut`/`arch_specific` and the resolve order all match ref/SPEC-saguaro.md:253-254 (CFG-4, CFG-5) and tuning/qfn.toml line-for-line; untested-card claim matches PLAT-2 (:243) |
| 4 | Doc: what the calibrate driver measures and writes | done - section c; CLI, seven families, options, the 3% keep-rule and the guardrails verified against tools/calibrate_driver/__init__.py:1-30, profile.py and mm3_prefill.py:23-24 (two nits, N1/N2, below) |
| 5 | Doc: how to read the startup line that says which tuning row was picked | done - answered with the truth: no such line exists in this tree (verified - nothing reads the compiled tuning table or the machine profile yet). Section d states this, lists the four start lines that do exist (all verified present), and lists the row-pick line under the doc's "Names not found" section, per the plan's own "check every name ... list any you could not find" instruction |
| 6 | Doc: a migration table from every 1.3.x `SAGUARO_*` env switch to its 1.4 home (or "removed: why") | done - section e; the `SAGUARO_*` layer is documented as staying environment (verified: every schema entry `env = false`, the 1.3.2 rename at serve/server.py:3683, the allowlist at config/env_reads_allow.txt), the complete per-switch table is pointed to in docs/SETTINGS.md, and the doc carries the 40-row old-flags/config-keys -> settings table (one row per `replaces` entry) plus the `migrate_env_names.py` tool and the server's start line. See the note under the table - this is the one judgment call |
| 7 | Check every name against the code (grep), list any that could not be found | done - the doc's "Names not found in the code" section lists two (the row-pick start line; the tuning ABI value); both verified genuinely absent from the tree |
| 8 | `REPORT-doc-p6-settings-guide.md` untracked | done with a disclosed deviation - the report is written and committed at `fff8cfcfe8` (force-add past the shared info/exclude), disclosed as the report's O1 following the house precedent (REPORT-int-p6a.md `638d0956e5`, REPORT-int-14b.md `edc1808e66`; the int-p6a review at `3a4977c09b` accepted the identical deviation) and the run brief's "until its report is committed"; the report exists and is complete |

No item is absent and none is a deferral of plan work. Two notes for the manager:

- **Item 6 is the one judgment call.** The plan's literal wording asks for a per-`SAGUARO_*`-switch table in
  this doc. The coder instead documented the layer (it stays env - the code carries no per-switch migration:
  every schema entry is `env = false`) and pointed to docs/SETTINGS.md, which already carries the complete
  per-switch table, rather than duplicating it or inventing a migration the code does not carry. I judge the
  item done in substance - section e answers "where did my 1.3.x switch go" for both layers (old flags/keys
  via the 40-row table; `SAGUARO_*` via the explanation + the SETTINGS.md pointer) - and the deviation is
  disclosed (report O3). A stricter reading that wants the per-switch table inside SETTINGS-1.4.md itself
  would call this a gap; I do not, because the table the plan imagines would be a redundant "still env" per
  row and the code carries no such migration. Flagging it so the manager can overrule.
- **Item 5's premise is false in this tree.** The plan asks how to read a start line that does not exist yet
  (the resolver and kernel registry are later items; nothing reads the tuning tables). The coder could not
  document a line that is not there and correctly did not invent one; the honest handling (state the absence,
  list what does exist, list it under "names not found") follows the plan's own grep-and-list instruction.

Rules checked: CFG-1, CFG-2, CFG-3, CFG-4, CFG-5, CFG-6, PLAT-2, OBS-4, ERR-12, D-024, S-16, CTX-7,
ARCH 4.1, ARCH 4.2, VER-6, R24 (checked against `ref/SPEC-saguaro.md`, which is present in this worktree -
the brief's `plans/arch-next/SPEC-saguaro.md` path is not; the ids are also as cited in-tree by
config/settings.toml, tuning/*.toml and tools/calibrate_driver/profile.py).

## Findings (by severity)

None blocking. Nothing in the diff is a correctness bug in shipped code, a weakened test, a behaviour change
with the feature off, a generated-file violation, a lock/thread/stdout hazard, an out-of-repo path or a
secret. The doc is accurate on every substantive claim; the findings are imprecise sentences and
cross-references a user is unlikely to be harmed by, listed so the doc can be tightened.

Nits:

- N1 - `docs/SETTINGS-1.4.md:141` (section c, "What it measures"): "the result goes into the config, and a
  setup again keeps it." The calibrate driver CLI writes the machine profile
  (`var/tuning/<device-key>.toml`, per the very next subsection "What it writes") and treats the model config
  as read-only input (tools/calibrate_driver.py reads `a.config`; it writes no model config). It is setup's
  calibration (setup.py:1045-1062 `calibrate_config`: "write them into the run config and remember them per
  PC and model in the settings file") that writes results into the run config. As written the sentence
  attributes setup's config-writing to the driver and could lead a user to expect the driver to modify their
  model config. Suggest: "the result goes into the machine profile; a setup calibration also writes it into
  the run config and keeps it across updates."
- N2 - `docs/SETTINGS-1.4.md:150-159` (section c, the profile "shape" example): shows `device = "..."` (a
  string) and omits `schema = 1`. The file the driver writes (tools/calibrate_driver/profile.py `render()`)
  has `schema = 1` and `device = { key = "...", name = "...", driver_major = ..., host_cpu = "..." }` (an
  inline table). The `made_by` and `[[row]]` parts of the example are accurate. A user hand-checking a
  profile's shape would see the `device` field's type wrong.
- N3 - `docs/SETTINGS-1.4.md:146-147` (section c): "The load reads it beside the compiled tuning table" is
  present tense, in tension with section d's "nothing reads them yet" (verified true). The sentence mirrors
  tools/calibrate_driver/profile.py:3-4's own header wording, and section d plus section b's blockquote
  (:116-118) make the resolver's lateness explicit, so a full read is not misled - but section c read alone
  states the profile is read at load today, which the code does not yet do.
- N4 - `docs/SETTINGS-1.4.md:286-287` ("Names not found"): cites "(ref/PLAN-migration.md P6 items 3 and 6)"
  for "the resolver and the kernel registry." Item 3 is the kernel registry (correct); item 6 is "Today's arch
  tables ... become rows; the exact-cc matching ... goes" - the row data, which this task's own plan header
  lists as landed ("P6 items 1, 2, 6, 7 landed") - not the resolver, which is not a numbered P6 item (it is
  implied by P6's exit criteria, ref/PLAN-migration.md:266-268). The cross-reference is imprecise; the
  substantive claim (nothing reads the tables yet) is verified true.
- N5 - report nits: REPORT-doc-p6-settings-guide.md:41 says the migration table has "38 rows, lines
  171-708"; config/settings.toml carries 40 `replaces` entries (lines 171-708) and the doc's table has 40
  rows - the table is complete and one-for-one correct, the report's count is off by two. And the report
  (:35) cites the deprecation-note call at "saguaro.py:15560"; it is at saguaro.py:15562 (the
  serve/server.py:12737 cite is correct). The doc itself cites no line number at either spot.

Observations (not findings):

- O1 - `docs/SETTINGS-1.4.md:86-87` (section b): "A root's parent is the backend generic (the resolve order
  ends there)." The parenthetical is loose: CFG-4's resolve order continues past the backend generic to the
  global generic (the doc's own step 7, :108). What ends at a root is the class tree (the `tuning_parent`
  chain), not the resolve order.
- O2 - `docs/SETTINGS-1.4.md:193-195` (section d, the GLM env-tuning bullet) cites
  `include/maya/platform/env_report.hpp` for the four names; the names themselves are the `kRanges` table at
  src/program/generate.cpp:5909-5913, passed to `env_report` at :5919 (env_report.hpp is the reporting
  mechanism and carries `GLM_PREFETCH_N` only as a comment example at :17). All four names are verified
  in-tree (also as `SAGUARO_GLM_*` in serve/env_switches.py:562/623/734/773) and the claim - the GLM engine
  prints its env tuning settings at start - is true (src/program/generate.cpp:5905-5921).
- O3 - the report discloses it was committed against the plan's "untracked" note (report O1), force-added
  past the shared info/exclude; the report cites `/data/llm/maya/.git/info/exclude:1747`, a path in the
  repo's shared git dir and outside this worktree. This is the house pattern (the int-p6a review at
  `3a4977c09b` recorded the same for `REVIEW-RESULT.md` at line 42), it is a disclosure of the commit method
  rather than a runtime dependency, and the report exists and is complete.
- O4 - the plan asked the coder to read "the CFG-7 completeness test"; the doc does not document CFG-7 (it is
  not among the plan's five required doc parts). tools/test_cfg7_completeness.py exists. Not a gap against
  the plan's required items.

## What I checked, beyond the plan's items

- **Diff scope.** `git diff --stat 3a4977c09b..HEAD`: two new files, +390/-0, both agent/doc files
  (`docs/SETTINGS-1.4.md`, `REPORT-doc-p6-settings-guide.md`). No code, test, generated or build file moves.
- **Feature OFF byte-identical.** Trivially true: the diff adds two files and changes no runtime code, so
  every path with the feature off (indeed every path at all) is byte-identical to the base.
- **Generated files.** `serve/qfn_engine.py` 0-line diff vs the base; the generated-file rule (edit
  `engines/qfn/serve/server.py` + run `tools/saguaro/extract_qfn_engine.py`) is honored by non-touch. The
  report correctly notes `engines/qfn/serve/server.py` does not exist in this tree (the deprecation note and
  load-table call sites live in `serve/server.py` and `saguaro.py`).
- **Locks/threads/stdout.** No new lock, no thread, no stdout/handler change anywhere in the diff (no code).
- **Tests really exercise the change.** The plan names no test module (docs task) and names nothing to run;
  none was run. No test was changed, so none was weakened. `tools/review_lint.py` run against this review:
  OK (verdict MERGE-WITH-NITS, a Plan conformance table with item rows and no bad row, a rules-checked line).
- **The migration table is complete.** 40 `replaces` entries in config/settings.toml (lines 171-708), 40
  rows in the doc's table, one-for-one (each old flag/config key mapped to the right settings key, e.g.
  `--draft` -> `drafter`, `--mcp-config`/`mcp_servers`/`mcpServers` -> `mcp_servers`,
  `thinking_budget`/`reasoning_budget_tokens` -> `thinking_budget`).
- **The class tree and capabilities.** tuning/qfn.toml's `[[class]]` ids/matches/parents/`arch_specific`/
  `tuning_cut` and the twelve `[class.capabilities]` keys match ref/SPEC-saguaro.md:254 (CFG-5) exactly -
  NVIDIA c60..c120, AMD gcn5/cdna/rdna2/3/35/4, apple7/8/9, x86 avx1..avx512vnni, arm neon/dotprod/i8mm;
  capabilities declared per class, never inherited; `nv.c61` cuts `fp16` (CFG-5's own 1/64-rate example).
- **The calibrate driver.** CLI (`<family> <config.json>`, `families`, `check <profile.toml>`), the seven
  families, the six options, the 3% keep-rule (`MIN_GAIN = 0.03` in strata/glm/qfn), the guardrails (exact
  tuning fields only - profile.py:59 "tiles, rows, threads, pipeline depth, worker count and the engine's own
  split/IO"; MM3's GEMM backend rejected because a different GEMM library can round, mm3_prefill.py:23-24;
  evidence per entry; validity by `tuning_abi` + `driver_major`, S-16/CFG-6) - all present as the doc says.
  The old `tools/calibrate*.py` / `qfn_calibrate.py` remain as thin shims (tools/calibrate.py:1).
- **The four start lines that exist.** Load table (serve/mem_ledger.py:92 `say_load_table`, called at
  serve/server.py:12355; OBS-4); deprecation note (tools/settings_schema.py:443, called at serve/server.py:
  12737 and saguaro.py:15562); GLM env report (src/program/generate.cpp:5909-5919, the four `kRanges` names);
  arch defaults (engines/qfn/src/program/generate.cpp:3876 `strata::core::apply_arch_defaults`). All present.
- **The two "names not found" are genuine.** No code includes `include/saguaro/config/tuning_table_generated.
  hpp` (only the header itself) and no engine/runtime code reads `var/tuning` (the `TuningTable` in
  src/prefill/hipblaslt_tuning.hpp:24 is hipBLASLt's own GEMM tuning, unrelated); `tools/gen_tuning_table.py`
  mints no `tuning_abi` (:133/:290 "waits"), so `current_tuning_abi` (tools/calibrate_driver/profile.py:253)
  returns "pending" - no comparable tuning ABI value exists yet.
- **Hygiene.** No out-of-repo path and no secret in the doc (scanned; the doc's links - SETTINGS.md,
  SETTINGS-TOML.md, TUNING.md, ../README.md - all resolve in-tree). The report's one out-of-worktree cite is
  the shared-git exclude path (O3, house pattern). Both commits single-author (Ken Sanislo), no
  Co-Authored-By/Claude-Session/Assisted-by lines (grep over the range: 0). `scratch/` used for every temp.

## House-rule compliance of this review

REVIEW-RESULT.md the only file written and committed (it is tracked from the base; staged by name, never
`git add -A`); no code edited; no GPU, no engine, no nvidia-smi; no path outside the worktree read, listed or
written; no test module run (the plan names none); `tools/review_lint.py` run against this review (OK); no
sub-agents; no questions asked; relative paths only; no cd, no cd .., no git stash, no pkill -f/pgrep -f, no
`git add -A`; no attribution lines.