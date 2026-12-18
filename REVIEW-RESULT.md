# REVIEW-RESULT.md - p6-live-config-migrate review (read-only; this file is the only one written)

VERDICT: MERGE-WITH-NITS

Review of `git diff 3a4977c09b385f100e6e3a71b7340fd1a3312718..HEAD` (5 commits: `067a995f49` the migration
module + its tests, `502460018a` the do_update wiring, `f6b57ee273` the fixtures + pins, `a9ef9ca6a8` the gate
check + the release_gate step, `2f7dcfaa93` the report; 25 files +2436/-15 including the report's own 257
lines - the report's "24 files, +2179/-15" is the same diff minus the report) against
PLAN-p6-live-config-migrate.md and REPORT-p6-live-config-migrate.md. All runs CPU-only, inside the worktree,
one module at a time, the sanctioned venv's python: tools.test_migrate_live_config 24 OK,
tools.test_check_production_configs 10 OK, tools.test_release_gate 156 OK, tools.test_update_cli 54 OK - the
report's exact counts. No GPU: no CUDA/HIP test binary, no engine, no nvidia-smi; the diff carries no GPU code
(verified: serve/, engines/, src/, include/, runtime/, bench/, CMakeLists.txt, tests/*.cpp all 0-line vs the
base - the changed paths are docs/, saguaro.py, tools/, tests/fixtures/ only), so nothing is owed to the
manager on cards. No path outside the worktree read, listed or written; scratch/ left as the coder left it.

## Verdict

**MERGE-WITH-NITS.** Every plan item is carried (table below); nothing missing, nothing deferred; no test
weakened (test_release_gate's pins are grown - STEP_NAMES, the two RunHost reply sequences, the documented
ProductionIsNeverTouched exception - and its assertions keep their meaning); the feature-OFF path is
byte-identical (a config with no tuning-equal key is never rewritten: `changed()` False -> no write, no .bak,
no new output, saguaro.py:4555-4561 - pinned by the override/keep-only/turbo tests and the 54-test do_update
regression); `serve/qfn_engine.py` and every generated file untouched (the generated-file rule honored by
non-touch); no locks, no threads, stdout single-threaded in do_update with the existing flushing ok()/say()
(setup.py:43-58). One latent correctness bug in the settings-move mechanism - unreachable today (SETTINGS_HOME
is empty), M1 below - plus two nits and the observations the report's own O-list carries, verified.

## Plan conformance

PLAN-p6-live-config-migrate.md's numbered items, each against its commit(s). The plan names no PLAN-UPDATE or
RCA as binding (it points at ref/PLAN-migration.md P6 item 10 - verified present at ref/PLAN-migration.md:263
with the same words - and at the int-p6a settings/tuning work already merged; the P6 exit criteria quoted there
belong to the wider P6, and item 10's own ask is what this plan elaborates).

| # | Plan item | Status |
|---|-----------|--------|
| 1 | The stock `./saguaro.sh --update` migrates every installed 1.3.x model config to the 1.4 form: env switches with a settings/tuning home move there or drop when equal to the tuning row's default; unknown ones kept AND reported; a dry run prints the diff; the real run keeps a .bak of each file | done - `067a995f49` (tools/migrate_live_config.py: `migrate` pure, the tuning loader over all seven family files, the ambiguity guard, drop-equal/keep-override/keep-unknown, the Turbo note kept, the CLI's default dry run printing the fates + the JSON diff, `--write` with the `.bak-<date>-pre-live-config` and the parse-both verify, idempotent), `502460018a` (saguaro.py:4552-4586: do_update runs it after the four 1.3.x moves and before the rebuild, every installed config through `configs()`/CN.list_configs - saguaro.py:983,4520-4530 - the sidecars out, one ok() line naming dropped/moved, one say() line reporting every kept key with its short_reason, the .bak at :4559). Two disclosed readings, both checked and accepted: the settings home table is EMPTY on purpose (OQ2 - config/settings.toml seeds no key from env, every entry `env = false` at :26-27,83-84; nothing reads a SAGUARO_* settings alias; the move mechanism is implemented and pinned synthetically, tools/test_migrate_live_config.py:156-184) and the dry run is the tool's CLI default, not a new `--update` flag (OQ4 - the plan's words "a dry run prints the diff; the real run keeps a .bak" are the tool's two modes, and `--update` is the real run; adding a dry variant of a checkout+rebuild is outside the ask) |
| 2 | A gate check (tools/, called by release_gate) that FAILS when a production config still carries an override the tuning table already gives | done - `a9ef9ca6a8` (tools/check_production_configs.py: FAIL rc 1 on the equal-to-default keys naming key/row/fix, NOTE (never FAIL) on the differing ones - the migration keeps those, and failing them would make a correctly-migrated config un-passable, OQ5's reading; unknowns silent; `--install` through CN.list_configs; a folder absent or carrying no configs is clean), tools/release_gate.py:267 + 616-628 (the prod-configs step between report and served-smoke, the beta tree's `.venv/bin/python` over the production install's configs, read-only, from the candidate's tuning/*.toml, never prod-clear wrapped, absent on the win host), docs/RELEASE-CHECKS.md (step 3, the rest renumbered), tools/test_release_gate.py's ProdConfigsStep + the grown pins. The FAIL/NOTE line is the plan's own words ("an override the tuning table already GIVES" = the equal ones; a differing value is not what the table gives) - accepted, disclosed as OQ5) |
| 3 | Fixtures: copies of the four production hosts' configs - mangonel's Qwen4 1M x16, mortar's HIP Qwen4 + GLM Turbo, Paul's 2x512K, the Mac's Metal UD-Q4_K_XL - each migrated, with the expected output checked in. No GPU | done - `f6b57ee273` (tests/fixtures/live_configs/: five fixtures - mortar carries two - each with its `.migrated.json` and `.report.txt`, README.md's provenance citing every figure's in-tree source; mangonel's verified verbatim against ref/saguaro-qwen4-35b-a3b-ud-q4_k_xl.json (content-identical; the ref copy uses 2-space indent, the fixture 1 - the test pins JSON equality, tools/test_migrate_live_config.py:277-285); the other four are reconstructions because the live configs live on the hosts, outside the worktree - the only four hosts' configs in the tree are mangonel's (ref/ carries no others, verified) - built the mem_planner way the folder's README discloses, OQ7; pinned by the Fixtures class: each input migrates to exactly its checked-in output + report, validates against the settings schema, with the fates per fixture; CPU-only) |
| - | "REPORT-p6-live-config-migrate.md untracked: every key moved/dropped/kept per fixture" (the plan's closing clause, unnumbered) | done with a disclosed deviation - `2f7dcfaa93` (the report committed, force-added past the shared info/exclude that names it, the house way - REPORT-int-p6a's O2 and the precedents it names; the int-p6a review's own record at the base was committed the same way). The substance is carried in full: §3 restates every fixture's fates and the five checked-in `.report.txt` files are the enumeration (mangonel 1 drop + 49 keeps - I re-derived the diff: exactly `SAGUARO_MMQ_DIRECT=1` out; mortar-qwen4-hip 9 keeps, 0 drops - input and migrated identical, verified; mortar-glm-turbo 9 keeps + the note, 0 changes - identical, verified; paul 11 keeps, mac 3 keeps - identical, verified) |

No item is absent, and none the coder deferred: the nine open questions are disclosed readings and hand-offs
(OQ1 the report's commit, OQ2 the empty settings home, OQ3 the Turbo level to item 8, OQ4 no `--update`
dry-run flag, OQ5 the FAIL/NOTE line, OQ6 the release ordering, OQ7 the reconstructions' assumptions, OQ8 the
setup's T4_ENV still writing the one redundant key, OQ9 the union tuning home), each with its reason - none is
a plan item skipped.

Rules checked: CFG-1, CFG-4, CFG-5, CTX-7, DET-6/D-034, D-005, D-024, VER-6, R24 (ids from ref/SPEC-saguaro.md
and ref/DECISIONS.md - the brief's `plans/arch-next/SPEC-saguaro.md` is absent from this worktree, as the base's
int-p6a review recorded; D-005 is this item's own rule: "expiring registered overrides (none in production)";
CFG-1: the migrated configs validate against the settings schema, pinned per fixture; CFG-4/CFG-5: the tuning
rows are the compiled defaults' source - the migration reads them, never re-derives, and CFG-4's arch-scoped
resolution is what OQ9's union reading narrows, below; CTX-7 as the tree's own settings.toml:26-27,83-84 cites
it for the env=false policy; DET-6/D-034: the Turbo note kept, the level item 8's; D-029/D-037's stamp and
clean-rebuild rules untouched - the migration sits beside them in do_update's loop, changes no build path;
VER-6/R24: this review's two conformance pieces).

## Findings (by severity)

**M1 (medium, latent - a correctness bug in the settings-move mechanism; unreachable today; must not ship the
day SETTINGS_HOME seeds).** tools/migrate_live_config.py:232 rebuilds the settings block from the ORIGINAL
config on every move (`block = copy.deepcopy(cfg.get("settings")) ...`) and :241 replaces `new["settings"]`
with it, so a config moving TWO OR MORE env keys to settings keeps only the LAST moved value (plus whatever the
original settings block carried) - every earlier move's value is silently lost. Reproduced here with a
two-entry synthetic table: env `{SAGUARO_A: 1, SAGUARO_B: 2}` moving to `one.a` and `two.b` gives
`settings = {"keep": "x", "two": {"b": 2}}` - `one.a` gone. Worse, `_verify` (:294-311) checks only that the
moved keys are gone from env, the kept keys stand and the rest is untouched - it never checks the settings
block's contents - so a `--write` run would persist the loss and report success. Unreachable in this tree:
SETTINGS_HOME is empty (:86), the move branch cannot fire, and the single-move test (:156-170) is the only
pinned path. The fix is small (build the block once on the first move and reuse it; add a multi-move test;
extend `_verify` to pin the moved values in the settings block) and changes no behaviour today - but
PLAN-p6-names-classify (item 5) must not seed SETTINGS_HOME over it, or a production config with two moved
keys loses values on the stock `--update` with nothing but the .bak to recover. Not FIX-FIRST for THIS plan (no
item missing, no shipped behaviour changes - the lint's and VER-6's FIX-FIRST triggers are plan items and
weakened tests, neither present) - the manager should route the fix to this plan's owner or to item 5's, before
any seeding.

Nits:

- N1 - the do_update wiring itself (saguaro.py:4552-4586) is not exercised by any in-tree test:
  tools/test_update_cli.py's fake configs carry no env block (:83 - `{"exe", "gpu", "model_name"}`), so the
  `if live:` branch - the .bak at :4559, the ok()/say() lines at :4570-4586 - never runs in the suite (the 54
  OK are the regression: do_update unbroken with the wiring in). The migration's logic is pinned at unit level
  (24 tests, the CLI included) and the coder simulated the block's line shapes in scratch/sim_do_update.py
  (untracked, disclosed §4), but one test_update_cli case - a fake install whose config carries an env block
  with a tuning-equal key, pinning the drop, the .bak and the report lines - would close the gap. The plan does
  not ask for it; a nit, not a missing item.
- N2 - tools/migrate_live_config.py:217-218's comment says "the --update path renames the old prefixes before
  this runs (migrate_env_names / migrate_engine_env_names)", but do_update runs only migrate_engine_env_names
  (saguaro.py:4548); migrate_env_names (the MAYA_/STRATA_ rename) runs in server_command (saguaro.py:7163),
  not in do_update. Harmless - such keys find no home under either candidate spelling and are kept and reported
  as unknowns - but the comment overstates what runs beside the migration.

Observations for the manager (the report's own O-list, verified and left as it stands):

- OQ4/OQ5's readings (the dry run as the tool's CLI default; the gate's FAIL-on-equal / NOTE-on-differ line)
  are the plan's own words read narrowly and disclosed - accepted, with the widening points named (one list in
  check_production_configs.check_config, :44-66).
- OQ8 - tools/qfn_fit.py's T4_ENV still writes `SAGUARO_MMQ_DIRECT=1`, so a fresh T4 setup re-arms the gate's
  FAIL on that box until the next `--update` clears it; the plan does not ask for the setup change, and the
  test pins it. Worth a follow-up ticket with the manager's.
- OQ9 - the union tuning home: a key equal to ANOTHER arch's row default drops even when the machine's own arch
  row lacks it (verified: 25 of the 42 names live in exactly one row - e.g. SAGUARO_MMQ_DIRECT is sm_75's
  alone, nv_defaults.cpp:37-55 - so an sm_86 box's config carrying it with value 1 would drop, and the sm_86
  engine would not inject it back; CFG-4's resolution order is arch-scoped, the union is not). The configs
  carry no GPU-arch field (verified over the fixtures - `backend` at most), so the union is the only in-tree
  option without new infrastructure; the drop is reported by name and the .bak kept, and configs in practice
  carry their own machine's table (mangonel the proof). Disclosed; the arch-scoped resolver is P3's / P6
  items 3/6's. Same shape on the gate side: check_config would FAIL such a key on a non-sm_75 box - the fix
  line's "run --update" is still the way out, but the manager should know the FAIL is union-wide.
- OQ6 - the release ordering (production takes the 1.4 `--update` before the full gate passes prod-configs) is
  real and by design; scheduling is the manager's.
- OQ7 - the four reconstructed fixtures: every figure cited to an in-tree source in the folder's README.md
  (checked: the mem_planner figures, gpu_reserve_mib's batches, qfn_fit's env sets, the Metal writer's env);
  the live copies replace them when the manager's read-only copies land, and the test fails by design on any
  tuning/*.toml growth - verified the pin is live (TheTuningTable's 42-name count, :59-68).
- OQ3 - the Turbo note's keep-and-report is pinned (mortar-glm-turbo fixture + the test at :287-295); item 8's
  migration will need the note's level reading - disclosed.

## What I checked, beyond the plan's items

- **Correctness of the classification.** The tuning loader reads `[[row]]`/`[row.values]` exactly as the seven
  family files carry them (verified by re-parsing: 7 rows, 42 names, all qfn.toml, one default each, the eight
  off_switches not row values - the pin at tools/test_migrate_live_config.py:75-87 holds); the equality is
  word-for-word-or-numeric against the TOML ints the config's env carries as strings (the comparison and its
  tests, :104-112); the ambiguity guard keeps a name several rows give differently (:89-101, synthetic
  two-row table). The drop's safety argument verified at the source: the engines inject the same tables
  themselves with `setenv(..., 0)` - "the user's setting wins" (nv_defaults.cpp:117-119,
  arch_defaults.cpp:128-130) - so an equal-valued config key changes nothing when it goes.
- **Feature OFF byte-identical.** The migration has no off switch; the invariant that matters is that a config
  the tuning table says nothing about is never rewritten: `changed()` is drop/move only (:269-272), do_update
  writes only on reader/one/bare/floor/live (saguaro.py:4556), and the keep-only paths return the SAME dict
  (migrate_live_config.py:264-265) - pinned by the override test, the no-env test, the turbo-note test and the
  four 0-drop fixtures. The 54-test do_update regression passes with the wiring in.
- **Locks/threads/stdout.** No new lock, no thread, no handler anywhere in the diff; do_update is single-
  threaded and its ok()/say() flush (setup.py:43-58, the existing pattern); the gate's step is one generated
  bash script (bash -n clean per the suite), no interleaving surface.
- **Generated files.** serve/qfn_engine.py and every generated artifact 0-line vs the base (verified by the
  diff's path list); no generator ran, none needed - the migration reads tuning/*.toml (hand-edited sources,
  not generated) and writes only configs.
- **Tests really exercise the change.** The four modules re-run green with the report's exact counts (above);
  the fixture pins are live (they fail on any tuning growth, by design - the 42-name pin); the gate-step pins
  carry the position, the script, the win host's absence and the ProductionIsNeverTouched exception with its
  citation (tools/test_release_gate.py:980-1011); the one gap is N1's do_update-level case.
- **Hygiene.** No secrets (scanned; the hits are "tokenizer" paths inside config fixtures); no out-of-repo
  paths in the new code (the fixtures' /opt/llm strings are config text, never executed - the folder's README
  says so; release_gate's PRODUCTION constant is the base's, :164, named by this plan and documented in the
  pin's exception); scratch/ gitignored (.gitignore:22); every commit single-author, no Co-Authored-By /
  Claude-Session / Assisted-by lines (grep over the range: 0); named-path commits, no `git add -A` in the log.

## House-rule compliance of this review

REVIEW-RESULT.md the only file written (replacing the base's int-p6a review record, which survives in history
at `3a4977c09b`) and the only file committed, by name; no code edited; no GPU, no engine, no nvidia-smi; no
path outside the worktree read, listed or written (the one absolute path used: /opt/llm/saguaro/.venv/bin/python,
the sanctioned venv's); the four test modules run one at a time; no sub-agents; no questions asked; relative
paths only; no cd, no cd .., no git stash, no pkill -f/pgrep -f, no `git add -A`; no attribution lines.