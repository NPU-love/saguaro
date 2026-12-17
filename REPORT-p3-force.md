# REPORT-p3-force.md - 1.4 P3 item 9: force_config ("I know what I'm doing"), visible everywhere, never in the gate

Branch `saguaro/q1-p3-force`, base int-p3b (90e6c05592). CPU-only run: no GPU, no engine, no nvidia-smi;
the GPU work is listed for the manager below. Plan: PLAN-p3-force.md (ref: SPEC CTX-7/OBS-3/OBS-4/VER-4,
ARCH 5.2a, DECISIONS D-019/D-020, P3-BREAKDOWN item 9). Commits on the base: one per numbered step except
step 3 (no code change - see below), plus one fix to step 1. serve/qfn_engine.py: 0-line diff (never
hand-edited; the server's INFO parser is generic). serve/web/: 0-line diff (OBS-1: the web UI shows nothing
extra).

## What changed, per step

### 1. The planner's forced result (ARCH 5.2a) - commit d0f74f265d (+ fix 82caa07b3b)
`runtime/mem/include/saguaro/mem/planner.hpp`:
- `PlanConfig.force_config` (the config file's key - never env, never the command line; the fixture parser
  reads `force_config 0|1`, absent = the schema's default false).
- `PlanResult.forced / configured / guaranteed / short_by`: `forced = force_config && (!valid || pin failed)`
  - the pin-failure half arrives with p3-memory-modes (the pin check is not this tree's yet), today the
    !valid half (documented in the header). `configured` = the G x context the config asked for;
    `guaranteed` = the largest G x context the machine CAN guarantee - the suggestions' pair (the largest
    product under the request's budget; ARCH's example "guaranteed 2 x 262144, configured 4 x 1048576" is
    that shape); `short_by` = the shortfall per device / node / kind, in the plan's own vocabulary
    ("device 0", "node 1", "host" for the pinned total, "unified pool") - the `where` the server turns into
    /metrics' `saguaro_forced_shortfall_bytes{where}`. Every field stays at its default on a plan that is
    not forced.
- `forced_line(r)` - the one load line: `FORCED: guaranteed 2 x 816708, configured 2 x 1048576, short
  5.87 GiB unified pool`. `runs_shared(forced, memory_mode)` - CTX-7/D-020's rule stated once: a forced
  load always runs shared. `to_string`'s table and `to_json` carry the same fields (the fix commit 82caa07b3b
  gives the table's FORCED line its own newline so it never rides the suggestions' last line).
- Tests (`tests/mem_planner_test.cpp`, +97): the plan's pin - the forced Mac 2 x 1M: guaranteed 2 x 816708,
  configured 2 x 1048576, the unified pool's 6306782827 B pinned (the same figure the unforced shortfall
  carries); the discrete forced case (ARCH 5.2's rejection config) - `node 0` + `host` short_by entries, the
  pair 8 x 152520 pinned maximal (152521 does not fit); valid + force_config and invalid + force_config off
  keep every forced field at its default; the parser's key (1/0/absent/missing value); `runs_shared`'s four
  cases; the JSON's forced/configured/guaranteed/short_by.

### 2. The engine's FORCED load and the server's forced facts - commit 89b80198fa
Engine (`engines/qfn/src/program/generate.cpp`, +40/-6):
- `plan_config_of` rides `settings.force_config` (read by settings_file.hpp from --settings-file's path -
  never env, never argv).
- The guarantee point gains the forced branch: the plan table plus the one FORCED line
  (`saguaro::mem::forced_line`), the dedicated->shared downgrade note when the config said dedicated
  (D-020; `runs_shared`'s rule), and the INFO facts the server reads:
  `INFO forced=1 over_allocated=1 plan_shortfall_bytes=N forced_guaranteed_g=G forced_guaranteed_context=C
  forced_short_<where>_bytes=B ...` (the where tokenised: "node 1" -> `node_1`). The load GOES ON: request
  time unchanged, nothing within max_context refused, the shortfall uses the wait/pause path.
- The physical gate (the arena's pre-weights ERR-12 stop) is NOT opened by force: the model that physically
  cannot run is refused forced or not (PLAT-5; Ken 12-16's rule - force walks past the CONTEXT check, never
  past physics; VER-4's "impossible config rejected at load" still holds). The three stale "force_config
  stays a later job" comments (the physical gate's, the Options field's, the settings-read block's)
  updated.
- The p3-plan-at-load pins' strings in the edited block are byte-preserved (`INFO over_allocated=0/1`,
  `over_allocated_line(r)`, `guaranteed_line(r)`, `to_string(r)`, the kValid if, no `return 1;` in the
  block) - verified by inspection; the pin module itself is not in the plan's Run-ONLY list (see below).

Server (`serve/server.py`, +26):
- /metrics: `saguaro_forced 1` and one `saguaro_forced_shortfall_bytes{where="..."}` sample per INFO
  `forced_short_<where>_bytes` fact (HELP/TYPE blocks; absent while the engine says nothing - an older
  engine's or a load that has not planned yet).
- /health: `forced: true` next to `over_allocated` (the over_allocated pin strings preserved).
- Tests (`serve/test_server.py`, +65, class ForcedFacts): the forced facts reach /metrics/prometheus
  (`saguaro_forced 1`, the where-labelled samples) and /health (`forced: true`); absent while the engine
  says nothing; a plain over-allocated load stays its own flag (over-allocated is not forced).

### 3. Request time unchanged - no code change
Verified, nothing to change: `forced`/`over_allocated` appear in generate.cpp only at the load's plan points
(the guarantee point's branches and comments); the request path (admission, slot alloc, generation, the rc5
guarantee block's 1.3.x warning) never reads them; serve/qfn_engine.py has no forced reference (0-line diff;
the server's INFO parser is generic, so the facts ride it without a driver change). Nothing within
max_context is refused - the forced branch only prints and flags; a conversation whose growth outruns the
guarantee uses the existing wait path, and the pause path proper is p3-pause-engine's job (not this tree's).

### 4. The gate never runs forced - commit 6b31c8df39
`tools/gate/run.py` (+49/-10):
- `config_refusal` now reads force_config where it lives - the config's `"settings"` block (the
  config/settings.toml shape; the server validates that block before the engine spawns) - and the top level
  too (the P0 shape). The P0 read alone could never fire on a real config: the key lives in the block.
- New `forced_health_refusal(health)`: the RUNNING engine's own word - /health carries `forced: true` from
  the engine's INFO fact, so a config edited after the load (force_config taken out while the server ran)
  leaves the engine FORCED and the file check cannot see it. The refusal names the fix (stop the engine,
  take force_config out, start it again).
- `gs_checks` grows the optional `health` parameter (the parsed /health JSON): the "forced engine" check
  runs when the caller names one (between config and gpu claim; the tree-stamp-uncomputable skip list names
  it too when health is given) and does not run when nothing is running - the five-check list stays the
  five-check list. `run_gate` passes `health` through; its docstring and the module's check-2 text say when
  to give it.
- Tests (`tools/gate/test_gate_run.py`, +72/-1): the settings block's force_config refuses (false/empty/None
  pass); `forced_health_refusal` - forced refuses with "fix:", false/absent/None/non-dict pass; the check
  runs only with a health (the order/count pins: 5 without, 6 with; the refusal over a clean config file);
  the entry end to end - a clean config but a FORCED running engine refuses before any measurement, a
  not-forced health passes; every refusal names its fix, extended to both new refusals.

### 5. Settings: force_config comes only from the config file - commit 02bad61366
`engines/qfn/tests/core/settings_file_test.cpp` (+26/-2): with SAGUARO_FORCE_CONFIG / SAGUARO_FORCE /
SAGUARO_SETTINGS_FORCE_CONFIG set, a config without the key keeps the schema's default (false), a config
that says false stays false, a config that says true carries the FILE's value. The other two layers were
verified, not added: the reader has zero getenv calls (settings_file.hpp) and the engine's argv parser has
no force flag (generate.cpp: zero "--force" spellings; the server's path-only argv --settings-file is
pinned by serve/test_settings_load.py), and the tree-wide ban on new SAGUARO_* env reads
(config/env_reads_allow.txt, tools/check_env_ban.py) is the third. NOT RUN here: the plan's Run-ONLY line
names the planner tests, the server metrics/health test and the tools/gate tests - this module is not among
them - so it is compiled clean (`-std=c++17 -Wall -Wextra` rc 0, the header's standalone command) and left
to the manager with the engine CPU tests (see below).

## Files changed (8 files, +477/-23; 5 commits + the report)
- runtime/mem/include/saguaro/mem/planner.hpp (+102/-4) - the forced result, forced_line, runs_shared,
  the parser key, the table and the JSON
- tests/mem_planner_test.cpp (+97/-0) - the forced tests, the plan's Mac pin
- engines/qfn/src/program/generate.cpp (+40/-6) - plan_config_of's force_config, the guarantee point's forced
  branch, the comments
- serve/server.py (+26/-0) - /metrics' saguaro_forced + saguaro_forced_shortfall_bytes{where}, /health's forced
- serve/test_server.py (+65/-0) - ForcedFacts
- tools/gate/run.py (+49/-10) - the settings-block read, forced_health_refusal, the health parameter
- tools/gate/test_gate_run.py (+72/-1) - the new gate tests
- engines/qfn/tests/core/settings_file_test.cpp (+26/-2) - the env/argv test (compiled, not run - below)

## Tests run (the plan's modules only, one at a time, CPU-only)
- `tests/mem_planner_test.cpp` (fresh compile, `-std=c++17 -Wall -Wextra -I runtime/mem/include`):
  **227 checks OK** (183 before, +44) - rc 0.
- `serve/test_server.py` (the server metrics/health module): **251 tests OK** in 87.2 s - rc 0, including
  the 3 new ForcedFacts tests.
- `tools/gate/test_gate_run.py`: **50 tests OK** - rc 0. `tools/gate/test_gate_fold.py`: **37 tests OK** -
  rc 0 (the fold's run_gate calls pass no health - unchanged).
- Compile checks only (no run): settings_file_test (rc 0), scratch/force_block_check (the new engine-side
  code shapes against the real planner header - rc 0, the INFO line's shape printed), load_plan.hpp
  (compiles against the changed planner - rc 0). scratch/ holds the binaries and the server log
  (gitignored); nothing outside the worktree was read, listed or written.

## GPU / owed to the manager
1. The engine's full builds (CUDA/HIP/Metal) carrying the generate.cpp changes - no GPU toolkit here.
2. `ctest -R settings_file_test` (CPU; the module with step 5's new env block - compiled clean, not run per
   the plan's Run-ONLY line).
3. `serve/test_paul_kv_180k.py` re-run: it pins the guarantee-point block this branch edited. Every pinned
   string was verified byte-preserved by inspection (see step 2), but the module is not in the plan's
   Run-ONLY list, so it was not run.
4. CB2's forced test config smoke (P3-BREAKDOWN item 9's own acceptance, "never the gate"): on a GPU box,
   load a config with `"settings": {"force_config": true}` that over-allocates - the FORCED line, the INFO
   facts, /metrics' `saguaro_forced` + `saguaro_forced_shortfall_bytes{where}`, /health's `forced: true`,
   the shared downgrade note, and a conversation growing past the guarantee taking the wait/pause path.
5. The gate's real-host wiring: the gate flow that reads the live /health and passes `health=` into
   run_gate/gs_checks (release_gate.py's curl /health is readiness-only today; the CPU tests pin the pure
   decision between inputs, per the module's own contract).
6. `--plan --settings-file <forced config> --json` on a real box: the forced/configured/guaranteed/short_by
   fields over real facts (the JSON shape is additive - see open questions).

## Open questions
1. **The 12-16 CHANGE note.** ref/P3-BREAKDOWN.md's head says over-allocation is now load+warn+flag and
   "p3-force (likely dropped)". This run followed PLAN-p3-force.md as written (the plan file is the
   directive; force_config already lives in the schema and the settings reader, and CTX-7/D-020's
   pin-failure path still needs the FORCED label). Everything added is additive and inert unless a config
   sets force_config - if the manager drops the branch, the drops are safe; if it keeps it, the items above
   stand.
2. **The pin-failure half** of ARCH 5.2a's formula (`force_config && pin failed`) is not this tree's yet -
   the pin check is p3-memory-modes' (MEM-11/D-020). Today `forced = force_config && !valid` (documented
   in planner.hpp's header); p3-memory-modes should extend the formula when the pin lands.
3. **`guaranteed`'s shape**: the suggestions' pair (the largest G x context product under the request's
   budget). ARCH's example is consistent with it; if Ken wants "the largest context at the configured G" or
   "the largest G at the configured context" instead, it is a one-line change in plan().
4. **Force does not open the physical gate** (PLAT-5, Ken 12-16): a physically infeasible config (the
   weights that must stay past a card's capacity) is refused forced or not. CTX-7's "accepts a config CTX-3
   rejects" is read as the CONTEXT check, not physics - VER-4's "impossible config rejected at load" still
   holds. Flagging in case Ken reads CTX-7 otherwise (it could not run anyway - the weights would not fit).
5. **The forced INFO line also carries `over_allocated=1`** (a forced plan is over-allocated): /health then
   shows both flags. The plan names the forced facts only; the pairing is disclosed here.
6. **to_json's shape grew** (`forced`, `configured`, `guaranteed`, `short_by` - additive): the --update
   check (ARCH 5.2b, CTX-8) and p3-setup-validity read the JSON when they land; they should read these.
7. **The gate's health wiring**: `health=` is a parameter today; which production flow (release_gate.py's
   GM, a restarted-server gate) reads the live /health and passes it is the manager's call (owed list 5).

## Rules checked
- **CTX-7**: force_config is the config file's key only - the server validates the block and passes the
  PATH (--settings-file), the engine's reader has zero env reads, the argv parser has no force flag, the
  env-ban allowlist forbids a new SAGUARO_* read, and the new test pins the env half (step 5). It accepts
  the config CTX-3 rejects (the over-allocated plan loads, FORCED). The load line, /metrics
  (`saguaro_forced 1`, `saguaro_forced_shortfall_bytes{where}`) and /health (`forced: true`) say FORCED,
  with guaranteed vs configured context and the shortfall (steps 1-2). Request time is unchanged: nothing
  within max_context is refused; the shortfall uses the wait/pause path and may stall (step 3). A forced
  load always runs shared (`runs_shared` + the downgrade note; D-020). The release gate never runs forced
  (step 4: the config file's block AND the running engine's /health).
- **OBS-3**: /metrics covers FORCED - `saguaro_forced`, `saguaro_forced_shortfall_bytes{where}` (the plan
  item 9's two names, from the engine's INFO facts).
- **OBS-4**: the load prints FORCED - the one line (`forced_line`) inside the plan table it already prints;
  the table's other rows are unchanged. The web UI shows nothing extra (OBS-1: serve/web/ 0-line diff).
- **VER-4**: the gate never runs forced - the config check reads force_config where it lives (the
  "settings" block) and the /health read refuses a forced engine even over a clean file (the
  config-edited-after-the-load case); the gate still never runs Turbo; the GM step's "impossible config
  rejected at load" stands (the physical gate is not opened by force).
- Also touched, honoured: MEM-11/D-020 (shared-only), PLAT-5 + Ken 12-16 (the physical stop stands),
  CFG-1 (the settings reader unchanged), ERR-12 (the one config_invalid line unchanged).

## Run constraints kept
The plan's modules only, one at a time (mem_planner_test, serve/test_server.py, tools/gate's two modules);
no GPU, no engine, no nvidia-smi; relative paths only; nothing outside the worktree read, listed or
written; scratch/ for every binary and log; no sub-agents; no questions asked; no cd, no cd .., no git
stash, no pkill -f / pgrep -f; named-path commits after each numbered step (never git add -A); no
Co-Authored-By / Claude-Session / Assisted-by lines; serve/qfn_engine.py never hand-edited (0-line diff);
this REPORT is on the repo's info/exclude (REPORT-*.md) and is committed with -f, named-path, per the
house pattern the int-p3b report set.