VERDICT: MERGE-WITH-NITS

REVIEW-RESULT.md - local-agent review of `git diff e4bfb933b6ebcb28fc51a88721599975aa987e8b..HEAD` (the re-land
is 4b357fe607; 0983a04968 is its report) against PLAN-p11-calib-profile-reland.md and
REPORT-p11-calib-profile-reland.md. Read-only: no code edited; this file is the only thing written.

## Scope, and what I ran

The diff is 6 files (+563/-9): the machine tuning profile's LOAD half - `tools/calibrate_driver/profile.py`'s
reader (`card_set_key` :308, `machine_key` :321, `LOAD_FIELDS` :523, `compiled_row` :529,
`ignore_machine_profile` :543, `fmt`/`_arg_value`/`overrides_of`/`resolve`/`_load_line` :550-598, `tuning_args`
:601; `device_block` now keys through `machine_key` at :349), the `--device`-mismatch note in
`tools/calibrate_driver/__init__.py:104-106`, the wiring in `serve/qfn_engine.py` (`calibrate_driver` import
:41, `_TOOLS` on sys.path :11-13, `machine_tuning_args` :4373-4379 called from `engine_args` :4370), and two
new test modules.

Generated-file check: `serve/qfn_engine.py` is the SOURCE in this tree, not a generated file - its own docstring
(:3) reads "This file is the source: edit it directly", and the generator (`tools/saguaro/extract_qfn_engine.py`)
plus `engines/qfn/serve/server.py` were deleted in 3b064de7d9 (REPORT-int-p3a.md:149-150; docs/FEATURES.md:41).
So the "changed only via its source + generator" rule has nothing to regenerate here; the direct edit is the
intended path and is not a violation. (Stale "generated" wording survives in comments - e.g. serve/server.py:1102
- but that is pre-existing and outside this diff.)

Tests run, CPU only, one at a time, venv python 3.13, `TMPDIR=scratch/tmp` so no temp file leaves the worktree:

| Module | Result |
|---|---|
| `tools.test_machine_profile_load` | 17/17 OK |
| `serve.test_qfn_machine_tuning` | 9/9 OK |
| `tools.test_calibrate_driver` | 57/57 OK (covers the changed `device_block`/`_write_profile`: config key, synthesized no-card key, single-DRM-card key, `run_family` round trip) |
| `import serve.server` | OK |
| `tools/check_env_ban.py` | rc 0 (3144 reads, all in the allowlist) |

These three modules are the diff's whole blast radius, traced by caller: `tuning_args`'s only caller is
`machine_tuning_args` (serve/qfn_engine.py:4378); `machine_key`'s only non-test callers are `device_block`
(profile.py:349), `tuning_args` (profile.py:615) and the `_write_profile` comparison
(tools/calibrate_driver/__init__.py:104-105); `device_block`'s only caller is `_write_profile`
(__init__.py:103). The per-family `test_calibrate*` modules the report also lists exercise the unchanged
measurement code and the engine's expert-profile (`profile_copy`), never `run_family`/`device_block`/`machine_key`
(grep: no `run_family`/`_write_profile`/`CDV.` in them), so the diff cannot reach them and I did not run them.
No GPU, engine or nvidia-smi was run.

## Findings

Critical: none. Major: none. The feature-OFF path is byte-identical, the plan's items are all done, and the new
tests really exercise the change. The findings below are nits.

### Minor / nits

- **N1 - the "compiled row" is a stand-in, and it is display-only.** `compiled_row` (profile.py:529-540) returns
  the strata family's `DEFAULTS` (strata.py:277), because the compiled tuning table carries no values yet
  (include/saguaro/config/tuning_table_generated.hpp:159 "No tuning values yet"; no `kTuningAbi` anywhere in
  include/ or gen_tuning_table.py). It feeds only the load line's "compiled X" text and `resolve`'s source label:
  `tuning_args` appends a flag only when the resolved source is "profile" (profile.py:641), so the stand-in never
  changes which flags reach the engine. Documented in the docstring; when the real table's values land,
  `compiled_row` must read them (the seam is noted there). Not a bug today.

- **N2 - a `SAGUARO_PREFILL_PIPE` read is not in the env allow-list (tool-invisible; the gate passes).**
  `LOAD_FIELDS` maps `prefill_pipe` to the env key `SAGUARO_PREFILL_PIPE` (profile.py:525) and `overrides_of`
  reads it as `env.get(env_name)` (profile.py:571-572) - a variable, so `check_env_ban` (which matches literal
  `SAGUARO_*` reads) does not see it; the gate passes (rc 0). The read is a faithful mirror of the engine's own
  already-allowlisted `--prefill-pipe` fallback (engines/qfn/src/prefill/prefill.cpp:2748;
  config/env_reads_allow.txt:613) and exists only to let the environment outrank the profile. But the allow-list
  carries no `(tools/calibrate_driver/profile.py, SAGUARO_PREFILL_PIPE)` pair. Manager may want to record it or
  accept the tool's documented "names built at runtime ... are not seen" limit. Not a behaviour or gate failure.

- **N3 - two sysfs probes per profile write.** `_write_profile` calls `device_block` (which keys through
  `machine_key` -> `drm_nvidia_cards`) and then calls `machine_key` again for the mismatch comparison
  (tools/calibrate_driver/__init__.py:103-106) - two `/sys/class/drm` scans where one would do. Read-only and
  harmless; a minor inefficiency on the calibration path only.

- **N4 - the synthesized multi-card device key changed format (intended; on the record).** `card_set_key`
  (profile.py:308-318) replaces the old inline synthesis: more than one card used to key `nv:multi:<N>`, now it
  keys the card set (`nv:10de:1eb8x4`; mixed `nv:10de:1b38+10de:1eb8x2`). The single-card key is unchanged
  (`nv:10de:1eb8`, pinned by tools/test_calibrate_driver.py:545) and the no-card key is unchanged
  (`unknown:<model>`, pinned at tools/test_calibrate_driver.py:533). This is the plan's card-set-key design;
  writer and reader share `machine_key`, and there is nothing to migrate (var/ is git-ignored, .gitignore:84; the
  tuning ABI is "pending", so no real profiles exist). No `nv:multi` reference survives anywhere in the tree.

- **N5 - `CALIBRATABLE` and `LOAD_FIELDS` must stay in step.** A field `validate_profile` admits (CALIBRATABLE,
  profile.py:62-67) but `LOAD_FIELDS` (profile.py:523-526) lacks would be kept on write and silently skipped on
  read (the `field not in compiled` guard, profile.py:639). For qfn the two sets agree (pcie_frac, spec_min_p,
  cpu_workers, prefill_pipe). A future field added to one and not the other would diverge; worth a comment or a
  pinning test if the sets grow.

### Confirmed clean (the brief's checks)

- **Feature OFF is byte-identical.** With no profile file for the card set, `tuning_args` returns `list(args)`
  unchanged and logs nothing (profile.py:616-617), so `engine_args`' output is content-identical to before the
  diff; `--repeatable` (profile.py:616) and `ignore_machine_profile` (profile.py:618-620) also leave the args
  alone. The only addition on the off path is the necessary, read-only, non-observable sysfs key probe (skipped
  entirely when the config names a device key, profile.py:327-329).
- **One profile format.** No `tools/machine_profile.py` (the old branch's second writer/reader) is present; the
  load reads HEAD's `calibrate_driver/profile.py` schema and `validate_profile`. The old format did not come back.
- **Locks / threads / stdout.** The reader takes no lock and `machine_tuning_args` says its lines with
  `print(..., flush=True)` (serve/qfn_engine.py:4379), the same shape as the rest of `engine_args`; it runs
  synchronously at start, so no interleaving or nested-acquire surface is introduced.
- **No out-of-repo paths, no secrets.** The diff is repo-relative; the probes read procfs/sysfs identity
  (documented CPU-only), and the tests write only under a temp dir.
- **Tests really exercise the change; none weakened.** The diff adds two test modules and edits no existing test,
  so nothing flipped answered->refused and no assertion was weakened. The new tests drive the real
  `tuning_args`/`validate_profile`/`resolve` (only the card probe, profile dir and driver probe are patched) and
  cover: round trip (driver writes -> loader finds), stale ABI and stale driver major ignored with one line, the
  build stamp alone not staling, a lossy row rejected while the rest applies, precedence compiled < profile <
  override, config-arg and env overrides winning, the ignore switch, repeatable left alone, another quant's row
  not applied, the card-set key, and the `--device` mismatch note.
- **Env precedence matches the engine.** `overrides_of` inspects `os.environ` + the config's `env` (cfg wins,
  profile.py:631-632), exactly how `child_env` builds the engine's environment (serve/qfn_engine.py:4836,
  :4845-4846), so the profile cannot apply a value the engine will override (or vice versa) for the one env-valued
  field.

## Plan conformance

PLAN-p11-calib-profile-reland.md carries no numbered items - it is a review-only pointer whose binding text is its
"Intent" sentence (from the absent plans/q1/p11-calib-profile/PLAN.md) plus DECISIONS r2-Q7 (also absent from this
worktree). The re-land spec it answers is REPORT-int-14f.md section 3 ("re-land of the branch's load half ... onto
calibrate_driver/profile.py's schema and validate_profile"). Decomposed into the items below; each is done at
4b357fe607.

| # | Item required | Status |
|---|---------------|--------|
| 1 | The engine reads the machine profile at load - `serve/qfn_engine.py`'s `engine_args` (the re-land of the old branch's load half; PLAN intent, REPORT-int-14f s3) | done (4b357fe607) |
| 2 | Read after the compiled tuning row and before overrides - resolve compiled < profile < override (PLAN intent; r2-Q7) | done (4b357fe607) |
| 3 | Log which source set each value - one load line per field (PLAN intent; D-024) | done (4b357fe607) |
| 4 | A stale profile is ignored with one log line (PLAN intent; S-16) | done (4b357fe607) |
| 5 | ONE profile format - HEAD's `tools/calibrate_driver/profile.py`; the old branch's second format must not come back (PLAN intent) | done (4b357fe607) |
| 6 | r2-Q7 - the machine profile wins over the compiled row, with guardrails (exact fields only, evidence per entry) (PLAN; r2-Q7) | done (4b357fe607) |
| 7 | Re-land onto `calibrate_driver/profile.py`'s schema + `validate_profile`, carrying the branch's 9 serve tests (REPORT-int-14f s3) | done (4b357fe607) |
| 8 | One device-key rule for writer and reader (`machine_key`); the driver says when `--device` names a key the load won't look up (report) | done (4b357fe607) |

No required item is absent or pushed to a later round by the coder, so the verdict is not FIX-FIRST. The report's
four "Open items" and its "Card checks owed" are documented follow-ups outside this re-land's scope, not skipped
plan items (next section).

## Open items / observations for the manager (not plan-required, so not conformance rows)

The report's open items are out-of-scope follow-ups, product calls, pre-existing states or documented
limitations - none is a plan-required item of this load-half re-land that the coder set aside:

1. **QFN only is read at load**; the glm/ds4/mm3 rows are written but not read. The re-land's scope is the QFN
   `engine_args` (REPORT-int-14f s3); reading the other families needs each family's `LOAD_FIELDS` entry and a
   serve hook, which is separate work.
2. **`setup --calibrate` and `saguaro.py`'s `qfn_hardware_calibration` write config args, not a profile.** Both
   reach `strata.run()` through the `tools/calibrate.py` shim (saguaro.py:119 + :7255-7261; setup.py:1049 +
   :1055-1058) and apply the kept settings into `cfg["args"]`; they never call `run_family`/`_write_profile`, and
   config args outrank a profile. The report calls profile-only setup "a product call"; the canonical
   `saguaro calibrate` (calibrate_driver) does write the profile. This is a write-half boundary the re-land (the
   load half) does not touch - flagged so the manager can decide whether those entry points should also file a
   profile.
3. **The card-set key counts every NVIDIA card sysfs shows**, not the config's `gpu` subset (DRM order != CUDA
   order); AMD / Metal / Windows get `unknown:<model>` unless the config has a device block. A documented
   limitation of the key synthesis.
4. **`kTuningAbi` is still "pending"** (gen_tuning_table.py mints nothing today); the driver major IS enforced
   (validate_profile, profile.py:467-475). Pre-existing state, not introduced here.

Card checks owed to the manager (the report lists them; none ran here, and none is CPU-runnable): a real strata
calibration on mangonel (expected var/tuning/nv_10de_1eb8x4.toml) and the key it builds on mortar and Paul; an
engine start with a profile and a config that does not name the flags (the `[saguaro] tuning:` lines appear, the
flags are honoured, speed matches the calibration); a driver-major or ABI mismatch (one ignore line, compiled
values run). This diff adds no GPU test of its own - the load path is CPU-only by design.

Rules checked: CFG-6, CFG-4, D-024, S-16, r2-Q7 - the machine-profile rules the diff implements and the plan
names. SPEC-saguaro.md (plans/arch-next/) and docs/spec/ are absent from this worktree, so the rule text was not
re-readable here; the review checked the diff against PLAN-p11-calib-profile-reland.md's intent,
REPORT-int-14f.md s3, and the rule ids the code itself cites. Format per tools/review_lint.py / SPEC VER-6.