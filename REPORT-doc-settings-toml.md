# REPORT-doc-settings-toml - the settings.toml user page (docs only)

Base: p6-settings-complete (a8e63bb182). Branch saguaro/q1-doc-settings-toml. One commit for the page, one for this
report. Docs only: no code, no engine, no GPU. The plan (PLAN-doc-settings-toml.md) names no test module, so no test
module was run; two CPU-only checks were run to back the page's claims (below).

## What changed

One file: `docs/SETTINGS-TOML.md` (commit 5d7180fdf2, 90 lines). It is the user page the plan asks for, in plain short
sentences with no em dashes:

- Where the file lives: the schema at `config/settings.toml` (read-only reference), the user's values in the model
  config JSON's `"settings"` block (the `configs/` the setup writes, the Models page edits), the load-time validation,
  and the self-check `python3 tools/settings_schema.py <config.json>`.
- Precedence (settings.toml vs config JSON vs env): the schema decides the default of every absent key, the config's
  `"settings"` block decides every value set, a request's own sampling fields win over the config's, the old flags and
  config keys keep working with a one-line deprecation note, no key comes from a `SAGUARO_*` env (`env = false` on every
  entry), and `force_config` is config-file only.
- The 20 settings people change most, one plain line each.
- How to find any other setting: the generated table at `docs/SETTINGS.md`'s end, the schema's per-key entries, the
  validator's report, and the deprecation line.
- The over-allocation WARNING: asking for more memory than the box has gives a WARNING, never a silent refusal (CTX-3
  check at setup and load, `force_config` labelled FORCED, nothing refused within `max_context`, memory pressure never
  refuses at runtime, the one size refusal is ContextTooLong, and the start's "RAM is tight" line is a warning).

## Each claim's source line in config/settings.toml

The plan asks the report to list each claim's source line in settings.toml. Claims whose source is not settings.toml
are marked with the file they come from.

| Claim in the page | Source |
|---|---|
| The schema is one `[settings.name]` entry per setting with type, default, range, one-line doc | settings.toml:11-32 (the entry fields), :64 (`schema = 1`) |
| The user's values go in the model config's `"settings"` block | settings.toml:4-6 (header); the Models page is serve/models.py (not settings.toml) |
| A start validates the block; an unknown or invalid key stops the load naming the key and its rule | settings.toml:58-60 (the validator); rule CFG-1 (ref/SPEC-saguaro.md:250) |
| Self-check `python3 tools/settings_schema.py <config.json>` | tools/settings_schema.py:36 (docstring); settings.toml:58 |
| The schema decides the default of every absent key | settings.toml:14-18 (the `default` field) |
| A table merges over its fields' defaults | tools/settings_schema.py:340-383 (`resolve`/`_merge`); settings.toml:15-18 |
| A request's own sampling fields win over the config's | settings.toml:506 (`sampling` doc) |
| Old flags and config keys keep working; a start using one prints the line naming the key | settings.toml:6-9 and :32 (`replaces`); tools/settings_schema.py:443-453 (`deprecation_note`); wiring serve/server.py:12737, saguaro.py:15562 |
| No key comes from a `SAGUARO_*` env; every entry `env = false` | settings.toml:26-28 (the `env` field) and every entry's `env = false` line; tools/check_env_ban.py |
| `force_config` is config file only | settings.toml:73 (`force_config` doc) |
| `max_context` | settings.toml:154-161 |
| `parallel` | settings.toml:163-171 |
| `gpus` | settings.toml:173-181 |
| `host` | settings.toml:357-363 |
| `port` | settings.toml:365-373 |
| `api_key` | settings.toml:384-390 |
| `allow` | settings.toml:375-382 |
| `ram_budget_gib` | settings.toml:326-334 |
| `vram_reserve_mib` | settings.toml:336-344 |
| `idle_unload_s` | settings.toml:307-314 |
| `session_saves` | settings.toml:298-305 |
| `drafting` | settings.toml:211-218 |
| `reasoning_effort` | settings.toml:580-588 |
| `thinking_budget` | settings.toml:590-598 |
| `sampling` | settings.toml:501-506 |
| `open_browser` | settings.toml:401-407 |
| `turn_log` | settings.toml:491-497 |
| `aliases` | settings.toml:602-609 |
| `loop_guard` | settings.toml:465-471 |
| `force_config` (the 20th) | settings.toml:68-73 |
| How to find any other one: the generated table | docs/SETTINGS.md:2844-2921 (generated section); tools/gen_settings_doc.py |
| Over-allocation: the planner checks the guarantee at setup and load, stops an invalid config with numbers and a suggestion | ref/SPEC-saguaro.md:37 (CTX-3); settings.toml:73 names CTX-3 |
| `force_config: true` runs shared, labelled FORCED, with the shortfall; within `max_context` nothing is refused | settings.toml:73; ref/SPEC-saguaro.md:42 (CTX-7); ref/DECISIONS.md D-019, D-001 |
| Memory pressure never refuses a request; the one size refusal is ContextTooLong | ref/SPEC-saguaro.md:35-36 (CTX-1, CTX-2), :179 with :186-187 (the ERR-8 row and the Removed note); ref/DECISIONS.md D-038 |
| The start's "RAM is tight" line is a warning, not a refusal | serve/server.py:11320-11337 (`warn_tight_ram`) |

## Tests run and their results

The plan names no test module, so none was run. Two CPU-only checks were run to back the page:

- `python tools/settings_schema.py configs/Inkling-2-Mini-UD-Q4_K_XL.json configs/Inkling-2-Mini-UD-Q4_K_XL.1card.json configs/Hy4-Flash-Maya-S-IQ2_S.json` - exit 0 (all three real configs valid against the schema).
- `python tools/gen_settings_doc.py --check` - exit 0 (the generated table at docs/SETTINGS.md's end is in sync with the schema).

## GPU tests left to the manager

None owed. The change is one new Markdown file; no GPU code, no engine, no build, no card-side behaviour.

## Open questions

1. The plan's phrase "the over-allocation WARNING" is the manager's wording; the literal string does not appear in the
   code. The page documents the real behaviour it maps to (CTX-3/CTX-7 config-validity stop, `force_config` FORCED,
   CTX-1/CTX-2 never-refuse, and the `warn_tight_ram` start line). If the manager meant one specific log line, the page
   covers all four so the right one is there.
2. The page's precedence section describes the schema, the config and env as the plan names them. The command line's old
   flags are mentioned as "keep working" (sourced), but the flag-vs-config winner is not claimed per key, since only
   `host` and `api_key` were verified in serve/server.py:12741-12742.
3. `docs/SETTINGS.md`'s hand-written `SAGUARO_*` table above the generated section is left untouched (the env names are
   PLAN-p6-names-classify's); the new page links to it as the engine's older layer.

## Rules checked

CFG-1 (user settings typed and validated at load; an unknown or invalid key stops the load - the page says so), CFG-2
(no getenv outside the config module; every key `env = false` - the page says so), CTX-1/CTX-2 (never refuse within
`max_context`; the one size refusal is ContextTooLong), CTX-3/CTX-7 (the config-validity check and `force_config`),
ERR-12 (the load stop is the caller's; the validator is the report), ERR-8 removed (no memory refusal). VER-6/R24: this
report maps every plan clause to its commit and lists each claim's source line. No test weakened (none touched).

Operational rules: no GPU, no CUDA/HIP test binary, no engine, no nvidia-smi; stayed inside the worktree (no path
outside it read, listed or written); relative paths only; committed after each step with named paths (never `git add
-A`); no `git stash`, no `pkill`/`pgrep`, no `cd ..`; no sub-agents; no questions asked (unattended);
serve/qfn_engine.py untouched; no Co-Authored-By / Claude-Session / Assisted-by lines.