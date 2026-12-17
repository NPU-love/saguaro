# REPORT-p6-cfg7-completeness - P6 item 7: the CFG-7 completeness test

Base: the review commit a8e63bb182 (saguaro/q1-p6-cfg7-completeness; the branch carries p6-settings-complete's
4 steps + the review). Two commits: 3416457c1b (the schema gaps the scan found, fixed) and 7168bdbd8c (the
test). CPU only: no GPU, no engine, no nvidia-smi, no build; serve/qfn_engine.py 0-line diff (the engine's
reads are keyed, not edited). PLAN-p6-cfg7-completeness.md stays untracked (the shared info/exclude names it,
line 1602); this report is force-added past the same exclude (line 1603), the house way.

## The plan's clauses, and the plan's own reading of CFG-7

The plan says "Read ref/SPEC-saguaro.md CFG-7 and ref/PLAN-migration.md P6 item 7. Write the test: every
setting the code reads (env, args, config keys) is in settings.toml with type/default/doc, and nothing in
settings.toml is unread. It must fail on a planted unlisted read (show it). Fix only gaps it finds that
p6-settings-complete missed (list them)."

SPEC CFG-7 itself is the build matrix's completeness (every class compiles; a CPU test resolves every
class's representative arch to a complete, valid row) - a build/GPU-side test this run cannot run (CPU
only, no build) and that P6 items 2-3/6 own the machinery for. The plan's own description after the colon
is unambiguous - the settings completeness test - and this run carries it out as written: the plan's
"CFG-7" is the "Completeness" rule applied to settings. Flagged as open question 1.

## What changed, per plan clause

| Plan clause | Commit | What |
|---|---|---|
| "Write the test: every setting the code reads (env, args, config keys) is in settings.toml with type/default/doc, and nothing in settings.toml is unread" | 7168bdbd8c | tools/test_cfg7_completeness.py, 15 CPU tests. The scan: every argparse flag of the two entry points (serve/server.py 17, saguaro.py 63); every direct config-key read (cfg/config receivers, incl. `(cfg or {}).get`) in every module the server and setup carry (serve/*.py, test files out - a test's reads are its fixtures) + saguaro.py + the QFN engine's two draft-layer modules (engines/qfn/strata_control/drafting.py, draft_layer.py - the review's F1); the SAGUARO_* env reads through check_env_ban's own shapes and allowlist. The pin table classifies every flag and (file, key) pair: keyed (a schema entry the read names, or one of whose `replaces` it is), excluded (the reason cites the schema header's list), or not-a-setting. The checks: the scan equals the pin both ways (an unlisted read fails; a stale pin fails); every keyed read names a schema entry that resolves, and a top-level keyed read is the entry's own name or one of its `replaces`; every exclusion carries a reason; the reverse direction - every schema top-level key is read by name, or through a `replaces` old form the code carries, or as a mechanism seed (the p2a set, pinned to test_settings_schema's SEED_KEYS, each provided by resolve()); no schema entry may come from env (env = false everywhere, the ban kept); every env read in the scanned files sits in config/env_reads_allow.txt. |
| "It must fail on a planted unlisted read (show it)" | 7168bdbd8c | The PlantedReads class: a planted flag (serve/server.py + `--planted-knob`), a planted config-key read (`cfg.get("planted_key")`), a planted env read (`SAGUARO_PLANTED_READ`) and a synthetic unread schema entry each fail the completeness check, the controls pass (the real tree is clean; an entry whose old form is read is not unread). Shown live as well: `--planted-demo-knob` appended to serve/server.py failed the module (2 failures, "serve/server.py: unlisted flag reads"), the file restored byte-identical (git diff empty), green again. |
| "Fix only gaps it finds that p6-settings-complete missed (list them)" | 3416457c1b | The gaps, listed below - each keyed in config/settings.toml (4 new top-level keys, 7 new table fields: 47 top level, 79 entries), the drafting entry extended per the review's F1 schema decision, and the newly reasoned exclusions added to the file's header. No gap beyond these was fixed. |

## The gaps the scan found that p6-settings-complete missed (the list)

Keyed (new entries; every default read from the code, every key env = false, each naming the old config
key in `replaces` - none of the three real configs carries one, so no start says a word about them):

1. **mtp** - the draft layer's switch: the person's key per engines/qfn/strata_control/draft_layer.py's
   docstring ("setup keeps it when it writes the file again, the app's Models settings and `strata launch
   --mtp off` write it, and every start applies it"); read by draft_layer.is_off at serve/qfn_engine.py:4074
   and by drafting.py. The review's F1. [settings.mtp] bool, default true (only an explicit false is off),
   DRAFT-1, replaces ["mtp"].
2. **user_args** - "the options the person set by hand, over the generated ones at every start"
   (strata_control/user_args.py; #3216 #3215 #3270), read at serve/qfn_engine.py:4059. [settings.user_args]
   array of string, default [], CFG-1, replaces ["user_args"].
3. **vram_elastic** - the setup WRITES it (saguaro.py:11778, one NVIDIA card at parallel 1, where the
   batch slots have no room to give the encoder) and the engine reads it (serve/qfn_engine.py:4101 ->
   --vram-elastic). [settings.vram_elastic] bool, default false, MEM-12, replaces ["vram_elastic"].
4. **mcp** - the MCP client's limits block, read by serve/mcp.py's settings_from (timeout_s,
   start_timeout_s, max_result_chars, max_rounds; the reader refuses 0 and below, ignores an unknown key
   with a line). [settings.mcp] a table of those four fields, no defaults (an absent field stays absent,
   the client's own default applies), CFG-1, replaces ["mcp"].
5. **vision.elastic_mib / vision.elastic_idle_s / vision.elastic_keep_s** - the elastic reader's own
   tunables, read in the vision section (serve/qfn_engine.py:3572-3574); the setup writes elastic_mib
   where it writes vram_elastic (saguaro.py:11746). Fields without defaults (the engine's 2048 / 30 / 600
   named in the docs, the vision.max_tokens precedent), MEM-12.
6. **drafting, extended** (the review's F1 schema decision): the QFN engine reads the SAME config key
   with its own drafter vocabulary (strata_control/drafting.py's MODES: auto | mtp | dflash2 | off; an
   unknown value falls back to auto) while the name was taken by the setup's semantics (auto | measure |
   on | off). The entry's choices are now the union (auto, measure, on, off, mtp, dflash2), `replaces`
   names the config key "drafting" too, and the doc names both readers. One key, the two vocabularies,
   both documented.

Excluded, each now reasoned in config/settings.toml's header (the scan's other unlisted reads - none of
them a user setting):

- **the QFN engine's own 13 keys** (batch_telemetry, effort_position, engine_ready_s, engine_silence_s,
  exit_save_timeout_s, expert_profile_save, expert_profile_save_every, gpu_order, hip_ordinal, pool_cores,
  repeatable, split_skip_if_fits, vram_segment_mib): operational/experimental knobs read from the run
  config with the engine's own defaults; nothing in this tree's setup, server or app turns them
  (verified: no writer outside the engine's own docstrings/prints - hand-edits only).
- **the Turbo toggle's record** (serve/models.py: turbo_enable writes the config's "turbo" -
  since/before/args/env/parallel/applied/one_at_a_time - turbo_info/turbo_disable read it): the
  mechanism's state, not a setting; the schema's turbo seed is ARCH 4's availability/level form (DET-6).
- **the MCP server descriptors' own fields** (command, args, env, cwd, url, type, headers - serve/mcp.py
  reads them off each server entry): mcp_servers is free, the subtables are the user's own.
- **the tokenizer extract's pre / vocab_size** (saguaro.py:12332): not config keys at all - the scanner's
  receiver (`cfg` there is STK.extract's return) pinned not-a-setting with the reason.

The p2a seeds (force_config, memory_mode, ram_cap_mib, vram_cap_mib, full_context_conversations,
ignore_machine_profile, turbo) are read by no entry point yet - the reverse direction accepts them as the
mechanism seeds (settings_schema.validate/resolve reads and provides them; the consumption is P3's), and
pins the seed set to test_settings_schema's SEED_KEYS.

## Files changed (git diff a8e63bb182..HEAD: 4 files, +746/-9)

- config/settings.toml (the 4 new top-level keys + 7 new fields, the drafting union, the header's new
  exclusion bullets)
- docs/SETTINGS.md (the generated section regenerated: 79 keys, 47 top level)
- tools/test_settings_schema.py (COMPLETE_KEYS and EXPECTED_DEFAULTS grown to the 47; the comment names
  the completeness test)
- tools/test_cfg7_completeness.py (new: the test, 626 lines)

No engine file (serve/qfn_engine.py 0-line diff), no CMake, no generated C++ header, no spec.lock change
(none of the touched tests is pinned there), no CHANGELOG (release-time only, the house pattern), no env
read added or renamed (the ban's pin kept; config/env_reads_allow.txt untouched).

## Tests run and their results (the plan's modules and the ones the schema change touches, one at a time)

- `python -m unittest tools.test_cfg7_completeness` - Ran 15 tests, OK (the plan's test: the scan==pin
  both ways, the keyed reads resolve, the reverse direction - all 47 keys read - the env clause, the
  planted-read self-tests).
- `python -m unittest tools.test_settings_schema` - Ran 43 tests, OK (the validator accepts the complete
  file at 47 keys; the seed keys kept verbatim; the 1.3.10-behaviour defaults pin extended to the four
  new keys - no-force/no-caps behaviour kept).
- `python -m unittest tools.test_settings_mapping` - Ran 18 tests, OK (no old form maps to two keys -
  the five new replaces entries collide with none; the plan's examples still map).
- `python -m unittest tools.test_gen_settings_doc` - Ran 17 tests, OK (the committed section IS what the
  schema gives; a tampered value fails --check).
- `python tools/settings_schema.py configs/Hy4-Flash-Maya-S-IQ2_S.json configs/Inkling-2-Mini-UD-Q4_K_XL.json` -
  exit 0 (both real configs valid against the 47-key file).
- `python tools/gen_settings_doc.py --check` - exit 0.
- The planted-read demo (the plan's "show it"): `--planted-demo-knob` appended to serve/server.py -> the
  module FAILED (2 failures: the pin test's "serve/server.py: unlisted flag reads", and the PlantedReads
  control asserting the real tree clean); the file restored byte-identical (git diff empty), the module
  green again (15 OK).
- The deprecation note over the three real configs: unchanged from p6-settings-complete's (gpu/host/
  reasoning_effort/sampling/tokenizer/vision - the forms that job keyed); none of the five new replaces
  entries fires on any of them.

The serve suite was NOT run: the plan names this run's test; the schema change is additive (the new keys'
defaults are no-ops, nothing reads the settings block yet - P3 wires it) and no serve code changed. Flagged
for the manager's full-tree pass as open question 7.

## GPU tests left to the manager

None owed: no GPU code, no engine, no build, no card-side behaviour - the diff is a schema file, the
generated docs section, two test files. (The SPEC CFG-7 build-matrix test - every class's fat-binary
targets complete - is a separate, build/GPU-side test this run's plan description does not ask for; see
open question 1.)

## Open questions

1. The plan cites SPEC CFG-7 (the build matrix's completeness) but describes the settings completeness
   test; this run carries the description. If the manager also wants the build-matrix CFG-7 test (every
   class resolves to a complete, valid row; fat-binary targets), it is P6 items 2-3/6's machinery and
   needs a build - owed to the manager's GPU pass.
2. The scan's known limits (stated in the test's docstring): a receiver the patterns do not name (a
   vision section passed as `vcfg` - e.g. serve/server.py:3500's `vcfg.get("resident")`, the key IS in
   the schema as vision.resident, the read shape is outside the pin), a key read through a module
   constant (strata_control/user_args.py's USER_KEY - the entry file's direct read at
   serve/qfn_engine.py:4059 IS pinned), a call split over lines, a name built at runtime. The pin covers
   what the patterns see; the reverse direction asks the stronger question (is every schema key read
   SOMEWHERE). A read that moves to another shape is a read the next review sees - the house pattern
   (check_env_ban.py lists its own limits the same way).
3. The drafting union is this run's schema decision for the review's F1 (one key, the two vocabularies,
   the doc naming both readers). A reviewer may prefer a separate key for the engine's drafter choice -
   but the engine reads the config key "drafting" itself, so a separate settings key would not be the
   key the engine reads; the union keeps the name honest.
4. settings.mcp's float fields carry min = 0 (the schema's bounds are inclusive) while the reader refuses
   0 and below - the docs name the reader's rule; the schema has no exclusive bound.
5. The QFN engine's 13 excluded keys are excluded because nothing in this tree turns them; if the app
   later writes one, it becomes a setting - the pin forces the review at that moment (the scan==pin check
   fails on the new write's read).
6. The "turbo" name collision (the Models page's toggle record vs the schema's ARCH 4 availability/level
   seed) is documented in the header and the pin's reason; the reverse direction counts the seed as read
   through the mechanism. If P8's Turbo registry consumes the seed, the page's record may want its own
   name.
7. The serve suite is unrun here (the plan names this run's test); the schema change is additive and no
   serve code changed - an output-exactness assertion in an unnamed serve test could in principle see the
   new keys only through the deprecation note, which fires on none of the three real configs.

## Rules checked

CFG-1 (user settings typed and validated at load: the schema grows to every read setting, each entry with
type/default/doc/rule; the validator's pins kept and extended, none weakened), CFG-2 (no getenv outside
the config module: no env read added; every key env = false, pinned; the ~2,424 env names left to
p6-names-classify and the allowlist), CTX-7 (force_config config-file only - unchanged, the seed kept),
DRAFT-1 (mtp, drafting, drafter), MEM-12 (vram_elastic and the vision.elastic_* fields - the encoder's
loan), MEM-10 (vram_reserve_mib - unchanged), VER-6 / R24: this report maps every plan clause to its
commit; no test weakened - test_settings_schema's pins were EXTENDED (COMPLETE_KEYS 43 -> 47,
EXPECTED_DEFAULTS 43 -> 47, the seed subset pin and the top-level-default refusal pin re-pinned
unchanged), and the new module adds checks, replacing none.

Operational rules: no GPU, no CUDA/HIP test binary, no engine, no nvidia-smi; stayed inside the worktree
(no path outside it read, listed or written - the one absolute path that appeared, in a failing assert's
output before the fix, was this test's own bug, fixed and re-run clean); relative paths only; temp files
and the plant backup under scratch/; committed after each step with named paths (never git add -A); no
git stash, no pkill/pgrep, no cd ..; the plan's test module run one at a time; no sub-agents; no
questions asked (unattended); serve/qfn_engine.py untouched (no engine change to extract); no
Co-Authored-By / Claude-Session / Assisted-by lines.