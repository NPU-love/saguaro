# p3-engine-settings - REPORT

**1.4 P3 items 1/8/9 prerequisite**: the QFN server validates the model config's `"settings"` block before it
spawns the engine and passes `--settings-file <absolute config path>`; the engine reads ONLY that block through
its own reader.  All three plan items landed, one commit each: step 1 (server) `9e6d84dc69`, step 2 (engine)
`75152d75b6`, step 3 (tests) `e02bba4d42`.  The base `int-14a` predates the p2a merge, so the plan's validator
came in by three cherry-picks first: `264926a735` (`config/settings.toml`), `5dcb43f2f4`
(`tools/settings_schema.py`), `e4345a061d` (`tools/test_settings_schema.py`, the plan-named test).  CPU-only:
no GPU, no CUDA/HIP binary, no engine run, no `nvidia-smi`; no env read added, no Monitor page change.

## What changed

- **`serve/server.py`** (step 1) - before the QFN engine spawns: `qfn_settings_args(cfg, config_path)` runs
  `settings_schema.validate_config` + `resolve`; a problem stops the load as `ConfigInvalid` (ERR-12
  `config_invalid`, the key, rule and message of every problem) shown where a failed load is shown today - the
  standing failed page, the log's failed-to-load line, `/health` - with no engine process started.  The argv
  then carries `--settings-file <absolute path>`: the path, never the values (CTX-7).  A config without the
  block is valid (every 1.3.10 config passes) and still carries the flag.  The line engine (`engine_args`) is
  untouched.
- **`engines/qfn/include/strata/core/settings_file.hpp`** (new, step 2) - the engine's reader: the config's
  `"settings"` block into `struct Settings` through the tree's own JSON reader (`src/strata_fmt/sf_json.h`).
  Header-only, pure file reading, no GPU.
- **`engines/qfn/src/program/generate.cpp`** (step 2) - `--settings-file PATH` in `Options`, `usage()`, parsed
  beside `--serve`; the read after the parse loop and before `protocol_init()`: an unknown or invalid key stops
  the engine (exit 2, the key and what is wrong on stderr), so a standalone run refuses what the server refuses.
  The values are read and held; nothing consumes them yet (the P3 jobs after this one do).
- **`engines/qfn/CMakeLists.txt` + `engines/qfn/metal/CMakeLists.txt`** (step 2) - the top tree's `src/` on the
  include path for the two `generate.cpp` targets, the way the engine takes Saguaro's shared `hip_compat` layer
  from `../../include`; plus the `settings_file_test` registration beside `route_window_test`.
- **`engines/qfn/tests/core/settings_file_test.cpp`** (new, step 2) - the CPU test of the reader.
- **`serve/test_settings_load.py`** (new, step 3) - the server-half test, incl. the drift pin of the engine's
  known keys against `config/settings.toml`.
- **`REPORT-p3-engine-settings.md`** - this report, force-added past the shared `info/exclude` that names
  `REPORT-*.md`, the house way.

## Plan items 1-3

### 1. Server (commit `9e6d84dc69`)

- `import settings_schema` on the `tools/` path seam `serve/server.py` already carries; `class
  ConfigInvalid(RuntimeError)` beside the other load-time errors, its docstring naming ERR-12/CFG-1.
- `qfn_settings_args(cfg, config_path) -> list[str]`: `validate_config(cfg)` problems raise
  `ConfigInvalid("config_invalid: " + "; ".join(...))` - every problem's `key: message  [RULE]` (the validator's
  own `Problem.__str__`), unknown keys included (their message names CFG-1); then `resolve` as a belt (it
  refuses what validate refuses, carrying the problems).  Returns `["--settings-file", os.path.abspath(path)]`.
- `start_qfn(cfg, tok, config_path)` - the config's path is now required; the check runs before the vision
  encoder and the engine spawn, so a bad block starts nothing.  The argv is
  `QE.engine_args(cfg) + effort_end + settings_argv`.
- `"settings": null` is absent to the validator (`cfg.get("settings") or {}`), matching the engine's reader.
- **The stop's place**: `LoadState.fail` already shows an exception where a failed load is shown (the standing
  failed page, the log's failed-to-load line, `/health`); `ConfigInvalid` rides that path - no new Monitor row,
  per the plan's "don't".

### 2. Engine (commit `75152d75b6`)

- **The reader** (`settings_file.hpp`): `struct Settings` - the five mapped keys at their schema defaults
  (`force_config` false, `memory_mode` "shared", `ram_cap_mib` 0, `vram_cap_mib` empty,
  `full_context_conversations` = the sentinel's answer); `kSettingsKeys` - all seven of
  `config/settings.toml`'s top-level entries; `load_settings_file(path, out, error)`.
- **The known-key decision**: the five mapped keys are read into the struct; `ignore_machine_profile` (CFG-6)
  and `turbo` (DET-6) are recognised and shallow type-checked, their consumers landing later - so a config the
  schema accepts never stops the engine on a key the schema knows.  An unknown key stops (CFG-1), the error
  naming the key.
- **The sentinel**: `"parallel"` (or an absent key, or an absent/null block) resolves to the config's top-level
  `"parallel"` - int >= 1, else 1, the server's `--batch 1` default (`serve/qfn_engine.py`'s `parallel_args`).
  An explicit count wins; an explicit `0` is in the schema's range (`min = 0`) and stays 0.
- **The refusals**: a file that cannot be read, a config that is not an object or JSON, a `"settings"` that is
  not a table, a wrong type or range per key (the schema's types and ranges, per key), `turbo` not a table -
  each `false` + the error naming the key and what is wrong; the first problem in key order stops.
- **The shared reader**: the JSON reader is `src/strata_fmt/sf_json.h` (the `.strata` manifests' parser), taken
  across the trees the way the engine already takes Saguaro's shared `hip_compat` from `../../include`
  (`engines/qfn/CMakeLists.txt`'s metal include precedent).  No collision: no engine include starts with the top
  tree's `src/` top directories.
- **generate.cpp**: the flag parsed beside `--serve` (`next()`'s missing-value error comes free); the read after
  the parse loop, before `protocol_init()` - the error goes to stderr in the file's own
  `"saguaro generate: %s\n"` shape and exits 2, the usage error's code.  `Options` gains `settings_file` +
  `settings`; the usage line documents the flag.
- **Nothing consumes the values yet** - the plan's own words ("nothing uses the values yet (later jobs do)"):
  force's FORCED label, the memory modes, the caps and the guarantee's enforcement are the P3 jobs after this.

### 3. Tests (commits `75152d75b6` + `e02bba4d42`)

- **`engines/qfn/tests/core/settings_file_test.cpp`** (the `route_window_test` pattern, header-only CPU,
  `ctest -R settings_file_test`; temp configs under `temp_directory_path()`, the `expert_profile_save_test`
  pattern, TMPDIR honoured): a valid block with all seven keys; the defaults (no block, empty block, null
  block); the sentinel against the config's parallel (present / false / non-number / below 1 / null -> 1,
  explicit 0 kept, an explicit count wins); an unknown key (names the key and CFG-1); every wrong type and range
  per key; the recognised pair's shapes (`ignore_machine_profile` non-bool, `turbo` non-table); a config that is
  not an object, bad JSON, a `"settings"` that is not a table, a missing file; `settings_key_known` itself.
  **The test caught one bug, fixed before the commit**: the no-block early return skipped `out = s`, so the
  sentinel never reached the caller's struct.
- **`serve/test_settings_load.py`** (CPU, imports `serve.server` like `serve/test_conversations.py`): a wrong
  type, an unknown key, a range error, a value error, a non-table block and a multi-problem config all stop as
  `ConfigInvalid` naming key, rule and message; a valid block, no block and a null block give
  `--settings-file <absolute path>`; every seeded key at once is valid; **the drift pin**: the engine's
  `kSettingsKeys` (parsed from the header) are `config/settings.toml`'s top-level entries exactly (membership -
  the header keeps the file's order, the schema sorts), so a schema key the engine does not know fails here
  until the engine recognises it; two real configs in the tree pass and carry the flag.

## Files changed

- `serve/server.py` - step 1 (the only server file; `serve/qfn_engine.py` untouched - see open questions).
- `engines/qfn/include/strata/core/settings_file.hpp`, `engines/qfn/src/program/generate.cpp`,
  `engines/qfn/CMakeLists.txt`, `engines/qfn/metal/CMakeLists.txt`,
  `engines/qfn/tests/core/settings_file_test.cpp` - step 2.
- `serve/test_settings_load.py` - step 3.
- Prerequisites (cherry-picks): `config/settings.toml`, `tools/settings_schema.py`,
  `tools/test_settings_schema.py`.
- `REPORT-p3-engine-settings.md` - this report.

`PLAN-p3-engine-settings.md` and `scratch/` stay untracked (gitignored).  The line engine
(`serve/server.py`'s `engine_args`) and the Monitor page are untouched, per the plan.

## Tests run and results

All CPU-only, `/opt/llm/saguaro/.venv/bin/python`, `TMPDIR=scratch`, no GPU, no engine run - the plan's named
modules, each run once:

| command | result |
|---|---|
| `python -m unittest tools.test_settings_schema -v` | 35 OK (the prerequisite validator, on this base) |
| `python tools/settings_schema.py configs/Hy4-Flash-Maya-S-IQ2_S.json configs/Inkling-2-Mini-UD-Q4_K_XL.json` | exit 0 (real 1.3.10 configs pass; no settings block is valid) |
| `ctest --test-dir <engine build> -R settings_file_test` (built via the engine's CMake, `-DSAGUARO_BUILD_TESTS=ON`) | 1/1 passed (`settings_file_test: ok`) |
| `python -m unittest serve.test_settings_load -v` | 13 OK |

Build checks (not tests): the engine's CMake configures clean with the new include path and test registration
(CPU fallback); the reader + test compile standalone under `g++ -std=c++17 -Wall -Wextra` (the test header's own
command) and through the engine's CMake (`-O3 -std=c++20`).  `generate.cpp`'s full compile needs the CUDA
toolkit - the manager's box (see below); the fake-shim syntax check covers the expert-cache/vmm TUs, not the
whole file, and its gaps are pre-existing.

## Rules checked

- **CFG-1** (an unknown or invalid key stops the load): both halves stop - the server before the spawn
  (`validate_config` -> `ConfigInvalid`, every problem listed), the engine at startup (exit 2, the key named) -
  and the drift pin keeps the engine's known-key set equal to the schema's, so the two cannot rot apart.  A
  config the schema accepts never stops the engine (all seven keys known; the recognised pair type-checked).
- **CTX-7** (`force_config` is config-file only, never env, never the command line - the source rule): the
  engine receives the config's PATH on argv, never the values; the block is read from the file itself; no env
  read was added (the plan's "don't"; p2a's ban stands); `force_config` is read into the struct for the FORCED
  label's job to consume later.
- **MEM-11** (`memory_mode` setting): `"shared"` | `"dedicated"` read into the struct, default `"shared"` =
  1.3.10; a wrong value or choice stops (server and engine); the consumer is a later job.
- **ERR-12** (`config_invalid` shown where a failed load is shown today): `ConfigInvalid` rides the standing
  `LoadState.fail` path - the failed page, the log's failed-to-load line, `/health`; no new Monitor row; no
  engine process starts on a bad block.
- Supporting: **CTX-3** (`ram_cap_mib` >= 0, `full_context_conversations` >= 0 or `"parallel"`, the sentinel
  resolving to the config's parallel or 1), **MEM-10** (`vram_cap_mib` an array of ints >= 0, order kept),
  **CFG-6** / **DET-6** (`ignore_machine_profile`, `turbo` recognised, shapes checked, consumers later), and
  **1.3.10 behaviour kept**: no block -> every default (no force, shared, no caps, the guarantee as
  1.3.10), pinned in both test halves.

## GPU tests left to the manager

**None owed.**  This branch changes no GPU code path: the reader and its test are header-only CPU, the server
half is Python, and no engine run is needed to verify either.  What the card box does owe is the **build**:
`generate.cpp`'s full compile (CUDA) and the Metal `strata` target's, both with the new `../../src` include
path - the one check this machine cannot run (no CUDA toolkit; the fake shim covers fewer TUs).  A belt-and-
braces pass on the box is the same CPU commands above.  Per the plan's "run only the named modules", the
neighbouring guards (`serve/test_server.py` and the rest) did not run.

## Open questions

- **The boilerplate's engine paths are stale**: it names `engines/qfn/serve/server.py` +
  `tools/saguaro/extract_qfn_engine.py`; neither path exists in this tree, and `serve/qfn_engine.py:3` says
  "This file is the source: edit it directly" (`3b064de7d9`).  Neither needed editing anyway: the settings flag
  is appended in `start_qfn` beside `engine_args`, and `engine_args` itself is untouched.
- **The consumers are later jobs**: this step reads and holds the values.  `force_config`'s FORCED label and
  the `saguaro_forced` `/metrics` promise (the schema's doc), `memory_mode`, the caps' enforcement and the
  guarantee's G are the P3 jobs after this one; `ignore_machine_profile` and `turbo` wait for theirs.
- **The known-key set is all seven schema keys** (the decision above): a future schema key must join
  `kSettingsKeys` - the drift pin fails `serve.test_settings_load` until it does, which is the point.
- **The sentinel maps in the engine, not the server**: `resolve` keeps `"parallel"` a string (p2a's
  documented split); the engine resolves it against the config's `parallel`.  The server never needs G.
- **The `../../src` include crosses the trees** - precedent: `hip_compat` from `../../include`, and the
  engine's CMake already references `../../include/maya/hip_compat`.  If the top tree's `src/` top directories
  ever collide with an engine include path, the reader's include moves; today no engine include starts with
  `core/`, `strata_fmt/`, `platform/`, `spec/` or `prefill/`.
- **`vram_cap_mib`'s per-GPU enforcement** stays the planner's (p2a's open question, carried): the shape is
  fixed here, the enforcement later.