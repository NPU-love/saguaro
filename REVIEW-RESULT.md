# REVIEW-RESULT - p3-line-protocol (git diff ec13d46d15..HEAD, reviewed 12-16)

VERDICT: MERGE-WITH-NITS

Reviewed `git diff ec13d46d15155dadac13b73e718f3690a7d214e3..HEAD` (4 commits: 45466595c0, 450caad9ca,
4a316f57be, 0f621709b9) against PLAN-p3-line-protocol.md and REPORT-p3-line-protocol.md. No PLAN-UPDATE or RCA
files exist in the repo; the plan itself is the binding document. I re-ran every test module the report names
(CPU only, TMPDIR=scratch, one at a time): all 10 green, counts matching the report exactly.

## Plan conformance

| # | Plan item | Status |
|---|---|---|
| 1 | QE accepts BPAUSE/BRESUME/BWAIT wherever slot lines are read - SLOT_LINES, the pump's RHB/BRA block, `_control`, `_admission_wait`, `generate`; each a heartbeat (yield None) carrying its reason; the 10 s HTTP heartbeats carry the last reason; logs and /metrics get `saguaro_pause_seconds_total{cause}` / `saguaro_paused_bytes{cause}`; no Monitor page change | done (45466595c0) - verified at serve/qfn_engine.py:711-717 (SLOT_LINES/PAUSE_LINES), :1507-1521 (the pump records via `_pause_line`, :1918-1963), :2182-2183 (`_control`), :2455-2457 (`_take_control` heartbeat), :2784-2786 (`generate_batched`), :3052-3053 (`_admission_wait`), :3285-3292 (solo `generate`); serve/server.py:6787-6807 (the two metrics, additive); no web file in the diff. The "heartbeats carry the last reason" reading is noted at N3 below |
| 2 | A paused request never times out by itself (no server default deadline, SCHED-11); a client deadline still ends it as QueueWaitExpired | done (450caad9ca) - the batch BT/BDONE loop has no deadline of its own (serve/qfn_engine.py:2760-2767, comment); the solo silence allowance and the #1317 frozen-engine check wait for the BRESUME (serve/qfn_engine.py:3238-3241, :3285-3292); the client deadline is untouched (serve/qfn_engine.py:2416-2418); both directions pinned (serve/test_line_pause.py:360-403) |
| 3 | New serve/test_line_pause.py: the recorded session replayed through the driver with fake engines; stream continues, no token twice, slot reserved during the pause (Q8), reasons reach the heartbeat, cancel during a pause ends cleanly | done (4a316f57be) - 9 tests, all five promised assertions present (serve/test_line_pause.py:287-450); re-ran: 9 OK (17.98 s) |
| 4 | Run ONLY serve/test_line_pause.py and the QE tests that read slot lines (named in the report) | done - the report names nine modules (REPORT-p3-line-protocol.md:85-96); I re-ran all ten named modules one at a time: test_line_pause 9 OK, test_batch_admit_fallback 14 OK, test_qfn_read_beats 2 OK, test_qfn_batch_stats 9 OK, test_qfn_finish_slot 2 OK, test_qwen4_yield 2 OK, test_read_heartbeat 19 OK, test_room_wait_bound 6 OK, test_slot_solo 3 OK, test_turn_metrics 14 OK - every count matches the report |
| 5 | Don't touch engines/ or the web UI | done - the diff touches only serve/qfn_engine.py, serve/server.py, serve/test_line_pause.py and the report; no engines/, no web/ file |
| 6 | REPORT-p3-line-protocol.md with "Rules checked" (LIFE-8, LIFE-9 stream side, SCHED-11, MEM-9 heartbeats, ARCH 1.2) | done (0f621709b9) - the report's rules-checked section names all of them plus OBS-1 |

No required item is absent, and no test was changed from "answered" to "refused/fails" or weakened: the report's
table matches my re-run exactly, and the keeper tests (the #481 watchdog still ends a silent engine,
serve/test_line_pause.py:374-385; the client deadline still raises QueueWaitExpired, :387-403) pin that the
pause handling took nothing away.

## Findings

### Low

- **L1 - the solo `generate()` finally drain can wait untimed while paused.** BPAUSE sets `allow = 0.0`
  (serve/qfn_engine.py:3288); if the consumer leaves early during the pause (stop token / disconnect), the
  finally drain computes `left = None` and blocks on `self.lines.get(timeout=None)` until DONE/ERR/EOF
  (serve/qfn_engine.py:3316-3320) - the #481 comment right above (:3311-3313) says "never an untimed wait
  here". Reachable only when the engine ignores STOP while paused (the engine half is p3-pause-engine, wave
  D, not in this diff); the batch path, the main one, is unaffected. A bounded floor for the drain (keep the
  last allowance, or a SESSION_WAIT_MAX-style cap) would close it.
- **L2 - `generate_batched`'s pause-line branch does not check cancel** (serve/qfn_engine.py:2784-2786): a
  repeating BWAIT during a client cancel delays the BSTOP to the next BT or the 10 s queue Empty
  (:2762-2766), where cancel is sent. Worst case ~10 s of extra cancel latency against a paused slot - the
  same order as the pre-existing quiet-slot behaviour, and the cancel test passes (BSTOP seen, slot freed,
  serve/test_line_pause.py:405-431); the BT branch right above does check cancel (:2778-2783), so a cancel
  check here would make it symmetric.
- **L3 - "the 10 s HTTP heartbeats carry the last reason" is carried as state, not in the yielded value.**
  The plan's heartbeat mechanism is `yield None` (plan item 1), and the change keeps it: `last_pause` records
  the reason and the two heartbeat sites are commented as carrying it (serve/qfn_engine.py:2142-2143,
  :2455-2457), but the yielded value stays `None` and serve/server.py does not read `last_pause`. The reason
  is observable via the logs, /metrics and `last_pause`, and the replay test pins `last_pause`'s kind at each
  heartbeat (serve/test_line_pause.py:332-345) - a fair reading of the plan, noted so the manager can ask for
  the reason on the wire itself if that was the intent.
- **L4 - a BRESUME with no preceding BPAUSE books its seconds under cause "?"** (serve/qfn_engine.py:1950),
  and repeated BRESUMEs would double-count. The engine contract should never emit those; lenient parsing is
  the house pattern, so this is noted, not required.
- **L5 - the cause is interpolated into the Prometheus label without escaping `"` / `\`**
  (serve/server.py:6801, :6805). Causes are the fixed vocabulary (memory, game, vision, card_in_use,
  deadlock_break); a malformed engine line carrying a quote would produce an unparseable scrape line.

### Checked, no finding

- **Feature OFF is byte-identical.** The pump's new blocks fire only on the three prefixes
  (serve/qfn_engine.py:1507-1521); the BT/BDONE/BRA handlers only pop from empty dicts; solo `generate` is
  unchanged while `paused` stays False; `prometheus()` appends nothing when `pause_view()` reports no causes
  and nothing at all for an engine without `pause_view` (serve/server.py:6794-6795), and the existing rows
  are formatted by the unchanged join - pinned by serve/test_line_pause.py:448-450.
- **Locks / threads / stdout.** No new lock, no nested acquire: `_pause_line` runs only on the pump thread
  (called at serve/qfn_engine.py:1508, "the pump is the only writer"); `pause_view()` reads without a lock
  using EngineStats' retry pattern so a mid-copy BRESUME cannot raise into /metrics
  (serve/qfn_engine.py:1966-1980); the new logs are single `print(..., flush=True)` lines, the house pattern,
  so no interleaved halves.
- **Generated file.** serve/qfn_engine.py is the source, not a generated copy - its own header says "This
  file is the source: edit it directly" (serve/qfn_engine.py:2), no extract_qfn_engine.py exists anywhere in
  the repo, and the plan names serve/qfn_engine.py while forbidding engines/. The edit was made there
  directly, as the plan binds.
- **Tests really exercise the change.** The fake engines print the real lines through the real driver (QE's
  `Popen` redirected, serve/test_line_pause.py:256-272) in the batch (T/DONE/BADM + BT/BDONE), SAGUARO_SLOT_ADMIT
  (BQ/BWAIT/BRA/BT/BDONE), cancel (BSTOP) and solo (GEN) shapes; every assertion the plan lists is present
  and passed on my re-run.
- **Scope / secrets.** No path outside the repo (tests use `tempfile.TemporaryDirectory`, run under
  TMPDIR=scratch); no secrets or keys in the diff.
- **GPU.** Nothing GPU-related was run or built for this review; the report owes the manager no GPU test -
  the engine side that prints the lines is p3-pause-engine's, and its card tests belong to that job.

## Rules checked

Rules checked: ARCH 1.2, LIFE-8 (stream side), LIFE-9 (stream side), SCHED-11, MEM-9 (heartbeats), OBS-1.
(plans/arch-next/SPEC-saguaro.md is not in this worktree - no arch-next/ directory - so the rule ids were
checked as the plan and report name them: the pause is received as a heartbeat with cause/bytes logged, the
slot record survives the pause to its BDONE, the resume books the pause length, no server default deadline
while the client deadline stands, and the facts reach the logs and /metrics only.)