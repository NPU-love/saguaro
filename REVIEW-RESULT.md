# REVIEW-RESULT.md - p6-cfg7-completeness review (read-only; this file is the only one written)

VERDICT: MERGE-WITH-NITS

Review of `git diff a8e63bb182ca30ac04c569d1a3a820324bd797f2..HEAD` (3 commits on the base: 3416457c1b the schema
gaps, 7168bdbd8c the test, 01b81a8933 the report; 5 files +924/-9 counting the report itself) against
PLAN-p6-cfg7-completeness.md and REPORT-p6-cfg7-completeness.md. Working tree clean at review start. All runs
CPU-only, inside the worktree, one at a time: the plan's test module tools.test_cfg7_completeness (Ran 15, OK),
plus the modules the schema change touches, which the report names (tools.test_settings_schema Ran 43 OK,
tools.test_settings_mapping Ran 18 OK, tools.test_gen_settings_doc Ran 17 OK), the validator CLI on all three
configs in the tree (exit 0 each), tools/gen_settings_doc.py --check (exit 0), and direct reads/greps auditing
the report's claims against the code - every code cite I checked is accurate. No GPU: nothing in the diff touches
GPU code; no CUDA/HIP binary, no engine, no nvidia-smi. No path outside the worktree read, listed or written;
command output went to scratch/ only.

## Verdict

**MERGE-WITH-NITS.** The plan's operative clauses are all carried: the completeness test exists and is green
(15 tests - scan==pin both ways over the two entry points' 80 flags and every direct cfg/config-key read in
serve/*.py + saguaro.py + the QFN engine's two draft-layer modules; every keyed read resolves; the reverse
direction over all 47 keys; the env clause through check_env_ban's own shapes and allowlist), it fails on a
planted unlisted read (the PlantedReads class), and the gaps it found that p6-settings-complete missed are
fixed and listed (4 new top-level keys, 3 vision fields, the drafting union - the base review's F1 resolved).
No runtime code changed (the diff is schema data, the generated docs section, two test files, the report):
serve/qfn_engine.py 0-line diff, and none of the three real configs carries any of the five new `replaces`
old forms, so the deprecation note fires on none - feature-OFF paths are byte-identical. No test weakened (the
test_settings_schema diff is additions only, pins grown 43 -> 47). No correctness bug found; no paths outside
the repo, no secrets, no attribution lines in any of the three commits. One observation for the manager (the
plan's CFG-7 citation vs its operative description - disclosed by the coder as its open question 1) and one
report-wording nit.

## Findings

### Blocking

None.

### Observation for the manager (a scoping call - O1)

**O1 - the plan's title/citation and its operative description name different tests; the coder followed the
description and disclosed it.** The plan's header is "P6 item 7: the CFG-7 completeness test" and it directs:
"Read ref/SPEC-saguaro.md CFG-7 and ref/PLAN-migration.md P6 item 7." SPEC CFG-7 (ref/SPEC-saguaro.md:256,
DECIDED Ken 12-15 Q5) is the build matrix's completeness - every class compiles and a CPU test resolves every
class's representative arch to a complete, valid row - and PLAN-migration P6 item 7 (ref/PLAN-migration.md:259)
is that test. The plan's operative clause after the colon, however, is unambiguous - "Write the test: every
setting the code reads (env, args, config keys) is in settings.toml with type/default/doc, and nothing in
settings.toml is unread" - which is what the run carries out (REPORT lines 9-20, open question 1). The
build-matrix test could not be written in this tree anyway: its machinery is PLAN-migration P6 items 2/3/6
(tuning/*.toml class tree, the kernel registry by needed capabilities, today's arch tables as rows) and none of
it is here (no tuning/ tree; arch_defaults.cpp is still C++ at engines/qfn/src/core/arch_defaults.cpp). I read
the plan as requiring the described test - which is done, verified green - so this is not a FIX-FIRST; but if
the manager reads P6 item 7 as the build-matrix test, it stays owed to the manager's build pass with items
2/3/6, and this plan's title misnames the run's deliverable.

### Nits

N1 - REPORT line 107: "the validator CLI exits 0 on both real configs" - there are three in the tree
(configs/Hy4-Flash-Maya-S-IQ2_S.json, configs/Inkling-2-Mini-UD-Q4_K_XL.json,
configs/Inkling-2-Mini-UD-Q4_K_XL.1card.json). I ran the CLI on all three: exit 0. The same wording the base
review's N1 flagged; the claim is true for every config in the tree. Wording only.

## Plan conformance

The PLAN carries no numbered items; each of its clauses is one row. No PLAN-UPDATE or RCA names this plan (the
plan names no binding update; nothing in the tree references PLAN-p6-cfg7-completeness besides the report and
the test's docstring).

| Item | Plan requirement | Status |
|---|---|---|
| P1 | Read ref/SPEC-saguaro.md CFG-7 and ref/PLAN-migration.md P6 item 7 | done - both cited and read (ref/SPEC-saguaro.md:256, ref/PLAN-migration.md:259); the citation-vs-description divergence is O1 above, disclosed as the report's open question 1 |
| P2 | Write the test: every setting the code reads (env, args, config keys) is in settings.toml with type/default/doc, and nothing in settings.toml is unread | done (7168bdbd8c) - tools/test_cfg7_completeness.py, 15 tests, Ran 15 OK here: the scan==pin both ways over the two entry points' argparse flags (serve/server.py 17, saguaro.py 63 - counted, the pin matches the real scan) and every direct cfg/config read (incl. `(cfg or {}).get`) in serve/*.py (test files out) + saguaro.py + the two QFN draft-layer modules; every keyed read resolves to an entry that claims it; the reverse direction walks all 47 top-level keys (by name, by a `replaces` form the code carries, or as a p2a seed pinned equal to test_settings_schema's SEED_KEYS and provided by resolve()); the env clause reuses check_env_ban's PY_READS/ASSIGN_TAIL/load_allowlist (tools/check_env_ban.py:47,54,122 - one source) |
| P3 | It must fail on a planted unlisted read (show it) | done (7168bdbd8c) - the PlantedReads class plants a flag (--planted-knob), a config-key read (cfg.get("planted_key")), an env read (SAGUARO_PLANTED_READ) and an unread schema entry, each asserted to fail the same scan->unlisted path TheScanMatchesThePin runs on the real tree, with the real-tree and old-form controls passing; the report's live --planted-demo-knob demo (2 failures, file restored byte-identical) is claimed - I did not re-plant, this review being read-only, but the in-test plants exercise the identical wiring and the real-tree scan is verified clean by the passing pin test |
| P4 | Fix only gaps it finds that p6-settings-complete missed (list them) | done (3416457c1b) - the report's list matches the diff exactly: mtp (draft_layer.py:29-31, only an explicit false is off, so default true - serve/qfn_engine.py:4074), user_args (serve/qfn_engine.py:4059), vram_elastic (saguaro.py:11778 writes, serve/qfn_engine.py:4101 reads), mcp (serve/mcp.py:623-637), vision.elastic_mib/elastic_idle_s/elastic_keep_s (serve/qfn_engine.py:3572-3574), and the drafting union (drafting.py:23 MODES auto/mtp/dflash2/off - the base review's F1 schema decision); every default read from the code, every key env = false; no other gap touched - the diff is confined to settings.toml, the generated docs section, the two test files and the report |
| P5 | REPORT-p6-cfg7-completeness.md | done (01b81a8933) - carries a Rules checked section; the clause-to-commit mapping verified against the three commits; every code cite spot-verified (below) |
| P6 | CPU only | done - the diff touches no GPU code, engine or build; every module run here is CPU-only; the report lists no GPU work owed from this diff |

## Checks performed (file:line)

- Correctness: every line the report cites verified against the code: serve/qfn_engine.py:4059 (the user_args
  merge over the generated args), :4074 (`draft_layer.is_off` - engines/qfn/strata_control/draft_layer.py:29-31,
  `cfg.get("mtp") is False`, only an explicit false is off, so the schema's default true is right), :4101
  (vram_elastic -> --vram-elastic), :3572-3574 (elastic_mib/idle_s/keep_s with the engine's 2048/30/600 the
  docs name); saguaro.py:11746 (the setup writes elastic_mib), :11778 (the vram_elastic write), :12332
  (pre/vocab_size - STK.extract's return, the not-a-setting classification right); serve/mcp.py:623-637
  (settings_from refuses 0 and below with SystemExit, ignores an unknown key with one line - the schema docs
  name the rule; the schema's inclusive min = 0 is disclosed, report OQ4); strata_control/drafting.py:23
  (MODES = auto, mtp, dflash2, off - the union's engine side is right, and an unknown value falls back to auto
  per drafting.py:138). The 13 ENGINE_OWN exclusions: none of the 13 keys is written anywhere in saguaro.py,
  serve/server.py, serve/models.py or serve/mcp.py (grep over the four: no hit for vram_segment_mib,
  split_skip_if_fits, pool_cores, gpu_order or the rest) - the exclusion reasons hold for this tree. The Turbo
  toggle's record is mechanism state (serve/models.py:1381 turbo_enable, :1397 the since/one_at_a_time write),
  not a setting; the schema's turbo entry stays ARCH 4's availability/level form.
- Feature OFF unchanged: the diff touches no runtime code (5 files: config/settings.toml - data, the generated
  section of docs/SETTINGS.md, tools/test_settings_schema.py - pin growth, tools/test_cfg7_completeness.py -
  new, the report); serve/qfn_engine.py 0-line diff (verified). None of the three configs in the tree carries
  any of the five new `replaces` old forms (grep over configs/*.json for mtp/user_args/vram_elastic/mcp/
  drafting: no hit) - the deprecation note (wired in the base run) fires on none of them, so no start says a
  word; settings.toml still loads and validates (the schema module green; the validator CLI exit 0 on all
  three configs; gen_settings_doc --check exit 0 at 79 keys / 47 top level, the report's counts).
- Locks / threads / stdout: no runtime change at all; the new test module is single-threaded, takes no lock,
  prints nothing on import; no interleaving surface added.
- Generated file: serve/qfn_engine.py untouched (0-line diff - no engine change to extract; engines/qfn/serve/
  server.py likewise untouched). docs/SETTINGS.md's generated section is what the schema gives (tools/
  gen_settings_doc.py --check exit 0 on the real file; the 17 generator tests pin it both ways, a tampered
  value fails --check). spec.lock pins none of the touched tests (its only tools pins are tools/test_spec_trace.
  py at spec.lock:135,137) - the report's claim holds.
- Tests really exercise the change: TheScanMatchesThePin scans the real tree both ways - an unlisted read fails
  ("unlisted flag/config-key reads") and a stale pin fails; TheSchemaCoversEveryRead resolves every keyed read
  and requires a top-level keyed read to be the entry's own name or one of its `replaces`;
  NothingInSettingsIsUnread walks every schema top-level key (name read / replaces form in use / seed, the
  seeds pinned equal to SEED_KEYS and each provided by resolve()); TheEnvClause reuses check_env_ban's own read
  shapes and allowlist; PlantedReads asserts the failure modes and the controls. No test weakened: the
  test_settings_schema.py diff is additions only (COMPLETE_KEYS and EXPECTED_DEFAULTS grown 43 -> 47, the
  comment updated); no test removed or changed from answered to refused anywhere in the diff.
- The scan's disclosed limits verified real (report OQ2, the test's docstring lines 30-35): serve/server.py:3500
  `vcfg.get("resident")` (and :3489, :3532-3543, :12240; saguaro.py:13997/14118 `lay.get("resident")`) are
  config reads whose receivers the patterns do not name; the key is in the schema (vision.resident) and the
  same vision fields are pinned where serve/qfn_engine.py reads them; the strata_control/user_args.py USER_KEY
  read is covered by the entry file's direct read at serve/qfn_engine.py:4059, which is pinned. The limits are
  stated the house way (check_env_ban.py lists its own).
- Hygiene: no path outside the repo in any added line (the test builds every path from ROOT = the file's own
  location); no secrets; the three commits carry no attribution lines (trailers checked); each commit touches
  only its named files (3416457c1b: 3 files; 7168bdbd8c: 1 file; 01b81a8933: the report).

GPU owed to the manager: none from this diff - no GPU code, no engine, no build, no card-side behaviour. The
SPEC CFG-7 build-matrix test (if the manager reads P6 item 7 as that - O1) needs PLAN-migration P6 items 2/3/6's
machinery and a build; it is not writable in this tree and stays owed with those items.

Rules checked: CFG-1 (the schema grows to every read setting, each entry typed/defaulted/documented; the
validator's pins kept and extended, none weakened), CFG-2 (no env read added or renamed; every key env = false,
pinned by the new test over the whole schema; the allowlist unchanged), DRAFT-1 (mtp, drafting, drafter - the
new entries and the union), MEM-12 (vram_elastic and the vision.elastic_* fields - the encoder's loan), VER-6 /
R24 (this review maps every plan clause to its commit; no test weakened - the pins extended, none replaced; the
review carries the lint's Plan conformance table and rules-checked line).

Operational rules: no GPU, no CUDA/HIP test binary, no engine, no nvidia-smi; stayed inside the worktree (no
path outside it read, listed or written - `git check-ignore` answered from the shared git dir, nothing read
there); relative paths only; the test modules the report names run one at a time (15 + 43 + 18 + 17, all OK);
no sub-agents; no questions asked (unattended); serve/qfn_engine.py untouched; REVIEW-RESULT.md the only file
written and committed (force-added past the shared info/exclude that names it - the house way); no code edited;
no git stash, no pkill/pgrep, no cd ..; no Co-Authored-By / Claude-Session / Assisted-by lines.