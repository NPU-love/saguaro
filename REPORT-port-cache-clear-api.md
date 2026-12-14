# REPORT-port-cache-clear-api.md

Task: PLAN-port-cache-clear-api.md - port the FIRST item of the up-sweep-1213b excerpt: **Basalt #2576**
(merged upstream; `POST /v1/cache/clear` empties the conversation cache's RAM and disk tiers while the engine
runs).  Base: saguaro/q1-int-1310a.  Run: unattended, CPU-only, no GPU of any kind (no CUDA/HIP binary, no
engine run, no nvidia-smi).

## 0. Verdict: APPLY - ported, server-side shape (commit 6b701805b0)

The cited source (REPORT-up-sweep-1213b.md:412-414) says: no clear endpoint in our serve (grep clean;
`/metrics` carries the session files/bytes figures); an ops idea for the long-running serve.  The trace
confirms both halves, and fixes what "the conversation cache" is on this tree:

- **No clear endpoint exists.**  `grep -rn "cache/clear\|cache_clear\|clear_cache\|/v1/cache" serve/` hits
  only `functools.lru_cache`'s `cache_clear()` in serve/test_telemetry.py:458/:464 - nothing route-shaped.
- **Our serve's conversation cache is the server's own**: the Monitor's Conversations rows
  (`Service.convs`, serve/server.py:4175 - the LRU table the code itself calls the cache, e.g. :4018 "the
  conversation cache held stays out", :3944 "gone when the row leaves the cache") and the client sessions'
  records (`Service.conv_sessions`, :4183).  What the ENGINE holds - the slots' K/V (`holds_conversation`,
  serve/qfn_engine.py:3044; emptied by the engine's own BIDLE, engines/qfn/src/program/generate.cpp:24049/
  :24103) and the session folder (serve/qfn_engine.py:1153's `session_dir`, the engine's SessionDir,
  engines/qfn/src/core/session_dir.cpp) - is a separate thing the Context panel already draws apart
  (PLAN-context-panel-held: `_conv_held` serve/server.py:6213, `_session_file_cache` :6243, the `/metrics`
  figures the sweep item itself cites).
- **No wire releases the engine's holds.**  The QFN driver sends only BGEN / BSTOP / BYIELD / SAVE / RESTORE
  (serve/qfn_engine.py's `_send` sites; the engine's between-request control lines, generate.cpp:24417-24427),
  and BIDLE is engine-to-driver only.  Forcing the engine's tiers would be a new engine wire command - card-side
  engine work, not portable off-card (see §6).

So the port is the endpoint in the upstream shape (POST /v1/cache/clear, empties the cache while the engine
runs), doing completely and verifiably what THIS server owns, and answering - not claiming - the engine's
figures.  The plan's rules followed: new behaviour behind a SAGUARO_* switch (SAGUARO_CACHE_CLEAR_API, default
off; it is an addition, not a pure fix), credit in NOTICE.md, an off-card test module, commit per part.

**Deviation, disclosed:** the plan says to copy the cited REPORT from /data/llm/saguaro-q1-up-sweep-1213b/ -
outside this worktree, off-limits by the run rules.  It was recovered from this repo's git history instead
(`git show 71f05ad696:REPORT-up-sweep-1213b.md` -> scratch/port-cache-clear-api/, gitignored) and its full
section read (§2.6's runner-up bullet is the whole of it - the item is one line; :510 lists it among the
runners-up, no other section carries it).

## 1. What changed

Commit **6b701805b0** (5 files, +280/-1):

- **serve/server.py**
  - `Service.clear_conversation_cache()` (:6401): under `status_lock`, drops every idle Conversations row and
    all session records; a row with a turn running is counted and kept (`in_flight`); rows the engine still
    held at the clear are counted (`engine_held`, via the existing `_conv_held`); answers
    `{"cleared": {"conversations": N, "sessions": M}, "in_flight": K, "engine_held": H}`.  The labels'
    sidecar (kept between starts, PLAN-conv-titles step 3) is not this cache and stays; the next turn
    re-labels under its rule (`_conv_session_touch` re-creates a missing record - verified at :6124-6131).
  - `_cache_clear` handler (:10680) + the `do_POST` branch (:10404): off without `SAGUARO_CACHE_CLEAR_API=1`
    (a 501 naming the switch, the house shape of the disk-session API's 501 without --slot-save-path,
    `_slot_file` :10626); a body, if sent, is read and set aside (the call takes no fields); the door's API-key
    check (`_authorized`, :10385) applies as to every POST.
  - The module docstring's endpoint list names the route (:9-10).
- **docs/USING.md**: the route row in "The page, status and model listing" (after `/v1/strata/cancel`).
- **docs/SETTINGS.md**: the `SAGUARO_CACHE_CLEAR_API` row (after `SAGUARO_LOG_CLIENT_META`, the server's
  conversation-switch pair), default off, with the engine-tier honesty the endpoint carries.
- **NOTICE.md**: the credit entry - Basalt PR #2576 (jesdga95/basalt, MIT License, Copyright (c) 2026
  Jesús Gulfo): the idea's shape, no code copied; our tree splits the cache across server and engine the way
  the Context panel already does, so ours empties what this server owns and reports the rest.
- **serve/test_cache_clear.py** (new): 5 CPU-only tests, mock engine - see §3.

Untouched on purpose: serve/qfn_engine.py and every engine file (no wire exists to use, and inventing one is
§6's follow-up); serve/env_switches.py (its scan covers src/ and engines/ only - tools/gen_env_switch_table.py:37
- neither tree is touched, so no regeneration is owed; the new switch is server-only, like the ~20 other
server-side SAGUARO_* reads, which the table has never carried).

## 2. Design notes (why this shape)

- **Default off.**  A destructive admin endpoint ships behind its switch per the plan's rule; `=1` enables,
  any other value (including `0` and unset) is the 501.  The read is per request (the house has both shapes;
  per-request is what the tests toggle and what an operator can flip without a restart).
- **In-flight rows stay.**  A row with `stat` is a request reading or writing now: the Monitor needs it, the
  engine holds its K/V anyway, and the priority machinery keys off it (`set_conv_priority`'s turns walk,
  :6384).  Clearing it mid-turn would break the bookkeeping for no freed memory; it leaves with the
  cache when its turn ends and a clear comes after - the test pins both halves.
- **`engine_held` is a figure, never a claim.**  The engine's holds go on its own idle policy (BIDLE) and its
  folder on its cap (session_dir's LRU under --session-dir-gib); the answer counts what was held at the clear
  so the caller sees what the endpoint did not empty, instead of a 200 that over-promises.
- **No FIFO wait** (unlike /slots save|restore): the call touches no engine line and needs no quiet engine -
  "while the engine runs" is the point; the in-flight rule above is the safety.

## 3. Tests run (CPU only, one at a time) and their results

1. **serve/test_cache_clear.py** (the plan's "an off-card test where one can be written"): `cd serve &&
   python -m unittest -q test_cache_clear` - **5 OK** (7.6 s).  The five: the 501 without the switch (and
   `=0` stays off); with `=1` an idle row and its session record cleared (a body read and set aside;
   `engine_held` counted through a stand-in `holds_conversation`); an empty cache answering zeroes; the
   direct `Service.clear_conversation_cache()` call after a finished turn; and a mid-turn clear over HTTP
   keeping the running row (`in_flight`=1, the row still listed by id) with the next clear after the turn
   taking it.  Mock engine - no GPU, no pack.
2. **tools/test_settings_doc.py** - **5 OK**: the new SETTINGS.md row is what the scan of serve/'s reads
   gives (the gate that would fail on an undocumented switch).
3. **tools/test_api_doc.py** - 4 tests, **3 OK + 1 pre-existing failure, not from this change**:
   `test_no_unmapped_route_families` fails on `POST /slots/*` (serve/server.py's `path.startswith("/slots/")`
   branch).  It fails identically at HEAD: HEAD's server.py carries the same branch (:10376), and HEAD's
   tools/test_api_doc.py PREFIX_ROUTES and HEAD's docs/USING.md carry no POST /slots entry (verified with
   `git show HEAD:...` + a re-run of the test's own scan over HEAD's server.py, scratch/).  The Strata #9483
   /slots port added the route without the family mapping.  Left as it is (out of this plan's scope); the
   fix is a PREFIX_ROUTES entry + a USING.md row, a house follow-up.  The new route's own checks pass in
   both directions (code-to-docs: the row exists; docs-to-code: no orphan row).

py_compile clean on serve/server.py and serve/test_cache_clear.py (the venv python).  TMPDIR under scratch/
for the runs.  No GPU, no engine, no full suite; no other test module run (the brief's plan-named rule: the
plan names no module beyond the off-card test it asks for - the two doc gates above police the exact files
this change touches and are run for that reason alone).

## 4. GPU work

None taken, none owed for the change itself: it is pure server-side Python over the mock-tested HTTP path.
The engine and every kernel are untouched.

## 5. Card test owed (the manager's list)

The endpoint's logic is mock-covered; what no off-card run can witness is it against a REAL engine's holds:

- **Arms:** (a) a real QFN serve config (solo, --session-dir on), switch off; (b) the same with
  SAGUARO_CACHE_CLEAR_API=1.
- **Shape:** two turns of one conversation; between turns (the slot held, the Monitor showing it held /
  file_cache or on_disk) POST /v1/cache/clear; then a third turn continuing the conversation; read /metrics
  after each step.  A second arm: POST the clear mid-answer (a long generation) and watch the row stay.
- **Bar:** (a) switch off -> 501 naming SAGUARO_CACHE_CLEAR_API, no state touched; (b) switch on -> 200 with
  `cleared.conversations`/`cleared.sessions` matching the Monitor's table, `engine_held` matching the rows
  the Context panel counted held, the Conversations card empty afterwards; the third turn still CONTINUES the
  conversation exactly as before the clear (the engine's holds were not touched - same reused tokens, same
  first-token time class); mid-answer clear -> `in_flight`=1 and the row present until the answer ends.

## 6. Open questions / follow-ups (for the manager)

1. **The engine's tiers stay unforced.**  Upstream #2576 empties the engine's RAM and disk tiers in one call;
   ours empties what the server owns and reports the engine's figures.  Forcing the engine's half needs a new
   QFN wire command (a between-request BCLEAR beside SAVE/RESTORE, generate.cpp:24417's shape: release the
   idle held slots - answering BIDLE per slot, the driver's existing contract, serve/qfn_engine.py:1441 - and
   empty the session folder through SessionDir's own entries, engines/qfn/src/core/session_dir.cpp, so its
   tables stay consistent) plus the driver and endpoint legs.  That is engine work this run could not
   compile-test or run; it is listed, not attempted.  If Ken wants the full upstream shape, this is the
   follow-up, card-gated.
2. **The switch's default.**  Shipped off (the safe reading of the plan's switch rule).  If the ops want it
   live by default on the long-running serve, that is one word in docs/SETTINGS.md and the handler.
3. **The pre-existing test_api_doc failure** (POST /slots/ family, §3.3) - a two-line house fix, out of scope
   here.
4. **The supervisor question:** the endpoint is not in the supervisor refusal list (/api/port & co.) - it
   restarts nothing and owns no config - but if a supervised deployment should refuse it too, that is one
   tuple at serve/server.py:10414-10419.

## 7. Process footer

Worktree-only throughout (the cited report recovered from git history, §0); relative paths in every command;
scratch/ under scratch/port-cache-clear-api/ (gitignored, uncommitted); no cd, no git stash, no pkill/pgrep;
no sub-agents; no questions asked; named-path commits (6b701805b0 the port, this report force-added past the
shared info/exclude that names REPORT-*.md - the house way); no attribution trailers; PLAN-port-cache-clear-api.md
left uncommitted per the shared exclude.  GPU left to the manager: nothing owed for the change itself, the
§5 shape listed for the real-engine witness, §6.1's wire work card-gated if taken.