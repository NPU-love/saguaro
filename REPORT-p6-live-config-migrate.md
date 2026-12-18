# REPORT-p6-live-config-migrate.md - P6 item 10: live configs migrated by the stock update; no overrides in production configs

Base: `saguaro/q1-int-p6a` review tip `3a4977c09b`. The plan's three items, in its order: (1) the stock
`./saguaro.sh --update` migrates every installed 1.3.x model config to the 1.4 form - env switches that
now have a settings / tuning home move there or are dropped when they equal the tuning row's default,
unknown ones kept AND reported; a dry run prints the diff, the real run keeps a .bak of each file;
(2) a gate check (tools/, called by release_gate) that FAILS when a production config still carries an
override the tuning table already gives; (3) fixtures - the four production hosts' configs, each migrated,
with the expected output checked in. CPU-only end to end: no GPU, no engine, no `nvidia-smi` anywhere;
the diff carries no GPU code (`engines/`, `src/`, `include/`, `tests/*.cpp`, `CMakeLists.txt`,
`serve/qfn_engine.py`, `runtime/`, `bench/` all 0-line vs the base - `git diff --stat` below).

| plan item | commits |
|---|---|
| 1. the migration + the stock update's wiring | `067a995f49` (tools/migrate_live_config.py + its tests), `502460018a` (saguaro.py's do_update wiring + Change.short_reason) |
| 3. the fixtures + the expected outputs | `f6b57ee273` (tests/fixtures/live_configs/ + the fixture pins) |
| 2. the gate check + its release_gate step | `a9ef9ca6a8` (tools/check_production_configs.py + tests, release_gate.py's prod-configs step + pin extensions, docs/RELEASE-CHECKS.md) |
| this report | the commit that carries it (force-added past the shared info/exclude that names it, line 1751 - the plan says "untracked"; committed per the run's instruction, the house way: REPORT-int-p6a's O2, REPORT-int-14b's `edc1808e66`, int-p3a's `75783068f4` - disclosed as OQ1) |

## 1. What changed, and the decisions the plan left to the run

**tools/migrate_live_config.py** (new; commit `067a995f49`) - the migration, pure (`migrate(cfg)` returns
the new config + every key's fate; no file IO, the input never touched). Per env key, against the two
homes the tree gives:

- **Tuning home** - the name is a `tuning/*.toml` `[[row]]` value (the module's own tomllib pass over all
  seven family files; today's 42 names all live in qfn.toml, one default each, no ambiguity - pinned; the
  other six families' rows are empty as of today). Equal to the row's default (word for word, or as
  numbers - the rows carry ints, the config's env strings) → **DROPPED**. Safe, and the reason the plan's
  drop is safe: the engines inject the compiled tables themselves - `nv_defaults.cpp`'s `nv_default_env`
  and `arch_defaults.cpp`'s `apply_arch_defaults`, both `setenv(..., 0)`, "the user's setting wins,
  whatever it is" - so a config key carrying the table's own value changes nothing when it goes; P3's
  resolver and P6 items 3/6 consume the same rows. A name several rows give different defaults is
  ambiguous: kept, never dropped (none today; the guard is pinned over a synthetic two-row table).
- **Settings home** - `SETTINGS_HOME`, the switch → settings-key table: **empty, on purpose**, and the
  honest state of this tree. `config/settings.toml` seeds no key from env (every entry `env = false`,
  CTX-7; PLAN-p2a item 3), nothing in the tree reads a `SAGUARO_*` name as a settings alias (the schema's
  `replaces` lists carry no env name - verified over all 40 entries), and the classification of the ~2,424 names
  is PLAN-p6-names-classify's (item 5 - not merged here; its behaviour-changing deletions wait for Ken).
  The mechanism is implemented and pinned by synthetic tests (the value coerced to its JSON shape, the
  settings block made, the env key out, a move into a non-table kept); the table seeds when item 5 lands,
  and a moved key's runtime reader is P3's (the settings block is not the run-time source yet -
  `serve/models.py`'s `settings_of` reads args and env). So no fixture exercises a move on a real config,
  and none can until item 5 merges - disclosed as OQ2.
- **Unknown** - no home: **KEPT AND REPORTED**, nothing deleted on a guess (the plan's words). A row's
  `off_switch` (e.g. `SAGUARO_SM75_STACK`) is not a row value: kept and reported like any unknown key
  (the plan drops "when they equal the tuning row's default" - the row's values, nothing wider; pinned).
- **The 1.3.x Turbo note** (the page button's record - `serve/models.py`'s `turbo_enable`/`turbo_on`/
  `turbo_disable`): **kept and reported untouched**. The 1.4 form is `settings.turbo {available, level}`
  (D-034: "mortar GLM Maya-L: drop 3"; R29: "the mortar GLM config migrates with its level"), but the
  registry that reads it is P6 item 8 - not merged in this tree - and the engine still reads the lever env
  the note records; rewriting the note now would break the live button's undo. The
  `mortar-glm-turbo` fixture pins the keep-and-report. Disclosed as OQ3.

CLI in the `migrate_env_names.py` precedent: the **default dry run prints every key's fate and the JSON
diff** (the plan's "A dry run prints the diff"); `--write` is the real run - it rewrites, keeps
`<config>.bak-<date>-pre-live-config` of each file (the `migrate_qwen4_spec_min_p` precedent's shape) and
verifies the rewrite by parsing both files (every dropped key gone, every kept key standing, nothing
outside env/settings changed). Idempotent. `--update` itself carries no new flag - the plan's dry run is
the tool's; adding `--update --dry-run` would mean a dry git checkout + rebuild, outside the plan's ask
(OQ4).

**saguaro.py's do_update** (commit `502460018a`) - the stock update's per-config loop runs the migration
after the four 1.3.x moves (vision reader, engine, bare env names, draft floor) and before the rebuild:
drops applied, `.bak` kept, the rewritten config through the same write the other migrations use, and
every fate reported - one `ok()` line per config naming the dropped/moved keys ("the engines set the same
values themselves; a switch you set is kept whatever it is, so nothing here changes an answer"), one
`say()` line reporting every kept key with its `Change.short_reason()` ("unknown ones are kept AND
reported"). Every installed config passes the loop (`--config`, `--configs-dir` and the install's own), so
every installed config is migrated.

**tools/check_production_configs.py** (commit `a9ef9ca6a8`) - the gate check, on the migration's own
classification (one source). An env switch **equal** to a tuning row's default → **FAIL** (rc 1), naming
the key, the row that gives it and the fix (the stock `--update`'s migration drops it - so one still in a
production config means the migration did not run there, or the key went back by hand). An override that
**differs** → **NOTE**, never a FAIL: the migration keeps those (dropping one would change an answer -
the plan's drop is "when they equal the tuning row's default", nothing wider), and the operator's call it
is - the same standing as the table's rows being the tested defaults production should run (OQ5 says this
reading down). Unknown switches: neither. `--install DIR` checks an install's configs through
`config_names`' list (sidecars and old copies out); a missing folder or one without configs is clean
("nothing to check", the build-log step's own rule).

**release_gate.py's prod-configs step** (same commit) - between `report` and `served-smoke`: the beta
install's `.venv` python runs the check `--install /opt/llm/saguaro` (PRODUCTION) - read-only (the
gate's production access that reads, like the in-flight `/metrics` wait and Paul's config's port), from
the beta tree so the `tuning/*.toml` checked against is the candidate's. Not a model step, never
prod-clear wrapped; the win host has no production install and no step here. `docs/RELEASE-CHECKS.md`'s
step list gains it (item 3, the rest renumbered). The house pin "the steps the gate does not clear
production around never name the production install" is extended with its own documented exception - "the
plans give by name": this plan names the production install's configs here, read-only; the exclusion
asserts the script runs `check_production_configs.py` (test_release_gate's ProductionIsNeverTouched).
**The release flow this implies** (OQ6): the production install takes the 1.4 `--update` (which migrates
its configs) BEFORE the full gate can pass prod-configs - a beta run against unmigrated production FAILs
the step by design, naming the keys. That is the gate doing its job ("so production runs the tested
defaults"), but the ordering is the manager's to schedule.

## 2. Files

New: `tools/migrate_live_config.py`, `tools/check_production_configs.py`,
`tools/test_migrate_live_config.py`, `tools/test_check_production_configs.py`,
`tests/fixtures/live_configs/` (README.md + 5 fixtures x 3 files: the 1.3.x input, the expected
`.migrated.json`, the expected `.report.txt`). Changed: `saguaro.py` (the do_update wiring + the import),
`tools/release_gate.py` (the step + the header's list), `tools/test_release_gate.py` (the pins, below),
`docs/RELEASE-CHECKS.md` (the step list). 24 files, +2179/-15 vs the base.

## 3. Every key moved / dropped / kept, per fixture (the plan's report clause)

The full per-key enumeration is checked in beside each input (`tests/fixtures/live_configs/
<name>.report.txt` - what the dry run prints); the tables below are the same data. Provenance per fixture
is in the folder's README.md: **mangonel's is the real live config verbatim** (ref/
saguaro-qwen4-35b-a3b-ud-q4_k_xl.json, the manager's read-only copy - identical to the mem_planner
commit `76989e423e`'s mangonel-config.json bar `SAGUARO_GDN_KEYHEAD`); the other four are
**reconstructions** the way `tests/fixtures/mem_planner/`'s were built (commit `d83d217d29`: "every
figure cited to its in-tree source") - the live configs live on the hosts, outside this worktree, and the
run's rules keep everything in-tree (OQ7 lists the assumptions each reconstruction carries).

**mangonel-qwen4-1m-x16** (4x T4 sm_75, CUDA, `--max-context 1048576`, parallel 16 - the real config):
- dropped (1): `SAGUARO_MMQ_DIRECT=1` - the tuning table already gives it (tuning/qfn.toml sm_75 row: 1;
  the engine injects the same from nv_defaults.cpp:36-55; `tools/qfn_fit.py`'s T4_ENV gate still writes it
  on a T4 setup today - OQ8).
- moved (0).
- kept (49, all "no home yet"): SAGUARO_NO_LARGEPAGES, SAGUARO_MMQ_KQ, SAGUARO_PARK_FAST,
  SAGUARO_ELASTIC_SLOTS, SAGUARO_ELASTIC_SLOTS_GIVE, SAGUARO_ELASTIC_IDLE, SAGUARO_ELASTIC_IDLE_S,
  SAGUARO_SLOT_GRID, SAGUARO_CACHE_MESSAGE_BOUNDARY, SAGUARO_STAGE_SERVE, SAGUARO_PARALLEL_LOAD,
  SAGUARO_P2P_HANDOFF, SAGUARO_SLOT_ADMIT, SAGUARO_SLOT_ADMIT_CHUNK, SAGUARO_SLOT_ADMIT_MULTI,
  SAGUARO_READ_YIELD, SAGUARO_READ_YIELD_CHUNK, SAGUARO_BATCH_READS, SAGUARO_BATCH_READS_MAX,
  SAGUARO_BATCH_READS_FAST, SAGUARO_BATCH_READS_FAST_SHRINK, SAGUARO_BATCH_READS_DECODE_WINDOWS,
  SAGUARO_BATCH_READS_DECODE_SHARE, SAGUARO_FAST_LANE, SAGUARO_FAST_LANE_MAX, SAGUARO_PIPED_MTP,
  SAGUARO_PIPED_MTP_DRAFTS, SAGUARO_PIPED_MTP_MAX, SAGUARO_SLOT_COPY_DIRECT, SAGUARO_SHORT_READS,
  SAGUARO_PARALLEL_LOAD_REGISTER, SAGUARO_SM75_PERF, SAGUARO_SM75_STACK (the sm_75 row's off switch -
  not a row value), SAGUARO_SM75_Q8G, SAGUARO_KQL, SAGUARO_BF16_TC, SAGUARO_MMQ_KTAIL,
  SAGUARO_MMQ_SWIGLU_Q8, SAGUARO_BF16_TC_SKIP, SAGUARO_SELECT_SM75, SAGUARO_ARGMAX_ROWS_SM70,
  SAGUARO_GDN_KEYHEAD, SAGUARO_NUMA_PLACE, SAGUARO_NUMA_POOL, SAGUARO_Q36_CHUNK,
  SAGUARO_Q36_MTP_BATCH_MAX, SAGUARO_Q36_BESIDE_PRIO, SAGUARO_Q36_BESIDE_SHARE,
  SAGUARO_ELASTIC_IDLE_FAST_S.

**mortar-qwen4-hip** (one RX 9070 XT gfx1201, HIP, 2x1M, parallel 2, the 512 MiB headless reserve):
- dropped (0) - the gfx12 speed table the engine injects itself (arch_defaults.cpp:14-47, the
  tuning/qfn.toml gfx1200/gfx1201 row) is NOT in the config's env: the box never ran it through the
  config the way mangonel ran the sm_75 table.
- moved (0).
- kept (9, all unknown): SAGUARO_NO_LARGEPAGES, SAGUARO_MMQ_KQ (saguaro.py:12516's base) + the 7 of
  qfn_fit's GENERIC_ENV: SAGUARO_PARK_FAST, SAGUARO_ELASTIC_SLOTS, SAGUARO_ELASTIC_SLOTS_GIVE,
  SAGUARO_ELASTIC_IDLE, SAGUARO_ELASTIC_IDLE_S, SAGUARO_SLOT_GRID, SAGUARO_CACHE_MESSAGE_BOUNDARY.

**mortar-glm-turbo** (GLM-5.3-Flash Maya-L on mortar, HIP, Turbo on - the 1.3.x page button's record):
- dropped (0) - `tuning/glm.toml`'s rows are empty as of today; the Turbo levers have no home until
  item 8's registry lands.
- moved (0) - the note is the live button's undo record (section 1).
- kept (9): the HIP env `write_config` writes - SAGUARO_GLM_RESERVE_MB=512, SAGUARO_GLM_RAM_HEADROOM_GB=16,
  SAGUARO_VRAM_RESERVE_SETUP_MB=512, SAGUARO_GLM_SPLIT=0 (single card), SAGUARO_HIPBLASLT_TUNING (the two
  gfx1201 tables under tools/hip/) - + Turbo's applied levers `serve/models.py`'s TURBO_ENV["glm"]:
  SAGUARO_GLM_MISS_SKIP_W=0.16, SAGUARO_GLM_MISS_SKIP_FROM=23, SAGUARO_GLM_RESIDENT_TOPK=4 - + the
  `turbo` note itself (reported: item 8's home is not in this tree). The migration changes NOTHING here.

**paul-qwen4-2x512k** (Tesla P40 sm_61, CUDA 12, 2x512K, parallel 2, the 1024 MiB Pascal reserve):
- dropped (0) - the sm_61 row's six names (PATTN_SM60, DENSE_F32, KQ_SPLIT, EXPERT_V2K, SM75_Q8ROWS1,
  SM61_EXPERT_GRP) are what the ENGINE injects for sm_61 (nv_defaults.cpp:69-107); the setup writes none
  of them into the config on a UD-Q4_K_XL box.
- moved (0).
- kept (11, all unknown): SAGUARO_NO_LARGEPAGES, SAGUARO_MMQ_KQ + the 7 of GENERIC_ENV (as mortar's) +
  qfn_fit's PASCAL_ENV: SAGUARO_Q8_SM60=1, SAGUARO_MTP_Q8_SM60=1 ("belt-and-braces - kept, because
  test_setup_qfn pins the generated config").

**mac-qwen4-metal** (M2 Max 32 GB, QFN's Metal engine, UD-Q4_K_XL streamed, 2x1M):
- dropped (0) - Metal has no arch-default row.
- moved (0).
- kept (3, all unknown): SAGUARO_METAL_STREAM=1, SAGUARO_METAL_ARENA_GB=14.4 (the arena mac.txt /
  METAL.md measure), SAGUARO_METAL_EXPERT_PROFILE_SAVE (saguaro.py:12963's Metal writer).

No fixture carries an override that DIFFERS from a row's default (none of the real boxes hand-sets one
in-tree evidence) - the NOTE path is pinned by the check tool's own tests (SAGUARO_MMQ_DIRECT=0,
SAGUARO_TOPK_REG_MIN_BLOCKS="4097") and the migration's by its synthetic SYNTH table.

## 4. Tests run and their results (CPU-only, one module at a time, the venv's python)

| module | result |
|---|---|
| tools.test_migrate_live_config | 24 OK (the new module: the loader's pins - 42 names one default each, the off switches not row values, the ambiguity guard; the comparison and the coercion; one test per fate; the Turbo note; the bare key; mangonel's real config over the real table - exactly the one drop; the five fixtures - each migrates to exactly its checked-in output and report and validates against the settings schema (`settings_schema.validate_config`); the short_reason; the CLI's dry run / --write / .bak / idempotence / rc 2) |
| tools.test_check_production_configs | 10 OK (the new module: the FAIL and the fix named, the numeric comparison, the differing override as a NOTE with the unknown silent, the clean and no-env configs, the bare key's twin, rc 2, --install with the sidecar out, the missing and config-less folders, and the five checked-in fixtures - the unmigrated mangonel fails on its one redundant key, the other four are clean) |
| tools.test_release_gate | 156 OK (the base's 153 + 3 new; the pins grown, none weakened: STEP_NAMES carries prod-configs; the two RunHost reply sequences gain the fourth cheap step so the AWAY still lands on served-smoke; ProductionIsNeverTouched's two scans exclude prod-configs with the plan's citation; the new ProdConfigsStep class pins the script, its position and the win host's absence; every generated script stays bash -n clean) |
| tools.test_update_cli | 54 OK (the stock update path's own module - do_update's regression with the wiring in: fake installs, cmake replaced, no GPU) |
| py_compile | saguaro.py, tools/migrate_live_config.py, tools/check_production_configs.py, the three test modules, tools/release_gate.py - clean |

Trials outside the modules (scratch/, untracked): the tool's dry run and `--write` over scratch copies of
the mangonel fixture (the one drop, the 49 keeps, the .bak, the second run's nothing-to-do); the do_update
block's line shapes simulated verbatim (scratch/sim_do_update.py); the check tool over the fixtures and
synthetic configs (scratch/check_pc/, scratch/check_pc2/); the fixtures built by scratch/build_fixtures.py
(kept, untracked, the house pattern - the README.md names it as the rebuilder).

## 5. GPU work owed to the manager

**None.** The diff carries no GPU code: no engine, kernel, CMake or test-binary change (`git diff --stat`
vs the base touches only docs/, saguaro.py, tools/ and tests/fixtures/), nothing to build or run on a
card. The migration's safety argument is CPU-side and source-cited (the engines' own `setenv(..., 0)`
injection); the gate step's first real run on a host is a release-flow event (OQ6), not a card test.

## 6. Open questions

1. **The report committed against the plan's "untracked" note** - per the run's instruction, the house way
   (REPORT-int-p6a's O2 and the precedents it names); disclosed, not a deviation from the house.
2. **SETTINGS_HOME is empty** - the plan's "move them there" for env switches with a settings home cannot
   fire on a real config until PLAN-p6-names-classify (item 5) merges and seeds the table (and P3 wires
   the settings block into the runtime - a moved key's reader). The mechanism is pinned by synthetic
   tests; the fixtures exercise drop/keep/report only. The schema's `env = false` (CTX-7) is honoured: no
   key here claims an env origin.
3. **The Turbo level** - D-034's "mortar GLM Maya-L: drop 3" migration to `settings.turbo {available,
   level}` is P6 item 8's (the registry is not in this tree); the fixture pins the keep-and-report until
   it lands, and item 8's migration will need the note's level reading (the note records the levers, not
   a drop count - the level's derivation from `SAGUARO_GLM_RESIDENT_TOPK` is item 8's call, not this
   plan's).
4. **No `--update --dry-run`** - the plan's dry run is the tool's CLI default (prints the fates and the
   diff); `--update` itself is the real run (it checks out a ref and rebuilds - a dry variant of that is
   outside the plan's ask).
5. **The gate's FAIL/NOTE line** - FAIL on the equal-to-default overrides (what the migration drops; the
   plan's "still carries an override the tuning table already gives"), NOTE on the differing ones (the
   migration keeps those by the plan's own rule - failing them would make a correctly-migrated config
   un-passable). If the manager reads "overrides" wider, the widening is one list in
   check_production_configs.check_config.
6. **The release ordering** - prod-configs FAILs a beta run against unmigrated production by design; the
   release flow must take production's `--update` (which migrates) before the full gate passes. Scheduling
   is the manager's.
7. **The four reconstructed fixtures' assumptions** (the folder's README.md cites every figure's source
   and names them): the GLM note's `since` timestamp and pack folder name (the live note's exact text is
   not in the tree); the Mac's drafting-on (`--mtp`) and text-only (no vision block) readings; the
   reconstructions carry no hand-set keys the live boxes might have (only mangonel's real config shows
   those - `SAGUARO_ELASTIC_IDLE_FAST_S=0` among them). When the manager's read-only copies of the four
   live configs land in-tree, the fixtures replace them and the expected outputs re-derive (the test fails
   by design on any `tuning/*.toml` growth too).
8. **The setup still writes the one redundant key** - `tools/qfn_fit.py`'s T4_ENV carries
   `SAGUARO_MMQ_DIRECT=1` (the sm_75 row's own value), so a fresh T4 setup writes back what the migration
   drops; `test_setup_qfn` pins the generated config. Whether T4_ENV should stop writing it (it is the
   engine's own default since K1, qfn_fit's comment's own words) is a setup change this plan does not ask
   for; until then a re-setup re-arms the gate's FAIL on that box, and the next `--update` clears it.
9. **The union tuning home** - the migration reads every family file's rows as one table (no family
   scoping; today identical to qfn-only, since only qfn.toml has values) with the ambiguity guard for the
   day two files give a name different defaults. Family-scoped resolution (and the machine's own arch
   row) is P3's resolver / P6 item 3's registry; a config key equal to ANOTHER arch's row default drops
   even if the machine's own row lacks it - in practice configs carry their own machine's table (mangonel
   the proof), and the drop is reported by name either way.

## 7. Rules checked

CFG-1 (the migrated configs validate against the settings schema - pinned per fixture), CFG-5 (the
tuning rows are the compiled defaults' source; the migration reads them, never re-derives), CTX-7 (no
settings key claims an env origin; SETTINGS_HOME's entries would carry the schema's own key, never a new
env read), DET-6/D-034 (the Turbo note kept and reported; the level is item 8's), D-005/D-024 (the
tuning table's standing - the migration drops only what the table itself gives), VER-6/R24 (no test
weakened: test_release_gate's pins grown - STEP_NAMES, the two reply sequences, the documented exception -
none replaced; the new modules add pins only), the --update rules' house precedents (D-029/D-037's stamp
and clean-rebuild rules untouched - the migration sits beside them in the loop, changes no build path),
and the run's rules: no GPU/engine/nvidia-smi anywhere, worktree containment (every path relative; the
one absolute python is the sanctioned venv's), scratch/ for every temp and log, named-path commits never
`git add -A`, no stash, no sub-agents, no questions asked, no attribution lines, the plan's test modules
run one at a time (the four above; the plan names none of its own - the modules it implies, the migration's
and the gate check's, plus the two regression modules the changed code sits in, `test_update_cli` for
do_update and `test_release_gate` for the step).