# REPORT-p6-turbo - PLAN-p6-turbo: the Turbo registry, per-chat opt-in, config availability/level, labels, mode-tagged caches

Base `int-p6a` (`3a4977c09b`), six commits, 16 files, +1103/-16.  Turbo is the one lossy mode (SPEC DET-6,
D-034): the model's config says whether it is available and at what level, a chat opts in per chat, every reply
made in it says so, and its caches never cross an exact chat's.  CPU only: no GPU, no engine, no `nvidia-smi`;
`serve/qfn_engine.py`, `engines/`, `src/`, `include/`, `CMakeLists.txt` and `runtime/` are 0-line against the
base.

## 1. What changed

### Step 1 - the registry (`49e2213b3e`)

`tools/turbo_registry.py` (new): the one list of every lossy mode Saguaro knows, each with its config key, its
level range and the words shown for it - today's two, `drop` (`turbo.level.drop`, 0..9, "-N experts": the GLM
expert drop / live Turbo drop N) and `skip` (`turbo.level.skip`, off|ssd|ram, "no SSD"/"VRAM only"), each with
what it bends, its measured cost and the families it applies to.  Around the list:

* `available()` / `declared()` / `level_of()` / `problems()` read the model's config
  (`settings.turbo`, the keys `config/settings.toml` already carries);
* `opt_in()` / `resolve()` / `enabled()` are the plan's rule - a request's ask at the config's level as its
  ceiling, and exact wherever the config does not make Turbo available: **nothing lossy runs unless the
  request's chat opted in AND the config makes it available**;
* `label()` / `features()` / `fingerprint()` / `lossy_header()` are the labels (step 3);
* `mode_of()` tags a cache entry with its mode (step 4).

A level the registry cannot carry reads as the exact one - a bad value never turns a lossy feature on by
accident (the settings schema is what refuses it at a start).

Enforcement, `serve/server.py`: `Service.check_request` settles a request's Turbo through `turbo_level()` -
a request that asks where the config does not make it available is a 400 naming the config key (ERR-2), and
where it does the request runs at the resolved level (`turbo_live`'s shape, so the engine's line is unchanged
in form).  `set_turbo_default` refuses a level the config does not make available rather than storing one
every chat would then be refused for.  `GET /api/turbo/options` carries `available`.  Only a request that asks
pays for reading the config.

### Step 2 - the config and the stock update (`0c898a63e7`)

`config/settings.toml`'s `turbo` keys (`available`, `level.drop`, `level.skip`) are the schema's already (and
`docs/SETTINGS.md`'s generated table already carries them).  What was missing was a live config saying it:
`tools/turbo_registry.migrate_turbo_config(cfg, live=, cfg_path=)` folds a model's live Turbo level - today's
`<config>.turbo.json` sidecar, mortar's GLM Maya-L at drop 3 - into the config as
`settings.turbo = {"available": true, "level": {"drop": 3, "skip": "off"}}`.  The config's own level parts
stay, the rest come from the sidecar; the sidecar is kept (it is still the page's default); a config that
already says `available` (true or false - a hand switched off stays off) is never touched again; a model with
no live Turbo level is left alone.  `saguaro.py`'s `do_update` runs it beside its other per-config migrations
and says so in one line.

### Step 3 - labels (`e69c1ba591`)

`serve/turbo_live.turbo_label(req)` is the one wording - the registry's label ("Turbo · -3 experts · VRAM
only") and the features bent (`["drop=3", "skip=ram"]`), None for an exact request.  It rides on the reply:

* `/v1/chat/completions`: `saguaro_turbo` on the first chunk (`openai_chunks`) and on the collected
  completion (`openai_collect` picks it up);
* `/v1/responses`: `new_response` carries the same field;
* the page: `chats.js` keeps the server's label on the message (`m.turbo`) and saves it with the chat, and
  `chat-view.js`'s `Answer` shows it beside the answer's own marks (a new `.answer__turbo` span, styled in
  `app.css`), through `turbo-core.js`'s `turboMark` so the chunk, the kept message and the marker read one
  thing.

An exact reply carries neither: no field on its chunks, no field on its completion, no marker - byte for byte
what it was (pinned both ways).

### Step 4 - mode-tagged caches (`323cdda495`)

The server's conversation row *is* its prefix cache: `_conv_open` continues the longest row whose last prompt
the request's prompt starts with ("the engine's prefix reuse works the same way"), and the row's id is what
the engine's session holds from then on (`sampling["_conv_id"]`, PLAN-context-panel-held).  So the row carries
`mode` - `turbo_registry.mode_of()` of the request's own Turbo - set when it opens, and a request continues
only a row of the **same** mode: a Turbo turn's prefix, and the K/V and saved context behind it, is never
picked up by an exact chat, nor the reverse (LIFE-I5).  The row's mode is in its `/metrics` view too.

### Then (`d3abaefeae`, `3d78b776c9`)

`docs/SETTINGS.md`'s Turbo section says what the config says about Turbo (availability, the ceiling, the
migration, the label, the caches).  And DET-6's "unavailable -> no button": the page hides the chat's bolt
(`TurboChip`) and the panel's rows (`TurboLive`) where `available` is false; an older server carries no field
and shows them, as today.

## 2. Files

| file | what |
| --- | --- |
| `tools/turbo_registry.py` | new: the registry, availability/level, the opt-in rule, the labels, the mode tag, the migration |
| `tools/test_turbo_registry.py` | new: 30 tests |
| `serve/server.py` | the import; `Conversation.mode`; `check_request`'s gate; `turbo_available()` / `turbo_level()`; `set_turbo_default`'s refusal; `/api/turbo/options`' `available`; `turbo_label`; the chunk/completion field; `_conv_open`'s mode; the row's `mode` |
| `serve/turbo_live.py` | `turbo_label()` (+ the tools path, as `serve/models.py` does) |
| `serve/responses.py` | `new_response`'s `saguaro_turbo` |
| `serve/web/turbo-core.js` | `turboMark` |
| `serve/web/chats.js` | the label kept on the message |
| `serve/web/chat-view.js` | the answer's marker; `TurboChip`'s availability guard (exported for the test) |
| `serve/web/turbo.js` | `S.turboAvail`; `TurboLive`'s guard |
| `serve/web/app.css` | `.answer__turbo` |
| `saguaro.py` | the update's migration + its line; the registry import |
| `docs/SETTINGS.md` | the Turbo section's config/labels/caches paragraph |
| `serve/test_turbo_live.py` | `ConfigMakesItAvailable`, `LabelsOnTheReply`, the marker under node; `ButtonAndLiveApart`'s config declares availability |
| `serve/test_conversations.py` | the cross-mode proofs; `post()` takes extra fields |
| `serve/test_dashboard.py` | the bolt/rows hide where unavailable |
| `tools/test_update_cli.py` | the stock update's migration, both ways |

## 3. Tests run (one module at a time, CPU only, no GPU, no engine)

| module | result |
| --- | --- |
| `tools.test_turbo_registry` | 30 OK |
| `tools.test_update_cli` | 56 OK |
| `tools.test_gen_settings_doc` | 17 OK |
| `serve.test_turbo_live` | 26 OK |
| `serve.test_server` | 248 OK |
| `serve.test_conversations` | 40 OK |
| `serve.test_responses` | 25 OK (skipped=2) |
| `serve.test_responses_schema` | 15 OK (skipped=1) |
| `serve.test_dashboard` | 103 OK |
| `serve.test_new_engines_ui` | 47 OK |

`python tools/check_env_ban.py` rc 0 (3115 reads, all in the allowlist - no new env read).  `node --check` on
the four page files.  No test weakened; `ButtonAndLiveApart`'s config gained an availability declaration
because without one the live half it pins could not be switched on at any more.

## 4. GPU tests owed to the manager

None new: this diff carries no GPU code (`engines/`, `src/`, `include/`, `tests/`, `CMakeLists.txt`,
`serve/qfn_engine.py`, `runtime/`, `bench/` are all 0-line against the base), so nothing here needs a card,
a build or an engine run.  The items owed from `REPORT-int-14b.md` / `REPORT-int-p6a.md` ride unchanged (the
full CUDA build, the HIP gfx906 build, the route-allocs CPU test binaries under TAB/--wrap, the on-card Ledger
table, the reconcile run's sources, `settings_file_test`'s ctest seat).

## 5. Open questions

* **O1 - a server with no run config keeps today's live Turbo.** `turbo_available()` reads the config only
  when there is one; started without `--config` (or a test's bare `Service`) a request's own opt-in is the
  only gate, so DET-6's "unavailable means no button" is not enforced there.  The strict reading would refuse
  every Turbo request on such a server; the loose one keeps every existing test and every hand-run server
  working.  Flagged, not settled.
* **O2 - the migration runs at `--update` only.** `server_command`'s start-time migrations (the others' list)
  do not run it, so a config that is never updated stays undeclared and its Turbo requests are refused until
  an update or a hand edit.  The plan names the stock update; widening it is one line if Ken wants it.
* **O3 - DET-6's other two labels are not here.** The plan's item 3 asked for the response field and the page
  marker; the `X-Saguaro-Lossy` response header and the load line naming what is available (OBS-4) are owed.
  `turbo_registry.lossy_header()` is the header's value, ready to send.
* **O4 - `system_fingerprint` is not set.** DET-6 names it as a per-request label; the `saguaro_turbo` field
  carries the same words, and adding a field to every exact completion was avoided (exact stays byte for byte).
* **O5 - `/v1/messages` (Anthropic) carries no label.** Chat completions and `/v1/responses` do; the
  Anthropic stream's message object was left alone.
* **O6 - the engines' own caches.** The K/V, prefix and turn-save tagging inside `src/` and `engines/` is
  theirs; this is the half the server owns, and the conversation id it hands the engine is what keeps the two
  modes' state apart.  Whether the engine also keys its session files by mode is the engine's call.
* **O7 - the level's ceiling.** A request asking *less* than the config's level runs at what it asked
  (`min`); a request asking more gets the config's.  DET-6 says "the level is the config's" without saying
  which way a smaller ask goes.
* **O8 - the report is committed** although the plan's last line says "untracked" - the run's instruction is
  to commit it, and `REPORT-int-p6a.md` / `REPORT-int-14b.md` set the precedent.

Rules checked: no GPU, no engine, no `nvidia-smi`; no path outside the worktree read, listed or written
(the test suites' own `tempfile` use is the suites', not a command of mine); relative paths only (except the
venv python); `scratch/` for my own temp files (none were needed); commits by named path, never `git add -A`;
no `cd`, no `git stash`, no `pkill`/`pgrep`; the test modules run one at a time; no sub-agents; no questions
asked; no attribution lines; `serve/qfn_engine.py` untouched.