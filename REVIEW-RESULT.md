VERDICT: MERGE

# REVIEW-RESULT.md - p5-engine-client (EngineClient, from QE) - re-review after the fixes

Read-only re-review of `git diff ad5fbaaaa55772cf9f0aacb836a268d70be7d6d6..HEAD` - the original
EngineClient move (serve/engine_client.py, serve/fake_wire_engine.py, serve/test_engine_client.py new;
serve/qfn_engine.py switched) **plus the fixes for the prior REVIEW-RESULT.md's FIX-FIRST findings**
(F1/N1/N2: serve/server.py's hooks rewired, serve/test_vision_elastic.py's ProductionWiring,
serve/test_engine_client.py's TextHandshake, serve/qfn_engine.py's `_client_lock`) - against
PLAN-p5-engine-client.md, REPORT-p5-engine-client.md and FIX-REPORT.md. Verdict MERGE: the move is
faithful for QE's text path, all three prior findings are fixed and verified (the new ProductionWiring
tests fail on the pre-fix source and pass on HEAD - they really exercise the seam they pin), the serve
suite is green, nothing the user sees changes. No blocking finding; the remaining notes are observations
(theoretical / disclosed / pre-existing), none requiring action.

## The prior findings - fixed and verified

- **F1 (was blocking)** - the move bypassed the shared server's two `QfnEngine` hooks. Fixed
  (5b00a7f533): the reader starts through the `self._pump` seam again (serve/qfn_engine.py:1371
  `threading.Thread(target=self._pump, ...)`), so serve/server.py:12438 `QfnEngine._pump` runs and wraps
  `self.lines` in `_VlenLines` before the client's `read_lines`; the handshake keeps
  `EngineClient.wait_ready` with a new `on_line` hook (serve/engine_client.py:97,125-126) that
  `QfnEngine._ready_line` (serve/server.py:12509-12521) overrides to capture the start-up `VRAM dev=`
  lines; the dead `QE.StrataEngine._ready_pump` reference is gone with the rewired method. Verified: the
  four new ProductionWiring tests (serve/test_vision_elastic.py:565) drive the real `QfnEngine.__init__`
  over a fake line engine and **fail on the pre-fix source** (checked out 718bbbdb75's
  serve/{qfn_engine,server,engine_client}.py and ran them: `LendTimeout` on the lend, `eng.vram` empty,
  the `ERR VLEND:` landing on a request's lines - exactly F1's symptoms), and pass on HEAD (29 OK). The
  vision lend / VRAM follow are diverted as in production.
- **N1 (was nit)** - the text-mode handshake had no direct unit test. Fixed (85f8ebd019): `TextHandshake`
  (serve/test_engine_client.py:293) drives `wait_ready`/`_ready_reader` directly - READY's context and
  capability words, the INFO facts, a session note shown and kept but never an answer, the `on_line` hook
  (F1's seam) seeing every forwarded line up to READY, a still-loading engine timing out rather than
  hanging (3/3 stable runs), and output that closes before READY being an eof.
- **N2 (was nit)** - `_client()`'s creation window could hand two threads two clients (two write locks on
  one stdin). Fixed (025b313c2d): the creation/swap runs under a class-level `_client_lock`
  (serve/qfn_engine.py:1381,1393-1400) with a lock-free fast path (serve/qfn_engine.py:1389-1392); the
  guard is held only for the cheap `EngineClient` construction, which takes no other lock (no nested
  acquire, no lock-order cycle), and being class-level, test-built engines (`object.__new__`) get it too.

## Verified good (the checks that passed)

- Move fidelity for QE's own text path: the per-line dispatch is the old `_pump` body verbatim
  (serve/qfn_engine.py:1431-1519 `_pump_dispatch` - the session notes, INFO facts, BSTAT/PSTAT, BIDLE,
  HMEM, KMEM, STAT, RHB, BRA, the slot routing); the fatal line's order is equivalent (`FATAL_PREFIXES`
  are all `ERR verify...`, no collision with the dispatch prefixes; `es.on_line` and the ERR log write
  still run first, serve/qfn_engine.py:1436-1445, then the reader's fatal check,
  serve/engine_client.py:204-210); the EOF publication, the fatal self-exit grace and the remaining kill
  are in the old order (serve/engine_client.py:212-227 vs the base `_pump`); the `self.proc is proc`
  guards are kept (`_pump_eof`/`_pump_fatal`, serve/qfn_engine.py:1525,1537); the keep-alive computation
  is identical (`>= 10.0`, all six beat sites moved: serve/qfn_engine.py:2059, 2371, 2897, 2921, 2931,
  3154, via serve/engine_client.py:331-336, `HEARTBEAT_S` 10.0); `_send`'s `EngineGone` -> `EngineDied`
  wrap is equivalent (serve/qfn_engine.py:2030-2036 vs the base's `(OSError, AttributeError, ValueError)`
  -> `EngineDied`); `wlock` is gone with `_send` and no other user existed (the base's only `wlock` user
  was `_send`, base serve/qfn_engine.py:2011; the other direct `stdin.write` sites - the drain STOP
  serve/qfn_engine.py:3207, close's STOP+QUIT :3404 - never took it in the base either); the restart
  ladder is equivalent (the marked `EngineStuck` ends it at once, serve/qfn_engine.py:1712-1714 +
  serve/engine_client.py:352-354; the F2 context restore skips a stuck failure,
  serve/qfn_engine.py:1724-1727); the between-tries line is preserved, print-then-sleep
  (serve/qfn_engine.py:1717-1719 via serve/engine_client.py:357-359).
- The shared server's hooks: `QfnEngine._pump` (serve/server.py:12438-12451) wraps `self.lines` in
  `_VlenLines` and drains what was queued before the swap, so the VLENT/VRECLAIMED/ERR VLEND:/ERR
  VRECLAIM: answers go to `vlen_lines` and the `VRAM dev=` follow to `_vram_follow`
  (serve/server.py:12453-12465) - the lend answers and the Monitor's map work as in production. The
  start-up VRAM capture rides the handshake's `on_line` hook (`_ready_line`, serve/server.py:12509-12521,
  the same `gpu_map.parse`/`act_own`/`at` the base's `_ready_pump` used); `gpu_map.parse` is defensive
  (returns None on a malformed line, never raises - serve/gpu_map.py:20-38), so moving the capture onto
  the `__init__` path adds no failure mode. `self.vram = []`/`self.vlen_lines` are initialised in
  `QfnEngine.__init__` (serve/server.py:12410-12411, pre-existing in the base), so the reset the deleted
  `_ready_pump` did still happens on every start/restart.
- Locks: one leaf write lock (serve/engine_client.py:85), acquired only in `send`/`_write`
  (serve/engine_client.py:289,302); no nested acquire; `reconnect` sleeps without holding it;
  `_client_lock` (serve/qfn_engine.py:1381) is held only for the cheap construction and never re-entered.
  No lock-order cycle.
- Threads/stdout: the reader is a daemon thread as before (serve/qfn_engine.py:1371,
  serve/engine_client.py:183-184); `close()` still joins it (serve/qfn_engine.py:3459-3460); the client
  prints nothing itself; stdin writes are under the one write lock (the direct-write sites never took it
  in the base either, so no new interleaving).
- Feature OFF: there is no feature switch; frame mode is new code QE never enables (`mode="text"`,
  serve/qfn_engine.py:1177), and the generated codecs are untouched (the diff touches no serve/wire/
  file) - the text path is behaviour-identical to the base.
- Generated file: serve/qfn_engine.py is edited directly - the generator route (engines/qfn/serve/server.py
  + tools/saguaro/extract_qfn_engine.py) is inapplicable in this tree (both absent; serve/qfn_engine.py:3
  "This file is the source: edit it directly."; the deletion 3b064de7d9 is an ancestor of the base).
  Disclosed (REPORT O3) and accepted, as the wave-A reviews did.
- Tests: no existing test was weakened or flipped; the new tests are additive (test_engine_client.py
  26 -> 31, test_vision_elastic.py 25 -> 29). The new tests really exercise the change (ProductionWiring
  fails pre-fix, verified above). The wire library is unchanged (the report re-runs
  serve.test_wire_codec/handshake green).
- No paths outside the repo, no secrets (the new files use only `Path(__file__)`-relative paths); no
  engine-side change (the diff is serve/ + the reports only).

## Observations (non-blocking, no action required)

- O1: the N2 fix guards `_client()`'s creation/swap but not `__init__`'s client creation
  (serve/qfn_engine.py:1177), which runs outside `_client_lock`. The window is unreachable in practice:
  during `__init__` the engine is not READY (no request thread is sending) and the pump thread starts
  only after the client is set (serve/qfn_engine.py:1371), so no other thread reaches `_client()`
  concurrently; and even a stray second client would be dropped (every `_send` re-resolves `_client()`).
  Noted only so the "one client per process" invariant's coverage is on the record; routing `__init__`'s
  creation through the same guard would make it airtight.
- O2: QE's cancel goes through `_send("STOP")` / `_send(f"BSTOP {slot}")` (serve/qfn_engine.py:2055,
  2193, 2672, ...) rather than the client's `cancel()`/`cancel_slot()` (serve/engine_client.py:308-322).
  Functionally identical in text mode (both end at `client.send` under the one write lock), and the
  report discloses "QE's `_send` keeps its shape"; the client's cancel methods are the frame-mode API and
  are unit-tested (serve/test_engine_client.py Cancel). Not a gap - the cancel's write lock and pipe are
  the client's.
- O3: `_VlenLines.put`'s INFO branch (serve/server.py:12342-12347) is dead on the QfnEngine path -
  `_pump_dispatch` folds INFO first and returns True (serve/qfn_engine.py:1448-1456), so INFO never
  reaches the queue. Pre-existing (the base's inline `_pump` consumed INFO the same way); unchanged by
  this diff.
- O4: the prior review's accepted disclosures stand - the report committed where the plan says "untracked"
  (the run instruction's; house precedent), the generator route inapplicable (above), and `paused`/
  `resumed` not yet in wire/schema.toml (item 1 owns the schema; EngineClient dispatches by name,
  serve/engine_client.py:259-274, so they ride the stream when it gains them; the `bidle` stand-in is
  tested).

## Plan conformance

PLAN-p5-engine-client.md carries no numbered items; its requirements are enumerated below (no PLAN-UPDATE
or RCA is named by it as binding). PLAN-migration.md P5 item 3 ("EngineClient (from QE) (L)") is the
binding item.

| # | plan requirement | status |
|---|---|---|
| 1 | Base: int-p5a (wire/schema.toml + generated codecs, the two-stage handshake, the error envelope, rank counters) | done - base ad5fbaaaa5 is the int-p5a tip; no serve/wire/ file in the diff |
| 2 | Read ref/PLAN-migration.md P5 item 3, ref/ARCH-saguaro.md (EngineClient), ref/SPEC-saguaro.md WIRE-* rules | done - the report and the code cite D-006/ERR-12 (the plan's WIRE-* id is stale, prior review O1) |
| 3 | CPU only | done - no GPU code built or run; every test re-run here CPU-only |
| 4 | Build serve/engine_client.py: one class owning an engine process's connection | done (1ba30496d2) - EngineClient, serve/engine_client.py:71 |
| 5 | the handshake | done - text `wait_ready` + frame `handshake` (two-stage, ERR-12 one line both values), serve/engine_client.py:97,155 |
| 6 | sending requests | done - `send`/`send_message` under the one write lock, `EngineGone`, serve/engine_client.py:283-306 |
| 7 | the TOKEN/paused/resumed/error frame stream | done - `read_frames` dispatches by name (serve/engine_client.py:229-279); paused/resumed ride it when the schema gains them (O4); bidle stand-in tested |
| 8 | cancel | done - `cancel`/`cancel_slot` (serve/engine_client.py:308-322); QE's text cancel via `_send` -> `client.send` (O2) |
| 9 | keep-alive | done - `quiet_s`/`heartbeat_due`; all six of QE's beat sites moved, identical computation |
| 10 | reconnect/backoff | done - `reconnect` ladder + `start_backoff_s` (2/4/8), serve/engine_client.py:340-365 |
| 11 | extracted from serve/qfn_engine.py where QE does each of these today, with QE switched to use it (a move, not a rewrite: same behaviour, the serve suite stays green) | done - F1 fixed and verified (the two QfnEngine hooks restored; the ProductionWiring test fails pre-fix, passes now); the move is faithful (above); the suite's spot-checks green |
| 12 | No engine-side change | done - the diff touches serve/ + the reports only |
| 13 | Unit tests over a fake engine that speaks wire 3 (frames from the generated codecs) | done (cc00704e81) - serve/fake_wire_engine.py + serve/test_engine_client.py; 31 OK re-run |
| 14 | Nothing the user sees changes | done - F1 fixed; the text path is behaviour-identical; the vision lend / VRAM follow are diverted as production (pinned by ProductionWiring) |
| 15 | REPORT-p5-engine-client.md (what moved from where, the QE lines it replaces, tests) | done - the report carries all three sections; disclosed deviation: committed where the plan says untracked (the run instruction's; tracking status only) |

All 15 are done; the prior FIX-FIRST's two open items (11, 14) are now closed (F1 fixed and verified).
The report's open questions (paused/resumed's schema home, the frame mode's live peer) are later items'
work, disclosed and accepted - they are not the coder setting aside a plan item.

## Tests run and their results (CPU only, one module at a time)

No GPU code was built or run, no engine, no `nvidia-smi` - the cards served other work, by rule.

- serve.test_engine_client: 31 OK (the plan's module; the prior 26 + the 5 new TextHandshake; the
  timeout case run 3/3 to check it is not flaky)
- serve.test_vision_elastic: 29 OK (the prior 25 + the 4 new ProductionWiring)
- The pre-fix check: the 4 ProductionWiring tests run against 718bbbdb75's
  serve/{qfn_engine,server,engine_client}.py fail (LendTimeout, empty vram, the ERR on a request's lines)
  and pass against HEAD - they exercise the F1 seam for real; the three source files were restored from
  HEAD afterwards (tree confirmed clean, `git diff HEAD` empty)
- The serve suite spot-checks (the plan's "the serve suite stays green"), each alone: serve.test_starting
  24, serve.test_restart_recovery 7, serve.test_read_heartbeat 19, serve.test_priority 101,
  serve.test_errors 24, serve.test_stop 21 (1 skip), serve.test_shutdown_inflight 4,
  serve.test_qfn_control_cancel 2 - all OK, matching the prior review's counts

## GPU work owed to the manager

- None from this diff: serve-side Python only, no engine-side change (the report and FIX-REPORT agree).
  No GPU code built or run, no engine, no `nvidia-smi`.
- The p5-handshake branch's engine-side CUDA + HIP builds of runtime/wire (noted "owed with P5 item 3" in
  REPORT-int-p5a.md:89) remain owed to the manager if still wanted - that code is untouched here.
- An end-to-end of EngineClient's frame mode against a live wire-3 engine is future work (no engine
  speaks wire 3 yet; wire/schema.toml's own note) - not owed now.

Rules checked: none touched (the diff changes no SPEC file); the rules this change implements are ERR-12
(ref/SPEC-saguaro.md:183) and D-006's two-stage handshake (ref/ARCH-saguaro.md:79); the brief's
plans/arch-next/SPEC-saguaro.md path is absent from this worktree (ref/SPEC-saguaro.md is the spec here);
review under the VER-6/R24 contract tools/review_lint.py enforces - run on this file: OK.

REVIEW-RESULT.md the only file written and committed (named-path add); no code edited (the pre-fix check
checked out three source files and restored them from HEAD, tree confirmed clean); no GPU, no engine, no
nvidia-smi; no path outside the worktree; no sub-agents; no questions asked; relative paths only; no
cd .., no git stash, no git add -A; no attribution lines.