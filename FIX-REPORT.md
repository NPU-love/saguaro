# FIX-REPORT.md - p3-force UPDATE 1 rework: REVIEW-RESULT.md (VERDICT: FIX-FIRST) against PLAN-p3-force.md (incl. UPDATE 1)

Branch `saguaro/q1-p3-force`, from the review's HEAD (25d76d91cc) - eight commits: the rework's seven steps
(one per numbered step of UPDATE 1's items, plus the docs reconciliation), then the load_plan_test
qualification follow-up, then this report. The review's single FIX-FIRST subject - the UPDATE 1 conformance
gap (items 1, 2, 4, 5 missing: the branch implemented the SUPERSEDED force_config design) - is FIXED here by
reworking the branch to UPDATE 1: NO force_config setting at all, over-allocation REPORTING only. The run
brief ("fix every FIX-FIRST finding ... decide and carry on") is the sanction UPDATE 1 item 5's cross-plan
reach needs; nothing is deferred. CPU-only run: no GPU, no engine, no nvidia-smi; the GPU work is listed for
the manager at the end. Every finding of the review is answered below - what changed, or why not.

## The FIX-FIRST finding - UPDATE 1's binding items - FIXED

| UPDATE 1 item | status | commit |
|---|---|---|
| 1 - planner: guaranteed/configured/short_by/pin_failed; NO forced field, NO setting | done | a9d8075f3b |
| 2 - engine: OVER-ALLOCATED:/PIN FAILED: loads + INFO facts; /metrics saguaro_overallocated + shortfall{where} + saguaro_pin_failed; /health overallocated/pin_failed | done (engine d737601194, server 1bbced4f98) |
| 3 - request time unchanged | done (the rework adds nothing at request time: the facts exist only at the load's plan points - re-verified) |
| 4 - gate refuses on /health overallocated/pin_failed; ALL force_config handling removed; tested | done | 87c161b56d |
| 5 - force_config deleted wherever it exists (settings, docs, tests); unknown-key case: one warning, else ignored | done (settings layer + warning path 2da64ba750, tools/docs 4eb8c2001a, ref docs + D-041 dda06010ee) |
| follow-up - load_plan_test's ambiguous over_allocated_line call qualified | done | 12adde58af |

### Item 1 - the planner (a9d8075f3b)

`runtime/mem/include/saguaro/mem/planner.hpp`: `PlanConfig.force_config` and the fixture parser's
`force_config` key are gone (an old fixture naming it is an unknown key now - the fixture format is the
test/`--plan` format, not the config code; no fixture in the tree names it). `PlanResult` loses `forced`
and gains `pin_failed` (default false - the failed-pin half arrives with p3-memory-modes; the field and the
load path are ready for it). `plan()` fills `configured`/`guaranteed`/`short_by` on every over-allocated
plan (the old `force_config && !valid` gate becomes `!valid`; the N4 unified-pool summing is untouched
inside it); a valid-but-pin-failed plan gets `guaranteed == configured` (the report shape for the PIN
FAILED line). `forced_line` becomes `over_allocated_line` (the UPDATE 1 line: `OVER-ALLOCATED: guaranteed
..., configured ..., short ...`), `pin_failed_line` joins it (`PIN FAILED: ... running shared`),
`runs_shared`'s rule is restated for the pin (a failed dedicated pin continues shared, never dedicated),
`to_string`'s foot carries the one line, and `to_json` carries `"overallocated"`/`"pin_failed"`/
`"configured"`/`"guaranteed"`/`"short_by"` ONLY for an over-allocated or pin-failed plan - a valid plan's
`--plan --json` bytes stay the pre-p3-force's, byte for byte (N3's feature-off rule with "off" now meaning
a valid plan; the absence pins say so). `tests/mem_planner_test.cpp` rewritten for the new shape: the
forced pins become over-allocation pins (the plan's Mac pin stands - guaranteed 2 x 816708, configured 2 x
1048576, the one `unified pool` entry 6306782827 B, now pinned against `over_allocated_line`), the parser
pin now pins `force_config` as unknown, the pin-failed report shape is pinned. Verified: mem_planner_test
recompiled (`-std=c++17 -Wall -Wextra`) and run, **234 checks OK rc 0** (229 before).

### Item 2 - the engine and the server's facts (d737601194, 1bbced4f98)

`engines/qfn/src/program/generate.cpp`: `plan_config_of` drops the force_config ride; the guarantee
point's forced branch is gone. A valid, unpinned-failed plan prints the table + the guaranteed line +
`INFO over_allocated=0` exactly as before; an over-allocated or pin-failed plan LOADS with the plan table
whose foot carries the ONE loud line (`OVER-ALLOCATED: ...` / `PIN FAILED: ... running shared` - M1's
one-line shape kept), the dedicated->shared downgrade note keyed on `runs_shared(r.pin_failed, ...)` (N5's
rule-called shape kept), and the INFO facts `over_allocated=1 plan_shortfall_bytes=N` +
`overallocation_short_<where>_bytes=N` + `pin_failed=1`. The old `WARNING:` print
(`strata::core::over_allocated_line`) is REPLACED by the table line - UPDATE 1's one loud line subsumes
it; the function stays in `load_plan.hpp` (p3-plan-at-load's tested surface), with the header's docstring
saying so (disclosed below). `serve/server.py`: /metrics exports `saguaro_overallocated 1`, one
`saguaro_overallocation_shortfall_bytes{where}` sample per INFO `overallocation_short_<where>_bytes=`
fact and `saguaro_pin_failed 1`; /health says `overallocated: true` / `pin_failed: true` (UPDATE 1's
names; the old `over_allocated` /health key is renamed away - nothing in the tree reads it, the gate and
the later UI work read UPDATE 1's). The engine's INFO fact name `over_allocated=` stays p3-plan-at-load's
(the server maps fact -> /health key; the valid load's `over_allocated=0` says nothing, as before).
`serve/qfn_engine.py` and `serve/web/` keep 0-line diffs (the INFO parser is generic - the new facts ride
it with no driver change; this tree has no tools/saguaro/extract_qfn_engine.py and no engines/qfn/serve/ -
serve/server.py IS the source, so there is nothing to regenerate). `serve/test_server.py`'s ForcedFacts
becomes OverAllocationFacts (4 tests: both facts + the per-line samples + /health, absent-while-silent, a
guaranteed load's `over_allocated=0` says nothing, a failed pin alone is its own flag).
`serve/test_paul_kv_180k.py`'s guarantee-point and /health pins follow the new shape (the module's run
stays owed - not in the plan's Run-ONLY list). Verified: generate.cpp syntax-checked rc 0
(`g++ -std=c++20 -fsyntax-only -DSTRATA_VERSION` with the engine's include dirs and the CUDA toolkit's
headers - CPU-only; the full builds stay with the manager); scratch/force_block_check.cpp updated to the
post-rework engine shape and recompiled+run rc 0; **serve/test_server.py 252 tests OK rc 0** (251 before).

### Item 4 - the gate (87c161b56d)

`tools/gate/run.py`: `forced_health_refusal` becomes `overallocated_health_refusal` - /health
`overallocated: true` refuses (the load ran an over-allocated plan; fix: lower the context / the
conversations at once / the caps) and `pin_failed: true` refuses too (D-020: the load continued shared;
fix: prepare the OS for the dedicated promise or run shared). The check is named `over-allocated engine`
(the N6 skip-list order kept: between config and gpu claim). `config_refusal` drops the force_config
reads ENTIRELY - the P0 top-level read that pre-existed at the base AND the branch's settings-block read
(UPDATE 1 item 4: "remove any force_config handling it has"); the Turbo refusal stays. A config still
naming force_config now PASSES the config check (pinned) - it is the settings code's warning-and-ignore
case (item 5), not the gate's. `tools/gate/test_gate_run.py` follows (the force_config refusals become a
passes pin, the health tests pin both facts, the end-to-end run_gate refusal uses overallocated).
Verified: **test_gate_run.py 49 OK rc 0** (50 before: the two force_config refusal tests became one
passes test), **test_gate_fold.py 37 OK rc 0** (the fold's run_gate calls pass no health - unchanged).

### Item 5 - force_config deleted wherever it exists (2da64ba750, 4eb8c2001a)

Settings layer (2da64ba750): `settings_file.hpp` loses `Settings.force_config`, the `kSettingsKeys` entry
and the parse branch; the ONE warning path UPDATE 1 names is added - a config still naming force_config
gets one stderr warning at load and is otherwise ignored, its value not even read (every other unknown key
still stops, CFG-1). `config/settings.toml` loses the `[settings.force_config]` block (the schema's
top-level entries are the six that remain). `tools/settings_schema.py` gains `REMOVED_KEYS =
{force_config}` - `validate()` does not report them and `resolve()` drops them, so the server never
refuses an old config over the key; `removed_keys_found()` names them for a caller that wants to warn.
`tools/check_env_ban.py` + the allowlist header: the CTX-7-for-force_config mentions gone (the env ban
stands on CFG-2). Tests follow: `settings_file_test.cpp`'s force_config pins become withdrawn-key
acceptance pins (any value accepted, defaults stand; M2's env block and its guarded `set_env` helper are
removed WITH the feature they tested), `tools/test_settings_schema.py` pins the ignore-and-drop,
`serve/test_settings_load.py`'s wrong-type/listed pins move to keys that remain and a withdrawn-key test
pins the server does not refuse it.

Tools/docs (4eb8c2001a): `saguaro.py` - the CTX-8 update offer's choice (2) was "set settings.force_config:
true"; it becomes "keep the config as it is - it loads, the over-allocated part flagged"
(`offer_invalid_plan` returns "keep", writing nothing, reusing `setup_plan_keep_said`; the update goes on
with the user's EXPLICIT keep - D-033's "never silently force" stands, and there is no force to force with
any more); `config_is_forced` and the setup's "already forced - left alone" branch are removed (a config
still naming force_config gets the ordinary offer). `tools/release_gate.py`'s impossible-config skip line:
the "run under force_config labelled FORCED" half is retired with the setting, the refusal-at-load half
stays owed (the check is not wired into the step); `tools/qwen4/long_ctx_check.py` and
`docs/RELEASE-CHECKS.md`'s copies follow. Tests follow: test_update_check's choice-2 test pins the keep
(config byte-unchanged, no backup, update goes on), test_setup_plan's "already forced is left alone"
becomes "naming force_config gets the ordinary offer" and the `config_is_forced` pins go,
test_release_gate's skip-line pins follow.

Docs reconciliation (dda06010ee): see the next section - the review's reasons 1 and 2.

## The review's four deferral reasons (Why-FIX-FIRST notes 1-4) - answered

1. **UPDATE 1's dangling D-row** ("see DECISIONS.md, the newest D- row"; the newest was D-040) - FIXED:
   DECISIONS.md gains **D-041** (Ken 12-17, UPDATE 1): force_config WITHDRAWN, p3-force is over-allocation
   reporting only, the gate refuses on /health overallocated/pin_failed, an old config naming force_config
   gets one warning and is ignored - superseding the force_config halves of D-019/D-020 (noted in place,
   the D-015 pattern) and of D-033's offer choice (2). The row UPDATE 1's reference pointed at now exists.
2. **The landed SPEC contradicting UPDATE 1** (CTX-7 still naming force_config/saguaro_forced/FORCED) -
   FIXED: SPEC CTX-7 is amended to the report-never-refuse rule (the amendment dated and marked, the
   DECIDED history kept), CTX-8's choice (2) to "keep it as it is", MEM-11's failed-pin stop to
   "continues shared, reported", OBS-3/OBS-4/SCHED-9a/MEM-5/VER-4's FORCED mentions to the new names.
   ARCH-saguaro.md follows: 5.2a becomes "Over-allocation reporting" (the withdrawal noted in place),
   5.2b's choice (2), the pin-failure paragraph, the settings key list, the P2a note, the metrics list and
   the GS row. UPDATE 1 and the SPEC now hold together. (The three files were untracked under the shared
   info/exclude's `ref/` rule and are force-added past it with named paths - the house way, 4928e72ec7's
   pattern; the rest of ref/ stays out as it was. PLAN-migration.md and P3-BREAKDOWN.md are historical
   plan records and are left as written - P3-BREAKDOWN carries its own 12-16 CHANGE note.)
3. **UPDATE 1 item 5 reaching beyond the branch** (the base's pre-existing `Settings.force_config` and the
   P0 gate refusal - other plans' landed work) - DONE, the review's own recommendation (a): the run brief
   ("fix every FIX-FIRST finding", unattended, "decide and carry on") is the sanction, and UPDATE 1 item 5
   is explicit ("delete force_config wherever it exists (settings, docs, tests)"). The deletion is the
   cross-plan change UPDATE 1 itself orders; the warning-and-ignore path (item 5's own clause) is what
   keeps old configs alive through it, and the P0 gate refusal's removal is item 4's explicit "remove any
   force_config handling it has". Disclosed here as the deliberate, ordered consequence it is.
4. **The breakdown questioning the job** ("p3-force (likely dropped)", pointing at DECISIONS-ken-p3.md -
   a file NOT in this worktree) - NOT FIXABLE HERE, disclosed: DECISIONS-ken-p3.md is Ken's file and is
   not in the tree (generate.cpp's own p3-plan-at-load comment references it too); fabricating it is not
   mine to do. UPDATE 1 (Ken 12-17) is the binding, newest instruction and is what this branch now
   implements; the breakdown's "likely dropped" note is a historical record left as written. If Ken drops
   UPDATE 1 the rework here is the record of what it would have taken.

## The previous round's findings - carry-over status under the rework

- **M1 (the line printed twice)** - CARRIED: the one loud line rides the table's foot (now the
  OVER-ALLOCATED / PIN FAILED foot; no standalone print anywhere).
- **M2 (unguarded setenv in settings_file_test)** - MOOT, disclosed: the env block (and with it the
  guarded `set_env` helper) is deleted WITH force_config - the feature the env test guarded no longer
  exists. No setenv/unsetenv remains in that test; the MSVC concern goes with it.
- **N3 (to_json grew fields on every plan)** - CARRIED: the report fields ride ONLY an over-allocated or
  pin-failed plan; a valid plan's `--plan --json` bytes are the pre-p3-force's, byte for byte (the
  absence pins pin it).
- **N4 (duplicate "unified pool" label sets)** - CARRIED: the summing logic is untouched inside the new
  gate; the Mac pin (one entry, 6306782827 B) stands.
- **N5 (runs_shared defined but never called)** - CARRIED: the downgrade note still CALLS the rule, now
  keyed on `r.pin_failed` (dedicated + failed pin -> the note; behaviour unchanged in this tree, where
  pin_failed is always false - the note fires with p3-memory-modes' pin check).
- **N6 (gate skip-list order)** - CARRIED: the skip list keeps the normal order; the order pin follows the
  check's new name (`over-allocated engine`).
- **N7 (the downgrade note precedes the machinery)** - NOT CHANGED, agreed: still fine today, still a
  follow-up with p3-memory-modes (UPDATE 1's PIN FAILED line now exists in the planner's vocabulary for
  it to key on).

## Naming and shape decisions (disclosed)

- The engine's INFO fact name `over_allocated=` stays p3-plan-at-load's (the server maps it to UPDATE 1's
  /health key `overallocated` and /metric `saguaro_overallocated`; the valid load's `over_allocated=0`
  exports nothing, as before). The new facts are `overallocation_short_<where>_bytes=` and `pin_failed=`.
- `strata::core::over_allocated_line` (the WARNING builder) is now UNUSED by the engine - the engine
  prints the planner's table + foot line instead (UPDATE 1's one loud line). The function stays in
  load_plan.hpp, tested by load_plan_test.cpp, with the header's docstring saying so. Retiring it is a
  p3-plan-at-load follow-up, not this branch's to make (the N5 precedent cuts both ways: a tested,
  documented line builder with its own CPU test, kept on purpose and disclosed here).
- `load_plan_test.cpp`'s `over_allocated_line(r)` call is qualified to `strata::core::` (12adde58af): the
  rework's `saguaro::mem::over_allocated_line` made the unqualified call ambiguous there (a compile error
  the rebuild surfaced; the two names are each layer's own and both stay).
- saguaro.py's update-flow choice (2) changes meaning (force -> keep): the update proceeds with the
  config the user explicitly kept. D-033's stop-on-invalid stands for the unattended path (it stops
  before switching, as before); the terminal path now offers keep-cancelled-stay instead of
  keep-forced-cancelled-stay, because forced no longer exists.
- `runtime/sched/tests/displace_test.cpp`'s "FORCED shortfall" check labels are UNCHANGED: they describe
  the equal-rank deadlock scenario in another plan's self-contained CPU test (no force_config code, no
  planner API); renaming them is cosmetic churn outside UPDATE 1's scope.
- DECISIONS.md's old rows (D-019/D-020/D-033) carry superseded-in-place notes (the D-015 pattern); their
  text is not rewritten - the log is a record.

## Tests run (the plan's modules only, one at a time, CPU-only)

- `tests/mem_planner_test.cpp`: fresh compile (`-std=c++17 -Wall -Wextra`) and run - **234 checks OK rc 0**
  (229 before; the forced pins re-pinned as over-allocation pins).
- `serve/test_server.py`: **252 tests OK rc 0** (251 before - ForcedFacts' 3 tests became
  OverAllocationFacts' 4; run again as the final regression after the settings-layer commits).
- `tools/gate/test_gate_run.py`: **49 tests OK rc 0** (50 before). `tools/gate/test_gate_fold.py`:
  **37 tests OK rc 0** (unchanged count; the fold's run_gate calls pass no health).
- The mem-plan CLI over the four production fixtures (the planner, CPU-only): mac rc 1 with the
  `OVER-ALLOCATED: guaranteed 2 x 816708, configured 2 x 1048576, short 5.87 GiB unified pool` foot;
  mangonel/mortar/paul rc 0, output shape unchanged.
- Compile checks only, NOT run (not in the plan's Run-ONLY list): settings_file_test (`-std=c++17 -Wall
  -Wextra` rc 0), load_plan_test (rc 0), generate.cpp syntax-check (rc 0, re-verified after every engine
  edit), scratch/force_block_check (the post-rework engine shape, compiled AND run rc 0 - the one
  OVER-ALLOCATED foot line, the INFO facts, the PIN FAILED shape).
- Lints: `tools/check_env_ban.py` rc 0 (3118 reads, all allowlisted); `py_compile` rc 0 on every touched
  Python file; `serve/qfn_engine.py` and `serve/web/` 0-line diffs re-verified against the base.
- NOT run, owed to the manager (not plan-named): `ctest -R settings_file_test`,
  `serve/test_settings_load.py`, `tools/test_settings_schema.py`, `tools/test_update_check.py`,
  `tools/test_setup_plan.py`, `tools/test_release_gate.py`, `serve/test_paul_kv_180k.py` (its pins I
  rewrote - the pinned strings verified present by grep).

## GPU / owed to the manager (none run here - no GPU, no engine, no nvidia-smi)

1. The engine's full builds (CUDA/HIP/Metal) carrying the generate.cpp rework: only `-fsyntax-only`
   happened here (CPU); the builds and every GPU run stay with the manager.
2. `ctest -R settings_file_test` (CPU): the withdrawn-key acceptance pins (a config naming force_config is
   accepted, any value, defaults stand) and the stderr warning path. The M2/MSVC note is MOOT - the env
   block that needed the guarded helper is gone.
3. `serve/test_paul_kv_180k.py` re-run: its guarantee-point and /health pins were rewritten to the new
   engine/server shape (strings verified present by grep; the module is not in the plan's Run-ONLY list).
4. CB2's over-allocated smoke on a GPU box (P3-BREAKDOWN item 9's acceptance): the load now expects ONE
   `OVER-ALLOCATED: ...` line at the plan table's foot (NOT a FORCED line - M1's one-line shape), the
   /metrics `saguaro_overallocated 1` + `saguaro_overallocation_shortfall_bytes{where}` samples, /health
   `overallocated: true`, and the gate's `over-allocated engine` refusal over a live /health.
5. The gate's production wiring: STILL no caller passes `health=` to run_gate/gs_checks (release_gate.py
   reads /health for readiness only) - `overallocated_health_refusal` is dead code in production until
   some flow reads live /health and passes it (the review's owed 5, unchanged by the rework).
6. The runs of the touched non-plan-named test modules listed above (settings/schema/setup/update/
   release-gate/paul-kv).
7. p3-memory-modes' pin check will SET `pin_failed` - the field, the PIN FAILED load line, the shared
   downgrade note, the /metrics + /health facts and the gate's refusal are all in place and ready for it.
8. DECISIONS-ken-p3.md (referenced by generate.cpp's p3-plan-at-load comment and P3-BREAKDOWN) is not in
   this worktree - Ken's file; nobody can attach it from here.
9. D-041 records Ken 12-17's UPDATE 1 as signed (the UPDATE's own wording); if Ken wants the row worded
   differently, it is one line in ref/DECISIONS.md.

## Run constraints kept

Relative paths only; nothing outside the worktree read, listed or written (every compile, binary and log
under scratch/u1/ and scratch/; the mem-plan run reads tests/fixtures/ only); no cd, no cd .., no git
stash, no pkill -f / pgrep -f; no sub-agents (every step done by hand, one request at a time); the plan's
test modules only, one at a time; no GPU anything (no CUDA/HIP test binary run, no engine run, no
nvidia-smi - the "[saguaro] ... GPU" lines in the test_server run are the test suite's own fake-engine
output); named-path commits after every step, never git add -A; no attribution lines; the ref/ trio is
force-added past the shared info/exclude with named paths (the house way) and is the only -f add.