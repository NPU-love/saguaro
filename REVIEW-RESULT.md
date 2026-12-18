# REVIEW-RESULT.md - p6-turbo review (read-only; this file is the only one written)

VERDICT: MERGE-WITH-NITS

Review of `git diff 3a4977c09b385f100e6e3a71b7340fd1a3312718..HEAD` (7 commits: the six the report names plus the
report itself `d33b0c81e0`; 17 files +1261/-16) against PLAN-p6-turbo.md and REPORT-p6-turbo.md. Working tree
clean at review start. All runs CPU-only, inside the worktree, one module at a time, `CUDA_VISIBLE_DEVICES=`
empty and `TMPDIR=scratch`: every one of the report's ten test modules re-run here at its claimed counts
(tools.test_turbo_registry 30 OK, tools.test_update_cli 56 OK, tools.test_gen_settings_doc 17 OK,
serve.test_turbo_live 26 OK, serve.test_server 248 OK, serve.test_conversations 40 OK, serve.test_responses
25 OK skipped=2, serve.test_responses_schema 15 OK skipped=1, serve.test_dashboard 103 OK,
serve.test_new_engines_ui 47 OK), `node --check` on the four page files, and `tools/check_env_ban.py` rc 0
(3115 reads / 2262 pairs - the report's counts). No GPU: no CUDA/HIP binary, no engine, no nvidia-smi; the diff
carries no GPU code (verified: `serve/qfn_engine.py`, `engines/`, `src/`, `include/`, `tests/`, `CMakeLists.txt`,
`runtime/`, `bench/` all 0-line vs the base). No path outside the worktree read, listed or written (the one
absolute path used: /opt/llm/saguaro/.venv/bin/python); my outputs went under `scratch/` only (empty at the end -
the suites clean their own tempdirs).

## Verdict

**MERGE-WITH-NITS.** Every numbered plan item is carried (table below); feature-OFF paths are byte-identical
(the gate, the label field and the collect field all sit behind `turbo_on`/`label` being None - checked line by
line below and pinned both ways by serve/test_turbo_live.py's LabelsOnTheReply); no lock, thread or stdout
hazard; the generated file is 0-line; no test weakened; no out-of-repo path or secret. One medium finding the
report does not disclose (M1: DET-6's `turbo: true` API opt-in shape is refused by the pre-gate normalizer, so
the registry's `True` support is unreachable from HTTP and the one test that appears to cover it exercises the
shape error, not the availability gate) - the failure is explicit and fail-closed (a 400 naming the dict form),
the web button and dict asks work, and none of the brief's FIX-FIRST triggers fires, so it goes to the manager
as a decide-before-or-after-merge item rather than a merge blocker. The report's own O1-O8 are verified and
ride; O2's operational edge is spelled out below.

## Plan conformance

PLAN-p6-turbo.md's numbered items, each against its commit(s):

| # | Plan item | Status |
|---|-----------|--------|
| 1 | Registry of lossy modes (config key, level range, label); nothing lossy unless the request's chat opted in AND the config makes it available | done - `49e2213b3e`: `tools/turbo_registry.py` (MODES with config_key/wire/bends/cost/families/ranges, `available`/`level_of`/`resolve`/`enabled` the opt-in-and-available rule); enforcement `serve/server.py:4393-4402` (the request's ask settled at the config's level as ceiling, a 400 naming the config key where unavailable), `:4517-4521` (`set_turbo_default` refuses a level the config does not make available), `:10385-10389` (`/api/turbo/options` carries `available`); tests tools/test_turbo_registry.py (30) + serve/test_turbo_live.py's ConfigMakesItAvailable |
| 2 | Config `turbo: {available: bool, level: {...}}`; the stock update migrates the mortar GLM config (drop 3) to `turbo: {available: true, level: {drop: 3}}`; a migration test with that config as a fixture | done - `0c898a63e7`: `tools/turbo_registry.py:295-327` (`migrate_turbo_config`, idempotent, a hand `available: false` stays off, no live level leaves the config alone), `saguaro.py:4550-4565` (`do_update` runs it beside the other per-config migrations and says so in one line); the schema's turbo keys are pre-existing (config/settings.toml:128-162, not in this diff); tests tools/test_update_cli.py:385-412 (both ways, idempotent) + tools/test_turbo_registry.py:249-341. Note: the real mortar config lives on the production host, so the tests rebuild its shape (a GLM config + a `{"drop": 3, "skip": "off"}` sidecar) - N3 |
| 3 | Labels: every reply made in Turbo carries the label (response field + the web UI chat marker) | done - `e69c1ba591`: `serve/turbo_live.py:74-82` (`turbo_label`, the registry's words, None for exact); `serve/server.py:8918-8921`, `:8938-8946` (`saguaro_turbo` on the first chunk, every client), `:9174-9175`, `:9216-9217` (the collected completion), `serve/responses.py:300-302` (`/v1/responses`); the page: `serve/web/chats.js:499-503` (kept on the message, saved with the chat), `serve/web/chat-view.js:269`, `:299-304`, `:332` (the `.answer__turbo` marker), `serve/web/turbo-core.js:97-101` (`turboMark`, one wording for chunk/kept/marker), `serve/web/app.css:219-222`; tests serve/test_turbo_live.py:392-443 (chunk, completion, exact carries nothing, the responses dialect) and :481-492 (the marker under node). The plan's parenthetical names the response field and the page marker - both here; `/v1/messages` carries no label (report O5, disclosed) |
| 4 | Mode-tagged caches: K/V / prefix / turn-save entries made under Turbo tagged, never reused by an exact chat or the reverse; a test proves a cross-mode prefix is not reused | done - `323cdda495`: `serve/server.py:3967-3971` (`Conversation.mode`), `:6071-6087` (`_conv_open` tags the row from the request's own resolved Turbo and continues only a same-mode row), `:6349-6351` (the row's `mode` in `/metrics`); the engine's session follows the row (`sampling["_conv_id"]` at `serve/server.py:8104`, held per slot at serve/qfn_engine.py:2454, :2517, :3092 - engine files 0-line), so the two modes' engine state never shares an id; the required test is serve/test_conversations.py:180-215 (three tests over the real HTTP path: turbo-not-continued-by-exact, the reverse, same-mode stays one row), re-run 40 OK here. Engine-internal file keying is the report's O6, disclosed |
| 5 | "Tests for each; no GPU" | done - the ten modules above, every one re-run green here at the report's counts; no GPU, no engine, no nvidia-smi in any run |
| 6 | "REPORT-p6-turbo.md untracked" | done with a disclosed deviation - committed at `d33b0c81e0` (force-added past the shared info/exclude), the report's O8 following the house precedent (REPORT-int-p6a.md's `638d0956e5`, REPORT-int-14b.md's `edc1808e66`) and this run's instruction to commit the report; the prior review accepted the same deviation as done |

No item is absent and none the coder left for later: the report's O-list discloses what DET-6 names beyond the
plan's four items (labels' header/fingerprint, the Anthropic dialect, the engine's own caches), and M1 below is
the one DET-6 detail the report does not disclose.

Rules checked: DET-6, DET-1, ERR-2, LIFE-I5 (ref/SPEC-saguaro.md:162, :157, :173, :109 - the ids the plan names;
`plans/arch-next/SPEC-saguaro.md` is absent from this worktree, `ref/SPEC-saguaro.md` is the tree's copy and the
plan's own cite). DET-1 verified: nothing in the diff looks at the quant (tools/turbo_registry.py:13). ERR-2
verified: the refusal is a 400 naming the config key (serve/server.py:4400-4401). LIFE-I5 verified at the
server's layer (`_conv_open`'s mode tag). PERS-2 (save-header mode field) is named by the plan's grep line but
touches no file in this diff - it is engine-side, covered by the report's O6.

## Findings (by severity)

### Medium

- **M1 - DET-6's API opt-in shape `turbo: true` is refused with a 400 even where the config makes Turbo
  available; the new code's `True` support is unreachable from every HTTP endpoint, and the one test that
  appears to cover it exercises the shape error, not the availability gate. Not disclosed in the report's
  O-list.** DET-6 (ref/SPEC-saguaro.md:162): "An API request opts in with `turbo: true` (the level is the
  config's)." Every request path calls `svc.check_request` (serve/server.py:9987 Ollama, :11071 /v1/responses,
  :11148 /v1/chat/completions, :11266 /v1/messages), whose first statement is `check_request_sampling`
  (serve/server.py:4364), which normalizes the field with `normalize_turbo` (serve/server.py:1450-1451) - and
  `normalize_turbo` raises on any non-dict (serve/turbo_live.py:31-32; verified by running it: `True` ->
  `ValueError: turbo: {"drop": N, "skip": "off"|"ssd"|"ram"}`). The new gate (serve/server.py:4397-4402),
  `turbo_level` (serve/server.py:4551-4560) and the registry all implement the `True` shape - `opt_in` returns
  `{}` for it (tools/turbo_registry.py:183-184), `resolve` takes the config's level for it
  (tools/turbo_registry.py:202, pinned at tools/test_turbo_registry.py:179) - but they can never see it over
  HTTP. Coverage: serve/test_turbo_live.py:343 lists `True` among the asks, but only against an unavailable
  config, and the ValueError it catches comes from the normalizer's shape check, not the gate; no test pins
  `turbo: true` against an AVAILABLE config - which would fail today. Impact is bounded: the failure is an
  explicit 400 naming the dict form (fail-closed, self-documenting), the web button sends a dict
  (serve/web/chats.js:443) and dict asks work (serve/test_turbo_live.py:365-373). Two ways out, the manager's
  call: accept `true` at the normalize step (map it to a sentinel the gate resolves at the config's level), or
  drop the dead `True` branches (tools/turbo_registry.py:183-184, :202; serve/server.py:4557's no-config path
  still normalizes) and correct serve/test_turbo_live.py:343's coverage. Either way the report should say which.

### Nits

- N1 - `available: true` with no `level` silently caps every ask to exact: `resolve`'s ceiling is the config's
  level, whose unset parts read as the defaults (drop 0), so `min(asked, 0)` turns the ask off
  (tools/turbo_registry.py:212) - pinned as intended at tools/test_turbo_registry.py:183. A hand-written
  `{"available": true}` with no level therefore makes every Turbo ask a no-op exact run with no signal to the
  client (the reply carries no label - correctly, it was exact). Safe, but worth a load-time note or a 400;
  at minimum the manager should know the shape is silent.
- N2 - the engine-level Turbo button (POST /api/turbo, `set_turbo` at serve/server.py:5228) is not
  server-gated by availability - only the page hides the rows (serve/web/turbo.js:180,
  serve/web/chat-view.js:440). The registry's docstring (tools/turbo_registry.py:22-25) scopes the engine
  settings half out and DET-6's "button" is the per-chat bolt, so this is in scope as built - but an API client
  can still flip the engine-level Turbo on an unavailable model. Observation, not a violation.
- N3 - the migration test's fixture rebuilds mortar's GLM config shape rather than using the real file (the
  plan says "a migration test with that config as a fixture"; the config lives on the production host, not in
  the repo). The rebuild is faithful (a GLM config beside a `{"drop": 3, "skip": "off"}` sidecar ->
  `{"available": true, "level": {"drop": 3, "skip": "off"}}`, tools/test_update_cli.py:385-400,
  tools/test_turbo_registry.py:261-278). Noted for the record.

### Observations for the manager (the report's O-list, verified and left as it stands)

- O1 - a server with no run config keeps today's live Turbo: `turbo_available()` returns True and
  `turbo_level()` normalizes the ask when there is no `config_path` (serve/server.py:4547-4548, :4556-4557), so
  DET-6's "unavailable means no button" is not enforced there. Verified; the report flags it, not settled.
- O2 - the migration runs at `--update` only (saguaro.py:4550; the start-time migrations do not run it). One
  operational edge the report does not spell out: an install running Turbo from a sidecar starts refusing
  Turbo asks with 400s the moment the code is updated to this tree, until `--update` (or a hand edit) writes
  the declaration - ERR-2-compliant, but a real bump for a running install; worth a line in the release notes.
- O3 - the `X-Saguaro-Lossy` header and the load line are not sent: `lossy_header()` / `fingerprint()` exist
  (tools/turbo_registry.py:250-261) but nothing reads them. Verified.
- O4 - `system_fingerprint` is not set. Verified.
- O5 - `/v1/messages` (Anthropic) carries no label; the other two dialects do. Verified (serve/server.py:11260+
  has no `saguaro_turbo` path).
- O6 - the engines' own K/V / turn-save file keying is theirs; this diff's separation rides on the
  mode-scoped conversation id (serve/server.py:8104 -> serve/qfn_engine.py:2454, :2517, :3092). Engine files
  0-line vs the base, verified.
- O7 - the ceiling runs at `min` (a smaller ask stays as asked, tools/turbo_registry.py:212, pinned at
  tools/test_turbo_registry.py:180-181 and serve/test_turbo_live.py:365-373); DET-6 does not say which way a
  smaller ask goes. Disclosed.
- O8 - the report is committed although the plan's last line says "untracked"; the run's instruction requires
  it and the house precedent sets it (see conformance row 6).

## What I checked, beyond the plan's items

- **Feature OFF unchanged, byte-identical.** With no Turbo asked: the gate is skipped (`turbo_on` -> None,
  serve/server.py:4397), `openai_chunks` adds no field (`label` None -> `if label and not told` never fires,
  serve/server.py:8940-8943; the strata_conv logic is the same code renamed `told` -> `conv_told`),
  `openai_collect` adds nothing (serve/server.py:9174-9175, :9216-9217), `new_response` adds nothing
  (serve/responses.py:300-302), the engine's line keys are untouched (serve/turbo_live.py:60-71 unchanged),
  and the row's mode reads EXACT for every old row (`Conversation.mode` defaults to EXACT,
  serve/server.py:3971, so exact chats still continue each other exactly as before, serve/server.py:6074). The
  additive read-side fields (`available` on GET /api/turbo/options, `mode` on /metrics rows) change no request
  path. Pinned both ways: serve/test_turbo_live.py:415-421 (an exact reply carries no field on its chunks or
  its completion) and the 248-test serve.test_server re-run green.
- **Locks / threads / stdout.** No new lock anywhere. `_conv_open`'s mode read and write run under the existing
  `status_lock` (serve/server.py:6071-6087, called at :8097-8099); `mode_of` is a pure function; no nested
  acquire. `set_turbo_default` / `turbo_available` / `turbo_level` take no lock and nest none (the config file
  read is plain I/O, as the sidecar writes already were). No new print on any server request path; the
  migration's one `ok(...)` line is the CLI's, single-threaded (saguaro.py:4563-4565), and the stream's
  interleaving is unchanged (the turbo field rides the same first-chunk slot as strata_conv did).
- **Generated file.** `serve/qfn_engine.py` 0-line vs the base (the rule honored by non-touch); `engines/`,
  `src/`, `include/`, `tests/`, `CMakeLists.txt`, `runtime/`, `bench/` all 0-line (verified with
  `git diff --name-only`). `config/settings.toml`'s turbo keys are pre-existing, not in the diff.
  `docs/SETTINGS.md`'s generated table is pinned by tools/test_gen_settings_doc.py - re-run 17 OK here; the new
  Turbo section is prose in the hand-written part. No new env read: tools/check_env_ban.py rc 0, 3115/2262 -
  re-run here.
- **Tests really exercise the change.** The four modules that carry the plan's four items were read test by
  test and re-run: the registry's 30 (ranges pinned against serve/turbo_live.py's own bounds and the schema,
  tools/test_turbo_registry.py:64-74, :75-86), the server's gate over real HTTP (ConfigMakesItAvailable,
  serve/test_turbo_live.py:293-390), the labels on both dialects and the marker under node (:392-443, :481-492),
  the cross-mode proofs over the real HTTP path with the /metrics mode field (serve/test_conversations.py:180-
  215), and the migration both ways + idempotent (tools/test_update_cli.py:385-412). All ten of the report's
  modules re-run green at its counts (header). The one gap is M1's `True` shape.
- **No test weakened.** The only existing test touched is ButtonAndLiveApart's fixture, which gained the
  availability declaration (serve/test_turbo_live.py:224-228) because the new gate would otherwise 400 the live
  Turbo half it pins - disclosed in the report's section 3, its assertions unchanged, and the new
  ConfigMakesItAvailable class adds coverage rather than replacing any. `post()` in test_conversations.py gained
  extra fields (serve/test_conversations.py:79-80), additive.
- **Hygiene.** No out-of-repo path and no secret in the diff (scanned every added line for /data, /tmp, /opt,
  /home, key/secret/token/password: none); the suites' own `tempfile` use stayed under `TMPDIR=scratch` in my
  runs. All seven commits single-author (Ken Sanislo), no Co-Authored-By / Claude-Session / Assisted-by trailers
  (grep over the range: none). Worktree clean at review start and at the end apart from this file.

## GPU tests owed to the manager

None new: the diff carries no GPU code (`serve/qfn_engine.py`, `engines/`, `src/`, `include/`, `tests/`,
`CMakeLists.txt`, `runtime/`, `bench/` all 0-line vs the base - verified), so nothing here needs a card, a build
or an engine run. The items owed from REPORT-int-14b.md / REPORT-int-p6a.md ride unchanged (the full CUDA build,
the HIP gfx906 build, the route-allocs CPU test binaries under TAB/--wrap, the on-card Ledger table, the
reconcile run's sources, `settings_file_test`'s ctest seat). I ran nothing on a GPU, no engine, no nvidia-smi.

## House-rule compliance of this review

REVIEW-RESULT.md the only file written (and committed; it is tracked and not ignored in this worktree); no code
edited; no GPU, no engine, no nvidia-smi; no path outside the worktree read, listed or written (the one allowed
absolute path: /opt/llm/saguaro/.venv/bin/python); the report's named test modules run one at a time with
`CUDA_VISIBLE_DEVICES=` empty and `TMPDIR=scratch`; no sub-agents; no questions asked; relative paths only; no
cd, no cd .., no git stash, no pkill -f/pgrep -f, no git add -A; no attribution lines.