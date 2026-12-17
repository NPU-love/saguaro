# REPORT-p3-line-protocol - 1.4 P3 item 5: interim BPAUSE / BRESUME / BWAIT lines, handled by QE as heartbeats

Base: int-14a (ec13d46d15). Branch `saguaro/q1-p3-line-protocol`. CPU only - no GPU, no engine build, no
nvidia-smi; every test ran with `TMPDIR=scratch` against fake engine processes. Three commits, one per plan
step, plus this report.

The driver half of the interim line protocol (ARCH 1.2): the QFN engine driver (serve/qfn_engine.py, the QE)
now accepts `BPAUSE <slot> <cause> <bytes>`, `BRESUME <slot> <paused_ms>` and `BWAIT <slot> <reason>`
(causes / reasons: memory, game, vision, card_in_use, deadlock_break) wherever slot lines are read. Each is a
heartbeat (yield None) carrying its reason; the 10 s HTTP heartbeats carry the last reason; the server's slot
record is NOT freed by a pause (P3-BREAKDOWN Q8) - only BDONE frees it, as today. No engine file was touched:
when the engine prints these lines is p3-pause-engine's (wave D); this job is the driver's half and the replay
test. No web/Monitor file was touched (OBS-1).

## What changed, per step

### Step 1 - the QE accepts the three lines (commit 45466595c0)

`serve/qfn_engine.py`:
- `SLOT_LINES` gains the three prefixes, so the pump routes them to their slot's queue exactly as it routes
  BT/BDONE/BRP/BRA/BRE (and solo mode - no slot queues - lets them fall through to `_control` / `generate`).
  A new `PAUSE_LINES` constant names them.
- The pump (its RHB/BRA block, the plan's site) records and logs every one via a new `_pause_line` - the pump
  is the only writer, as with `EngineStats`: `pause_paused` (slot -> cause/bytes/since), `pause_waiting`
  (slot -> reason/since), `pause_seconds_total` (cause -> seconds, from BRESUME's paused_ms) and `last_pause`
  (the last of the three lines - the reason the 10 s heartbeats carry). A BWAIT is logged when a wait starts
  or its reason changes (the engine may repeat it); a BRA / BDONE / BRE / BRESUME / BT ends the slot's
  recorded wait; a pause that ends at BDONE/BRE without a BRESUME counts no seconds (only BRESUME's do).
- Every reader the plan names accepts the lines and yields None on them - a heartbeat carrying the reason:
  `_control` (the control reader), `_admission_wait` (the SAGUARO_SLOT_ADMIT admission wait), the batch
  driver's BT/BDONE loop in `generate_batched`, and the solo `generate`. The 10 s HTTP heartbeats
  (`_control`, `_take_control`) are noted as carrying `last_pause` (SCHED-11).
- `pause_view()` exposes the state for /metrics (copied with `EngineStats._samples`' retry pattern - a BRESUME
  landing mid-copy must not raise into the metrics reader).

`serve/server.py`:
- `prometheus()` (/metrics/prometheus) appends, from the engine's `pause_view()`, the pause per cause:
  `saguaro_pause_seconds_total{cause}` (counter - the seconds paused so far) and `saguaro_paused_bytes{cause}`
  (gauge - the bytes paused right now). Additive: the existing rows are formatted exactly as before (pinned by
  the new test). An engine without `pause_view` (an older build) exports nothing.

### Step 2 - a paused request never times out by itself (commit 450caad9ca)

`serve/qfn_engine.py`:
- The batch path already honoured SCHED-11 - a paused or quiet slot's BT/BDONE loop heartbeats every 10 s and
  has no deadline of its own (the client's `_strata_queue_deadline` ends a wait and is cleared when the
  request's BGEN goes out); that is now said so at the loop's heartbeat.
- The solo `generate()` was the one place a pause could still be ended: its #481 silence allowance
  (`engine_silence_s`) and the #1317 frozen-engine check would end a request the engine had paused and gone
  quiet with. A BPAUSE now suspends both (`allow = 0.0`; the stall check waits for the BRESUME); a BRESUME
  restores the allowance. A BWAIT only proves the engine is alive and waiting: it changes nothing.
- The client deadline is untouched: it still ends a wait as `QueueWaitExpired`.

### Step 3 - the replay test (commit 4a316f57be)

`serve/test_line_pause.py` (new): the recorded session ARCH 1.2 names - tokens, BPAUSE, heartbeats, BRESUME,
tokens, BDONE - replayed through the real driver against fake engine processes (the QE's `Popen`, redirected;
the batch shape T/DONE/BADM + BT/BDONE and the SAGUARO_SLOT_ADMIT shape BQ/BRA/BT/BDONE), pinning:
- the stream continues and no token is sent twice;
- the slot stays reserved during the pause (busy + claimed + paused at once, freed only at its BDONE - Q8);
- the reason reaches the heartbeat (the driver's `last_pause` carries the BPAUSE cause / BWAIT reason /
  BRESUME end on the yielded heartbeats; the admission wait reads its BWAIT); the logs say the cause, bytes
  and length;
- a paused request never times out by itself (a 1 s solo pause outlasting a 0.3 s silence allowance still
  answers), while the #481 watchdog still ends an engine that goes quiet WITHOUT pausing, and a client
  deadline still ends the wait as `QueueWaitExpired`;
- cancel during a pause ends cleanly (BSTOP, the BDONE, the slot freed, no hang);
- the pause facts reach /metrics/prometheus, and the pre-existing rows are unchanged.

`pause_view()`'s copy retry (found by this step's concurrent watcher) landed in the same commit.

## Files changed

- `serve/qfn_engine.py` - the driver: SLOT_LINES/PAUSE_LINES, `_pause_line`, `pause_view`, the pump's
  recording, the five reader sites, the solo pause suspension.
- `serve/server.py` - `prometheus()`: the two per-cause pause metrics (additive).
- `serve/test_line_pause.py` - new: the replay test (9 tests).

## Tests run and their results

Run one at a time, `TMPDIR=scratch`, CPU only, no GPU. The plan names `serve/test_line_pause.py` and "the QE
tests that read slot lines"; that set is the batch-slot protocol tests below (BT/BDONE/BRA/BRP/BRE/BGEN/
BSTOP/BQ/BYIELD/RHB lines through the real driver).

| Module | Result |
|---|---|
| `serve.test_line_pause` (new) | 9 OK (17.9 s) |
| `serve.test_batch_admit_fallback` | 14 OK (8.4 s) |
| `serve.test_qfn_read_beats` | 2 OK (6.9 s) |
| `serve.test_qfn_batch_stats` | 9 OK (2.1 s) |
| `serve.test_qfn_finish_slot` | 2 OK (1.8 s) |
| `serve.test_qwen4_yield` | 2 OK (4.8 s) |
| `serve.test_read_heartbeat` | 19 OK (1.3 s) |
| `serve.test_room_wait_bound` | 6 OK (11.3 s) |
| `serve.test_slot_solo` | 3 OK (1.3 s) |
| `serve.test_turn_metrics` | 14 OK (1.9 s) |

All green; no test was weakened. (The step-1 and step-2 commits were each smoke-checked with a fake engine
before committing; the numbers above are the post-change runs of the full named set.)

## Rules checked

- **ARCH 1.2 (interim line protocol for P3)** - the three lines are accepted wherever slot lines are read
  (`SLOT_LINES`/the pump, `_control`, `_admission_wait`, `generate_batched`'s BT/BDONE loop, solo
  `generate`); each is a heartbeat carrying its reason; the 10 s HTTP heartbeats carry the last reason
  (`last_pause`); the server's slot record is not freed by a pause, only by BDONE. The replay test asserts
  the stream continues and no token is duplicated, as ARCH 1.2 asks.
- **LIFE-8 (active -> PAUSED), stream side** - a BPAUSE is received as a heartbeat, recorded with its cause
  and bytes, and logged ("slot N paused: cause (bytes)"); the slot record (busy + claim) stands through the
  pause (pinned: busy + claimed + paused at once). The engine's actual park transition is p3-pause-engine's.
- **LIFE-9 (PAUSED -> RESTORING), stream side** - a BRESUME is received as a heartbeat, its paused_ms is
  booked as the pause length (`pause_seconds_total`), and the conversation resumes into the same slot (the
  record was never freed). Pinned: the pause state closes at BRESUME/BDONE.
- **SCHED-11 (waiting is visible)** - the heartbeats carry the wait reason (`last_pause`, what `_control` and
  `_take_control` yield on); there is no server default deadline (a paused request never times out by itself
  - the solo silence allowance and the frozen-engine check wait for the BRESUME); a client deadline still
  ends the wait as `QueueWaitExpired` (pinned both ways).
- **MEM-9 (heartbeats)** - a pause's cause, bytes and length go to the logs and /metrics:
  `saguaro_pause_seconds_total{cause}` and `saguaro_paused_bytes{cause}` (pinned, additive).
- **OBS-1 (the web UI stays clean)** - no web/Monitor file touched; the new facts go to the logs and
  /metrics/prometheus only.

## GPU work left for the manager

None owed by this job - it is pure Python driver code, tested CPU-only against fake engines. No engine
binary, no CUDA/HIP test, no nvidia-smi was run or built. (The engine side that prints BPAUSE/BRESUME/BWAIT
is p3-pause-engine, wave D; its card tests are that job's.)

## Open questions

1. **@rule tags / spec.lock.** LIFE-8, LIFE-9 and SCHED-11 are still `pending: P3` in spec.lock, and
   `tools/spec/trace.py` fails a pending rule whose tests carry `@rule` tags - so this job adds no tags.
   `p3-l1-scenarios` (wave F) lands the tags with the lock lines when the whole of P3 is in, as its brief
   says. Flagging it so the manager does not read the absence of tags as an omission.
2. **A pause that ends without a BRESUME counts no seconds.** If a paused slot is stopped (cancel -> BSTOP
   -> BDONE) before it resumes, `pause_seconds_total` does not book the elapsed pause (only a BRESUME's
   `paused_ms` does). That keeps the figure to the engine's own measurement; if the manager wants server-side
   lengths for interrupted pauses too, it is a small addition to the BDONE handler.
3. **The engine must print these lines through the protocol writer.** When p3-pause-engine lands, its
   BPAUSE/BRESUME/BWAIT must go through `strata::platform::protocol_printf` (the stdout swap), never
   `printf` to stdout - the driver reads them off the same pipe as BT/BDONE. Noted for that job's brief.