VERDICT: MERGE-WITH-NITS

# Review - p5-errors-envelope (re-review after the fix run; supersedes `a80e7439de`)

Reviewed `git diff edc1808e662446bf343af2cc2e0230237ed56eed..HEAD` (13 commits: the plan's steps 1-3 +
tests + report, then the previous review's FIX-FIRST record `a80e7439de` and the fixes it drove -
`c417e49b81` F1, `7ba4466038` F2, `357d373634` F5, `8cd89df11b` FIX-REPORT) against
`PLAN-p5-errors-envelope.md`, `REPORT-p5-errors-envelope.md` and `FIX-REPORT.md`. Read-only: I changed no
code. I ran only the plan-named module (`python -m unittest serve.test_errors` -> 24 tests, OK) and the
lint tool (`python tools/lint/err_lint.py` -> exit 0, "clean"). CPU-only throughout - no GPU, no engine,
no `nvidia-smi`.

The previous review's FIX-FIRST driver **F1 is resolved**: all seven stale assertions (its six plus the
`test_switch.py:156` the fix run found) now read the new wire shapes, and an independent sweep of
`serve/test_*.py` for old-shape reads found nothing left - the remaining `["loading"]` reads are 200
bodies (`/models/load`'s `{"success": true, "loading": true}`, `test_model_api.py:191`,
`test_switch_who.py:70`, `test_server.py:3212`) or Node page objects (`test_load_crash.py:393`,
`test_load_progress.py:234-236`, `test_starting.py:510-512`, `test_switch.py:193`), not error answers.
No test changed from answered to refused/failing; no assertion weakened (several are stronger - see
below). **F2 is resolved** by `_job_error_kind` (`serve/server.py:985-997`), and I checked its mapping
against every `JobError`/`StoreBusy` raise site (`serve/response_jobs.py:37,50,55,59,201,210,212,238`,
`serve/server.py:10088,11000` - statuses 400/409/410/413/429/503 plus a status-less `StoreBusy`):
409 -> ERR-6, 400/410/413 -> ERR-2 with the site's own status (no `Retry-After` - a permanent failure no
longer says "retry in 5 s"), everything else -> ERR-7. Both former sites use it
(`serve/server.py:10154`, `serve/server.py:10637`). **F5 is resolved** (`_refuse_model`'s dead
`plain`/`llamacpp` gone, `serve/server.py:9781`, all six call sites updated). **F3/F4** were graded
low/informational by the previous review and are documented in `FIX-REPORT.md` - accepted.

## Findings (by severity)

No correctness bugs found. The nits and notes below are non-blocking.

### N1 - nit: `envelope()` lets an `extra` field replace a kind's own fields

`serve/errors.py:104` - `err.update(extra)` runs after `message`/`type`/`code`/`saguaro_code` are set, so
a caller passing `envelope(kind, msg, message=...)` or `code=...` would silently replace the kind's word;
the docstring says extras are "never a field that replaces the kind's" but nothing enforces it. No caller
today does (the two `extra` users pass `loading=` / `published=True`, `serve/server.py:9898`,
`serve/server.py:10751`). A one-line guard (refuse an extra that collides with the kind's keys) would
make the docstring true; fine to leave as a follow-up.

### N2 - nit: `from_exception()` would KeyError on a string `.kind` (latent, unreachable today)

`serve/errors.py:129-131` - `from_exception` reads an exception's `.kind` and passes it to `kind_of()`,
which raises `KeyError` on anything outside the closed set. `SessionRefused.kind` is a *string*
(`"invalid"/"storage"/"memory"/"io"`, `serve/qfn_engine.py:393-403`), so a `SessionRefused` that reached
`from_exception` would blow up. It cannot today: `_slot_file` catches `QE.SessionRefused` before the
generic `ValueError` handler (`serve/server.py:10744-10753`) and maps the categories explicitly, and
`session_file` is only called there. Noted because the trap is silent: if a future site converts one
through `from_exception`, the failure is a `KeyError`, not the envelope.

### N3 - note: the wire `error.type` of two 503s changed; the fix report documents the `loading` move but not this

The switch 503s used to answer Anthropic-flavoured vendor types - `"overloaded_error"` on the non-plain
paths and `"model_not_loaded"` on the LoadingHandler's chat-during-switch 503 - and now answer the closed
set's `"server_error"` (ERR-7): `serve/server.py:9895-9898` and `serve/server.py:11849-11851`, pinned by
`serve/test_wrong_model.py:226` (updated from `"overloaded_error"`). This is inherent to the plan's
"one envelope" + the SPEC's closed ERR table (the old types are not in it), and `FIX-REPORT.md` documents
the `loading` position change explicitly - but it does not call out the `type` change, and an Anthropic
client that special-cases `overloaded_error` (its own 529 shape) would stop matching. Worth one line in
the manager's client note alongside the existing "read `error.message` / `error.saguaro_code`" pointer.

### N4 - note: the seven updated modules were not re-run in this review (constraint), the fix run's claims stand

Per the run constraint I executed only the plan-named module (`serve.test_errors`, 24 OK). The
`FIX-REPORT.md` claims `serve.test_switch` 13 OK, `serve.test_wrong_model` 15 OK, `serve.test_model_api`
28 OK after F1/F5; I verified statically that all seven updated assertions match the code's current
shapes (the `LOADING` constant, `error.loading`, `error.message` reads), and the sweep above found no
other old-shape reader. The manager should re-run those three (plus the report's original list -
`test_starting`, `test_priority`, `test_exit_save`, `test_security`, `test_server`, `test_switch_who`)
as the report asks; they are mock-engine/CPU with GPU-gated cases that skip without a card.

### N5 - note (already flagged by the coder): SCHED-11a's doc clause has nowhere to land

`ref/SPEC-saguaro.md:134` (SCHED-11a) says "docs/API.md documents it"; `docs/API.md` does not exist in
this tree (verified). `REPORT-p5-errors-envelope.md` open question 3 flags it - the keep-alive and the
envelope are therefore undocumented. Not a plan item (the plan's numbered items are 1-3 + tests +
report), so not conformance-blocking; whoever creates the doc owes it the envelope and the 10 s beat.

## Checked and clean

- **Plan conformance:** every numbered item done and committed (table below). The plan names no
  PLAN-UPDATE or RCA as binding (it cites `ref/PLAN-migration.md` P5 item 6 - whose text, line 236, is
  exactly items 1-3 - the SPEC ERR-* rules and `ref/DECISIONS.md` D-038). Nothing deferred.
- **`serve/qfn_engine.py` (generated) untouched:** 0-line diff over `serve/qfn_engine.py`,
  `engines/qfn/serve/server.py` and `tools/saguaro/extract_qfn_engine.py` for the whole range. The
  engine-adjacent changes (`_memory_refusal`, `serve/server.py:971-982`; the `SessionRefused` category
  mapping) read the generated classes lazily / explicitly and do not edit them.
- **The closed set matches the SPEC:** `serve/errors.py`'s `KINDS` is exactly `ref/SPEC-saguaro.md:172-184`
  (13 kinds, ERR-8 removed per D-038, ERR-12/13 not request answers); `kind_of`/`envelope` raise outside
  it. Pinned by `serve/test_errors.py:87-98`, which passed.
- **The migration is complete:** `tools/lint/err_lint.py` exits 0 on this tree (ran it). The only
  remaining raw `self._json(4xx/5xx, ...)` sites are the `from_exception` one (`serve/server.py:10653`)
  and `/health` (`serve/server.py:11806`, a supervisor probe whose body is the health document, not an
  error answer - intentional). The lint's two rules (AST scan for a `{"error": ...}` literal outside
  `errors.py`; `EngineOutOfVram`/`EngineOutOfRam` references) and both shrink-only allowlists read sound
  (`tools/lint/err_lint.py:103-208`); `EngineOutOfRam` subclasses `EngineOutOfVram`, so the guard's
  `isinstance` catches both.
- **`_job_error_kind` (F2's fix) is correct** against every raise site's status (see above), and the
  wire consequence holds: ERR-2 carries no `Retry-After` (`serve/errors.py:51`), ERR-7 carries 5
  (`serve/errors.py:63`); `_err` only sends the header when the value is truthy (`serve/server.py:9459`).
- **No test weakened:** the updated assertions read the new envelope and keep every status, message and
  `Retry-After` each test pinned; `serve/test_starting.py`'s `LOADING` constant (and `test_switch.py`'s
  use of it) pins the whole ERR-7 body - stronger than the plain string it replaces. The `loading`
  presence checks moved position, not strength (`serve/test_wrong_model.py:238`,
  `serve/test_model_api.py:187`).
- **Locks / threads / stdout:** the range adds no lock acquisition (the two `svc.fifo.acquire` lines in
  the diff are unchanged context) and no new `print` - no nested acquire, no new stdout interleaving.
  `_memory_refusal`'s lazy import + global cache (`serve/server.py:969-982`) is lock-free but idempotent
  (benign under concurrency). The keep-alive path (`serve/server.py:9540-9577`) is R122's mechanism
  unchanged except the beat: `t.join` + chunked single-space writes from the answering thread only.
- **Behaviour without the feature:** the envelope has no off switch and the plan mandates it on every
  error answer, so "feature OFF" does not apply; the one behaviour delta for an untouched deployment is
  the keep-alive defaults (20->10, 15->10, `serve/server.py:842-863`), which ride only a request that
  waited - a request that never waits answers whole exactly as before (F4, documented).
- **`serve.test_errors` really exercises the change:** 24 tests over the closed set, the wire (ERR-5/404,
  ERR-2/400, ERR-3/401, the loading gate ERR-7/503 + `Retry-After: 5`), the lint on fixtures (offender,
  allowlist quiets, expiry, shrink-ratchet against git, dead entries refused) and SCHED-11a (the 10 s
  defaults, early headers + a space until the JSON, the error-after-headers as ERR-9). All pass.
- **No secrets, no out-of-repo paths:** the diff adds no key/token; the test module's temp trees are
  pinned under `scratch/` (`serve/test_errors.py:60-63`). The `/data` string in the range is the
  REPORT's own prose.

## Plan conformance

The plan names no PLAN-UPDATE or RCA as binding. Every numbered item is committed; nothing is missing or
deferred. The verdict is MERGE-WITH-NITS on the strength of N1-N5 (notes), not any missing item.

| # | Plan item | Status |
|---|-----------|--------|
| 1 | `serve/errors.py`: closed set (SPEC ERR-*, ERR-8 removed) + one JSON envelope (OpenAI shape + `saguaro_code`) + HTTP status per kind; every error in `serve/` routed through it, each site listed | done (`752ca535d9`; 72 `serve/server.py` sites + 2 `serve/turn_record.py` sites, listed in the report; lint-enforced) |
| 2 | `tools/lint/err_lint.py`: fails on an error body built outside `errors.py` and on a memory-refusal kind as a client error; shrink-only allowlist | done (`4e7ad8dd9f`; exit 0 on this tree, re-verified here) |
| 3 | SCHED-11a keep-alive for non-streaming requests (whitespace heartbeat until the body), behind the envelope | done (`46584a92d8`; 10 s defaults, error-after-headers rides as the ERR envelope, `serve/server.py:9540-9577`) |
| - | Tests: each kind's envelope + status, the lint on fixtures, the keep-alive | done (`5bcc399c8a`; `serve.test_errors` 24 OK, re-run here) |
| - | `REPORT-p5-errors-envelope.md` + "Rules checked" | done (`9c2cd53e42`) |
| - | No GPU | done (CPU-only; this review ran no GPU code either) |
| - | Previous review's F1 (critical) resolved | done (`c417e49b81`; the 7 assertions updated, sweep clean, N4 notes the re-run list) |
| - | Previous review's F2 (medium) resolved | done (`7ba4466038`; `_job_error_kind`, checked against every raise site) |
| - | Previous review's F5 (low) resolved | done (`357d373634`) |
| - | Previous review's F3/F4 (low/informational) documented | done (`8cd89df11b` FIX-REPORT; accepted) |

Rules checked: ERR-1..ERR-13 (the closed error set, `ref/SPEC-saguaro.md:170-184`), SCHED-11a (the keep-alive, `ref/SPEC-saguaro.md:134`), MEM-9 / D-038 (no memory refusal as a client error), CTX-1/CTX-2 (via the ERR-1 code's `context_length_exceeded` contract), LIFE-16 (the ERR-7 `device_reset_needed` cause note).

## GPU work owed to the manager

**None from this plan or this review** - I ran no GPU code. The changes are HTTP-response and source
level and `serve/qfn_engine.py` is untouched (0-line diff holds), so there is no CUDA/HIP build or engine
run owed by these steps. The standing optional item rides with any GPU re-run the manager does:
confirming the `_memory_refusal` guard (`serve/server.py:971-982`, the mid-request memory refusal now the
retryable ERR-7 503) against a real VRAM/OOM refusal on a card.