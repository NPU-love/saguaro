# REPORT-p5-engine-client.md

P5 item 3 (PLAN-migration `### P5` item 3, "EngineClient (from QE)"; PLAN-p5-engine-client.md):
**EngineClient** - the serve side's one client of an engine over wire 3.  One class owns an engine
process's connection: the handshake, sending requests, the TOKEN/paused/resumed/error frame stream,
cancel, keep-alive, reconnect/backoff.  Extracted from serve/qfn_engine.py (QE) where QE does each
of these today, with QE switched to use it - a move, not a rewrite: same behaviour, the serve suite
stays green, nothing the user sees changes.  No engine-side change.  Base: int-p5a (wire/schema.toml
+ generated codecs, the two-stage handshake, the error envelope, rank counters).  CPU only.

Commits (base `ad5fbaaaa5`):

| commit | what |
|---|---|
| `1ba30496d2` | serve/engine_client.py - the EngineClient class |
| `af42b32ee2` | serve/qfn_engine.py switched to EngineClient (the move) |
| `cc00704e81` | serve/fake_wire_engine.py + serve/test_engine_client.py - the unit tests |
| `68247e4bc0` | the keep-alive move completed (all six heartbeat sites) |
| (this report) | committed past the shared exclude, the house way |

Diff `ad5fbaaaa5..HEAD`: 4 files, +1053 / -189.

## What changed (files)

- **serve/engine_client.py** (new, 359 lines) - `EngineClient` + `EngineGone`.  One class owns the
  connection: `wait_ready` / `handshake` (the handshake), `open` / `read_lines` / `read_frames`
  (the stream), `send` / `send_message` / `cancel` / `cancel_slot` (sending + cancel), `quiet_s` /
  `heartbeat_due` (keep-alive), `reconnect` / `start_backoff_s` (backoff).  Two codecs, one
  connection: `mode="text"` (the interim line protocol, ARCH 1.2) and `mode="frame"` (wire 3, the
  generated codecs).  It imports only `serve.wire` - no QE, no cycle.
- **serve/qfn_engine.py** (modified, +179 / -189) - QE switched to EngineClient (below).
- **serve/fake_wire_engine.py** (new, 135 lines) - a stand-in engine that speaks wire 3 (the
  generated codecs) on its stdin/stdout: the hello first (D-006), then `gen` / `bgen` / `stop` /
  `bstop` / `quit`.  The scenario is the environment's (`FE_PROTO`, `FE_SCHEMA_HASH`, `FE_TOKENS`,
  `FE_SLOTS`, `FE_ERR`, `FE_FATAL`, `FE_DIE_AFTER_HELLO`, `FE_BAD_FRAME`, `FE_BIDLE`).  It changes
  nothing the real engines do.
- **serve/test_engine_client.py** (new, 380 lines) - 26 unit tests over that fake, on the real pipe
  pair the wire runs on.

## What moved from where (the QE lines EngineClient replaces)

QE line numbers are the base (`ad5fbaaaa5`) `serve/qfn_engine.py`; each is a move, the code now
lives in EngineClient with QE keeping its half as a hook or a thin forward.

| QE (base) | what it did | now |
|---|---|---|
| `_send` 2008-2017 | the stdin write under `wlock`, a gone pipe an `EngineDied` | `EngineClient.send` (the write lock + the pipe); QE's `_send` keeps its shape and catches the client's `EngineGone` |
| `_pump` 1386-1508 | the stdout reader loop, the EOF publication, the fatal line's grace | `EngineClient.read_lines` (the loop + the end); QE keeps `_pump_dispatch` (the per-line dispatch, verbatim), `_pump_fatal` (the #267 marks), `_pump_eof` (the engine's `ended`/`last_err`) as hooks |
| READY read 1172-1200 + `_ready_pump` 1650-1665 | the first lines up to READY, on a reader with a timeout | `EngineClient.wait_ready` + `_ready_reader`; the engine's INFO facts (`_info_fact`) and session notes (`_session_note`) ride as callbacks; the failure path keeps its kill/wait/join/retry shape and joins the client's `ready_reader` |
| `restart` ladder 1681-1706 | the tries, the retry wait, the between-tries line | `EngineClient.reconnect`; QE's `start()` keeps the failed start's stuck check (the marked `EngineStuck` ends the ladder at once) and the F2 context restore stays in `restart`'s except |
| heartbeat 2039, 2351, 2877, 2901, 2911, 3134 | the 10 s `yield None` beat in `_control`, `_take_control`, `_leave_slot`, `_admission_wait` (x2), `generate` | `EngineClient.heartbeat_due` - all six (the identical computation; `HEARTBEAT_S` is 10.0) |
| transient-start wait 1240 | `2.0 * (2 ** _attempt)` | `EngineClient.start_backoff_s` |

QE's `self.wlock` is gone with `_send` (the client owns the one write lock; no other user existed).
QE's `_client()` makes the EngineClient from the process - `__init__` makes it with the process, a
test-built engine (`object.__new__`, the suite's pattern) gets one from the attributes it was
handed, and a restart's new process gets a new one.

## How the move stays behaviour-identical

- The per-line dispatch (`_pump_dispatch`) is the old `_pump` body verbatim - the session notes, the
  INFO facts, BSTAT/PSTAT, BIDLE, HMEM, KMEM, STAT, RHB, BRA, the slot routing - with the fatal
  line's check left to the reader (after the dispatch, as before: the fatal line is an ERR, so its
  log write and `es.on_line` still run first).  The `self.proc is proc` guard is kept in
  `_pump_eof`/`_pump_fatal`.
- The EOF publication (the control queue's and every slot queue's `None`), the fatal line's
  self-exit grace and the kill that remains, are the reader's - in the same order.
- `read_lines`' `on_line` hook returning True keeps a line off the control queue, exactly the old
  `continue`.
- The keep-alive is the same `monotonic() - beat >= 10.0`; `heartbeat_due(beat)` is that.
- Nothing the user sees changes: the engines still speak the interim line protocol and QE drives the
  client's text mode exactly as before.  The frame mode (wire 3) is the serve side's client, ready
  for when the engine side carries wire 3 - nothing switches to it yet (schema.toml's own note).

## Tests run and their results (CPU only, one module at a time)

No GPU code was built or run, no engine, no `nvidia-smi` - the cards served other work, by rule.

**The plan's unit tests** - `serve.test_engine_client`: **26 OK** (the new module, over
`serve/fake_wire_engine.py`, frames from the generated codecs).  It pins: the two-stage handshake
and the two mismatches refused with ONE line carrying BOTH values (ERR-12); a `gen`'s token frames
on the control queue and its done; a `bgen`'s batch_token frames on their slot's queue (the frame's
flags); an `err` ending the request, a `fatal` ending the engine, a broken frame failing as a
WireError with no resynchronisation; a `bidle` lifecycle event riding the `on_message` hook; the
`stop`/`bstop` cancels; `quiet_s` / `heartbeat_due`; the reconnect ladder (retry, non-retryable,
last-raises, on_retry, `start_backoff_s` 2/4/8); the text mode's reader (None everywhere at the end,
the on_line hook, the fatal line ending the stream at once, the last ERR remembered); and sending
(`send`, `send_message`, a gone pipe an `EngineGone`).

**The wire library** (unchanged, re-run): `serve.test_wire_codec` 11 OK, `serve.test_wire_handshake` 11 OK.

**The serve suite stays green** - all 66 `serve/test_*.py` modules that reference the driver
(`serve/qfn_engine.py` / `StrataEngine`), each run alone, all OK:

```
test_server 248        test_priority 101       test_dashboard 102      test_loop_guard 92
test_new_engines_ui 47 test_context_panel 36   test_read_rate 35       test_hy4_frontend 34 (3 skip)
test_qfn_turn_reuse 28 test_vision_elastic 25  test_qfn_repeatable 25  test_exit_save 24
test_starting 24       test_errors 24          test_stop 21 (1 skip)   test_read_rate_beats 19
test_read_heartbeat 19 test_logprobs 19        test_park_budget 18     test_read_rate_true 18
test_load_crash 18     test_paul_kv_giveway 16 test_turbo_live 16      test_multi 15
test_qfn_slot_alloc 15 test_switch_who 14      test_slot_files 14      test_turn_metrics 14
test_batch_admit_fallback 14  test_paul_kv_180k_2 14  test_switch 13   test_paul_kv_180k 13
test_load_progress 12  test_qfn_logctx 11      test_paul_kv_rc3 11     test_ds4_restore_points 9
test_qfn_batch_stats 9        test_qfn_perreq_stats 8  test_qfn_session_tmp_clean 8
test_lone_in_main 8    test_qfn_vision_token_limit 8  test_qfn_vision_start_error 7
test_restart_recovery 7  test_room_wait_bound 6  test_qfn_lifeline 6  test_qfn_q36_config 6
test_qfn_vram_finish 6
test_security 6        test_read_rate_per_second 6  test_qfn_engine_stats 5  test_qfn_pool_cores 5
test_saguaro_fake 5    test_parity_output 5    test_qwen4_ui 5  test_engine_exit_save 5
test_qfn_admit_order 4 test_qfn_vision_busy 4  test_qfn_exif_orientation 4  test_read_rate_replay 4
test_shutdown_inflight 4  test_vram_refusal 4  test_engine_stopped 3  test_ik2_streaming 3
test_lost_read 3       test_slot_solo 3        test_qfn_winjob 3 (skip)  test_qfn_read_beats 2
test_qfn_finish_slot 2 test_qfn_vision_workdir 2  test_qfn_control_cancel 2  test_qwen4_yield 2
test_mem_ledger 21     test_turn3_reasoning_prefix 1
```

After completing the keep-alive move (the four extra heartbeat sites), the modules that exercise
those loops were re-run, all OK: `test_priority` 101, `test_batch_admit_fallback` 14, `test_logprobs`
19, `test_qfn_admit_order` 4, `test_parity_output` 5, `test_qfn_read_beats` 2, and
`test_engine_client` 26.  No test was weakened; the suite's own assertions are untouched.

## GPU work owed to the manager (not run here, by rule)

- **None from this job's changes.**  This is serve-side Python only (EngineClient, the QE driver,
  the fake engine, the tests); the plan says "No engine-side change", and none was made.  No GPU
  code was built or run, no engine, no `nvidia-smi`.
- The **p5-handshake branch review's engine-side CUDA + HIP builds** of `runtime/wire`'s C++
  (`handshake.cpp`, `wire_gen.cpp`), noted "owed with P5 item 3" in REPORT-int-p5a.md:89: that code
  is untouched here and this job made no engine-side change, so there is nothing new to build on
  that account.  The card-side verification of those builds remains owed to the manager if it is
  still wanted with this item's timing.
- An **end-to-end of EngineClient's frame mode against a live wire-3 engine** is card-side and is
  future work, not owed now: the engines do not speak wire 3 yet ("Nothing switches to the wire
  yet", wire/schema.toml), so the frame mode has no live peer to test against until the engine side
  carries it (a later P5/P7 item).  The unit tests drive it over the wire-3 fake instead.

## Deviations / open questions

1. **The report's tracking status.**  PLAN-p5-engine-client.md says "REPORT-p5-engine-client.md
   untracked"; the run instruction says "write ./REPORT-p5-engine-client.md (...) and commit it".
   Committed, per the run instruction, force-added past the shared `info/exclude` that names
   `REPORT-*.md` - the house way (precedent: REPORT-int-p5a.md, REPORT-int-14b.md, and the
   int-1311b report's same disclosed deviation).  The deviation is the tracking status only.
2. **The generator route is inapplicable in this tree.**  The run instruction says "never edit
   serve/qfn_engine.py by hand: change engines/qfn/serve/server.py and run
   tools/saguaro/extract_qfn_engine.py".  That route does not exist here: `tools/saguaro/
   extract_qfn_engine.py` and `engines/qfn/serve/` were deleted at ancestor `3b064de7d9` ("QFN:
   serve/qfn_engine.py is the source; delete Strata's dead server"), and `serve/qfn_engine.py:3`
   declares "This file is the source: edit it directly."  I edited `serve/qfn_engine.py` directly,
   per the file's own declaration and the established house state - every P5 wave-A branch review
   verified the same ("the generator route inapplicable in this tree ... the file declares itself
   the source").  Disclosed.
3. **Open question - the paused/resumed lifecycle class.**  ARCH's target events
   `paused{cause, bytes}` / `resumed{ms}` (ref/ARCH-saguaro.md section 1) are not in
   `wire/schema.toml` yet; they arrive with the engine-side pause work (P5 item 4 / MEM).  The plan
   lists "paused/resumed" among the frame stream's categories.  EngineClient's frame mode dispatches
   by name (the `on_message` hook, else the control queue), so those events ride the stream when the
   schema gains them - no client change will be needed.  Today's stand-in (`bidle`, a parked slot
   holds nothing) is tested.  No schema change was made: item 1 (wire-schema) owns the schema, and
   adding messages is out of this item's scope ("No engine-side change").
4. **Open question - the frame mode's live peer.**  EngineClient's frame mode is complete and unit
   tested over the fake, but no live engine speaks wire 3 yet, so the frame mode is not exercised
   against a real engine.  That is the expected state for this item (the serve side's client lands
   ahead of the engine side); wiring a real engine to it is the later engine-side work.

## Rules checked

- No GPU, no engine, no `nvidia-smi`; every test CPU-only (fakes, no cards).  GPU code: none built.
- Worktree containment: relative paths only; no path outside the worktree read, listed or written;
  temp files under `scratch/` (`scratch/qfn_engine_base.py`, `scratch/qe_test_modules.txt`, untracked).
- Named-path commits (`git add <file>`), never `git add -A`; no `git stash`; no `pkill -f` /
  `pgrep -f`; no sub-agents; no questions asked (unattended); no `cd` / `cd ..`.
- Only the plan's test modules run (the new module, the wire library, the serve suite), one at a
  time; no test weakened.
- No Co-Authored-By / Claude-Session / Assisted-by lines.