# REPORT-p5-legacy-driver.md

P5 item 7 (PLAN-migration `### P5` item 7, "LegacyDriver for unported engines";
PLAN-p5-legacy-driver.md): **LegacyDriver** - the server-side driver of the engines not yet ported to
wire 3 (DS4, GLM, IK2, HY4, MM3 keep running).  One class, over today's maya-style engines' current
stdin/stdout protocol - unchanged, no engine source changes - presenting the same server-side interface
EngineClient (P5 item 3, in review) presents over a wire-3 engine: requests in, tokens/usage/errors out
mapped onto wire-3 frames and the one error envelope.  Base: int-p5a (`ad5fbaaaa5`, the wire 3 schema,
the two-stage handshake, the error envelope, the rank counters).  CPU only.

Commits (base `ad5fbaaaa5`, branch `saguaro/q1-p5-legacy-driver`):

| commit | what |
|---|---|
| `dafb140079` | serve/legacy_driver.py - the LegacyDriver class + map_line |
| `edea51ebe0` | serve/fake_legacy_engine.py - the scripted-line fake engine |
| `419ca90a0e` | serve/test_legacy_driver.py - the tests, and the driver/fake fixes they turned up |
| (this report) | committed past the shared exclude, the house way |

Diff `ad5fbaaaa5..HEAD`: 3 files, +1341 / -0.  Nothing else touched: no serve/server.py change, no
serve/qfn_engine.py change (0-line diff; the generator route is inapplicable in this tree - the file
declares itself the source - and nothing here was generated), no engine source, no wire/schema.toml
change (the mapping reads the schema; it adds no message).

## What changed (files)

- **serve/legacy_driver.py** (new, 707 lines) - `LegacyDriver`, `map_line`, `EngineGone`, `EngineErr`,
  `LegacyDied`.
  - **The mapping** (`map_line`, pure, unit-tested): every line wire/schema.toml names, into its
    (name, fields) event - the shape `serve/wire`'s `decode_frame` yields: `T <id>` -> `token`
    ({req, tokens, flags}), `DONE ...` -> `done` (the usage: produced / prompt / prompt_ms / decode_ms /
    finish / the cache and hit-rate fields), `ERR <msg>` -> `err` ({msg}), `PP` -> `pp`, `RESUME` ->
    `resume`, `RHB` -> `rhb` (pass=i/n split), `STAT` -> `stat`, `INFO` -> `info` ({entries}), `BIDLE` ->
    `bidle`.  A line the schema does not name is nothing (dropped, as today's StrataEngine.generate drops
    what it does not read); LP (logprobs) has no wire-3 message - the schema carries none - and rides the
    caller's `on_line` hook.  The multi shape (READY `multi=<n>`, rid-tagged lines) names its request
    (`req` / the rid routing).
  - **Requests in**: `request()` / `gen_line()` - the wire-3 `gen` / `geni` message in today's spelling
    (the GEN / GENI line, the sampling keys between max_new and the ids, `rid=<id>` for multi).
    `sampling_keys` is the core sampler table (temperature - 0 greedy not forwarded as a sampler key,
    top_p, top_k capped as today's, min_p, seed, logprobs, rid); the full table (penalties, think, tune,
    Turbo, bias, restore, gt, cvec) stays the caller's until the driver seam lands (open question 3).
  - **The stream**: `wait_ready` (the READY handshake - max_context, the stop / pause / multi= words, the
    INFO facts into `self.info`, NOTE printed, timeout / eof returns, EngineClient's shapes) and
    `open()` / `read_lines()` (one reader thread: the events on the queues, the rid routing with
    StrataEngine._route's drop rule, VRAM / END / NOTE taken by the driver, the EOF publication - control
    queue and every route - the last ERR as `last_err`, a fatal line's self-exit grace then the kill).
  - **The one error envelope**: the failures carry the closed set's kind, so `errors.from_exception()` -
    the one conversion - answers them: `EngineErr` (an ERR mid-request) is ERR-9 engine_fault, the same
    answer today's StreamJob gives a stream's error event; `LegacyDied` is ERR-9 engine_fault once output
    started, ERR-7 model_loading (retryable, 503) before it - nothing was lost, the next request restarts
    the engine.  `EngineGone` (a gone stdin) is wrapped into LegacyDied at the request's send.
  - **The handler's request path**: `generate()` - the Engine protocol serve/server.py:348's Service.run
    consumes (token ids, None heartbeats at the 10 s cadence, the end as an error), over the driver's own
    event stream; a consumer that stops early (or `cancel`) makes the engine STOP and the request drains
    to its DONE (one pipe, one request at a time), and the ERR tail - the DONE maya-ds4 / maya-mm3 print
    after an ERR - is taken (`_done_after_err`, ERR_DONE_S) so the next request never reads it as its own
    end.  The server's request path is identical for both drivers from the handler's side: the handler
    reads `generate()` and the wire-3 event names, and knows nothing of which engine speaks behind it.
  - **Ranks degrade to arrival order**: `serves_ranks = False`; a request keeps the place it arrived in
    whatever its rank (`request(rank=...)` records nothing else), and the log says the engine has no rank
    support **once per connection**, not once per request (`_note_ranks`, one line under a lock).
  - **paused / resumed absent**: no legacy line maps to them (P3's interim BPAUSE lines are QFN's), the
    schema names no such message, and a cancel is a STOP - the pause/keep slice is the service's
    fair-decode, which the wire-3 seam carries differently.
  - **The rest of EngineClient's surface**: `send` (one write lock, EngineGone), `cancel` / `cancel_slot`
    (STOP / BSTOP), `quiet_s` / `heartbeat_due` (the 10 s cadence), `reconnect` / `start_backoff_s`
    (2/4/8, the stuck start ending the ladder), `alive` / `exit_code`.  The interface was read from the
    in-review branch `saguaro/q1-p5-engine-client` (serve/engine_client.py there); nothing is imported
    from it - this tree has no serve/engine_client.py, and no unmerged detail is depended on (open
    question 1).
- **serve/fake_legacy_engine.py** (new, 138 lines, executable) - the fake legacy engine process: the
  interim line protocol on its stdin/stdout (INFO / READY first; GEN answered with a PP line, scripted T
  lines and a DONE with its usage; STOP ends the request in flight with DONE finish=stop; QUIT or the
  stdin's end ends the engine).  The scenario is the environment's: FL_TOKENS / FL_TOKEN_DELAY /
  FL_FINISH, FL_ERR / FL_ERR_AFTER, FL_DIE / FL_DIE_AFTER / FL_DIE_EARLY, FL_SILENT, FL_MULTI.  The
  answer's token ids are scripted, never random - 1000 + 100 * the request's place + 10 * rid + i - so a
  test tells the requests' answers apart.  It changes nothing the real engines do.
- **serve/test_legacy_driver.py** (new, 496 lines) - the tests (below).

## The plan, item by item

- "LegacyDriver is the same server-side interface over today's maya-style engines (their current
  stdin/stdout protocol, unchanged)" - the driver owns the pipes' traffic (spawn and restart stay the
  caller's, EngineClient's model); the protocol is untouched; no engine source changes (the diff is
  three new serve/ files).
- "requests in, tokens/usage/errors out mapped onto wire-3 frames" - `map_line`'s events are the schema's
  messages in `decode_frame`'s shape; the test pins every event name against `wire.BY_NAME` and the token
  / done / err field sets against the schema.
- "and the one error envelope" - the failures carry the closed set's kind; `errors.from_exception()`
  answers them (ERR-9 for an ERR or a crash after output, ERR-7 for a crash before it); no error body is
  built outside serve/errors.py (err_lint clean).
- "ranks degrade to arrival order (log once that the engine has no rank support)" - `serves_ranks =
  False`, the arrival counter, the one line per connection (both tested).
- "paused/resumed absent" - no mapping, no event, tested (BPAUSE maps to nothing; no event of either
  name rides a request; the schema names neither).
- "Tests: a fake legacy engine process (scripted lines) driving the driver through a request, a cancel,
  an engine error, an engine crash" - all four, over real pipe pairs (the Request / Cancel / EngineError
  / EngineCrash* classes), plus the handshake, the multi routing, the keep-alive, the backoff and the
  handler's side.
- "the server's request path is identical for both drivers from the handler's side" - the HandlerPath
  class runs the handler's consumption (Service.run's shape over the Engine protocol) against the driver
  and nothing else; EngineClient is in review, not in this tree, so its half of the identity is the
  shared surface + the shared event names (open question 1).
- "No engine source changes" - none; the diff touches no engine file, no schema, no server.

## Tests run and their results (CPU only, one module at a time)

No GPU code was built or run, no engine, no `nvidia-smi` - the cards served other work, by rule.

- `serve.test_legacy_driver` - **34 tests, OK** (run twice, the second run after the last fix; ~20 s,
  the cancel test's real-time drain).  `/opt/llm/saguaro/.venv/bin/python -m unittest
  serve.test_legacy_driver -v`.  What it pins, by class: MapLine (the mapping, the schema membership,
  the multi shape, paused/resumed absent, an unnamed line nothing), Handshake (READY's facts, a silent
  engine timing out, one dying before READY), Request (a request's tokens and usage; the events wire-3
  frames; no paused/resumed riding a request; a request to a dead engine), MultiRequest (two requests,
  each to its own queue), Cancel (STOP honoured, drained to DONE finish=stop, never run to its end),
  EngineError / EngineErrorMidAnswer (the ERR ending the request with the one envelope, mid-answer too,
  the engine going on after it), EngineCrashEarly / EngineCrashMidAnswer (ERR-7 before output, ERR-9
  after, the next request hearing the end), Ranks (arrival order whatever the ranks, the log line once),
  KeepAlive (quiet_s, the beat, a gone pipe), Backoff (2/4/8, the ladder, a stuck start), HandlerPath /
  HandlerPathError (the handler's path needs only the driver surface; a failure answers with the one
  envelope).
- `tools/lint/err_lint.py` - clean, rc 0 (the new modules build no error body outside serve/errors.py).
- `tools/lint/layering.py` - rc 0 (the pre-existing counts, unchanged by this diff).
- `py_compile` on the three new files - clean.

**GPU tests owed to the manager: none.**  The plan is CPU-only by its framing (the driver is
server-side Python; the engines keep running their current protocol, unchanged), and nothing in the diff
is card-dependent.  An optional card-side check the manager may want when convenient: drive LegacyDriver
over a real `saguaro-glm --serve` (or any of DS4 / IK2 / HY4 / MM3) beside today's StrataEngine and
compare the answers - it proves the mapping against the live engines' line dialects (the PP line's
GLM spelling above all); it is not required by the plan and was not run here.

## The fixes the tests turned up (in the driver, disclosed)

The first driver draft had four defects the tests caught; the commit `419ca90a0e` carries the fixes with
the tests:

1. `_route_rid` read a solo line's first field as a rid (`T <id>` / `DONE <produced>`), so every solo
   token and DONE was routed to a request that does not exist and dropped.  Gated on `self.multi` - the
   rid shape exists only there (StrataEngine._route runs `if self.multi`).
2. The engine's end could end a waiting request before its queued events were read (the token before the
   end it came with was discarded): the end-check now also requires an empty queue, and never discards a
   queued event.
3. The ERR tail: maya-ds4 / maya-mm3 print a DONE after an ERR; without taking it, the next request reads
   that stale DONE as its own end.  `ERR_DONE_S` + `_done_after_err` (StrataEngine's, over the events);
   the fake prints the tail too, as those engines do.
4. The drain could hang on a dead engine whose end was already consumed, and a request whose send failed
   leaked its multi route: the drain ends on a dead engine's silence, the route is popped on a failed
   send, and the EOF's route publication runs over a snapshot (a request ending may pop one meanwhile).

## Interpretations and open questions

1. **EngineClient is in review, not merged** (saguaro/q1-p5-engine-client, 11 commits past this base).
   The plan says read it, do not depend on unmerged details: the interface was mirrored (same names,
   shapes, returns), nothing is imported.  When both land, the seam should reconcile the two - notably
   `EngineGone`, which each driver defines with the same name and cause (a shared module is the obvious
   follow-up), and the one `generate()` the handler consumes (EngineClient's branch keeps generate() in
   QE.StrataEngine over the client; LegacyDriver presents it directly).  Until then the identity of the
   request path is the shared surface + the shared wire-3 event names, pinned by the tests.
2. **The driver is not wired into serve/server.py** - deliberate: the plan says the engines "keep
   running", and today's driver for them is StrataEngine (with the Monitor, the restart ladder, the stall
   watchdog, the reserve restart it carries).  Swapping the server onto LegacyDriver is the driver-seam
   step that follows EngineClient's merge; this branch delivers the component and its tests.
3. **`sampling_keys` is the core subset** (temperature / top_p / top_k / min_p / seed / logprobs / rid).
   The full key table (penalties, think budget, strata_tune, Turbo, logit_bias, restore points, gt,
   cvec) is StrataEngine.sampling_keys' - the driver's line builder is the seam's, and the full table
   moves with it (or the driver calls the table when the seam lands).  Disclosed: a production wiring
   without it would drop those keys.
4. **The PP mapping follows the schema's line note** (`PP <done> <total> <ms> <rate> k=v...`); GLM's PP
   dialect carries its reuse figure positionally (StrataEngine.generate reads f[5]) - such a field is not
   a k=v pair, so it rides the caller's `on_line` rather than a made-up field.  The schema's PP is the
   wire's word; the driver does not invent fields for it.
5. **"log once" is once per connection** (the driver instance): a restart makes a new driver and says it
   again.  A per-engine once would need class-level state that survives restarts (StrataEngine.gpu_busy's
   pattern) - not built: the line is for an operator reading the log, and a restart is a new connection.
6. **Ranks themselves (P5 item 4) are not in this tree** - no Principal ceiling, no rank-ordered queue.
   The driver accepts `rank=` and does what item 7 says: arrival order, the one line.  When item 4 lands,
   the server passes the rank and nothing here changes.
7. **The report is committed against the plan's "untracked" note** - the run instruction's "write ... and
   commit it", the house precedent (REPORT-int-p5a.md, REPORT-p5-rank-counters.md,
   REPORT-p5-engine-client.md all committed past the shared info/exclude that names REPORT-*.md; the
   named-path force-add).  The deviation is the tracking status only.
8. Scratch artefacts (untracked, under scratch/ per the run instruction): the two reference files read
   from the in-review branch (engine_client.py, fake_wire_engine.py), the three debug scripts that found
   the fixes above, the commit-message file, the two test-run logs.

## Rules checked

No GPU, no engine, no nvidia-smi; worktree containment (relative paths only; the git dir never read or
written - the exclude learned from git check-ignore's output); named-path commits, no git add -A; no git
stash; no sub-agents; no questions asked (unattended); only the plan's test module run, one at a time;
no test weakened (the diff adds a new test file, touches no existing test); serve/qfn_engine.py untouched
(0-line diff); no secrets, no out-of-repo paths; no attribution lines.