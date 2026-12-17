VERDICT: FIX-FIRST

# REVIEW-RESULT.md - p5-engine-client (EngineClient, from QE)

Read-only review of `git diff ad5fbaaaa55772cf9f0aacb836a268d70be7d6d6..HEAD` (5 files, +1229/-189: serve/engine_client.py new, serve/fake_wire_engine.py new, serve/test_engine_client.py new, serve/qfn_engine.py +179/-189, the report) against PLAN-p5-engine-client.md and REPORT-p5-engine-client.md. Verdict FIX-FIRST: the move is faithful for QE's own text path (verified line by line, below), but it silently broke the shared server's two production hooks on `QE.StrataEngine` - `QfnEngine._pump`'s `_VlenLines` wrapping and `QfnEngine._ready_pump`'s VRAM capture - so behaviour is NOT identical for the shared server: the vision VLEND/VRECLAIM answer routing and the engine's `VRAM dev=` follow are broken there (F1). The serve suite stayed green only because its tests build the wrapping by hand and bypass the broken seam.

## F1 (blocking) - the move bypassed the shared server's two QfnEngine hooks: vision lend and VRAM follow broken in production

The base started the reader through a dynamically-dispatched seam the shared server overrides; the move calls the client directly, so the overrides never run.

- Reader start: base serve/qfn_engine.py:1383 `self.pump = threading.Thread(target=self._pump, daemon=True)` dispatched to serve/server.py:12438 `QfnEngine._pump`, which wraps `self.lines` in `_VlenLines` (serve/server.py:12323-12348) before `super()._pump()`. HEAD serve/qfn_engine.py:1366 `self.pump = self._client().open(self.lines, self.slot_q, **self._pump_hooks())` (serve/engine_client.py:162-179) starts `read_lines` on the raw queue; nothing calls `QfnEngine._pump` any more (QE's own `_pump` forward, serve/qfn_engine.py:1385-1389, is reached only by tests that call `eng._pump()` directly).
- Handshake reader: base serve/qfn_engine.py:1175 `threading.Thread(target=self._ready_pump, args=(self.proc, ready_q, self._session_note), ...)` dispatched to serve/server.py:12509 `QfnEngine._ready_pump`, which captured the engine's `VRAM dev=` lines into `self.vram` at startup. HEAD serve/qfn_engine.py:1177 uses `self.client.wait_ready(...)` (serve/engine_client.py:97-147, the client's own `_ready_reader`); the hook is never called - and serve/server.py:12514 still references `QE.StrataEngine._ready_pump`, which this diff deleted (base-only static method), so the dead hook is also an `AttributeError` waiting for any caller.
- Production impact (serve/server.py:12316 instantiates `QfnEngine` as the server's QFN engine; serve/server.py:4654-4667 is the request path):
  - (a) `VLENT` / `VRECLAIMED` / `ERR VLEND:` / `ERR VRECLAIM:` answers are no longer diverted to `vlen_lines`, so `vision_lend()` / `vision_reclaim()` (serve/server.py:12467-12507) never get an answer: every lend times out (45 s `LendTimeout`) and the vision turn fails. Worse, an `ERR VLEND:` answer now lands on the control queue and raises `engine_refusal` against an in-flight request (serve/qfn_engine.py:2087-2089) where it used to be the lend command's own answer.
  - (b) The engine's periodic `VRAM dev=` lines are no longer diverted to `_vram_follow` (serve/server.py:12453): the Monitor's GPU map is never updated (the PLAN-vram-live follow regresses) and the start-up VRAM capture (`self.vram`) is lost.
  - (c) The INFO folding survives - the base `_pump_dispatch` folds `INFO ` lines itself (the diff's dispatch body, serve/qfn_engine.py:1248-1258 region) - so `_vision_lends()` still answers true and the doomed lend is always attempted: (a) is deterministic, not a race.
- Why the suite stayed green: serve/test_vision_elastic.py:442-456 and 517-524 build a Stub that constructs `_VlenLines` by hand and never runs the production `__init__` wiring; the tests that call `eng._pump()` directly (serve/test_dashboard.py:573, serve/test_mem_ledger.py:155, serve/test_read_heartbeat.py:60, serve/test_server.py:3876, and the paul_kv/qfn_vram_finish threads) use `object.__new__` engines. No test drives the seam `__init__` actually starts - the "tests that really exercise the change" check fails on this seam.
- Fix direction (for the coder, not done here): keep the dynamic-dispatch seam - start the reader through `self._pump` (a thread target or an overridable hook the client's `open()` calls) - or have `QfnEngine` wrap `self.lines` before the base starts the reader; restore `QE.StrataEngine._ready_pump` or rewire `QfnEngine._ready_pump` to the client's `wait_ready`; and add a test that drives the production wiring (a fake line engine printing a `VLENT`/`VRAM dev=` line and asserting it is diverted).

## Nits (non-blocking)

- N1: the text-mode handshake - `wait_ready` / `_ready_reader` (serve/engine_client.py:97-147), the most behaviour-critical half of the move - has no direct unit test in the new module (the handshake tests are frame-mode only: serve/test_engine_client.py:98-128); it is exercised only through the serve suite's `__init__` paths.
- N2: `_client()` (serve/qfn_engine.py:1368-1379) can hand two threads two different `EngineClient`s for the same proc inside the creation window (both see `c is None` or the proc swap), each with its own `wlock` - two write locks on one stdin where the base had one engine-wide lock (base serve/qfn_engine.py:1381). The window is narrow (creation only at the first call or a proc change; the heartbeat loops call `_client()` per iteration) and the old code's own proc-swap race is equivalent in shape; a lock around the swap, or creating only in `__init__`, would close it.

## Observations

- O1: the plan's "ref/SPEC-saguaro.md WIRE-* rules" reference is stale - ref/SPEC-saguaro.md carries no WIRE-* rules; the rules the change implements are ERR-12 (ref/SPEC-saguaro.md:183) and D-006's two-stage handshake (ref/ARCH-saguaro.md:98-104, served by serve/wire/handshake.py). Not the coder's fault; the report cites the right rules.
- O2 (disclosed, accepted): the report was committed where the plan says "untracked" - the run instruction says commit it, the house precedent (REPORT-int-p5a.md, REPORT-int-14b.md) and the previous review's identical acceptance (ad5fbaaaa5) cover it; the deviation is the tracking status only. The report carries all three sections the plan names (what moved from where, the QE lines it replaces, the tests).
- O3 (disclosed, verified): the generator route (edit engines/qfn/serve/server.py, run tools/saguaro/extract_qfn_engine.py) is inapplicable in this tree - tools/saguaro/extract_qfn_engine.py and engines/qfn/serve were deleted at ancestor 3b064de7d9 (verified an ancestor of the base), and serve/qfn_engine.py:3 declares itself the source. Direct edit is the only route; the previous wave-A reviews accepted the same.
- O4 (disclosed): `paused`/`resumed` are not in wire/schema.toml yet (item 1 owns the schema; PLAN-migration item 10 - "once wire 3 carries paused/resumed" - confirms they arrive with the engine-side pause work). EngineClient dispatches by name, so they ride the stream when the schema gains them; the `bidle` stand-in is tested (serve/test_engine_client.py:176-193). The client-side requirement is met; adding schema messages would breach "No engine-side change".

## Verified good (the checks that passed)

- Move fidelity for QE's own text path: the dispatch body is the old `_pump` body verbatim; the fatal line's order is equivalent (`FATAL_PREFIXES` are all `ERR verify...`, serve/qfn_engine.py:714-715, no collision with the dispatch prefixes; `es.on_line` and the ERR log write still run before the fatal check, as before); the EOF publication, the fatal self-exit grace and the remaining kill are in the old order (serve/engine_client.py:196-221 vs the base `_pump`); the `self.proc is proc` guards are kept in `_pump_eof`/`_pump_fatal`; the keep-alive computation is identical (`>= 10.0`, all six sites moved: serve/qfn_engine.py:2029, 2341, 2867, 2891, 2901, 3124); `_send`'s `EngineGone` -> `EngineDied` wrap is equivalent (serve/qfn_engine.py:2000-2007); `wlock` is gone with `_send` and no other user existed (the other direct `stdin.write` sites - VRAM/GEN/STOP/SAVE/ENC/close - never took it in the base either, verified against the base); the restart ladder is equivalent (the marked `EngineStuck` ends it at once, F2 restore skips a stuck failure - the old `raise` path's shape, serve/qfn_engine.py:1665-1697); the between-tries stdout line is preserved, print-then-sleep in the same order (serve/qfn_engine.py:1687-1689 via serve/engine_client.py:351-353).
- Locks: one leaf write lock (serve/engine_client.py:85), acquired only in `send`/`_write` (serve/engine_client.py:282-300); no nested acquire; `reconnect` sleeps without holding it; no lock-order cycle.
- Threads/stdout: the reader is a daemon thread as before; `close()` still joins it (serve/qfn_engine.py:3429-3430 - `self.pump` is now the client's thread); the client prints nothing itself.
- Feature OFF: there is no feature switch; frame mode is new code QE never enables (`mode="text"`), and the generated codecs are untouched (the diff touches no serve/wire/ file) - the text path is byte-identical except for F1's wiring break.
- Tests: no existing test file was touched (the diff adds only new files); no assertion weakened; no test flipped from answered to refused. The new module's 26 tests pin the frame stream, both handshake mismatches (ONE line, BOTH values, ERR-12), the cancels, the keep-alive, the reconnect ladder and the text reader's shape.
- No paths outside the repo, no secrets (the new files use only `Path(__file__)`-relative paths); no engine-side change (the diff is serve/ + the report only).

## Plan conformance

PLAN-p5-engine-client.md carries no numbered items; its requirements are enumerated below (no PLAN-UPDATE or RCA is named by it as binding). PLAN-migration.md P5 item 3 ("EngineClient (from QE) (L)") is the binding item.

| # | plan requirement | status |
|---|---|---|
| 1 | Base: int-p5a (wire/schema.toml + generated codecs, the two-stage handshake, the error envelope, rank counters) | done - base ad5fbaaaa5 is the int-p5a tip; no serve/wire/ file in the diff |
| 2 | Read ref/PLAN-migration.md P5 item 3, ref/ARCH-saguaro.md (EngineClient), ref/SPEC-saguaro.md WIRE-* rules | done - the report and the code cite D-006/ERR-12; note O1: the WIRE-* rule ids do not exist in ref/SPEC-saguaro.md (stale plan reference) |
| 3 | CPU only | done - no GPU code built or run; every test re-run here CPU-only |
| 4 | Build serve/engine_client.py: one class owning an engine process's connection | done (1ba30496d2) |
| 5 | the handshake | done - text `wait_ready` + frame `handshake` (two-stage hello/hello_ack, ERR-12 one line both values), serve/engine_client.py:97-158 |
| 6 | sending requests | done - `send`/`send_message` under the one write lock, `EngineGone`, serve/engine_client.py:277-300 |
| 7 | the TOKEN/paused/resumed/error frame stream | done - `read_frames` dispatches by name (serve/engine_client.py:223-273); paused/resumed ride it when the schema gains them (O4); bidle stand-in tested |
| 8 | cancel | done - `cancel`/`cancel_slot` (STOP/BSTOP + stop/bstop frames), serve/engine_client.py:302-316 |
| 9 | keep-alive | done - `quiet_s`/`heartbeat_due`; all six of QE's beat sites moved (68247e4bc0), identical computation |
| 10 | reconnect/backoff | done - `reconnect` ladder + `start_backoff_s` (2/4/8), serve/engine_client.py:334-359 |
| 11 | extracted from serve/qfn_engine.py where QE does each of these today, with QE switched to use it (a move, not a rewrite: same behaviour, the serve suite stays green) | missing - F1: the switch bypassed the shared server's `QfnEngine._pump`/`_ready_pump` hooks (serve/server.py:12438, 12509); behaviour is not the same for the shared server; the suite stayed green only because the tests bypass the broken seam |
| 12 | No engine-side change | done - the diff touches serve/ + the report only |
| 13 | Unit tests over a fake engine that speaks wire 3 (frames from the generated codecs) | done (cc00704e81) - serve/fake_wire_engine.py + serve/test_engine_client.py; 26 OK re-run |
| 14 | Nothing the user sees changes | missing - F1: the shared server's vision lend (VLEND/VRECLAIM) and the `VRAM dev=` follow are user-visible paths, broken there |
| 15 | REPORT-p5-engine-client.md (what moved from where, the QE lines it replaces, tests) | done - the report carries all three sections; disclosed deviation: committed where the plan says untracked (the run instruction's, O2) - the tracking status only |

Items 11 and 14 missing -> FIX-FIRST (VER-6: a required item missing makes the verdict FIX-FIRST, whatever the reason given). The report's open questions (paused/resumed's schema home, the frame mode's live peer) are later items' work, disclosed and accepted - they are not coder deferrals of plan items.

## Tests run and their results (CPU only, one module at a time)

No GPU code was built or run, no engine, no `nvidia-smi` - the cards served other work, by rule.

- serve.test_engine_client: 26 OK (the plan's module, re-run)
- The serve suite spot-checks (the plan's "the serve suite stays green" requirement), each alone: serve.test_priority 101 OK, serve.test_starting 24 OK, serve.test_stop 21 OK (1 skip), serve.test_restart_recovery 7 OK, serve.test_shutdown_inflight 4 OK, serve.test_read_heartbeat 19 OK, serve.test_qfn_control_cancel 2 OK, serve.test_errors 24 OK, serve.test_vision_elastic 25 OK - the last green but bypassing F1's seam (its Stub builds the `_VlenLines` wrapping by hand, serve/test_vision_elastic.py:442-456).

## GPU work owed to the manager

- None from this diff: serve-side Python only, no engine-side change (the report agrees). No GPU code built or run, no engine, no `nvidia-smi`.
- The p5-handshake branch's engine-side CUDA + HIP builds of runtime/wire (noted "owed with P5 item 3" in REPORT-int-p5a.md:89) remain owed to the manager if still wanted - that code is untouched here.
- An end-to-end of EngineClient's frame mode against a live wire-3 engine is future work (no engine speaks wire 3 yet; wire/schema.toml's own note) - not owed now.

Rules checked: none touched (the diff changes no SPEC file); the rules this change implements are ERR-12 (ref/SPEC-saguaro.md:183) and D-006's two-stage handshake (ref/ARCH-saguaro.md:98-104); the brief's plans/arch-next/SPEC-saguaro.md path is absent from this worktree (ref/SPEC-saguaro.md is the spec here); review under the VER-6/R24 contract tools/review_lint.py enforces - run on this file: OK.

REVIEW-RESULT.md the only file written and committed (named-path add); no code edited; no GPU, no engine, no nvidia-smi; no path outside the worktree; no sub-agents; no questions asked; relative paths only; no cd .., no git stash, no git add -A; no attribution lines.