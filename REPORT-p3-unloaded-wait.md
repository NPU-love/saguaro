# REPORT-p3-unloaded-wait - P3 item 11 (server half): a request while the model is unloaded and the card is held waits

PLAN-p3-unloaded-wait.md, carried out step by step on the int-14a base (ec13d46d15; the plan's note: the P3 base
int-14b is not ready, these are new files, merged into int-p3 later).  Off-card: no GPU, no CUDA/HIP binary, no
engine started, nothing listed under nvidia-smi.  Every command ran inside the worktree; temp files and scratch
checks under scratch/ (git-ignored).

## What changed, per step

### Step 1 - the card check and the wait (commit 4aba2bff85)

A start that fails because another program holds the card is no longer remembered-and-refused (F2's 503) when the
shortage is memory: the request WAITS (MEM-9's unloaded clause, D-038) and the load starts by itself when the
memory frees.  No load is attempted while the foreign process holds the memory (the game wins).

- serve/server.py:
  - `CARD_IN_USE` ("card in use by another program") and `PLAN_NEED_QUERY_S` (30 s) beside `START_RETRY_S`.
  - `CardInUse` and `WaitExpired` (the latter with `code = "wait_expired"`) beside `EngineStartFailed`.
  - `Service._plan_need_mib` / `_ask_plan_need_mib`: the load's need from the engine's `--plan --json` when it
    answers one (`need_mib`, or `need_bytes`), asked once per spawn command and cached (a context change rewrites
    the command and asks again); no plan mode, a failure, or no need in the answer -> None -> today's start.  The
    query runs the engine's exe with the engine's env/cwd, `stdin=DEVNULL` (step 3), bounded by `PLAN_NEED_QUERY_S`.
  - `Service._card_free_mib`: the cards' free memory from the telemetry the server already has
    (`gpu_mem_total - gpu_mem_used`); None when the telemetry cannot say -> today's start.
  - `Service._check_card_room`, called by `ensure_engine` before any load (after the F2 back-off check, so a
    remembered non-memory start failure still answers first): free below need -> `CardInUse`.  The model is
    unloaded, so what the card holds is not ours - the shortage is the foreign process's.
  - `Service._ensure_engine`: the request generator's start (in place of the bare `ensure_engine()` call in
    `_answer`): on `CardInUse` it waits - a heartbeat every `QUEUE_PING_S` as a new run() item
    `("wait", {"reason": CARD_IN_USE})`, one log line saying the wait and why, `stat.had_to_wait` marked (R122:
    the non-streaming keep-alive - today's `_queue_wait` shape - and the streams' empty events are its) - and
    retries `ensure_engine` until the memory frees (the load starts by itself) or the client's cancel ends it.
  - The heartbeat's wire shape: the OpenAI stream carries it as an empty chunk with a `strata_wait` field (the
    `strata_mcp` precedent - clients' parsers ignore what they do not know); Anthropic and /v1/responses as their
    keep-alives (`serve/responses.py`, `serve/response_schema.py` pass the kind beside `"ping"`); `run_with_mcp`
    and the reclose/without-reasoning wrappers pass it through untouched.
- models/fake/saguaro_fake.py: the stand-in answers `--plan [--json]` with the plan's need
  (`{"need_mib": N}` - the fake card's whole, or `SAGUARO_FAKE_PLAN_MIB`), the shape p3-plan-at-load's engine
  will give; the server's plan query runs it through the same Popen the tests mock.

### Step 2 - the client's deadline (commit bb647e45e4)

The client's own deadline (SCHED-11) ends a wait as `wait_expired` (ERR-10, 503).  No server default deadline
(D-009): without one a request waits as long as it must.

- serve/server.py:
  - The deadline is the queue wait's own - `cancel._strata_queue_deadline`, where the QFN driver already reads it
    (its `QueueWaitExpired`, QE:336).  `Service.check_request` reads it from the body's `max_wait_s`, else the
    `X-Saguaro-Max-Wait` header the handler stamps in (`Handler._max_wait_header`, called beside
    `_priority_header` on all four routes); the body wins; a value that cannot be read (or is not above 0) is
    the 400, as a bad sampling field is.  `_answer` puts it on the request's cancel, so all three waits end on
    it: the FIFO's (`_queue_wait` now checks it and raises `WaitExpired`), the card wait (`_ensure_engine`), and
    the driver's own queue wait.
  - `WaitExpired` is the answer where it surfaces: `do_POST`'s 503 JSON with the `wait_expired` code (mid-stream
    on a route without an error event of its own, the log has it, as `_fail` does); the OpenAI and Anthropic
    streams' error events; the collected non-streaming body and the web app's `StreamJob` (`error_body`'s shape,
    which keeps a code); and the QFN driver's `QueueWaitExpired` - no longer folded into an engine's death (F2's
    `_as_death`) but into the 503 that says what ran out.
  - `CardInUse` on a path that cannot wait with heartbeats (image preparation, a load on request: `/models/load`,
    the Ollama preload) is the 503 with the reason (`do_POST`).
- serve/responses.py: `max_wait_s` joins the allowed set and the carry into the chat-style request.
- docs/USING.md: the field and the header, on every route.

### Step 3 - the tests (commit fabc6a686c)

- serve/test_unloaded_wait.py (new), against saguaro-fake through the real driver and the real server (ARCH 15's
  L2 line: no GPU, no engine build, no mocks of the engine protocol).  The foreign holder is the telemetry's
  free-memory figure (a stand-in the test sets and releases - the card cannot be read on a CPU box, and the check
  reads exactly that figure); the plan's need is the stand-in's `--plan --json`.  Ten tests:
  - a request waits with the reason and the load starts when the memory frees (heartbeats carry
    "card in use by another program"; the engine was never started - its log does not exist; on release the load
    starts by itself and the request is answered, finish length, the engine's log then says BGEN);
  - the client's deadline ends the wait as `wait_expired` (the body's `max_wait_s`; the same deadline ends the
    FIFO's own wait; a bad value is the 400);
  - the 503 end to end over HTTP (`/v1/chat/completions` with `max_wait_s` -> 503, error code `wait_expired`);
  - the idle-unload story (loaded -> unloaded -> held -> the next request waits -> answered once it frees);
  - the check itself (`CardInUse` - what the paths that cannot wait get);
  - the two fallbacks that keep today's start (an engine without a plan need; a telemetry that cannot say);
  - F2 stands for a start failure that is not memory (the failure is remembered, the 503 carries the reason, no
    start is tried again inside the back-off).
- serve/server.py: the plan query runs with `stdin=DEVNULL` - a program that ignores `--plan` and reads its stdin
  (the restart-recovery tests' fakes answer every flag by serving) would otherwise sit on the server's stdin
  until the 30 s timeout, stalling every restart-recovery test; the one-shot question ends it at once (verified:
  0.04 s against an argument-ignoring fake, scratch/plan_query_check.py).

## Files

- serve/server.py (steps 1-3)
- models/fake/saguaro_fake.py (step 1)
- serve/responses.py, serve/response_schema.py (steps 1-2)
- docs/USING.md (step 2)
- serve/test_unloaded_wait.py (step 3, new)

Commits: 4aba2bff85 (step 1), bb647e45e4 (step 2), fabc6a686c (step 3), this report's commit (step 4).  Named
paths only; no `git add -A`, no stash, no attribution lines.

## Tests run and their results (one at a time, TMPDIR=scratch, no GPU)

- `serve.test_unloaded_wait` - 10 OK (8.0 s) - the plan's new tests.
- `serve.test_saguaro_fake` - 5 OK (8.9 s) - the plan's other named module, unchanged and passing.
- `py_compile` clean: serve/server.py, models/fake/saguaro_fake.py, serve/responses.py,
  serve/response_schema.py, serve/test_unloaded_wait.py.
- Scratch checks (scratch/, git-ignored, not test modules): the plan query's stdin ends a stdin-reading program
  at once (0.02 s); the plan query against an argument-ignoring fake returns no need in 0.04 s (an F2 restart is
  not stalled by the query).

No other test module was run (the plan: "Run ONLY: those tests + serve/test_saguaro_fake.py").  The full suite
runs in CI (`.github/workflows/tests.yml` discovers serve/test_*.py - the new module is picked up automatically).

## Rules checked

- **MEM-9 (the unloaded clause)** - "A request arriving while the model is unloaded and a foreign process holds
  the card waits with heartbeats (reason 'card in use by another program') and starts by itself when memory frees.
  No load happens while the foreign process holds the memory.": `ensure_engine` checks the card's free memory
  (the telemetry the server already has) against the load's plan need (the engine's `--plan --json` when it
  answers one) before any load; not enough -> `CardInUse`, no `restart()` is attempted (the test pins the engine
  was never started - its log does not exist); `_ensure_engine` waits with heartbeats carrying the reason, and the
  load starts by itself when the memory frees (the test pins the request answered and the engine running after).
- **SCHED-11** - "Waiting is visible... There is no server default deadline. A client may set one per request
  (header `X-Saguaro-Max-Wait` or body `max_wait_s`) -> `wait_expired`.": the wait is visible - streaming
  heartbeats every `QUEUE_PING_S` (the OpenAI stream's chunk carries the reason as `strata_wait`; Anthropic and
  /v1/responses as their keep-alives), non-streaming the day's keep-alive (`had_to_wait` -> the padding spaces,
  `_queue_wait`'s shape); the client sets the deadline per request (header or body, body wins, a bad value the
  400) and it ends the wait as `wait_expired`; the server sets no deadline of its own (no default anywhere - the
  waits run while no deadline is set).  The heartbeat carries the reason; the queue POSITION is not part of this
  wait - the request holds its FIFO turn while the card is held (the queued-position heartbeat is the FIFO's own
  `_queue_wait` ping, unchanged).
- **ERR-8 (removed)** - "`gpu_busy` is gone: such a request waits (MEM-9, D-038)": on the unloaded-and-held path
  there is no error any more - the request waits; the 503 with the reason remains only on the paths that cannot
  wait with heartbeats (image preparation, a load on request), and a start failure that is NOT memory keeps F2's
  503 (tested).  QE's `GpuBusy` class (the batch-slot-busy raise, QE:413/2561) is a different thing and belongs
  to p3-delete-qe-refusals (wave F) - untouched here.
- **ERR-10** - "`wait_expired` | 503 | only when the client set a deadline": `WaitExpired.code = "wait_expired"`,
  a 503 on every route (JSON before the headers, the stream's error event after), and only ever from a deadline
  the client set (the FIFO's, the card wait's, the driver's queue wait's - all the same `cancel` deadline).
- **D-038** - the decision as a whole: waits with heartbeats and the reason, starts automatically when memory
  frees, the game still wins (no load while the foreign process holds the memory), `gpu_busy` removed from the
  error set.  (The decision's note for the auth/proxy design - "if llama-swap peers ever fail over on 503,
  revisit" - stands: a waiting request holds its connection instead of answering 503 fast; that is the decision's
  own trade.)

## GPU work left for the manager

None required - the job is off-card (P3-BREAKDOWN: p3-unloaded-wait, off-card).  Optional card checks when a
card is free (they need a build whose engine answers `--plan --json`, i.e. after p3-plan-at-load, or the
stand-in): unload a real model, hold the card with another program, send a request - it waits with heartbeats
carrying "card in use by another program" and starts by itself when the program exits; send one with
`X-Saguaro-Max-Wait: 5` - it ends as a 503 `wait_expired`.  Until an engine answers `--plan --json` the check is
dormant on real engines (no plan need -> today's start), so the card behaviour of the wait itself cannot be seen
before p3-plan-at-load lands.

## Open questions

1. **The real `--plan --json` format** (p3-plan-at-load, wave B): the server reads `need_mib` (or `need_bytes`)
   from the engine's answer and queries `exe --plan --json` WITHOUT the serve arguments.  p3-plan-at-load's
   `--plan <config> [--json]` may need the config path (p3-engine-settings' `--settings-file`) and the context -
   the integration point is `Service._ask_plan_need_mib`; until then the check measures nothing on real engines
   (today's start), which is the plan's "else today's start".
2. **The Anthropic dialect's heartbeat carries no reason on the wire** (a keep-alive comment; the reason is in
   the server's log and the wait's line): Anthropic's event schema has no field for it, and the OpenAI dialect
   (the primary one, and the tested one) carries `strata_wait`.  A dialect-uniform carrier would need a protocol
   decision.
3. **The load-on-request paths 503 instead of waiting** (`/models/load`, the Ollama preload, image preparation):
   a synchronous request with no stream to heartbeat on gets the 503 with the reason (today's shape for a failed
   start).  D-038's wait is the chat request's; whether a Models-page load should wait (and how it would show
   it) is for Ken if it matters.
4. **The queue watchdog's WARNING** (QUEUE_WEDGED_S, 120 s) reads a long card hold as a possibly wedged FIFO -
   the waiting request holds a FIFO place while it waits.  Diagnostic only (the request is not stuck: the wait
   ends when the memory frees or its deadline does); if the noise matters, the watchdog could learn the wait's
   state - not this job's.
5. **Free-memory staleness**: the telemetry samples once a second (`touch()` keeps it fresh through the wait),
   and the driver frees a dead engine's VRAM seconds after it ends - `wait_gpu_release` covers the unload path;
   after a crash the wait's own polling absorbs the lag (the load starts as soon as the reading clears the need).
6. **The plan query's cost**: once per spawn command (cached; a context change asks again), bounded by
   `PLAN_NEED_QUERY_S` (30 s) - on a real engine a plan is a manifest read (fast by p3-plan-at-load's design),
   but the bound is what a hung engine would cost one start before today's shape returns.