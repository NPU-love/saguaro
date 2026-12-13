# REPORT-port-session-ladder

**Plan:** `PLAN-port-session-ladder.md` (1.3.8, shortlist-138 §3, code-only).  Base: branch `saguaro/q1-port-session-ladder` at `cde67168cb` (the q1-rel-137 / v1.3.7-rc line; `VERSION` reads 1.3.7-rc1, the tree carries the slot-picture-saves pair `2b2a634c54`/`b32b7327ae` and its REVIEW-RESULT on top).
**Verdict: the PRs do not apply to this tree.**  Every serve-side anchor both PRs modify or assume is absent here; the engine-side primitives they drive are already ours.  Report-only per the plan's audit rule ("if it does not apply, say so in the report and stop"); no code changed, nothing committed but this report.  The house precedent for exactly this outcome is `0036660daa` (port-start-total-ngram, "the plan's else branch, report-only") and the batch-window-slots audits `71196241f8`/`99299d98a6` on this same base.

## 1. What was read

Upstream PRs on `Niko1221/Strata`, both open, both against base `68d642db`:

- **#4306** "serve: session ladder — conversations survive an engine unload" — head `88d51ae7`, 17 commits, +2908/−3, 7 files: `docs/DETAILS.md`, `terminal/serve/server.py` (+216/−3), `terminal/serve/server_parts/engines.py` (+8), `terminal/serve/session_ladder.py` (new, 888), `terminal/serve/test_session_ladder.py` (new, 795), `terminal/serve/test_session_ladder_lifecycle.py` (new, 512), `terminal/serve/test_session_ladder_wiring.py` (new, 474).
- **#4307** "serve+webui: unload that works — pre-staged checkpoints, polite waits, honest answers" — head `3f541161`, stacked on #4306 (same base, so its diff is the cumulative state: +3656/−17, 10 files — everything in #4306 plus `terminal/serve/test_monitor.py`, `terminal/serve/test_server.py` and `terminal/serve/web/monitor.js`).

Fetched with `gh api` (the `gh pr view` GraphQL path errors on the repo's classic-project deprecation; `gh api` works).  Diffs kept under `scratch/` (git-ignored): `scratch/pr4306.diff`, `scratch/pr4307.diff`, `scratch/session_ladder_4306.py` (the new module extracted for reading).  The plan's own description matches: session ladder + unload, 16+11 commits, serve-side.

## 2. The audit — every anchor, against our tree

Our `serve/server.py` (12,914 lines) is a diverged lineage of the same server, but every structure the PR hunks attach to is missing.  Grep evidence (whole tree, `serve/` + `tools/`, generated and test files included): **no `class ConvCacheLog`, no `drain_events`, no `request_trace`, no `slot_save_path`, no `ensure_loaded`, no `encode_prompt`, no `begin_request`, no `restore_after_load`, no `SessionRefused` in any `serve/*.py` except `qfn_engine.py`, no `serve/server_parts/` package.**  Per anchor:

| Upstream anchor (#4306/#4307 hunk) | Our tree |
|---|---|
| `terminal/serve/server.py` `class ConvCacheLog` (~:670) + `poll()`/`_poll()` — the PR adds `_feed()`/`drain_events()`/`SNAPSHOT`/`SKIP_MIN`/`SKIP_BUDGET` to it; the ladder's whole event intake rides `drain_events()` | **No such class.**  Only comment references to it as an upstream concept: `serve/server.py:1683`, `:1695`, `serve/engine_stats.py:147` ("as ConvCacheLog").  Our serve side never parses the engine's `conversation cache:` stderr lines into events at all; the tree's only parser of those lines is the standalone tool `tools/qwen4/restore_check.py:192-193` (`PARKED_LINE`/`RESTORED_LINE`) |
| `Service.__init__`: `self.conv_log = ConvCacheLog()`, `self.slot_save_path`, `self.session_ladder` (~:4633) | None of the three exist (`slot_save_path`: 0 hits; the engine's `--session-dir` folder "stays the engine's", `serve/server.py:6111`, read only for the file-cache panel at `:6222`) |
| `Service.ensure_loaded` warm-restore hook (~:5450) | **No `ensure_loaded`.**  Ours is `ensure_engine` (`serve/server.py:4514`) |
| `Service.unload` hooks: `on_idle`/`sweep_child_ttl` before the idle decision, `on_unload` save-all before `engine.unload()` (~:5596) | `unload` exists (`serve/server.py:4714`) but the body diverged: guards on `self.active`/`self.reload`, `engine.close()` (QUIT + exit save) not `engine.unload()`, `wait_gpu_release`; the idle loop is `start_idle_unload` (`:4754`).  The hunk's context does not exist |
| `Service.metrics` drain feed (`parked = self.conv_log.poll(...)` + `drain_events()` loop, ~:5830) | `metrics` exists (`:6476`) but has no `conv_log` and no drain; the conversation-cache figures come from the engine's own rows/`EngineLog`, not from parsed `conversation cache:` lines |
| `encode_prompt` prompt stash for the thread-local (~:5982) | **No `encode_prompt`** (0 hits) — no anchor for the rendered-prompt carry |
| `_run` request-path hooks: `request_trace.session_id`/`parent_id`/`prompt`, `on_arrival` before the engine read, `on_turn_done`/`record_saved_prefix` at DONE (~:6596/:6703/:7081) | **No `request_trace` thread-local** (0 hits; ours are `_tls`/`embeddings` at `:1792`/`:4130`/`:12125`, for pause/progress and image embeddings).  No `replica_selected`/`image_prompt_tokens` context either |
| `_post`: `self.record = svc.begin_request(path, req)` + header extraction via `extract_session_id`/`extract_parent_id` (~:8492) | **No `begin_request`** (0 hits).  Our client identity is `CLIENT_META_HEADERS` (`:3820`) + `client_session()` (`:3869-3875`: `x-session-id` → `x-session-affinity` → `prompt_cache_key`, parent `x-parent-session-id`) — a different mechanism the PR never touches |
| `main()`: `session_ladder` config gate beside the `slot_save_path` guard, park budget from `--conversation-cache-mib` (~:10422) | No `slot_save_path` anchor; config is `saguaro.json` (the `--conversation-cache-mib` arg and its INFO key exist engine-side, see §3, but the gate they would feed does not) |
| `terminal/serve/server_parts/engines.py`: `register_refused_class(SessionRefused)` (~:100) | **No `server_parts/` package.**  Our `SessionRefused` lives in `serve/qfn_engine.py:393` |
| `docs/DETAILS.md` paragraph (~:428) | **No `docs/DETAILS.md`** (docs/ carries DIVERGENCE.md, FEATURES.md, …) |
| #4307: `POST /unload` with `?wait=`, 409-with-message, 503-on-EngineDied (~:5609/:8399/:8448) | **No `POST /unload` endpoint at all.**  Ours: `/models/unload` (llama.cpp-style, `:9460`/`:10315`) and the Ollama `keep_alive=0` path calling `svc.unload()` (`:9774`).  The whole "unload that works" feature has no endpoint to hang on |
| #4307: `web/monitor.js` `controlLabel`/`/unload?wait=240` hunks (~:1/:93/:108) | Our `serve/web/monitor.js` is a **different app** (Preact-based, `state.js`/`lib.js` idiom, header `:1-10`); the vanilla-JS `let selected = null…`/`function control(load)`/`$("model-state")` context does not exist |
| #4307: `test_monitor.py` (~:226), `test_server.py` unload hunks (~:4517/:4746/:4757) | **No `serve/test_monitor.py`.**  Our `serve/test_server.py` is a different suite (`:26` imports `carry_embeddings`, `IM_END`, `RequestStat`, …; its unload tests are `test_unload_waits_for_a_running_request` etc.), with no `self.req("/unload")` harness |

### The three new test files cannot even import here

Independently of the hunks, the PR's own tests reach into the missing `serve.server` structures:

- `test_session_ladder.py`: `from serve.server import ConvCacheLog` (diff lines 523/558) and `from serve.server import ladder_config_of` (diff line 721) — neither exists.
- `test_session_ladder_lifecycle.py`: `from serve.server import ByteTokenizer, Service` plus `svc.restore_after_load` semantics and `from serve.test_session_ladder_wiring import …` — `restore_after_load` absent.
- `test_session_ladder_wiring.py`: `from serve.server import …, SessionRefused, serve` — `SessionRefused` is not in our `serve/server.py`; it also drives "the `serve(svc, port=0)` fixture of `serve/test_monitor.py`" and the "recording-mock engine idiom of `serve/test_session_save_retry.py`" — **neither file exists in this tree** (verified: `ls` fails on both).

So even a module-only port could not ship with its tests green here; the trio fails at import against `serve.server` as it stands.

## 3. What already exists in our tree (the port's dependencies, satisfied by our own code)

The ladder is "plumbing around the engine's own session-file SAVE/RESTORE" — and that engine side is already ours, so there was nothing to port on that half either:

- `serve/qfn_engine.py:3246` — `session_file(action, path)`: the `SAVE`/`RESTORE` protocol with `SERR` refusals, step-loss `EngineDied`, `SWAIT` allowances.  Exactly the actor the ladder's `_engine_save`/`_engine_restore` call (`service.engine.session_file`).
- `serve/qfn_engine.py:393` — `SessionRefused` (the class `register_refused_class` would have registered).
- `--conversation-cache-mib`: the engine arg (`engines/qfn/src/program/generate.cpp:1247` help, `:3623-3631` parsing, `auto` = shared pool) and the INFO key `conversation_cache_mib` parsed into `engine.info` (`serve/qfn_engine.py:1092`, `:1194`, `:1405-1412`) — the PR's `conversation_cache_mib()` park-budget reader has our equivalents already.
- The engine writes the ladder's event vocabulary: `saguaro serve: conversation cache: parked/skip parking/dropped …` (`engines/qfn/src/program/generate.cpp:13361-13596`, `:23403`, `:25055`) — but our serve side consumes none of it (§2 row 1), which is the intake the ladder would have needed.
- Session-dir machinery: `sess_json=`/`sess_event=`/`turn_saved`/`exit_save_s=` stdout notes (`serve/qfn_engine.py:1518-1558`), `clean_stale_session_tmp` (`:245-253`), the QUIT exit save; arrival context source noted per request (`ctx_source=`, `:1538-1546`).  Our tree's own resume story is engine-level: per-turn saves, exit save on QUIT, restore-on-arrival from `--session-dir` — the recent slot-picture-saves pair fixed the batch-slot picture saves on exactly that path.
- Client session identity: `serve/server.py:3820`/`:3869-3875` (see §2 row 8).

Note on the brief's generated-file rule ("never edit `serve/qfn_engine.py` by hand; change `engines/qfn/serve/server.py` and run `tools/saguaro/extract_qfn_engine.py`"): moot in this tree — neither `engines/qfn/serve/` nor that extractor exists, and `serve/qfn_engine.py:3` declares "This file is the source: edit it directly" (the same finding the start-total-ngram review recorded, `3b064de7d9`).  `serve/qfn_engine.py` is untouched by this task either way.

## 4. Why nothing was ported

1. **The plan's gate fires.**  "Audit our tree at the cited file:line first; if it does not apply, say so in the report and stop."  Every cited anchor is absent (§2); the diffs cannot apply — their context does not exist — and re-anchoring them by hand would be writing new integration code against a different architecture (a redesign), not porting.
2. **The only self-contained piece would be dead code.**  `serve/session_ladder.py` ("no imports from server.py") could be dropped in as a file, but with no event intake (no `ConvCacheLog.drain_events` source — our serve parses none of the engine's cache lines), no request-path hooks (no `request_trace`/`encode_prompt`/`_run` shape), and no `ensure_loaded`/unload hooks with the PR's semantics, nothing would ever call it: no switch, no config block, no caller.  And its own tests cannot import here (§2 last block), so it could not ship even green.  "Port only what applies" reaches nothing.
3. **No output-changing surface, so no default-off switch is owed** — trivially: nothing changed.  (The ladder itself was opt-in via the `session_ladder` config block; there is no config gate to port either, §2 row 9.)
4. **NOTICE credit clause: not triggered.**  No MIT code moved or was re-implemented (precedent: the start-total-ngram report-only outcome — "the plan's credit clause fires on re-implementing, nothing moved").  No CHANGELOG line for the same reason (no product change; the ple-auto-hip-lowram precedent).

## 5. Tests run (off-card, as the plan names) and results

- `python tools/check_non_linux.py` — **rc 0**: "30 of 31 source(s) checked (the Linux and non-Linux worlds compile and define the same strata:: symbols), 1 skipped"; the skip is the tool's own named one (`engines/qfn/src/core/mtp.cpp`: includes `ggml.h`, no llama.cpp checkout at `third_party/llama.cpp`).  CPU only, nothing run on a GPU.  Baseline only — this task touched no source, so the check verifies the tree as found, not a change.
- **No test modules run**: the plan's "the touched module's tests" is vacuous (no module touched), and the upstream ladder trio cannot run against this tree (§2).  `nvcc`/`hipcc -fsyntax-only`: moot — no GPU code changed, nothing to syntax-check.
- No GPU of any kind touched: no CUDA/HIP binaries, no engine run, no `nvidia-smi`.

## 6. Card test for the manager (<=5 min)

**Nothing new owed** — no code changed, no engine behaviour changed, so no card run is owed for this task.  For completeness: the engine's own session save/restore card path (`tools/card_tests/save_restore.py`) is unchanged baseline; a manager who wants the resume goal's current state on a card can run it, but its result says nothing about this port (the port landed nothing).

## 7. Open questions / findings for the manager

1. **If the ladder's outcome is still wanted for 1.3.8** (a 145k-token agent conversation warm-restoring in ~3 s vs ~2 min cold), it would be an **adaptation, not a port**: new serve-side intake over the engine's `conversation cache:` lines (which our serve does not parse today — `tools/qwen4/restore_check.py` is the only parser in the tree), plus hooks written against our `ensure_engine`/`_post`/`_run`/`unload`.  The engine-side dependencies are already satisfied (§3), so such a task is serve-side only.  That is a larger, separate piece of work than this plan's "port only what applies"; the plan's stop branch is where a port ends when the anchors are gone.
2. **Recorded observation, not ported:** our `client_session()` (`serve/server.py:3874`) reads the affinity family first (`x-session-id` → `x-session-affinity` → `prompt_cache_key`).  Upstream's subagent fix (#4306's later commits: prefer `x-opencode-session-id`, because OpenCode 2.1.4 stamps the affinity family with the PARENT id) lives entirely inside the ladder's own `extract_session_id` and never touches a `client_session`-like function — there is no server-side hunk to port.  If our clients include OpenCode 2.1.4+ subagents, the conversation-label collapse that fix addresses would exist independently of these PRs; the manager may want to track it on its own merits (it would change conversation labelling, i.e. output, and would need its own switch per this plan's rules).
3. The PR body's two intermittently-failing `serve/test_lifeline.py` watcher tests are upstream-environment noise on their machine; nothing here corresponds.

## 8. Hygiene

Worktree-only throughout (relative paths, no `cd`, no paths outside the tree; the PR diffs live under git-ignored `scratch/`).  No GPU of any kind.  No sub-agents.  No `git add -A`; the single commit names this report only.  The report is force-added past the shared `info/exclude` that names `REPORT-*.md` (line 28, verified with `git check-ignore`), the house way the branch's own reports were committed.  No attribution trailers.  `serve/qfn_engine.py` untouched (the generated-file rule moot and honoured).  The plan file stays untracked as found.