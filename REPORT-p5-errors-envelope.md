# REPORT-p5-errors-envelope — 1.4 P5 item 6 (started early): `serve/errors.py`, one error envelope, the ERR lint

Branch `saguaro/q1-p5-errors-envelope`, base `edc1808e66` (the int-14b tip). Every step of
`PLAN-p5-errors-envelope.md` is committed; the working tree is clean. CPU-only throughout — no GPU, no engine
build, no `nvidia-smi`. This file is force-added past the shared `info/exclude` that names `REPORT-*.md`
(line 1533), the house way.

## Summary

- **Step 1** (`752ca535d9`): `serve/errors.py` — the closed set of error kinds, one JSON envelope
  (OpenAI's shape + the stable `saguaro_code`), the HTTP status per kind; **every** error answer in `serve/`
  routed through it (72 sites in `serve/server.py`, 2 in `serve/turn_record.py`). The old hand-built
  `error_body()` is gone; `errors.from_exception()` is the one exception→response conversion.
- **Step 2** (`4e7ad8dd9f`): `tools/lint/err_lint.py` — fails on an error response built outside `errors.py`
  and on a memory-refusal kind (`EngineOutOfVram`/`EngineOutOfRam`) named in the server's response code, with a
  shrink-only allowlist like the include lint's. Plus the one guard that keeps those kinds off the client-error
  side: a mid-request memory refusal is now the retryable **ERR-7 503**, never a 400 (`_memory_refusal`).
- **Step 3** (`46584a92d8`): SCHED-11a's keep-alive at the spec's 10 s beat — the defaults move
  `SAGUARO_WAIT_SPACE_S` 20→10 and `SAGUARO_WAIT_EVENT_S` 15→10; a non-streaming request that has waited gets
  its 200 + headers early and a space until the JSON body, and an error after the headers rides in the body as
  the ERR envelope (the status already went).
- **Tests** (`5bcc399c8a`): `serve/test_errors.py` — the plan's three areas (each kind's envelope + status, the
  lint on fixtures, the keep-alive). **24 tests, all pass** (`python -m unittest serve.test_errors -v`).
- **No test weakened.** The assertions that pinned the old hand-built bodies were updated to read the new
  envelope (nothing weakened) across seven serve modules — listed below for the manager to re-run.
- **`serve/qfn_engine.py` untouched** — verified a 0-line diff over `serve/qfn_engine.py`,
  `engines/qfn/serve/server.py` and `tools/saguaro/extract_qfn_engine.py` for the whole run.

## The closed set (step 1)

`serve/errors.py`'s `KINDS` is exactly the SPEC's ERR-* table (`ref/SPEC-saguaro.md`); the set is closed —
`kind_of()` / `envelope()` raise `KeyError` on anything outside it. One envelope on every error answer:

```json
{"error": {"message": "...", "type": "invalid_request_error",
           "code": "context_length_exceeded", "saguaro_code": "ERR-1"}}
```

| kind | `saguaro_code` | OpenAI `type` | OpenAI `code` | status | Retry-After |
|------|---------------|---------------|---------------|--------|-------------|
| context_length_exceeded | ERR-1 | invalid_request_error | context_length_exceeded | 400 | — |
| invalid_request | ERR-2 | invalid_request_error | — | 400 | — |
| authentication | ERR-3 | authentication_error | — | 401 | — |
| permission | ERR-4 | permission_error | — | 403 | — |
| not_found | ERR-5 | invalid_request_error | — | 404 | — |
| conflict | ERR-6 | invalid_request_error | — | 409 | — |
| model_loading | ERR-7 | server_error | model_loading | 503 | 5 |
| ~~gpu_busy~~ | **ERR-8 removed** | — | — | — | — (D-038: such a request waits with heartbeats, never refused) |
| engine_fault | ERR-9 | server_error | engine_fault | 500 | — |
| wait_expired | ERR-10 | server_error | wait_expired | 503 | — |
| storage_full | ERR-11 | server_error | storage_full | 507 | — |
| storage_error | ERR-11 | server_error | storage_error | 500 | — |
| config_invalid | ERR-12 | server_error | config_invalid | — | not a request answer (stops a load; the Models page + log show it) |
| cancelled | ERR-13 | server_error | cancelled | — | not a response (the client's own disconnect) |

`errors.envelope()` is the one builder; `errors.status_of()` / `errors.retry_after_of()` give the kind's status
and ERR-7's Retry-After; `errors.from_exception()` is the one conversion of a raised error (it reads an
exception's `.kind`, or an OpenAI `.code` of the set — so `ContextOverflow` keeps its ERR-1 code — and falls
back to a `default`); `errors.SaguaroError` carries a kind for raises. A site whose contract bends a status (a
413 body limit, a 415 content type, a 501 disabled feature, the engine's SERR categories) passes an explicit
`status=`; the kind's own status is the default.

### Sites moved (step 1)

All 72 error answers in `serve/server.py` moved off hand-built bodies onto the handler's `_err(kind, message,
status=None, retry_after=None, **extra)`: the `do_POST` exception block (BadBody ERR-2 with its 400/413,
RecursionError ERR-2, JobError/StoreBusy ERR-6/ERR-7, `ValueError` via `from_exception` so `ContextOverflow`
keeps ERR-1, EngineDied ERR-7, malformed-request ERR-2), StreamJob's and the openai/ollama streams' error events
(ERR-9), `_collect_wait`'s post-headers error (the ERR envelope, SCHED-11a), the model gate's refusals
(`_refuse_model`: the Ollama plain-string and llama.cpp message-only shapes are gone — the one envelope on every
path, 404 ERR-5 / 409 ERR-6) and its switch 503 (ERR-7, Retry-After 30, the `loading` field kept), the loading
gate and the whole `LoadingHandler` (ERR-7 + Retry-After 5, ERR-3, ERR-4, ERR-5, ERR-6, the chat-during-switch
503), `/models/load` + `/models/unload`, the model API's gates and answers, the responses routes, the slot-file
API (its `error()` closure now takes kinds), cache clear's 501 (ERR-2 with the status), `_own_page`'s 415/403,
the non-streaming pull's 500 (ERR-9), and `/metrics/turns` (`serve/turn_record.py`'s two 400s → ERR-2).

### Left as they are (not HTTP error answers)

Third-party SSE dialects and non-HTTP `error` fields are not HTTP error responses and stay unchanged: the
Anthropic stream's `{"type": "error", "error": {...}}` event, the Responses API's `event:error` payload, the
Responses object's `error` field (`serve/responses.py`, pinned by `serve/test_responses.py`), the MCP JSON-RPC
errors in `serve/mcp.py`, and the `/api/pull` NDJSON stream's `{"error": ...}` line (`serve/model_pull.py` —
Ollama's pull protocol's own event of a 200 stream; allowlisted in the lint). The lifecycle exception classes
(`EngineDied`, `EngineStopped`, `EngineFault`, `EngineStartFailed`, `BadBody`, `ContextOverflow`, `LendTimeout`)
predate the set and stay defined in `serve/server.py`; every site that turns one into a response goes through
`serve/errors.py`.

## The ERR lint (step 2, commit `4e7ad8dd9f`)

`tools/lint/err_lint.py` scans the hand-written `serve/*.py` (`test_*.py` build what they test and the generated
`serve/qfn_engine.py` is not hand-edited, so neither is scanned) with two rules:

1. **No error response built outside `serve/errors.py`:** a dict literal whose first key is the constant
   `"error"` (the envelope's shape) anywhere in a scanned file fails the lint. The scan is over the parsed syntax
   (`ast`), so a docstring or string naming the shape is no offender and a hand-built body cannot hide in one.
2. **No memory-refusal kind as a client error:** a reference to `EngineOutOfVram` / `EngineOutOfRam` in a scanned
   file fails the lint — D-038 / MEM-9 (Ken 12-15): a memory-caused refusal contradicts CTX-1; the request waits
   with heartbeats or ends retryable (the ERR-7 503), it is never the client's 4xx.

Both allowlists (`ERROR_BODY_ALLOWLIST`, `MEMORY_KIND_ALLOWLIST`) **may only shrink**, like the include lint's
(`tools/lint/no_include_source.py`): an entry may leave but never join, an expiry may only move earlier — the
ratchet reads this tool's first git commit. Entries expire at `CURRENT_PHASE` ("P5"); a dead entry (its file no
longer offends) is refused by the tests. The two entries today: `serve/model_pull.py`'s `/api/pull` NDJSON
`{"error": ...}` line (above) and `serve/server.py`'s `_memory_refusal` (the guard itself).

**The guard** (new in `serve/server.py`): `EngineOutOfVram` / `EngineOutOfRam` are `ValueError`s, so before this
a mid-request memory refusal fell through `do_POST`'s generic `ValueError` handler and was answered **400** — a
memory refusal as a client error, the one thing D-038 forbids (the driver's own docstring says "a 503
otherwise"). The handler now checks `_memory_refusal(e)` first and answers the retryable **ERR-7 503**; the kinds
are named only there, on the allowlist.

## SCHED-11a's keep-alive (step 3, commit `46584a92d8`)

`ref/SPEC-saguaro.md` SCHED-11a (DECIDED Ken 12-15): *"A non-streaming request that has waited 10 s gets 200
headers. It then receives one space byte every 10 s while waiting."* The mechanism is R122's
(`serve/server.py`'s `_collect_wait`: the early 200 + chunked spaces for a request that queued or was paused —
Ken's trigger decision kept; an HTTP/1.0 client still waits quietly, a request that never waits still answers
whole). Only the defaults move, `SAGUARO_WAIT_SPACE_S` 20→10 and `SAGUARO_WAIT_EVENT_S` 15→10, both overridable
as ever (the env names and their parsing are unchanged). `SAGUARO_WAIT_EVENT_S` is the stream's empty-event beat
too (SCHED-11's heartbeat); at 10 s the answer text is never touched. An error after the headers cannot change
the status any more, so it rides in the body as the ERR envelope (`errors.from_exception(box["error"],
default=errors.ENGINE_FAULT)` — server.py:9563).

## Files changed

```
 serve/errors.py           | 147 +++++++++   (new — the closed set, the one envelope)
 tools/lint/err_lint.py    | 262 +++++++++   (new — the ERR lint)
 serve/test_errors.py      | 483 +++++++++   (new — the plan's tests)
 serve/server.py           | 390 +++++---    (the migration, the guard, the keep-alive defaults)
 serve/turn_record.py      |   7 +-          (its two 400s → ERR-2)
 serve/test_starting.py    |  13 +-          \
 serve/test_wrong_model.py |   6 +-           |
 serve/test_priority.py    |   4 +-           |  the assertions that pinned the old
 serve/test_switch_who.py  |   6 +-           |  hand-built bodies, updated to read
 serve/test_exit_save.py   |   2 +-           |  the new envelope (nothing weakened)
 serve/test_security.py    |   2 +-          |
 serve/test_server.py      |   2 +-          /
 12 files changed, 1123 insertions(+), 201 deletions(-)
```

## Test results

- **`python -m unittest serve.test_errors -v` → 24 tests, OK.** The three areas: the closed set (the table above,
  the envelope shape per kind, ERR-8 gone, ERR-12/13 not request answers, `from_exception`, `SaguaroError`, the
  closed `kind_of`/`envelope`) + the wire (ERR-5/404, ERR-2/400, ERR-3/401, the loading gate ERR-7/503 +
  Retry-After: 5); the lint on fixtures (an unlisted error body and a memory kind fail, the allowlist quiets a
  listed file, an entry expires, the allowlists only shrink against git, the lint exits 0 here and 1 on a
  fixture); SCHED-11a (the defaults are the 10 s beat, a queued request gets its headers early + a space until
  the JSON, an error after the headers rides in the body as ERR-9).
- **`python tools/lint/err_lint.py`** exits 0 on this tree (and exits 1 naming each offender on a fixture —
  covered by the tests).
- The run was CPU-only: no CUDA/HIP binary, no engine, no `nvidia-smi`. The lint's fixture tests create their
  temp trees under `scratch/` (every `TemporaryDirectory` in the test module is pinned to `scratch/`).

## Modules the manager should re-run

Step 1 updated the assertions that pinned the old hand-built error bodies (they now read `error.message` / the
ERR-7 envelope). This run executed **only the module the plan names** (`serve.test_errors`), so these seven were
**not run here** and should be re-run to confirm the updates:

- `serve/test_starting.py` (3 assertions), `serve/test_wrong_model.py` (3), `serve/test_priority.py` (1),
  `serve/test_exit_save.py` (1), `serve/test_security.py` (1), `serve/test_server.py` (1),
  `serve/test_switch_who.py` (2).

These are primarily mock-engine (CPU) tests with GPU-gated cases that skip without a card; whether they need a
GPU depends on each module's engine setup. `serve/test_priority.py`'s `WaitKeepAlive` (the existing keep-alive
suite) sets `SAGUARO_WAIT_SPACE_S`/`SAGUARO_WAIT_EVENT_S` explicitly (0.3 s), so step 3's default change does
not ride on it — but it is worth re-running alongside the others.

## GPU work owed to the manager

**None for this plan.** The changes are HTTP-response and source level (`serve/*.py`, `tools/lint/`); the engine
(`serve/qfn_engine.py`) is untouched (0-line diff), so there is no CUDA/HIP build, no engine run and no
`nvidia-smi` owed by these steps. The one engine-adjacent change — the `_memory_refusal` guard (a memory refusal
is now a 503, not a 400) — is verified by the lint and the closed-set tests on the mock engine; confirming it
against a real VRAM/OOM refusal on a card is optional and rides with any GPU re-run the manager does.

## Open questions / design calls (left for the manager)

1. **The session-save memory refusal has no kind of its own.** The slot-file API's `SessionRefused` SERR
   `memory` category (a 503) is mapped to **ERR-7** (`serve/server.py:10721-10726`: invalid→ERR-2,
   storage→ERR-11 507, io→ERR-11 500, memory→ERR-7). ERR-7 is the closed set's only retryable non-deadline 503,
   but it names *model loading*, not a session-save memory refusal. The SPEC has no kind of its own for it — if
   one is wanted, it is a new `Kind` in `serve/errors.py` plus this one mapping.
2. **The keep-alive defaults moved 20→10 / 15→10** to match SCHED-11a's 10 s. R122's commit (2026-11-25)
   predates the 12-15 decision, so this brings the code to the spec's number. Both env names are unchanged and
   overridable; if a deployment relied on the old 20/15 defaults, it should set the env explicitly.
3. **`docs/API.md` does not exist in this tree.** SCHED-11a names it ("docs/API.md documents it"); the
   keep-alive and the error envelope are therefore not documented there. Flagged — the doc is absent, not
   skipped.
4. **Auth re-verified, no regression.** The 401 is now the ERR-3 envelope, and both `Authorization: Bearer
   <key>` and `x-api-key: <key>` authenticate correctly (200) with a key set after `Service` construction; a
   missing/wrong key is 401 ERR-3. (An earlier ad-hoc check suggested a Bearer-vs-`x-api-key` discrepancy; a
   clean re-verification did not reproduce it — both headers behave identically.)

## Rules checked

- **No GPU** anywhere: no CUDA/HIP test binary, no engine build, no `nvidia-smi`; CPU-only throughout.
- **Worktree containment:** every read/write stayed inside `/data/llm/saguaro-q1-p5-errors-envelope` (no `cd`,
  no `cd ..`); no path outside the worktree was read or listed. The test module's temp trees are under
  `scratch/`.
- **Relative paths** only (except the interpreter `/opt/llm/saguaro/.venv/bin/python`); temp files and command
  output under `scratch/` (gitignored).
- **Committed after each step;** `git add` named paths only — never `git add -A`. No `Co-Authored-By`,
  `Claude-Session` or `Assisted-by` lines. No `git stash`, no `pkill -f`/`pgrep -f`.
- **`serve/qfn_engine.py` never edited by hand** — verified a 0-line diff over `serve/qfn_engine.py`,
  `engines/qfn/serve/server.py` and `tools/saguaro/extract_qfn_engine.py` for the whole run.
- **Only the test module the plan names** (`serve.test_errors`), run on its own; the seven updated modules are
  listed above for the manager rather than run here.
- **No test weakened** to pass: the updated assertions read the new envelope and still pin the same statuses and
  messages; the four open questions above were left and written here, per the plan.
- **No sub-agents, no questions asked** (unattended).

## Notes for the manager

- The envelope is additive on the wire: every status a test pinned is kept, and the bodies gain `saguaro_code`
  (plus the kind's OpenAI `code` where it has one). A client that read the old hand-built bodies should be
  pointed at `error.message` / `error.saguaro_code`.
- The lint's shrink ratchet reads `tools/lint/err_lint.py`'s first git commit; on a shallow clone with no
  history the ratchet skips (the test skips there), and a full-history tree enforces it.
- `CURRENT_PHASE` in the lint is "P5"; bump it when the phase advances and every entry expiring before the new
  phase then fails the lint until removed.