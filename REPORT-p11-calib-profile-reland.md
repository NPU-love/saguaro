# REPORT-p11-calib-profile-reland - P11 item 4 re-landed on int-14f's machine profile

Branch saguaro/q1-p11-calib-profile-reland, base saguaro/q1-int-14f (e4bfb933b6), commit 4b357fe607. CPU only, no card run.
(Written by the manager from the Opus agent's hand-back; the harness refused the agent's own write.)

## What the old branch did
saguaro/q1-p11-calib-profile (built on int-14b, before the P6 driver) added a second standalone tools/machine_profile.py
(writer + reader) wired into tools/calibrate.py run() and read in serve/qfn_engine.py engine_args; device key from sysfs
(nv:1eb8 / nv:1eb8x2 / nv:1eb8+2236 / unknown); stale = build stamp differs; compiled < profile < config args/env.

## What HEAD had
The one calibrate driver tools/calibrate_driver/ (tools/calibrate.py a shim over its strata family) and its profile layer
profile.py: schema 1 (ARCH 4.2) at var/tuning/<device-key>.toml, rows per (family, quant) for qfn/glm/ds4/mm3, guardrails,
evidence per entry, validate_profile on tuning ABI + driver major (S-16). Device key: --device, else the config's device
block, else nv:10de:1eb8 / nv:multi:<N> / unknown:<model>. No reader at load.

## The design landed
- HEAD's format and validity, unchanged in shape; a build stamp alone does not make a profile stale (S-16; pinned by a test).
- machine_key(cfg): one key rule for writer (device_block) and reader; nv:multi:<N> -> a card-set key (nv:10de:1eb8x4
  identical, nv:10de:1b38+10de:1eb8x2 mixed); the driver says in one line when --device names a key the load won't look up.
- tuning_args(family, cfg, args, ...): no file -> silent; --repeatable -> untouched; ignore_machine_profile -> one line,
  compiled row; else validate_profile (stale -> one line), the (family, quant_of(cfg)) row, compiled < profile < override
  (the flag in args, else its env fallback); each profile win goes in as its flag; a load line per field.
- compiled_row("qfn") = strata DEFAULTS through STRATA_FLAGS. LOAD_FIELDS["qfn"]: --pcie-frac, --spec-min-p,
  --pool-workers, --prefill-pipe (env fallback SAGUARO_PREFILL_PIPE).
- Wired in serve/qfn_engine.py machine_tuning_args, after learned_profile_args, before repeatable_sanitize.
- r2-Q7 guardrails: exact fields only, evidence per entry, other ABI/driver ignored + logged, a load line per override, one
  ignore setting.

## Tests and builds
tools.test_machine_profile_load 17 OK (round trip, stale ABI, stale driver, stamp alone not stale, lossy row rejected while
the rest applies, precedence, config/env override, ignore, repeatable, other quant, card-set key, driver writes -> loader
finds, --device mismatch note); serve.test_qfn_machine_tuning 9 OK; tools.test_calibrate_driver 57 OK; test_calibrate /
_glm / _ds4_tp / _mm3_prefill / _draft / test_build_stamp 14/30/26/13/16/26 OK; all serve.test_qfn_* + test_settings_load OK;
check_env_ban rc 0; import serve.server OK; CPU build + ctest 116/116; CUDA sm_75 saguaro-qfn rc 0.

## Open items
1. QFN only at load; glm/ds4/mm3 rows are written but not read (each needs a LOAD_FIELDS entry + a serve/server.py hook;
   env-valued fields via child_env).
2. setup's --calibrate and saguaro.py's qfn_hardware_calibration call strata.run() directly: they write config args, no
   profile, and those args outrank a profile. Profile-only setup is a product call.
3. The card-set key counts every NVIDIA card sysfs shows, not the config's gpu subset (DRM order != CUDA order); AMD /
   Metal / Windows get unknown:<model> unless the config has a device block.
4. kTuningAbi still "pending" (gen_tuning_table.py mints it); driver major is enforced.

## Card checks owed
1. A real strata calibration on mangonel (expected var/tuning/nv_10de_1eb8x4.toml); the key it builds on mortar and Paul.
2. An engine start with the profile and a config that does not name the flags: the [saguaro] tuning: lines appear, the
   flags are honoured, speed matches the calibration.
3. A driver-major or ABI mismatch: one ignore line, compiled values run.
