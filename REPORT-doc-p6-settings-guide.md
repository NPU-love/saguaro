# REPORT-doc-p6-settings-guide.md

Task: `PLAN-doc-p6-settings-guide.md` (role: coder) - user docs for 1.4's `config/settings.toml` + `tuning/*.toml`
(P6 items 1, 2, 6, 7 landed). Docs only. Base: int-p6a (HEAD `3a4977c09b`).

## What changed

One file written and committed: `docs/SETTINGS-1.4.md` (297 lines, commit `54ff688d44`). No code edited; no
test module run (the plan names none - it is a docs task); no GPU, no engine, no nvidia-smi; no path outside the
worktree read, listed or written; relative paths only; no sub-agents; no questions asked; no `cd`, no `git
stash`, no `git add -A`; no attribution lines.

The doc covers the plan's five required parts, each checked against the code by grep:

- **(a) What a user sets where** - the schema (`config/settings.toml`, the reference, not edited) vs the model
  config's `"settings"` block (the user's values) vs a request's own sampling fields (win over both); the
  precedence order; the old flags and old config keys keep working and a start using one prints the settings key
  that replaces it; no setting comes from a `SAGUARO_*` env var (every entry `env = false`, CFG-2);
  `force_config` is config-file only; the self-check `python3 tools/settings_schema.py <config.json>`.
- **(b) Capability classes and untested cards** - the twelve capabilities declared per class and never
  inherited (CFG-5): `dp4a, mma_f16, mma_i8, bf16, cp_async, fp8, wgmma_sm90a, tcgen05_sm100a, wmma_gfx11,
  wmma_gfx12, mfma, simdgroup_mm`; the class tree in `tuning/*.toml` (`[[class]]`: id, match, tuning_parent,
  arch_specific, tuning_cut, `[class.capabilities]`) - the NVIDIA Pascal->Blackwell line, AMD's gcn5/cdna roots
  and chained RDNA line, Apple M1<-M2<-M3/M4, the x86/arm CPU feature accumulations; the resolve order (CFG-4:
  override > machine profile > exact-arch row > capability class > parent class(es) > backend generic > global
  generic); an untested card runs through its class's defaults (PLAT-2).
- **(c) The calibrate driver** - the CLI and the seven families (`strata glm ds4-tp draft ds4 mm3-prefill
  qfn`), what it measures per engine, what it writes (`var/tuning/<device-key>.toml`, CFG-6; the box's own
  measurement wins over the compiled exact-arch row, D-024) and the guardrails (exact tuning fields only,
  evidence per entry, validity by `tuning_abi` + `driver_major`, S-16).
- **(d) The start line that says which tuning row was picked** - stated honestly: no code in this tree prints one
  yet (the compiled tuning table and the machine profile are data nothing reads yet; the resolver and the kernel
  registry are later P6 items). The lines that do exist are listed: the OBS-4 load table
  (`mem_ledger.say_load_table`, `serve/mem_ledger.py:92`, called at `serve/server.py:12355`), the deprecation
  note (`settings_schema.deprecation_note`, `tools/settings_schema.py:443`, called at `serve/server.py:12737` /
  `saguaro.py`), the GLM env-tuning report (`include/maya/platform/env_report.hpp`), and `apply_arch_defaults`
  (`engines/qfn/src/program/generate.cpp:3876`).
- **(e) Migration** - the `SAGUARO_*` env switches stay environment variables (their 1.4 home is still env,
  documented in `docs/SETTINGS.md`, allowlisted in `config/env_reads_allow.txt`; `tools/migrate_env_names.py`
  renames a config's old env names), plus the full old-flag/config-key -> settings-key table from every
  `replaces` entry in `config/settings.toml` (38 rows, lines 171-708).

## Files

- `docs/SETTINGS-1.4.md` - written and committed (`54ff688d44`).
- `REPORT-doc-p6-settings-guide.md` - this report, force-added past the shared `info/exclude` that names it
  (`/data/llm/maya/.git/info/exclude:1747`), the house way (`REPORT-int-p6a.md`'s precedent `638d0956e5`;
  `REPORT-int-14b.md`'s `edc1808e66`).

## Tests run

None. The plan is a docs task and names no test module; no code was edited, so no test module was run. Every
name written in the doc was checked against the code by grep (the `replaces` values at `config/settings.toml`
lines 171-708, the class ids and capabilities at `tuning/qfn.toml`, the calibrate driver's CLI and families at
`tools/calibrate_driver.py` / `tools/calibrate_driver/profile.py`, the deprecation note and load-table call
sites, the env-switch layer at `tools/gen_env_switch_table.py` / `tools/migrate_env_names.py` /
`config/env_reads_allow.txt`).

## GPU tests left to the manager

None. The task is docs-only; no GPU code was touched or run.

## Open questions / deviations

- **The report committed against the plan's "untracked" note.** The plan says "REPORT-doc-p6-settings-guide.md
  untracked"; the task instruction is to write **and commit** the report. Committed it and disclosed the
  deviation here - the house precedent (`REPORT-int-p6a.md` committed against its plan's untracked note,
  disclosed as its O2; `REPORT-int-14b.md`'s `edc1808e66`).
- **The row-pick startup line does not exist in this tree.** The plan asks "how to read the startup line that
  says which tuning row was picked"; no such line exists yet - the compiled tuning table
  (`include/saguaro/config/tuning_table_generated.hpp`) and the machine profile (`var/tuning/<device-key>.toml`)
  are both present as data but nothing reads them, and `tools/gen_tuning_table.py` deliberately mints no
  `tuning_abi` (the kernel registry and the resolver are later P6 items). The doc states this and lists the
  lines that do exist, rather than inventing a line.
- **The `SAGUARO_*` env switches are not migrated to `settings.toml`.** The plan's migration table asks for
  "every 1.3.x `SAGUARO_*` env switch a user is likely to have set" and its 1.4 home. The honest answer,
  verified in the code: these switches are the engine's own older layer and are **not** moved into
  `settings.toml` (every `settings.toml` entry says `env = false`; the old reads are allowlisted in
  `config/env_reads_allow.txt`). Their 1.4 home is still the environment / a config's `"env"` block, documented
  in `docs/SETTINGS.md`. The doc's migration table therefore maps the old flags and config keys (the `replaces`
  values) to their `settings.toml` keys, and explains the `SAGUARO_*` layer separately, rather than inventing a
  per-switch migration that the code does not carry.
- **`VERSION` reads `1.3.10`** while the plan targets 1.4 docs; the doc is titled for 1.4 as the plan directs.
- **`engines/qfn/serve/server.py` does not exist in this tree**, so the engine-edit rule (edit
  `engines/qfn/serve/server.py` + run `tools/saguaro/extract_qfn_engine.py`) was moot; the deprecation note and
  load-table call sites live in `serve/server.py` and `saguaro.py`.

## Rules checked

CFG-1, CFG-2, CFG-4, CFG-5, CFG-6, PLAT-2, OBS-4, ERR-12, D-001, D-005, D-024, D-027, S-16 (ids as cited
in-tree); worktree containment; relative paths only (except the venv python, not needed here); `scratch/` for
every temp; named-path commits, never `add -A`; no stash; no sub-agents; no questions asked; no attribution
lines.