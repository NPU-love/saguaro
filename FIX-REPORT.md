# FIX-REPORT-p5-errors-envelope — the branch review's findings, fixed

Branch `saguaro/q1-p5-errors-envelope`, fixes on top of the review commit `a80e7439de`
(`REVIEW-RESULT.md`, VERDICT: FIX-FIRST). Every finding is resolved below: **F1** (the
FIX-FIRST driver) and **F2** fixed in code, **F5** fixed (the dead parameters dropped),
**F3** and **F4** documented — no code change for those two, per the review's own reading
of them ("harmless-to-beneficial", "noted, not a defect"). CPU-only throughout: no CUDA/HIP
binary, no engine, no `nvidia-smi`; `serve/qfn_engine.py` untouched — the three fix commits
touch only `serve/server.py` and the three test modules, so the generated driver's 0-line
diff over `engines/qfn/serve/server.py` + `tools/saguaro/extract_qfn_engine.py` still holds.

| finding | severity | resolution | commit |
|---|---|---|---|
| F1 — the migration broke existing assertions; the suite was red | critical (the FIX-FIRST driver) | the 7 stale assertions updated to the new wire shapes (the review's 6, plus 1 the review missed); the review's 3-module re-run list executed, all green | `c417e49b81` |
| F2 — non-409 `JobError`/`StoreBusy` ride ERR-7 `model_loading` and gain `Retry-After: 5` | medium | the new `_job_error_kind(status)`: 400/410/413 → ERR-2 with the site's own status; 429/503/`StoreBusy` → ERR-7; 409 → ERR-6 (unchanged) | `7ba4466038` |
| F3 — `Retry-After: 5` now rides 503s that did not carry it | low | documented, no code change (rationale below) | this file |
| F4 — keep-alive defaults moved 20→10 and 15→10 | low / informational | documented, no code change (the review: "noted, not a defect") | this file |
| F5 — `_refuse_model`'s `plain` / `llamacpp` parameters are dead | low | parameters dropped, the 6 call sites and the docstring updated | `357d373634` |

## F1 (critical) — fixed, `c417e49b81`: the stale assertions, updated to the new wire

The review gave two options: (1) if moving `loading` inside `error` (and the ERR-7 envelope
on `_loading()`) is the intended "one envelope" behaviour, update the assertions and re-run;
(2) if the old shapes are a client-compatibility requirement, keep them and say so.

**Option 1 is the plan's intent**, so that is what was done: `PLAN-p5-errors-envelope.md`
asks for "one JSON envelope (OpenAI-compatible shape + a stable `saguaro_code`)" with every
error routed through it, and `REPORT-p5-errors-envelope.md` states the `loading` field was
"kept" — as an envelope extra, which is exactly what `errors.envelope()`'s `**extra` carries
(`serve/errors.py:96-105`). The old shapes are not coming back.

**The wire change, called out explicitly (the review asks for this, not silently):**

- the switch 503's `loading` field moved from a top-level sibling of `error` to **inside**
  `error` — at both sites that carry it: the model gate's switch 503 (`serve/server.py:9895`,
  ERR-7, `Retry-After: 30` — every route that starts a switch by name: the OpenAI load-by-name
  chat routes, the Ollama `/api`, `/api/chat`) and the `LoadingHandler`'s chat-during-switch
  503 (`serve/server.py:11849`, ERR-7, `Retry-After: 5`);
- the `LoadingHandler`'s `_loading()` (`serve/server.py:11751`) answers the **ERR-7 envelope**
  (`{"error": {"message": "the model is loading", "type": "server_error", "code":
  "model_loading", "saguaro_code": "ERR-7"}}`) where it used to answer the plain string
  `{"error": "the model is loading"}`.

A client that read `loading` at the top level of a switch 503, or `error` as a string on the
loading gate, must now read `error.loading` / `error.message` — the same migration every other
error answer in `serve/` went through (the REPORT's "Notes for the manager" already points
clients at `error.message` / `error.saguaro_code`; this report adds the `loading` position to
that note).

**The assertions.** The review's table lists six; there is a **seventh** the review missed:
`serve/test_switch.py:156` (`SwitchStart`, the real `serve.server.main()` run with the slow
mock engine and `SAGUARO_SWITCH=1`) reads `json.loads(b)["loading"]` — top level — from the
same `LoadingHandler` chat-during-switch 503 as the review's `:84`, so it failed the same way
(`KeyError`). The review did not run the module (it says so), which is why the table missed
it; running the module confirmed the seventh failure mode and its fix. All seven, updated,
nothing weakened:

| test | was | now |
|---|---|---|
| `serve/test_switch.py:70` (`/v1/models` while loading) | whole body `{"error": "the model is loading"}` | the whole **ERR-7 envelope**, pinned via `test_starting`'s `LOADING` constant (imported — the module already imports `WRAPPER, free_port, req` from there): message + type + code + `saguaro_code`, **stronger** than the plain string it replaces |
| `serve/test_switch.py:84` (chat-during-switch, `serve_loading`) | `j["loading"]` | `j["error"]["loading"]` (same value, `"glm-5.3-flash"`; the adjacent `j["error"]["message"]` check was already correct) |
| `serve/test_switch.py:91` (chat route, plain start) | `(503, {"error": "the model is loading"})` | `(503, LOADING)` — the whole envelope |
| `serve/test_switch.py:97` (`/metrics` while loading) | `{"error": "the model is loading"}` | `LOADING` — the whole envelope |
| `serve/test_switch.py:156` (SwitchStart, real run) — **the review's miss** | `json.loads(b)["loading"]` | `json.loads(b)["error"]["loading"]` (same value, `"Switch Fake 9B"`; the `Retry-After: 5` check was already correct) |
| `serve/test_wrong_model.py:238` (Ollama switch 503) | `assertIn("loading", b)` (top level) | `assertIn("loading", b["error"])` — the same presence check at its new position (the adjacent line 239, `b["error"]["message"]`, the review notes, was already updated by the coder) |
| `serve/test_model_api.py:187` (`/api/chat` switch 503) | `assertIn("loading", json.loads(body))` (top level) | `assertIn("loading", json.loads(body)["error"])` (the adjacent `Retry-After: 30` check was already correct) |

A sweep of `serve/test_*.py` for the old shapes found nothing else: the remaining
`["loading"]` reads are 200 bodies (`/models/load`'s `{"success": true, "loading": true}`,
`test_model_api.py:191`, `test_switch_who.py:70`, `test_server.py:3212`) or Node page objects
(`test_load_crash`, `test_load_progress`, the page tests); the defensive `err if isinstance(err,
str) else err["message"]` reads (`test_wrong_model.py:250/290/303`, `test_model_api.py:134`,
`test_server.py:4286`) accept the envelope as-is. The web page's JS reads none of these 503
bodies (the starting screen reads `/health`'s status document), so no page change rides with
this.

**Verified** (the review's re-run list for F1, one module at a time, CPU-only):
`serve.test_switch` **13 OK**, `serve.test_wrong_model` **15 OK**, `serve.test_model_api`
**28 OK**. No skips: `test_switch`'s `PageSwitch` ran (Node present) and its `SwitchStart`
drove the real `main()` child through the switch hand-over.

## F2 (medium) — fixed, `7ba4466038`: a permanent failure no longer says "retry in 5 s"

The migration mapped every `JobError` / `StoreBusy` whose status is not 409 to
`errors.MODEL_LOADING`, so e.g. `JobError(400, "starting_after is beyond the latest event")`
(`serve/response_jobs.py:212`) was answered 400 with an ERR-7 `model_loading` envelope **and**
a `Retry-After: 5` header — the review's point: semantically wrong, and a client that reads
`saguaro_code` could be misled into retrying a permanently-failing request. The old code
answered those with a plain `server_error` body and no `Retry-After` (status preserved); the
HTTP status is preserved here too — no status regression.

The review left it to the manager: "a new kind, or map these elsewhere". **A new kind is out**:
the closed set is the SPEC's ERR table exactly (`ref/SPEC-saguaro.md` section 7), pinned by
`serve/test_errors.py:87-98`, and the review's own "Checked and clean" confirms it — adding a
kind would break the plan's conformance. So: **map within the set**, the new
`_job_error_kind(status)` in `serve/server.py:986-998`, used at both former sites (do_POST's
except block, `serve/server.py:10635-10637`; the responses route's except,
`serve/server.py:10152-10154`):

- **409 → ERR-6 `conflict`** — unchanged (an admin action against a busy state, e.g. deleting
  a running response);
- **400 / 410 / 413 → ERR-2 `invalid_request` with the site's own status** — these are the
  request's own: a parameter out of range (`starting_after` beyond the latest event), an
  expired event cursor (the message says "retrieve the response snapshot" — the response
  itself exists, so ERR-5 would be a lie), an oversized body or event. `errors.py` bends
  statuses for exactly this family (its docstring: "the 413 body limit, a 415 content type,
  a 501 disabled feature" are ERR-2 with the site's status — the same pattern as `BadBody`'s
  400/413), and ERR-2 carries **no** `Retry-After`, so a permanent failure no longer claims
  retryability in kind, code or header;
- **everything else → ERR-7 `model_loading`** — 429 (queue / reader capacity), 503 (the
  manager is stopping) and a `StoreBusy` (no status, defaults to 503): the server is not
  answerable right now, retrying **is** correct, and ERR-7 is the closed set's only retryable
  kind — its `Retry-After: 5` and the message's real reason are right there. (The kind name
  is imperfect for a capacity error, but ERR-2 would be actively wrong — it tells the client
  not to retry.)

No test pinned the old mapping (the `JobError` tests are unit-level `assertRaises`,
`serve/test_response_jobs.py:332-338`), so nothing needed updating; the mapping was asserted
per status and the wire consequence checked (ERR-2 → no `Retry-After`, ERR-7 → 5), and the ERR
lint exits 0 on the tree. Residual wire delta, stated: a 429/503 `JobError`/`StoreBusy` now
carries `Retry-After: 5` where it did not before — correct for a retryable busy, and the same
family as F3 below.

## F3 (low) — documented, no code change

The 503s that now carry `Retry-After: 5` because `_err` falls back to the kind's
(`serve/errors.py:63,121`), at their current lines: the unload `EngineStuck`
(`serve/server.py:9616`), "the engine has no free place to start" / "the engine did not
start" (`:9631`, `:9636`), the keep_alive-0 unload's stuck engine (`:9731`), the Ollama "the
engine did not start" (`:9927`), the mid-stream `EngineDied` 503 (`:9997`), the slot-file "a
request is still running" (`:10720`), and `/props` "the engine is not running" (`:10773`).

No code change, because the review itself grades this "harmless-to-beneficial (a 503 with a
retry hint)": a 503 **promises** retryability, and a hint saying when is what the status code
asks for. Suppressing it would mean teaching `_err` a "no header" sentinel (today an explicit
`retry_after=` always overrides, and `None` falls back to the kind's) — more code, more risk,
worse HTTP, to restore a header no client needed. The sites that **did** send `Retry-After`
before keep doing so, verified by reading the code: the model gate's switch 503 at 30
(`:9898`), `_shutdown_503`'s 5 (`:10450`), the context-change 503's 30 (`:10612`, pinned by
`serve/test_responses.py`'s reload test), the loading gate's 5 (the kind's own, `:11751`).
The report's omission is corrected here; the wire change stands as beneficial.

## F4 (low / informational) — documented, no code change

The keep-alive defaults moved `SAGUARO_WAIT_SPACE_S` 20→10 and `SAGUARO_WAIT_EVENT_S` 15→10
(`wait_event_seconds()` / `wait_space_seconds()`, `serve/server.py:842-863`), both still
env-overridable with unchanged names and parsing. This is the SPEC's own number (SCHED-11a,
`ref/SPEC-saguaro.md:134`: "one space byte every 10 s"; DECIDED Ken 12-15, D-039) — R122's
20/15 predates the decision, so the code moves to the spec, as the REPORT's open question 2
already flagged. `serve/test_priority.py`'s `WaitKeepAlive` sets the env explicitly (0.3 s),
so no test rides the defaults. **For a deployment that relied on the old 20/15 defaults: set
the two env vars explicitly** — that is the whole mitigation, and it is the deployment's call,
not the code's.

## F5 (low) — fixed, `357d373634`: the dead parameters dropped

`_refuse_model`'s `plain` / `llamacpp` stopped shaping anything when the migration made every
refusal the one envelope (404 → ERR-5, 409 → ERR-6), and the docstring's claim that `plain`
"still picks the log line's path name" was never true of the body — the log line prints the
`path` the caller passes, as it always did. The review's "drop them" option: both parameters
gone from the signature (`serve/server.py:9781`), the six call sites in `_model_gate` updated
(the `/models/load` unknown-name 404 at `:9843`, and the five 409s — pinned `:9851`, under a
supervisor `:9857`, load-by-name off `:9863`, not started by saguaro.sh `:9872`, and
`switch_model`'s `ValueError` `:9879`), the docstring claim trimmed with them.
`_model_gate`'s own `plain` parameter is untouched and still live (the load-by-name check, the
switch log's dialect word, the `/api/ps` hint in the switch 503's message). Verified:
`py_compile`, the ERR lint exits 0, `serve.test_wrong_model` **15 OK** (the refusal paths —
pinned, supervisor, cannot-restart, the Ollama switch — all go through the changed signature),
`serve.test_errors` **24 OK**.

## Tests run (all CPU-only, one module at a time)

The plan names `serve.test_errors`; the review's F1 resolution path ("update the 6 assertions
… and re-run") and its explicit re-run list name `serve.test_switch`, `serve.test_wrong_model`
and `serve.test_model_api` — those are exactly the four modules run here, nothing else:

| what | result |
|---|---|
| `python -m unittest serve.test_switch -v` (after F1) | **13 OK** (incl. the real-run `SwitchStart` and the Node `PageSwitch`) |
| `python -m unittest serve.test_wrong_model` (after F1, again after F5) | **15 OK** (twice) |
| `python -m unittest serve.test_model_api` (after F1) | **28 OK** |
| `python -m unittest serve.test_errors` (after F2+F5 — the plan's module) | **24 OK** |
| `python tools/lint/err_lint.py` (a tool, not a test module; after each `serve/server.py` change) | exit 0, "clean" |
| `_job_error_kind` mapping check (one-liner, no files created) | ok per status; ERR-2 no `Retry-After`, ERR-7 keeps 5 |

No GPU-gated case needed a card in any of these (the mock engine carries them all); the modules
were run in this order and no other test module was touched.

## GPU work owed to the manager

**None from this fix run** — no GPU code was run, and the fixes are Python-level (test
assertions, an error-kind mapping, dead-parameter removal); `serve/qfn_engine.py` and the
engine sources are untouched. The review's standing optional item rides with any GPU re-run
the manager does: confirming the `_memory_refusal` guard against a real VRAM/OOM refusal on a
card.

## Rules checked

- **No GPU** anywhere: no CUDA/HIP test binary, no engine build, no `nvidia-smi`; CPU-only
  throughout (the test runs above are mock-engine / socket-level).
- **Worktree containment:** every read/write stayed inside this worktree; no `cd`, no `cd ..`;
  no path outside it was read or listed (the only absolute path typed is the interpreter
  `/opt/llm/saguaro/.venv/bin/python`). No temp files were needed — the one scratch check was
  a command-line one-liner; nothing was written outside the worktree, and `scratch/` was not
  touched.
- **Relative paths** only otherwise; named-path commits (`git add` the changed files, never
  `git add -A`); committed after each numbered fix; no `Co-Authored-By`, `Claude-Session` or
  `Assisted-by` lines; no `git stash`, no `pkill -f` / `pgrep -f`.
- **`serve/qfn_engine.py` never edited by hand** — not touched by any of the three fix commits
  (only `serve/server.py`, `serve/test_switch.py`, `serve/test_wrong_model.py`,
  `serve/test_model_api.py` changed), so the generated file's 0-line diff holds.
- **Only the named test modules**, one at a time: the plan's `serve.test_errors` plus the
  review's F1 re-run list (`serve.test_switch`, `serve.test_wrong_model`,
  `serve.test_model_api`); the lint tool was run as a tool, not a test module.
- **No test weakened:** the updated assertions pin the whole ERR-7 envelope where a plain
  string stood (stronger), and move the `loading` presence checks to the envelope's new
  position; every status, message and `Retry-After` each test pinned is unchanged.
- **No sub-agents; unattended** — no question asked, every step carried through to this
  report's commit.