VERDICT: FIX-FIRST

# Review - p5-errors-envelope (`serve/errors.py`, the ERR lint, the SCHED-11a keep-alive)

Reviewed `git diff edc1808e662446bf343af2cc2e0230237ed56eed..HEAD` (5 commits: `752ca535d9` step 1,
`4e7ad8dd9f` step 2, `46584a92d8` step 3, `5bcc399c8a` tests, `9c2cd53e42` report) against
`PLAN-p5-errors-envelope.md` and `REPORT-p5-errors-envelope.md`. Read-only: I changed no code. I ran only the
plan-named module (`python -m unittest serve.test_errors` -> 24 tests, OK) and the lint
(`python tools/lint/err_lint.py` -> exit 0). CPU-only throughout - no GPU, no engine, no `nvidia-smi`.

The closed set, the one envelope, the lint and the keep-alive are well built and the new module genuinely
exercises them. The FIX-FIRST verdict is driven by **F1**: the migration changes two wire shapes that six
existing test assertions pin, and those assertions were not updated, so the test suite is red.

## Findings (by severity)

### F1 - critical (the FIX-FIRST driver): the migration breaks 3 existing test modules; the suite is red

Steps 1/3 changed two wire shapes that existing tests pin:

- **(a) the switch-503's `loading` field moved from the top level of the body into the `error` object.**
  Old (base `edc1808`): the Ollama plain path answered `{"error": "<msg>", "loading": <loading>}` and the
  LoadingHandler's chat-during-switch answered `{"error": {...}, "loading": <model>}` - `loading` a top-level
  sibling of `error`. New: `serve/server.py:9880-9884` (`self._err(errors.MODEL_LOADING, ..., retry_after=30,
  loading=loading)`) and `serve/server.py:11835-11837` (`loading=state.model`) pass `loading` as an envelope
  extra, so `errors.envelope()` puts it **inside** `error` (`serve/errors.py:104`, `err.update(extra)`).
- **(b) LoadingHandler `_loading()` changed from the plain string `{"error": "the model is loading"}` to the
  ERR-7 envelope** (`serve/server.py:11736-11737`).

Six existing assertions pin the old shapes and were **not** updated, so they fail:

| test | assertion | why it now fails |
|---|---|---|
| `serve/test_switch.py:70` | `assertEqual(..., (503, "5", {"error": "the model is loading"}))` | `/v1/models` while loading (no switch) hits `_loading()`, now the envelope (`server.py:11737`) |
| `serve/test_switch.py:84` | `j["loading"]` (top level) | chat-during-switch 503; `loading` is now inside `error` -> `KeyError` (`server.py:11837`) |
| `serve/test_switch.py:91` | `assertEqual(..., (503, {"error": "the model is loading"}))` | chat route, plain start, `_loading()` |
| `serve/test_switch.py:97` | `assertEqual(json.loads(...), {"error": "the model is loading"})` | `/metrics` while loading, `_loading()` |
| `serve/test_wrong_model.py:238` | `assertIn("loading", b)` (top level) | Ollama switch 503; `loading` now inside `error` (`server.py:9884`) |
| `serve/test_model_api.py:187` | `assertIn("loading", json.loads(body))` (top level) | `/api/chat` switch 503; `loading` now inside `error` (`server.py:9884`) |

`test_switch.py` and `test_model_api.py` are **not in the diff at all** (the coder never touched them);
`test_wrong_model.py` is in the report's list of 7 but only partially updated - the coder fixed the adjacent
line 239 (`b["error"]` -> `b["error"]["message"]`) and missed line 238. The report (lines 24-25 and 156-169)
says the affected assertions "were updated to read the new envelope (nothing weakened)" and lists 7 modules to
"re-run to confirm the updates" - but it misses `test_switch.py` and `test_model_api.py` entirely, and
`test_wrong_model.py:238`. Re-running would surface 6 failures the report does not anticipate.

This is not inference - the code and the assertions are irreconcilable, and I confirmed the shape directly:
`errors.envelope(errors.MODEL_LOADING, "...", loading=True)` yields `{"error": {..., "loading": True}}`, so
`"loading"` is **not** a top-level key. Corroborating contradiction without running anything: `test_starting.py`
(which the coder **did** update to the `LOADING` envelope) and `test_switch.py:70/91/97` drive the **same**
`_loading()` path but now expect different bodies - they cannot both pass; the code produces the envelope, so
`test_switch.py` fails.

Two things for the manager to settle, either of which clears F1:
1. If moving `loading` inside `error` (and the envelope on `_loading()`) is the intended "one envelope"
   behaviour - which the plan and `REPORT` ("the `loading` field kept") imply - then update the 6 assertions
   (`b["error"]["loading"]` / the ERR-7 envelope) and re-run. Note the report says `loading` was "kept" but
   never says its **position** changed; Ollama/llama.cpp clients that read `loading` at the top level would
   break, so this wire change deserves an explicit call, not a silent one.
2. If the top-level `loading` / plain-string shapes are a client-compatibility requirement, keep them and say
   so.

The manager should re-run `serve.test_switch`, `serve.test_wrong_model`, `serve.test_model_api` (mock-engine /
CPU; GPU-gated cases skip without a card). I did not run them here - the plan names only `serve.test_errors`,
which I ran (24 OK).

### F2 - medium: non-409 `JobError`/`StoreBusy` ride ERR-7 `model_loading` and gain a new `Retry-After: 5`

`serve/server.py:10621-10624` (do_POST) and `serve/server.py:10138-10140` (responses) map every `JobError` /
`StoreBusy` whose status is not 409 to `errors.MODEL_LOADING` with the site's status:
`st = getattr(e, "status", 503); self._fail(errors.CONFLICT if st == 409 else errors.MODEL_LOADING, str(e), st)`.
`JobError` is raised with statuses 400, 410, 413, 429 as well as 409/503 (`serve/response_jobs.py:37,50,55,59,
201,210,212,238`). So e.g. `JobError(400, "starting_after is beyond the latest event")` is now answered **400**
with an ERR-7 `model_loading` envelope **and a `Retry-After: 5` header** (`MODEL_LOADING.retry_after = 5`,
`serve/errors.py:63`, applied by `_err` because no explicit `retry_after` is passed). The old code answered
those with `{"error": {"type": "server_error", ...}}` and **no** `Retry-After`. The HTTP status is preserved
(no status regression) and `code`/`saguaro_code` are new fields, so the practical risk is low - but a 400/410/
413 labelled "model_loading, retryable, try again in 5 s" is semantically wrong and could mislead a client that
reads `saguaro_code` into retrying a permanently-failing request. The closed set has no kind for 410/413/429;
this is a design gap the manager may want to decide (a new kind, or map these elsewhere).

### F3 - low: `Retry-After: 5` now rides 503s that did not carry it

Because `_err(errors.MODEL_LOADING, ...)` falls back to the kind's `retry_after` (`serve/errors.py:63,121`),
several 503s that previously sent no `Retry-After` now send `Retry-After: 5`: the unload `EngineStuck`
(`server.py:9594`), "the engine has no free place to start" / "the engine did not start" (`server.py:9616,9621`),
the Ollama "the engine did not start" (`server.py:9913`), the mid-stream `EngineDied` 503 (`server.py:9982`),
the slot-file "a request is still running" (`server.py:10684`), and `/props` "the engine is not running"
(`server.py:10756`). Harmless-to-beneficial (a 503 with a retry hint), but it is a wire change the report does
not list. The sites that **did** send `Retry-After` before (the switch 503's 30, `_shutdown_503`'s 5, the
context-change 503's 30, the loading gate's 5) are preserved correctly.

### F4 - low / informational: keep-alive defaults moved 20 -> 10 and 15 -> 10

`wait_space_seconds()` / `wait_event_seconds()` defaults moved (`server.py:848,857`; `SAGUARO_WAIT_SPACE_S`
20->10, `SAGUARO_WAIT_EVENT_S` 15->10), both still env-overridable. This matches SPEC SCHED-11a's 10 s beat
(`ref/SPEC-saguaro.md:134`) and the report flags it (open question 2), but it is a behaviour change for any
deployment that relied on the old defaults and did not set the env. `serve/test_priority.py`'s `WaitKeepAlive`
sets the env explicitly (0.3 s), so no test rides the change. Noted, not a defect.

### F5 - low: `_refuse_model`'s `plain` / `llamacpp` parameters are now dead

`serve/server.py:9767-9780`: the answer is now one envelope on every path (`self._err(errors.CONFLICT if
code == 409 else errors.NOT_FOUND, message)`), so `plain` and `llamacpp` no longer shape the response - the
docstring says they are "kept for the callers". Fine, but they are now unused parameters; a follow-up could
drop them or use `plain` for the log line as the docstring claims.

## Checked and clean

- **`serve/qfn_engine.py` (generated) untouched:** 0-line diff over `serve/qfn_engine.py`,
  `engines/qfn/serve/server.py` and `tools/saguaro/extract_qfn_engine.py` for the whole range. The one
  engine-adjacent change (`_memory_refusal`, `server.py:969-982`) reads the generated classes lazily and does
  not edit them.
- **The closed set matches the SPEC:** `serve/errors.py`'s `KINDS` is exactly `ref/SPEC-saguaro.md:170-184`
  (13 kinds, ERR-8 `gpu_busy` removed per D-038, ERR-12/13 not request answers); `kind_of`/`envelope` raise on
  anything outside it. `serve/test_errors.py:87-98` pins this.
- **The migration is complete:** `tools/lint/err_lint.py` exits 0 on this tree; the only remaining
  `self._json(4xx/5xx, ...)` sites are the `from_exception` one (`server.py:10639`) and `/health`
  (`server.py:11792`, a supervisor probe, intentionally not an envelope). The remaining `"error"` fields in
  `serve/` are JSON-RPC (MCP), the Anthropic SSE event, the Responses object's field, state/progress/record
  fields, the allowlisted `/api/pull` NDJSON line, and `/health` - none an HTTP error answer.
- **The lint's rules are sound:** rule 1 scans the parsed AST for a `{"error": ...}` dict literal outside
  `errors.py` (so a docstring naming the shape is not an offender); rule 2 flags `EngineOutOfVram`/`EngineOutOfRam`
  references; both allowlists are shrink-only against the tool's first git commit (`err_lint.py:159-208`), with
  a loud failure if the baseline format changes. `EngineOutOfRam` subclasses `EngineOutOfVram`
  (`serve/qfn_engine.py:356`), so the `_memory_refusal` guard's `isinstance(e, QE.EngineOutOfVram)` catches both.
- **No weakened assertion among the 7 listed modules:** the diffs read the new envelope and still pin the same
  statuses and messages (`test_starting.py` now compares the whole `LOADING` body - stronger, not weaker). The
  gap is F1's *missing* updates, not weakening.
- **Locks / threads / stdout:** the diff adds no lock acquisition; `_memory_refusal`'s lazy import + global
  cache is lock-free and idempotent (safe under concurrency); the keep-alive path (`server.py:9554-9568`) uses
  `thread.join` + chunked writes, no nested acquire; no new stdout prints that could interleave.
- **No secrets, no out-of-repo paths:** the diff adds no key/token; temp trees are pinned under `scratch/`
  (`serve/test_errors.py:60-63`). The `/data`/`/opt` strings in the range are the REPORT's own prose and a test
  docstring ("never /tmp").
- **`serve.test_errors` really exercises the change:** 24 tests over the closed set, the wire (ERR-5/404,
  ERR-2/400, ERR-3/401, the loading gate ERR-7/503 + `Retry-After: 5`), the lint on fixtures (offender,
  allowlist, expiry, shrink-ratchet), and SCHED-11a (early headers, the space beat, the error-after-headers as
  ERR-9). All pass.

## Plan conformance

The plan names no PLAN-UPDATE or RCA as binding (it cites `ref/PLAN-migration.md` P5 item 6, the SPEC ERR-*
rules and `ref/DECISIONS.md` D-038). Every numbered item is committed; the FIX-FIRST verdict comes from F1
(the migration breaks the existing suite), not from a missing item.

| # | Plan item | Status |
|---|-----------|--------|
| 1 | `serve/errors.py`: closed set + one envelope (OpenAI shape + `saguaro_code`) + per-kind status; every error in `serve/` routed through it, each site listed | done (`752ca535d9`) - but the move broke 3 existing test modules, F1 |
| 2 | `tools/lint/err_lint.py`: fails on an error body built outside `errors.py` and on a memory-refusal kind as a client error; shrink-only allowlist | done (`4e7ad8dd9f`) |
| 3 | SCHED-11a keep-alive for non-streaming requests (whitespace heartbeat until the body), behind the envelope | done (`46584a92d8`) |
| - | Tests: each kind's envelope + status, the lint on fixtures, the keep-alive | done (`5bcc399c8a`, `serve.test_errors` 24 OK) - the existing suite is red, F1 |
| - | `REPORT-p5-errors-envelope.md` + "Rules checked" | done (`9c2cd53e42`) - understates F1 (its re-run list misses 2 of the 3 broken modules) |
| - | No GPU | done (CPU-only; this review ran no GPU code either) |

Rules checked: ERR-1..ERR-13 (the closed error set, `ref/SPEC-saguaro.md` section 7), SCHED-11a (keep-alive), MEM-9 / D-038 (no memory refusal as a client error).

## GPU work owed to the manager

None from this review - I ran no GPU code. The report's claim stands: the changes are HTTP-response and source
level and `serve/qfn_engine.py` is untouched, so there is no CUDA/HIP build or engine run owed by these steps.
Confirming the `_memory_refusal` guard against a real VRAM/OOM refusal on a card remains optional and rides with
any GPU re-run the manager does.