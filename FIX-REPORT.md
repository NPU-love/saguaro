# FIX-REPORT.md - p5-engine-client review fixes

The fixes for `REVIEW-RESULT.md` (verdict **FIX-FIRST**) against `PLAN-p5-engine-client.md`.
The review found one blocking finding (**F1**) - the EngineClient move bypassed the shared
server's two `QfnEngine` hooks, so the vision lend / VRAM follow broke in production - and two
non-blocking nits (**N1**, **N2**).  All three are fixed; the four observations (**O1**-**O4**)
are disclosures the review itself accepted, so nothing in the code changes for them (below).
CPU only: no GPU code built or run, no engine, no `nvidia-smi` - the cards served other work,
by rule.  No engine-side change (serve/ + this report only).

Base: `718bbbdb75` (the review's `REVIEW-RESULT.md` commit).  Diff `718bbbdb75..HEAD`:
5 files, +272 / -29.

| commit | finding | what |
|---|---|---|
| `5b00a7f533` | **F1** (blocking) | the two `QfnEngine` hooks restored + the production-wiring test |
| `85f8ebd019` | **N1** | the text-mode handshake unit-tested directly |
| `025b313c2d` | **N2** | the `_client()` creation window closed |
| (this report) | - | committed past the shared exclude, the house way |

## F1 (blocking) - the move bypassed the shared server's two QfnEngine hooks

**The finding.**  The base started the reader through a dynamically-dispatched seam the shared
server overrides, and read the handshake through `self._ready_pump`, which `QfnEngine` overrides
to capture the engine's `VRAM dev=` lines.  The move called the client directly
(`self._client().open(...)` and `self.client.wait_ready(...)`), so neither override ever ran:
the `VLENT` / `VRECLAIMED` / `ERR VLEND:` / `ERR VRECLAIM:` answers were no longer diverted to
`vlen_lines` (every vision lend timed out, and an `ERR VLEND:` landed on the control queue as an
`engine_refusal` against an in-flight request), and the periodic `VRAM dev=` lines no longer
reached `_vram_follow` (the Monitor's GPU map went stale, the start-up capture lost).  The serve
suite stayed green only because its tests build the `_VlenLines` wrapping by hand and bypass the
broken seam.  The dead hook also referenced the deleted `QE.StrataEngine._ready_pump`
(server.py:12514) - an `AttributeError` waiting for any caller.

**What changed** - the move kept a move (same behaviour, the seam restored), following the
review's fix direction:

- **Reader start** (`serve/qfn_engine.py:1371`): `__init__` starts the reader through
  `self._pump` again - `self.pump = threading.Thread(target=self._pump, daemon=True)` - the
  dynamically-dispatched seam the base used.  `serve/server.py`'s `QfnEngine._pump` override now
  runs: it wraps `self.lines` in `_VlenLines` before `super()._pump()` reaches the client's
  `read_lines`, so the lend answers and the `VRAM dev=` follow are diverted as in production.
  `self.pump` is the reader thread `close()` joins, as before.  (The review's first option: a
  thread target on `self._pump`.)
- **Handshake** (`serve/engine_client.py:97,125`, `serve/qfn_engine.py:1180,1406`,
  `serve/server.py:12509`): `EngineClient.wait_ready` gains an `on_line` hook - every line the
  handshake forwards, after the session-note filter, before the INFO facts and READY.  QE's
  `__init__` passes `on_line=self._ready_line`; `StrataEngine._ready_line` is the seam (a no-op in
  the base).  `serve/server.py`'s `QfnEngine._ready_pump` - the dead method that referenced the
  deleted `QE.StrataEngine._ready_pump` - is **rewired** to a `_ready_line` override that captures
  the start-up `VRAM dev=` lines into `self.vram` exactly as the base's `_ready_pump` took them
  (same `gpu_map.parse`, same `act_own` / `at` fields).  This is the review's second option
  (rewire to the client's `wait_ready`); the deleted static method is **not** restored, because its
  body now lives in `EngineClient._ready_reader` and restoring it would duplicate the reader loop -
  rewiring keeps the move a move, and removes the dangling `QE.StrataEngine._ready_pump` reference
  with it (no code path references it any more; only docstring history remains).
- **The production-wiring test** (`serve/test_vision_elastic.py`, `ProductionWiring`, +136 lines):
  the review's third requirement - a test that drives the seam `__init__` actually starts.  It runs
  the **real** `QfnEngine.__init__` over a fake line engine (the real text handshake up to READY,
  the real reader thread through the `_pump` seam, the fake engine answering `VLEND` / `VRECLAIM`
  on its stdin), and asserts the `VLENT` answer, the `ERR VLEND:` refusal and the `VRAM dev=` lines
  (start-up capture and periodic follow) are diverted and never reach a request's line stream.
  These four tests **fail on the pre-fix code** (verified: the lend times out / raises, the `ERR`
  lands on the control queue, the VRAM capture is lost) - the seam the suite's hand-built stubs
  bypassed is now driven for real.

## N1 (nit) - the text-mode handshake had no direct unit test

**The finding.**  `wait_ready` / `_ready_reader` (`serve/engine_client.py:97-147`), the most
behaviour-critical half of the move, had no unit test in the new module (the handshake tests were
frame-mode only); it was exercised only through the serve suite's `__init__` paths.

**What changed** (`serve/test_engine_client.py`, `TextHandshake`, +75 lines): five tests driving
`wait_ready` over a fake line engine - READY's context and capability words, the INFO facts before
READY, a session note shown and kept but never parsed as an answer, the `on_line` hook (the F1b
seam the shared server's start-up VRAM capture rides) seeing every forwarded line up to READY, a
still-loading engine timing out rather than hanging, and output that closes before READY being an
`eof`.  The module docstring names the new coverage.  Test-only; no source changed.

## N2 (nit) - the _client() creation window could hand two threads two clients

**The finding.**  `_client()` (`serve/qfn_engine.py:1368-1379`) could hand two threads two
different `EngineClient`s for the same proc inside the creation window (both see `c is None` or the
proc swap), each with its own `wlock` - two write locks on one stdin where the base had one
engine-wide lock.  The review noted the window is narrow and the old code's own proc-swap race is
equivalent in shape, and that "a lock around the swap, or creating only in `__init__`, would close
it."

**What changed** (`serve/qfn_engine.py:1381-1399`): the creation/swap now runs under a
class-level `_client_lock` with a **lock-free fast path** (the common case - this process already
has its client - never takes the lock).  The guard is held only for the cheap `EngineClient`
construction, which takes no other lock, so engines never queue behind each other and there is no
lock-order cycle.  It is class-level rather than made in `__init__` so test-built engines
(`object.__new__`, no `__init__` - `test_read_heartbeat`'s `pump_engine` and the like, which call
`_client()` through `_pump`) get it too; a lock made in `__init__` would not exist on them.

**Verified** with a concurrency check (scratch, not committed): 8 threads past a barrier calling
`_client()` on a fresh engine, with `EngineClient`'s construction stalled to widen the window - the
pre-fix code handed out more than one client in **50/50** trials, the fixed code in **0/50**; and
16 threads x 200 trials at the natural width hand out one client and one write lock every time.

## Observations O1-O4 - not changed, and why

These are the review's own disclosures (it accepted each); none is a code finding, so nothing
changes for them.  Recorded here so the report maps every item the review raised:

- **O1** (the plan's `ref/SPEC-saguaro.md WIRE-*` reference is stale - the rules are ERR-12 and
  D-006): a stale reference in `PLAN-p5-engine-client.md`, not the coder's fault and not code.  The
  report and code already cite the right rules (ERR-12, `ref/SPEC-saguaro.md:183`; D-006,
  `ref/ARCH-saguaro.md:98-104`).  No change.
- **O2** (the report was committed where the plan says "untracked"): disclosed and accepted by the
  review (the run instruction says commit it; the house precedent and the previous review's identical
  acceptance cover it).  This report follows the same house way (committed past the shared exclude).
  No code change.
- **O3** (the generator route - edit `engines/qfn/serve/server.py`, run
  `tools/saguaro/extract_qfn_engine.py` - is inapplicable in this tree): disclosed and verified by
  the review (`tools/saguaro/extract_qfn_engine.py` and `engines/qfn/serve` were deleted at ancestor
  `3b064de7d9`; `serve/qfn_engine.py:3` declares itself the source).  Direct edit of
  `serve/qfn_engine.py` is the only route here, as every P5 wave-A review accepted.  No change.
- **O4** (`paused` / `resumed` are not in `wire/schema.toml` yet): item 1 (wire-schema) owns the
  schema; they arrive with the engine-side pause work (`PLAN-migration` item 10).  `EngineClient`
  dispatches by name, so they ride the stream when the schema gains them - the client-side
  requirement is met and the `bidle` stand-in is tested.  Adding schema messages now would breach
  "No engine-side change".  No change.

## Tests run and their results (CPU only, one module at a time)

No GPU code was built or run, no engine, no `nvidia-smi` - the cards served other work, by rule.

- **The plan's module** - `serve.test_engine_client`: **31 OK** (the review's 26 + the 5 new
  `TextHandshake`; the timeout case run three times to check it is not flaky).
- **The production-wiring test** - `serve.test_vision_elastic`: **29 OK** (the review's 25 + the 4
  new `ProductionWiring`).  The four new tests were also run against the pre-fix code and fail
  there, as they must.
- **The review's spot-checks** (the plan's "the serve suite stays green" requirement), each alone:
  `serve.test_read_heartbeat` 19, `serve.test_priority` 101, `serve.test_starting` 24,
  `serve.test_stop` 21 (1 skip), `serve.test_restart_recovery` 7, `serve.test_shutdown_inflight` 4,
  `serve.test_qfn_control_cancel` 2, `serve.test_errors` 24 - all OK, matching the review's counts.
  The lifecycle modules (`test_read_heartbeat`, `test_restart_recovery`, `test_shutdown_inflight`,
  `test_stop`) were re-run after the N2 change as well, all OK.
- No existing test was weakened or flipped; the new tests are additive.

## GPU work owed to the manager (not run here, by rule)

- **None from these fixes.**  They are serve-side Python only (the QE driver, the EngineClient
  handshake hook, the shared server's hook, the tests); no engine-side change was made, so there is
  no GPU code to build and no engine to run.  No GPU code was built or run, no engine, no
  `nvidia-smi`.
- The **p5-handshake branch's engine-side CUDA + HIP builds** of `runtime/wire`'s C++
  (`handshake.cpp`, `wire_gen.cpp`), noted "owed with P5 item 3" in `REPORT-int-p5a.md:89`, remain
  owed to the manager if still wanted - that code is untouched here and these fixes made no
  engine-side change, so there is nothing new to build on that account.
- An **end-to-end of EngineClient's frame mode against a live wire-3 engine** is card-side and is
  future work, not owed now: no engine speaks wire 3 yet (`wire/schema.toml`'s own note), so the
  frame mode has no live peer to test against until the engine side carries it.  The unit tests
  drive it over the wire-3 fake instead.

## Rules checked

- No GPU, no engine, no `nvidia-smi`; every test CPU-only (fakes, no cards).  GPU code: none built.
- Worktree containment: relative paths only; no path outside the worktree read, listed or written;
  temp files and command output under `scratch/` (`scratch/fixbak/`, `scratch/n2_check.py`,
  `scratch/n2_check_wide.py`, `scratch/base_qfn_engine.py`, untracked).
- Named-path commits (`git add <file>`), never `git add -A`; no `git stash`; no `pkill -f` /
  `pgrep -f`; no sub-agents; no questions asked (unattended); no `cd` / `cd ..`.
- `serve/qfn_engine.py` edited directly (the generator route is inapplicable in this tree, O3);
  `serve/engine_client.py` and `serve/server.py` are the sources for their halves.
- Only the plan's test modules and the review's spot-checks run, one at a time; no test weakened.
- No Co-Authored-By / Claude-Session / Assisted-by lines.