# REPORT-p6-settings-complete - 1.4 P6 item 1: config/settings.toml complete for the user settings that exist today

Base: int-14b (8136ddd990). Branch saguaro/q1-p6-settings-complete, 4 commits on the base. CPU only: no GPU, no
engine, no nvidia-smi; the serve/setup changes are print-only lines. PLAN-p6-settings-complete.md stays untracked
(the shared info/exclude names it, line 1584); this report is force-added past the same exclude (line 1585), the
house way.

## What changed, per plan clause

| Plan clause | Commit | What |
|---|---|---|
| "Every user-facing knob the server and the setup take today (CLI flags of serve/server.py and saguaro.py, config JSON keys) gets its settings.toml key: name, type, default (read from the code), range, one-line doc, the old flag/key it replaces" | 4513395199 (step 2) | config/settings.toml COMPLETE: the 7 p2a seeds kept verbatim + 36 new top-level keys (43 total) + 25 table fields (vision 11, sampling 10, turbo's 4 existing). Every default read from the code (serve/server.py's main() and its setting readers - host 127.0.0.1, port 8080 via saguaro.py:7260, model_management/load_by_name/loop_guard/pin_model/fit_max_tokens/priority/priority_idle_s/turn_log/cors_origins/sampling/aliases/live_prices/open_browser/layer_split; saguaro.py's flags - DEFAULT_CONTEXT 32768, parallel 1..32, session_saves "on", vram_reserve the per-card "auto" sentinel, drafting "auto", drafter "mtp", gpu_reserve 512-3072). Each new key names its old form in `replaces` (the flag and/or the config key). |
| "The validator accepts the complete file" | 7afb72e79b (step 1) | tools/settings_schema.py: three backwards-compatible entry additions - `replaces` (a non-empty list of old flags/keys), `free = true` (mcp_servers: the subtables are the user's own, accepted as they are, resolve() keeps the content), `type` as a list of scalar types (a union - reasoning_effort's int 1..100 or a named effort; vision.gpu's true/false or a card number; turn_log's true or a path) - and a table's FIELD may omit its default (an absent field stays absent: sampling's fields, vision's files). A TOP-LEVEL leaf still always carries its default (the p2a pin, kept). The complete file loads (43 keys); the CLI exits 0 on both real configs in the tree. |
| "the docs table (docs/SETTINGS.md) is generated from it (--check mode)" | fe02494692 (step 3) | tools/gen_settings_doc.py renders the schema - nothing added or fixed up - as one Markdown table, the section between its two markers at the end of docs/SETTINGS.md (2844-2921): all 68 entries, each a row with dotted path, type, default as the code reads it, range, the replaced old forms, the rule and the one-line doc (pipes escaped). `--check` exits 1 while the section is not what the schema gives (the house shape, gen_tuning_table.py's); splice() keeps the hand-written SAGUARO_* env table above untouched, appends when the markers are absent, and is idempotent. |
| "Old flags/keys keep working, mapped to the key, with a one-line deprecation note in the log" | 7afb72e79b (the mapping functions) + 6b4d253a43 (step 4, the wiring) | settings_schema.replaced_by / deprecated_flags / deprecated_keys / deprecated_forms / deprecation_note read every entry's `replaces`. serve/server.py's main() (+7 lines): after the config loads and the log tee is set - under the stamps (#783), in the log too - ONE line names every old form the start uses and its key ("--port -> settings.port; gpu -> settings.gpus"), flags=False when saguaro.py spawned it with --parent-pipe (the parent passes the flags; the user typed none). saguaro.py's main() (+5 lines): the same line for its own old flags, after the saguaro.sh re-exec guard so it prints once. Message only - no value touched, no behaviour changed; the smoke start loaded, bound and answered with old forms on the line and in the config. |
| "Tests for the mapping and the generator" | 7afb72e79b, fe02494692, 6b4d253a43 | tools/test_settings_mapping.py (18), tools/test_gen_settings_doc.py (17), tools/test_settings_schema.py grown to 43 (the 35 p2a tests unchanged and green + the complete-file additions + the complete-set and full-defaults pins). |
| "Do NOT touch env names (p6-names-classify owns that)" | - | Honoured: no env read added, renamed or removed anywhere; every key in the file is env = false (the ban's pin, kept); the config's "env" mechanism and the --env flag are excluded from the schema and reasoned in the header; the generated section's intro says the SAGUARO_* names are being classified beside it. |

## The enumeration, and what is deliberately not a key

Every CLI flag of serve/server.py (17) and saguaro.py (63) and every user knob among the config JSON keys was
enumerated against the code. Keyed: the server's --host --allow --port --gpu --tokenizer --idle-unload --pin-model
--fit-max-tokens --slot-save-path --api-key --mcp-config --exit-on-fail; the setup's --backend --draft --drafting
--no-speed-calibration --no-vision --vision-gpu --gpu --gpus --context --ram-budget-gib --parallel --session-saves
--vram-reserve-mib --mmap-experts --port --host --api-key --allow --idle-unload; the config keys host port allow
api_key gpu tokenizer idle_unload_s pin_model fit_max_tokens slot_save_path mcp_servers mcpServers model_management
load_by_name loop_guard priority priority_idle_s turn_log cors_origins reasoning_effort thinking_budget
reasoning_budget_tokens sampling aliases live_prices open_browser layer_split vision vision_off parallel backend.
Deliberately NOT keys, each reasoned in config/settings.toml's header (the review can check the list against the
two argparse blocks): one-shot actions and their modifiers (saguaro.py's --setup --check --update --ref --configs-dir
--report --bench --compare --bench-* --calibrate --speed-calibration --import-model --copy --download-model --rebuild
--repack --yes --plain --no-start --full-build-output; server.py's --open - the open_browser key is its kept form -
and --config, the path itself); test/internal flags (--engine mock, --script, --parent-pipe); the build toolchain
(--nvcc --cuda-arch --isa-floor --host-compiler --llama-dir - build-time inputs recorded in the build's metadata,
P6 item 4's calibrate driver and P11 own them); the install inputs and layout (--model with the quants' flags,
--model-dir --gguf-dir --vision-dir --models-dir - what to install and where); the engine-env mechanism (the config's
"env" block, --env); the install descriptors no one turns (exe, args, cwd, env, installer, lib_dirs, arch, label,
log). ARCH 4's crosswalk is in the header: model -> model_name is the config's identity, written by the setup, kept
out (a key there would put a deprecation line on every config forever); session_dir/session_cap -> today's
--session-saves (the session_saves key; the folder's cap is the engine's PERS-3 "auto"); auth store -> api_key;
proxies and log_topics do not exist today - nothing to seed for them.

## Files changed (git diff 8136ddd990..HEAD: 9 files, +1466/-32)

- config/settings.toml (the complete schema; header documents the fields, the exclusions, the ARCH crosswalk)
- tools/settings_schema.py (the entry additions + the mapping functions)
- tools/test_settings_schema.py (43 tests)
- tools/gen_settings_doc.py (new: the generator, --check mode)
- tools/test_gen_settings_doc.py (new: 17 tests)
- tools/test_settings_mapping.py (new: 18 tests)
- docs/SETTINGS.md (the generated section appended; the hand-written env table above untouched)
- serve/server.py (+7: the import, the one stamped logged line in main())
- saguaro.py (+5: the import, the one line in main())

No engine file, no CMake, no generated C++ header, serve/qfn_engine.py 0-line diff, no spec.lock change (none of
the touched tests is pinned there), no CHANGELOG (release-time only, the house pattern).

## Tests run and their results (the plan's modules, one at a time, TMPDIR=scratch)

- `python -m unittest tools.test_settings_schema` - Ran 43 tests, OK (the validator accepts the complete file;
  the seed keys are still asserted - subset pin plus the new complete-set pin; the defaults-keep-1.3.10-behaviour
  pin kept and extended to all 43 keys; the top-level-default refusal pin unchanged).
- `python -m unittest tools.test_gen_settings_doc` - Ran 17 tests, OK (the committed section IS what the schema
  gives; a tampered value fails --check with 1; every key a row, every replaced form named).
- `python -m unittest tools.test_settings_mapping` - Ran 18 tests, OK (the mapping, the scans, the one-line note,
  the wiring pins).
- `python tools/settings_schema.py configs/Hy4-Flash-Maya-S-IQ2_S.json configs/Inkling-2-Mini-UD-Q4_K_XL.json` -
  exit 0 (both real configs valid against the complete file; a realistic migrated block validates clean and a bad
  one reports every problem with its key and rule).
- `python tools/gen_settings_doc.py --check` - exit 0.
- `python -m py_compile` on every touched .py - clean; `serve/server.py --help` and `saguaro.py --help` - exit 0
  (the new imports load).
- Smoke (mock engine - no GPU, timeout-killed): a start with gpu/host/tokenizer in the config and --port on the
  line printed the ONE stamped deprecation line naming all four, then loaded, bound and answered as before - the
  old forms keep working.

The serve and tools suites were NOT run: the plan names the mapping and the generator tests (and the validator's
module through "the validator accepts the complete file"); the run rule is the plan's modules only, one at a time.

## GPU tests left to the manager

None owed: no GPU code, no engine, no build, no card-side behaviour - the only runtime change is one print-only
line per start. What the box owes beyond that is the manager's usual full-tree re-verification (the serve suite,
whose output-asserting tests could in principle see the new one-line note when a test config carries old keys -
see open questions).

## Open questions

1. The note fires per start for every old form a config carries (gpu/host/... - most live configs have some).
   That is the plan's migration nudge (P6 item 10 migrates the live configs); if the noise is too loud for the
   transition, the fix is one place (settings_schema.deprecation_note).
2. Keys no domain rule governs cite CFG-1 (host, port, open_browser, tokenizer, exit_on_fail, mcp_servers,
   loop_guard, sampling, reasoning_effort, thinking_budget, live_prices) - the header says so; a reviewer may
   want other citations.
3. `model` (ARCH 4) is not seeded: model_name is the config's identity, not a knob, and deprecating it would note
   on every config; --model is an install selector. Reasoned in the header; a one-entry addition if the manager
   wants the key anyway.
4. max_context's schema default is the generic 32768 (saguaro.py's DEFAULT_CONTEXT); the family defaults (DeepSeek/
   MiniMax/QFN 65536) are the setup's per-family choices - noted in the doc line; the consumers (P3's planner,
   P6 item 10's migration) resolve per family, as the sentinel split (p2a) already does for
   full_context_conversations.
5. The serve suite is unrun here (the plan names the mapping/generator/validator modules only); the note is one
   additive line - an output-exactness assertion in an unnamed serve test could in principle see it. Flagged for
   the manager's full-tree pass.
6. saguaro.py's --vram-reserve-mib help says "default 700" while the code's gpu_reserve_mib picks 512-3072 per
   card; the schema records the code (sentinel "auto", the doc names the range). The stale help text is untouched
   (no behaviour change this job).
7. The sentinel words ("auto", "model", "parallel") are the schema's "unset" values; mapping them to real values
   stays the caller's (P3's split, kept).

## Rules checked

CFG-1 (user settings typed and validated at load; an unknown or invalid key reported with its path and rule -
the validator's pins kept, the complete file accepted), CFG-2 (no getenv outside the config module: no env read
added, every key env = false, the schema takes no env name), CTX-7 (force_config config-file only - unchanged,
pin kept), DET-6 / LIFE-I5 (turbo unchanged), MEM-10 / MEM-11 / CTX-3 (the seeded keys' defaults kept at their
1.3.10 behaviour, pinned by the full defaults dict), ERR-12 (the validator remains the report; the stop is the
caller's - P3), and the rules the new keys trace to (CFG-1's "each key traces to a spec rule"): CTX-1/CTX-2
(max_context), SCHED-3 (parallel), SCHED-4 (priority), SCHED-8 (priority_idle_s), SCHED-13 (model_management,
load_by_name, pin_model), PLAT-1 (backend), PLAT-3 (gpus, layer_split), DRAFT-1 (drafter, drafting), MEM-7
(mmap_experts), MEM-10 (idle_unload_s, vram_reserve_mib), MEM-12/MEM-13 (vision and its fields), PERS-1
(session_saves), ERR-2 (fit_max_tokens), ERR-3 (api_key), ERR-4 (cors_origins), ERR-5 (aliases), ERR-11
(slot_save_path), OBS-2 (turn_log), AUTH-1 (allow), DET-4 (sampling.seed), CFG-6 (ignore_machine_profile,
unchanged). VER-6 / R24: this report maps every plan clause to its commit; no test weakened - the pins that changed in
tools/test_settings_schema.py changed because the plan completes the file (the seed set: equality -> subset plus
the new complete-set pin; the per-entry pin: union-aware and top-level-default-keeping, the replaces shapes added;
the defaults dict: now pins all 43 keys - strictly more), and the top-level-default refusal pin is re-pinned
unchanged.

Operational rules: no GPU, no CUDA/HIP test binary, no engine, no nvidia-smi; stayed inside the worktree (no
path outside it read, listed or written); relative paths only; temp files and the smoke config under scratch/;
committed after each step with named paths (never git add -A); no git stash, no pkill/pgrep, no cd ..; the
plan's test modules run one at a time; no sub-agents; no questions asked (unattended); serve/qfn_engine.py
untouched (no engine change to extract); no Co-Authored-By / Claude-Session / Assisted-by lines.