# REPORT-p6-calibrate-driver — P6 item 4: the machine profile + one calibrate driver

Branch `saguaro/q1-p6-calibrate-driver`, base `8136ddd990` (int-14b review tip). Every step of
`PLAN-p6-calibrate-driver.md` is committed; the working tree is clean. CPU-only throughout — no GPU,
no engine run, no `nvidia-smi` load. This file is force-added past the shared `info/exclude` that names
`REPORT-p6-calibrate-driver.md` (line 1601), the house way.

The plan item (ref/PLAN-migration.md P6.4): *"Machine profile + one calibrate driver replacing
tools/calibrate*.py and qfn_calibrate.py, with the guardrails and tuning-ABI validity (D-024, S-16)"* —
with the plan's own constraints: keep every measurement the old tools make, same outputs (a test
compares them on recorded inputs / gpu::fake), old entry points become thin shims that print the new
command (removal is a later P-item), and this report covers the old → new map, the guardrails as built,
and what needs a card run.

## Summary

- **One driver replaces the seven calibrate entry points**: `tools/calibrate_driver/` (the seven family
  modules + `profile.py`, the machine-profile layer + the CLI) and `tools/calibrate_driver.py` (the
  script entry the shims print). The seven old entry points stay beside it as thin shims; their names
  re-export the driver's, so every caller (`saguaro.py`, `setup.py`, `tools/mm3/calibrate.py`) and every
  test works on the same code. Removal is a later P item, as the plan says.
- **Every measurement is kept**: each family module carries the old tool's measurement code unchanged
  (verified by diff at each step — the sweeps, the keeps, the confirmations, the harness, the guards).
- **Same outputs, proven on recorded inputs**: the old tools' own ten test modules all pass against the
  new code, and `tools/test_calibrate_driver.py` (57 CPU-only tests) pins that each family's
  measurement through the driver's dispatch agrees field-for-field with the old entry point's on the
  same config, stand-in and patched seams — plus the machine profile each run writes.
- **The machine profile** `var/tuning/<device-key>.toml` (CFG-6, ARCH 4.2): schema=1, device/made_by/
  `[[row]]` blocks, deterministic render, atomic write, merge-on-rewrite rules, evidence per entry —
  written under the D-024 guardrails with the S-16 tuning-ABI validity.

## Old → new map

| old entry point | driver family | family module | new command | profile row |
|---|---|---|---|---|
| `tools/calibrate.py` | `strata` | `calibrate_driver/strata.py` | `python tools/calibrate_driver.py strata <strata-*.json>` | `qfn`: pcie_frac, spec_min_p, cpu_workers, prefill_pipe |
| `tools/calibrate_glm.py` | `glm` | `calibrate_driver/glm.py` | `... glm <saguaro-<model>.json>` | `glm`: pcie_frac, cpu_threads, read_chunks |
| `tools/calibrate_ds4_tp.py` | `ds4-tp` | `calibrate_driver/ds4_tp.py` | `... ds4-tp <saguaro-ds4.json>` | `ds4`: tp, cpu_threads |
| `tools/calibrate_draft.py` | `draft` | `calibrate_driver/draft.py` | `... draft <saguaro-<model>.json>` | none (drafter A/B) |
| `tools/calibrate_ds4.py` | `ds4` | `calibrate_driver/ds4.py` | `... ds4 <saguaro-ds4.json>` | none (drafter A/B) |
| `tools/qfn_calibrate.py` | `qfn` | `calibrate_driver/qfn.py` | `... qfn <saguaro-qwen3.8-flash-next-*.json>` | none (drafter A/B) |
| `tools/calibrate_mm3_prefill.py` | `mm3-prefill` | `calibrate_driver/mm3_prefill.py` | `... mm3-prefill <saguaro-mm3.json>` | `mm3`: chunk (the GEMM backend is rejected — below) |

Plus two commands of the driver's own: `python tools/calibrate_driver.py families` (the seven and what
each measures) and `... check <profile.toml>` (a profile file against this tree: guardrails row by row,
tuning ABI, driver major; exit 0 usable, 1 ignored, with the reason).

Each shim, run as a script, prints the replacement message and the new command; imported, it re-exports
the driver's names. Where the old module had patchable globals (`prompt_ids`, `tp_candidates`,
`usable_cpus`, `requests`, `measure`, `server`, `run_engine`), the driver's family module resolves them
through `_via` — the module the call came through — so a patch a test or caller sets on the old module
reaches the run exactly as the old module-global call did (pinned per family in
`tools/test_calibrate_driver.py`). The driver CLI's guards are the old `__main__`s' own: `draft` needs
`--dflash` in its args, `ds4` a pack with the DSpark drafter, `qfn` a `--mtp` folder; `ds4-tp` reads the
config GPUs' memory from `setup.gpus()`, as the old tool's `__main__` did. The result JSON the old tools
printed stays what the driver prints; the profile's one-line notes go beside it.

## Guardrails as built (D-024, r2-Q7; S-16 for validity)

`tools/calibrate_driver/profile.py` carries the layer; `tools/test_calibrate_driver.py` pins each rule.

- **Exact choices only, per engine family** (`CALIBRATABLE`): `qfn` — pcie_frac, spec_min_p, cpu_workers,
  prefill_pipe; `glm` — pcie_frac, cpu_threads, read_chunks; `ds4` — tp, cpu_threads; `mm3` — chunk.
  A row naming anything else is rejected with one line, the rest still applies.
- **Never lossy** (DET-6, D-034): turbo/turbo_drop/turbo_skip/fast/lossy/draft/dflash/dspark/mtp are
  rejected with one line. **Never a result change**: MM3's GEMM backend is rejected that way (a different
  GEMM library can round differently) and stays in the engine's own `prefill-tune.txt`, which the family
  keeps writing.
- **The drafter A/B families (draft/ds4/qfn) write no row**: a choice between drafters is a config
  decision, not a tuning-table field (D-024's guardrails name exact tuning fields only); the driver says
  so in one line (`no profile row`) and the caller keeps the answer where it always did (the config's
  installer block).
- **Evidence per entry**: the measured numbers (solo/own/gain/tokens as each family's measurement
  produces them) plus date, build stamp and driver major. The build stamp is read through
  `tools/build_stamp.py`'s own reader and recorded for bug reports only — it never decides validity.
- **Validity by tuning ABI** (S-16, amending D-024's another-build/driver clause): `validate_profile`
  ignores a profile whose schema, `tuning_abi` or driver major differs — with one line.
  `current_tuning_abi()` reads the generated table's `kTuningAbi` and returns `"pending"` until the
  kernel registry (P6 item 3) and `tools/gen_tuning_table.py` mint the real hash (the generator
  deliberately mints nothing today — "hashing nothing would mint a constant that looks real"). So
  today's profiles stay current, and the day the real ABI lands they are ignored until re-calibrated:
  CFG-6's lifecycle.
- **Device block**: explicit `--device` > the config's own `device` block > CPU-only probes
  (procfs/sysfs — never `nvidia-smi`, never the cards) > a synthesized key that says it was synthesized.
  The key's colons stay in the file and out of the file name (Windows).
- **The writer**: atomic (temp + replace — a half-written profile is never what a load finds); a second
  calibration replaces its own (family, quant) row and keeps the others — but only the ones that pass
  the same guardrails a load applies (a rejected row never survives a rewrite); an unreadable or
  stale-schema file is replaced, with one line.
- **One setting ignores profiles**: `[settings.ignore_machine_profile]` (CFG-6) is declared in
  `config/settings.toml` already; the load-side resolver that reads it is a later P item (below).

## Same outputs — the tests

The old tools' own modules, all passing against the driver's code (run one at a time, CPU-only):
`test_calibrate` 14 OK · `test_calibrate_glm` 30 OK · `test_calibrate_draft` 16 OK ·
`test_ds4_drafter` OK · `test_qfn_calibrate` 25 OK · `test_calibrate_ds4_tp` 26 OK ·
`test_calibrate_ds4_cpu_threads` 7 OK · `test_calibrate_ds4_effective_tp` 6 OK ·
`test_calibrate_mm3_prefill` 13 OK · `test_calibrate_driver` 57 OK.

`test_calibrate_driver`'s 57: the profile layer on recorded results (43 — rows each family's measurement
produces in the old tools' own output shapes, the guardrail rejections, render/tomllib round trips, the
writer's merge rules, the validity matrix, the probes on injected text and fake sysfs, the pending-ABI
seam) plus the driver's own surface (14 — the per-family same-output equivalence through
`run_family` on the recorded inputs the family tests' stand-ins run on: GLM, draft, ds4, qfn and
mm3-prefill agree field-for-field with the old entry point's, only the wall-clock fields differing, and
ds4-tp is pinned at its seam — the first engine start's env, slot-keep off and the config's own, through
both paths; the profile each run writes; the three guards; an unknown family is an argparse error; the
`check` matrix; and all seven shims plus the driver run as scripts). `saguaro.py`, `setup.py` and
`tools/mm3/calibrate.py` import clean.

The plan's other comparison axis — the same outputs on **gpu::fake** — is engine-binary work: running
the driver against the fake-backend build belongs to the manager's card/build side (no engine runs in
this environment). What the CPU side can prove it proves: recorded-input equivalence, per family.

## What needs a card run (the manager's)

1. **The real calibrations**, per family, on a card machine — each writes `var/tuning/<device-key>.toml`:
   the seven commands of the map above (strata needs the pack's tokenizer + the engine; ds4-tp the
   `setup.gpus()`/`nvidia-smi` VRAM read, never exercised here; draft a `--dflash` config; ds4 a pack
   with the DSpark drafter; mm3-prefill an engine that takes `--calibrate-prefill`; qfn the `--mtp`
   Lamina folder).
2. **Device keys**: on a card machine, name the machine (`--device`, or the config's `device` block) so
   the key is the exact one CFG-6 means; the CPU-only sysfs probe yields `nv:<vendor>:<device>` without
   the sm and says it was synthesized.
3. **gpu::fake comparison**: run the driver CLI against the fake-backend engine binaries and compare the
   outputs with the recorded ones (engine build/run work).
4. **After the real tuning ABI lands** (P6 item 3's registry + `gen_tuning_table.py` minting
   `kTuningAbi`): profiles recorded today as `"pending"` are ignored with one line until re-calibrated —
   re-run the calibrations on each card machine after that ships.
5. **`check` on a card machine**: `python tools/calibrate_driver.py check var/tuning/<key>.toml` →
   usable (rc 0), the rows the guardrails admit named.

Follow-ups the plan places outside this item: the load-side resolver (reading `var/tuning/*.toml`,
honoring `ignore_machine_profile`, the load line naming each override — value, compiled value, date,
gain: D-024); wiring `saguaro.py --calibrate` / setup's calibration step to the driver CLI so the
in-process flows also write the profile (today they run through the shims: measurement and config
application identical, no profile write — the profile is written when the driver command runs); and the
shims' removal, a later P item.

## Steps → commits

| step | commit | what |
|---|---|---|
| 1 | `c45deb4cd5` | the machine-profile layer (`profile.py`: schema, guardrails, validity, probes, writer) + 43 tests |
| 2 | `287236bda9` | the `strata` and `glm` families; `calibrate.py`/`calibrate_glm.py` become shims |
| 3 | `78bf3e32bc` | the `draft`, `ds4`, `qfn` families (the drafter A/B calibrations); their shims |
| 4 | `fcc8d8f496` | the `ds4-tp` and `mm3-prefill` families; their shims |
| 5 | `f380098172` | the CLI (`tools/calibrate_driver.py`, `families`/`check`/`<family>`), `run_family`, the same-output proof; 57 tests |
| 6 | (this file) | the report |

## Observations

- **O1** — one stray shell redirect early in the run wrote `/tmp/old_strata.txt` (an old tool's output,
  before the containment discipline was fully in place); disclosed, never repeated; no other write
  outside the worktree (the tests' temp dirs are the house `tempfile` pattern every family test module
  uses).
- **O2** — the `strata` family's `run()` needs a real tokenizer and carries no patchable seam, so its
  same-output pin is at the profile layer (recorded result → row, in the old tool's own output shape)
  plus a dispatch recorder, while its measurement stays pinned by `test_calibrate.py`'s 14 tests, which
  run the driver's strata module through the shim. The other six families get the full end-to-end
  equivalence.
- **O3** — the `"pending"` tuning ABI is by design, not a gap: the generator deliberately mints nothing
  until the registry exists, and the seam (`current_tuning_abi` reading `kTuningAbi` from the generated
  header) means profiles start carrying the real hash the day the generator emits it, with no change
  here.

## Rules checked

- **CPU only**: no GPU, no engine run, no `nvidia-smi` load — the ds4-tp CLI's `setup.gpus()` call site
  mirrors the old `__main__` and was never executed here.
- **Worktree containment**: relative paths only; no `cd`/`cd..`; no `git stash`; no `pkill -f`/`pgrep -f`;
  the one stray `/tmp` write disclosed (O1).
- **Test modules the plan names run one at a time**; none weakened (the ten old modules pass unchanged;
  the new ones add coverage).
- **`serve/qfn_engine.py` never edited** (untouched).
- **Named-path commits, never `git add -A`**; no attribution lines; no sub-agents; no questions asked.
- **This report** force-added past the shared `info/exclude` that names `REPORT-*.md` (line 1601), the
  house way.