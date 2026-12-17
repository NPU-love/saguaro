# REVIEW-RESULT.md - p6-settings-complete review (read-only; this file is the only one written)

VERDICT: MERGE-WITH-NITS

Review of `git diff 8136ddd99080d235aed6b12d7c31070089edbab7..HEAD` (branch saguaro/q1-p6-settings-complete; 5
commits on the base: the 4 steps + the report d40edd87fb; 9 files +1466/-32 counting the report itself) against
PLAN-p6-settings-complete.md and REPORT-p6-settings-complete.md. Working tree clean. All runs CPU-only, inside the
worktree, one at a time: the plan's three test modules - tools.test_settings_schema (Ran 43, OK),
tools.test_gen_settings_doc (Ran 17, OK), tools.test_settings_mapping (Ran 18, OK) - the validator CLI on the three
configs in the tree (exit 0), py_compile on every touched .py (clean), plus direct reads/greps auditing the
enumeration, the defaults and the wiring against the code. No GPU: nothing in the diff touches GPU code; no
CUDA/HIP binary, no engine, no nvidia-smi. No path outside the worktree read, listed or written; my command output
went to scratch/.

## Verdict

**MERGE-WITH-NITS.** The plan's two primary sources - the 17 CLI flags of serve/server.py and the 63 of saguaro.py
(counted, both verified) - are keyed or excluded with a reasoned entry in config/settings.toml's header; I audited
both argparse blocks against the schema and the report's enumeration and they match. The config JSON keys the
product actively exposes are keyed with their defaults read from the code (I spot-checked ~30 against serve/server.py,
saguaro.py, serve/qfn_engine.py, serve/models.py, serve/mcp.py, serve/turn_record.py, serve/turbo_live.py - names,
types, defaults, ranges and `replaces` all accurate). The validator's additions (replaces / free / union types /
optional field defaults) are backwards compatible: the 7 p2a seeds are byte-identical, the sentinel-branch message
for non-union types is unchanged from the base, and feature-OFF paths are unchanged (the deprecation note is
additive and returns None when no old form is in use). No correctness bug found; no test weakened (35 p2a tests
kept, none removed, 8 added; the two changed pins are plan-driven and net-stronger - see Checks); serve/qfn_engine.py
0-line diff; docs/SETTINGS.md's generated section is what the schema gives (--check passes, pinned both ways);
locks/threads/stdout clean (the note is one line on the main thread, under the stamps, through the existing tee; no
new lock, no nesting). One observation for the manager (F1: a dormant class of QFN config keys the server honors but
the schema does not key) and two report-citation nits.

## Findings

### Blocking

None.

### Observation for the manager (a scoping call - F1)

**F1 - the enumeration does not cover the QFN engine's hand-set config keys: "drafting" and "mtp" (and the opt-in
class).** The server honors two top-level run-config keys on every QFN start: "drafting" (auto | mtp | dflash2 |
off - read at serve/qfn_engine.py:4063, via engines/qfn/strata_control/drafting.py:216-228) and "mtp" (bool - read
at serve/qfn_engine.py:4076, via strata_control/draft_layer.py:29-31); both docstrings call the key "the person's"
(drafting.py:3, draft_layer.py:4). Neither gets a settings.toml key: the schema's `drafting`
(config/settings.toml:211-218) models saguaro.py's --drafting flag (choices auto/measure/on/off - a different value
set; the config key "drafting" is not in its `replaces`), and no key replaces "mtp". Same class, also unkeyed and
unmentioned in the exclusions header: user_args (serve/qfn_engine.py:4057-4060, "the options the person set by
hand"), split_skip_if_fits (serve/qfn_engine.py:4097, opt-in), vram_elastic / vram_segment_mib
(serve/qfn_engine.py:4099-4103, opt-in).

Why I do not call this blocking: in this tree nothing writes these keys - the Models page writes the engine's args
instead (serve/models.py:841-852), and `strata launch`, the "app's Models settings" and setup.carry_over that the
docstrings name do not exist here (strata_control is a borrowed package; its docstrings reference strata-<model>.json
while this tree's configs are saguaro-<model>.json), and no test exercises them against a run config (I checked
serve/test_*.py, tools/test_*.py and serve/web/*.js - the "mtp"/"drafting" strings there are engine-INFO dicts and
installer dicts, not run-config keys). They are a dormant mechanism the server happens to honor, on the boundary of
the plan's "user-facing knob" qualifier - not a knob the product exposes today. What is a real (if narrow) gap: the
report's enumeration claim ("every user knob among the config JSON keys was enumerated against the code",
REPORT lines 21-22) does not hold for this class, and the exclusions header (config/settings.toml:29-45) does not
reason about it. If the manager reads the plan's "config JSON keys" as unqualified, F1 is FIX-FIRST; the fix needs a
schema decision either way (the `drafting` name is taken by the setup's semantics - the QFN key would need its own
entry or a widened `replaces`, and "mtp" a new key). My reading: the plan's operative scope is the knobs the server
and setup take today as user settings - the CLI flags (complete) and the config keys the product writes and reads -
and F1 rides for the manager's call.

### Nits

N1 - REPORT line 68: "the CLI exits 0 on both real configs in the tree" - there are three (configs/
Hy4-Flash-Maya-S-IQ2_S.json, Inkling-2-Mini-UD-Q4_K_XL.json, Inkling-2-Mini-UD-Q4_K_XL.1card.json; all three
present at the base). I ran the CLI on all three: exit 0. Wording only; the claim is true for every config in the
tree.

N2 - REPORT line 16: "the 35 p2a tests unchanged and green" - two of the 35 were changed in a keeping-or-
strengthening way (test_every_seed_key_is_there: equality -> subset, with the new complete-set pin;
test_every_entry_carries_its_fields: union-aware, top-level-defaults-keeping), which REPORT's VER-6/R24 section
(lines 124-128) discloses; the summary line overstates "unchanged". Also REPORT line 12 cites saguaro.py:7260 for
the port default; it is :7261. Wording only.

## Plan conformance

The PLAN carries no numbered items; each of its clauses is one row. The plan names ref/PLAN-migration.md P6 item 1
("config/settings.toml complete (M)") and ref/SPEC-saguaro.md CFG-* as binding; no PLAN-UPDATE or RCA names this
plan (I checked - nothing in the tree references PLAN-p6-settings-complete besides the report).

| Item | Plan requirement | Status |
|---|---|---|
| P1 | Every user-facing knob the server and the setup take today (CLI flags of serve/server.py and saguaro.py, config JSON keys) gets its settings.toml key: name, type, default (read from the code), range, one-line doc, the old flag/key it replaces | done (4513395199) - both argparse blocks audited flag by flag (17 + 63; every one keyed or excluded with a reasoned header entry); ~30 config keys spot-checked against the code (name/type/default/range/replaces accurate); the dormant QFN config-key class is F1, for the manager's scoping call |
| P2 | The validator accepts the complete file | done (7afb72e79b) - replaces / free / union types / optional field defaults, each pinned (tools/test_settings_schema.py CompleteFileFields); the 43-key file loads; the CLI exits 0 on all three configs in the tree (verified here) |
| P3 | The docs table (docs/SETTINGS.md) is generated from it (--check mode) | done (fe02494692) - tools/gen_settings_doc.py; the marked section at docs/SETTINGS.md:2844-2921 is what the schema gives (--check exit 0, pinned by test, a tampered value fails it 1); splice idempotent; the hand-written env table above untouched (0 deleted lines in the diff) |
| P4 | Old flags/keys keep working, mapped to the key, with a one-line deprecation note in the log | done (7afb72e79b mapping + 6b4d253a43 wiring) - message only, no value touched (serve/server.py:12737-12738, saguaro.py:15562-15563); the note is ONE line (verified against the coder's smoke config scratch/p6-smoke/cfg.json: --port + gpu/host/tokenizer -> one stamped line naming all four); the server's flags=False under --parent-pipe matches how saguaro.py spawns it (saguaro.py:7360); old forms keep working exactly as today |
| P5 | Tests for the mapping and the generator | done (7afb72e79b, fe02494692, 6b4d253a43) - tools/test_settings_mapping.py (18), tools/test_gen_settings_doc.py (17), tools/test_settings_schema.py grown 35 -> 43; all three run green here, one at a time |
| P6 | Do NOT touch env names (p6-names-classify owns that) | done - no env read added, renamed or removed (diff scanned: no getenv/environ in any added line); every key env = false (pinned by test_no_key_may_come_from_env); the config's env mechanism and --env excluded from the schema and reasoned in the header |
| P7 | REPORT-p6-settings-complete.md, "Rules checked" | done (d40edd87fb) - the report carries a Rules checked section; its clause-to-commit mapping verified against the five commits; the exclude line citations (1584/1585) verified against the shared info/exclude |
| P8 | No GPU | done - no GPU code in the diff; the three test modules are CPU-only (the one serve import, serve.turbo_live, is pure stdlib); no engine, no card-side code, nothing for a GPU to do |

## Checks performed (file:line)

- Correctness: the mapping functions (tools/settings_schema.py:408-453) - replaced_by's count is pinned against the
  schema's lists (no old form maps to two keys); deprecated_flags/keys scan tokens and config keys without mutating
  (pinned); deprecation_note is one line, pluralization right, None when nothing is in use (pinned). The union check
  (_matches, tools/settings_schema.py:277-297) keeps bool out of int/float and applies each member's range/choices;
  the free table is accepted as-is and kept by resolve() (:255-256, :373-374); a field without a default stays
  absent (:180-181, :376-383). The sentinel branch's new `expected` wording is identical to the base for non-union
  types (compare `git show 8136ddd:tools/settings_schema.py:175-180`) - no behaviour change for the 7 seeds.
- Feature OFF unchanged: with no old form in argv/config, deprecation_note returns None and nothing prints
  (serve/server.py:12737, saguaro.py:15562); the validator's seed-key paths are unchanged (the p2a tests pass
  untouched); the diff adds no code path that runs when the feature is off beyond one read-only call per start.
- Locks / threads / stdout: no new lock; the note prints once on the main thread before the server binds
  (serve/server.py:12737, before serve_loading at :12757), under the stamps (#783, :12724-12725) and through the
  existing tee (ServerLogTee, :12139-12154; the lock order StampedStdout -> ServerLogTee -> terminal has no cycle);
  saguaro.py's line via say() after the saguaro.sh re-exec guard, so it prints once (saguaro.py:15554-15563).
- Generated file: serve/qfn_engine.py 0-line diff (verified); docs/SETTINGS.md's section is generated by
  tools/gen_settings_doc.py from config/settings.toml and pinned both ways (test_check_passes_on_the_real_file,
  test_a_tampered_section_fails_the_check). No other generated artifact consumes the schema (the only other reader,
  tools/check_env_ban.py, reads the env markers, and no new env read exists for it to see).
- Tests really exercise the change: the generator test runs main(["--check"]) on the real docs/SETTINGS.md and fails
  it on a tampered value; the mapping test pins the plan's examples (--port -> port, gpu -> gpus, --context ->
  max_context, reasoning_budget_tokens -> thinking_budget, mcpServers -> mcp_servers, vision_off -> vision,
  --no-speed-calibration -> drafting) and the wiring's source shape; the schema test pins the complete set, all 43
  defaults, and the union/free/replaces/optional-default behaviour. No test removed (35 -> 43, name-set compared
  against the base); the two changed pins are the plan-driven ones the report discloses (VER-6/R24), both
  net-stronger (subset + complete-set equality beats the old equality pin; the defaults dict now pins 43 keys
  instead of 7). The wiring pins are source-text based (tools/test_settings_mapping.py TheWiring) - acceptable for
  entry points that cannot be unit-tested without starting a server; the note's logic is tested functionally.
- Enumeration: serve/server.py's 17 flags and saguaro.py's 63 flags (counted) all appear in the report's keyed or
  excluded lists; the exclusions I checked against the code are sound (--open vs the open_browser key:
  serve/server.py:13101 + saguaro.py:7274; --parent-pipe internal: saguaro.py:7360; the build toolchain and the
  install inputs are not model settings). Defaults spot-checked: port 8080 (saguaro.py:7261), host 127.0.0.1
  (:7262), parallel 1..32 (:15417) with the per-family caps (PARALLEL_ENGINE_MAX :3052-3059) and the config's
  top-level "parallel" key (:7188), session_saves "on" (:15425-15427), max_context 32768 (:170), vram_reserve
  512-3072 per card (:1503-1519, SMALL_CARD_RESERVE_MIB 1536 at :1488), idle_unload_s 0 (serve/server.py:4262,
  :12943), turn_log true/path/off (serve/turn_record.py:121-133), sampling ranges (serve/server.py:11929-11973 -
  note top_p/repetition_penalty: the schema's range allows 0 while the server's loader refuses it; the schema doc
  line says so), vision fields (serve/server.py:3171-3179, :3489-3543; serve/qfn_engine.py:4085, :4660-4663),
  drafter choices (saguaro.py:607), model_management/load_by_name/loop_guard/pin_model defaults
  (serve/server.py:1313, :1333, :1353, :1342), mcp_servers/mcpServers (serve/mcp.py:645-646), aliases/cors_origins
  (serve/server.py:12960, :12983), reasoning_effort's DeepSeek 1..100 (serve/server.py:12926-12930),
  thinking_budget/reasoning_budget_tokens (serve/server.py:12937-12939). The report's open questions 1-7 are
  answered by the code as described (OQ4: DEFAULT_CONTEXT 32768 at saguaro.py:170 with the family defaults noted;
  OQ6: the stale "default 700" help at saguaro.py:15432-15434 is pre-existing and untouched).
- spec.lock: untouched and correct - none of the touched tests is pinned there (no "settings" in spec.lock; no
  @rule tags in the touched files), so no spec.lock change was owed.
- Paths / secrets: no absolute path outside the repo and no secret in any added line (scanned); the tests write only
  under scratch/ (their _scratch_root pins it).
- Commit hygiene: 5 commits, named paths each (the tree is clean - no git add -A residue), no Co-Authored-By /
  Claude-Session / Assisted-by lines (scanned), the report force-added past the shared info/exclude (line 1585) the
  house way; PLAN untracked per the exclude (line 1584), as the report says.

## GPU tests left to the manager

None owed by this diff: no GPU code, no engine change, no build, no card-side behaviour - the only runtime change
is one print-only line per start (verified message-only: no value anywhere is touched). What the box owes beyond
that is the manager's usual full-tree pass; the one risk the report itself flags (REPORT OQ5): a serve-suite
output-exactness assertion could in principle see the new one-line note when a test config carries old keys - the
serve suite was not run here (the plan names the mapping/generator/validator modules only; the run rule is the
plan's modules, one at a time).

Rules checked: CFG-1, CFG-2, CTX-7, VER-6 (the plan's CFG-* scope: the schema/validator against CFG-1, the env ban
against CFG-2, force_config unchanged per CTX-7; the review's own conformance per VER-6/R24 - no test weakened,
every plan clause mapped above; the key-trace rule ids the report cites were spot-checked to exist in
ref/SPEC-saguaro.md, LIFE-I5 included at ref/SPEC-saguaro.md:109)