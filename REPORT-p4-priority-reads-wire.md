# REPORT — P4-wire: finish priority-aware prompt reads (F2 wired, F3 gated, G's label made true)

Base: `int-14f` @ `e4bfb933b6` (p4-priority-reads merged there). Branch `saguaro/q1-p4-priority-reads-wire`, 4 commits
(`b2b8731331` fixture, `e3c63e0ce5` step 1, `e954e3d3cb` step 2, `58016bba51` step 3). No GPU work, no path outside
the worktree, one commit per numbered step, CPU-only tests one suite at a time.

The re-review (`ref/REVIEW-RESULT.md`) left three findings on the merged P4: **F2** (HIGH — `SAGUARO_PRIORITY_READS`
changed no read scheduling; the headline behaviour was not wired), **F3** (MEDIUM — three behaviours were always on,
so OFF was not byte-identical to before P4), **G** (MEDIUM — the plan/CHANGELOG labelled step 1 gated, the code was
not). This branch closes all three.

## What changed

### Prep — the OFF transcript fixture — `b2b8731331`
`serve/fixtures/priority-reads-off-transcript.txt`: the engine's own request-log lines for the fixed
saguaro-fake scenario (a 4000-token normal read under way, a 3000-token high arriving 0.15 s into it, a 500-token
low after) with the flag **off**, recorded from the pre-wiring base via `scratch/record_off_transcript.py` (scratch,
not committed; verified deterministic over two runs). Three lines, no `YIELDED`, all on slot 0:

    BGEN 0 4000 reused=0
    BGEN 0 3000 reused=0
    BGEN 0 500 reused=0

Step 3's test re-runs the same scenario with the flag off and requires these exact lines — the byte-identical-OFF
proof for the engine's own output.

### Step 1 — the flag now schedules the driver's read queue — `e3c63e0ce5` (F2)
The read queue that decides *when a prompt read gets the control lines* lives in the driver, `serve/qfn_engine.py`
(`Service._take_control`'s wait queue + `_admit_next` + `ask()`'s give-way rule). That is where the flag is now
wired:

- `serve/qfn_engine.py:328` — `PRIO_LOW, PRIO_NORMAL, PRIO_HIGH = 0, 1, 2` (matching `serve/server.py`'s level
  constants); `:331` — the driver's `priority_reads_on()` (a live per-decision env read, the driver's copy of
  `serve/server.py:480`'s).
- `generate_batched` (`serve/qfn_engine.py:2707`) reads the request's resolved level off `sampling["_priority"]` —
  the value `Service.check_request` already stamps, and the chat routes' `req` *is* the sampling dict, so no server
  change was needed to get the level to the queue. Validated (int, not bool, 0..2, else `None`) and carried on all
  four `_take_control` call sites (`:2715`, `:2741`, `:2796`, `:2809`); wait entries gained the level as `e[5]`.
- `_admit_next` (`serve/qfn_engine.py:2634`): with the flag on **and** some waiter carrying a level, the highest
  level is admitted first — a high request's read goes before the normals and lows waiting behind it — FIFO inside
  one level. Rank ordering (SCHED-5) still takes precedence; new waiters only, as `SAGUARO_ADMIT_SHORT_FIRST`'s: a
  resumed read's place is the epoch's (`after_epoch`), and the level order never demotes a high read.
- `ask()` (`serve/qfn_engine.py:2840-2855`): with the flag on, a lower-priority read **in flight gives way** —
  `BYIELD` at its next chunk boundary, keeping what it read (the slot's hold; the resend continues there, nothing
  re-read) — when a high request waits for the lines (`_high_waiting`, `:2670`; room-elder hold-backs excluded, as
  #656's rule). A high read never gives way (the brief: never lowered or paused), so with the flag on #656's
  shorter-waiter rule stands for it no more either; normal vs low keeps today's rule. Off: #656 alone, as before.

Off (the default) every decision above is inert: the five existing saguaro-fake tests (incl. the #656 give-way),
`serve/test_qfn_admit_order` (4) and `serve/test_qfn_rank_sched` (32) pass unchanged.

### Step 2 — the three always-on pieces are gated; G's label is now true — `e954e3d3cb` (F3 + G)
With the flag unset, base→HEAD was still different in three places (the review's F3 list). All three are now behind
`priority_reads_on()`:

- **model-id suffix** — `serve/server.py:4750-4751` (`check_request`'s `apply_model_priority`) and `:10313-10314`
  (the POST handler's pre-match strip in the three chat routes) are gated. Off, a `"glm:high"` id reaches the
  matcher and the load-by-name switch **unstripped**, exactly as before P4 — no level read off it, no model-switch
  surprise.
- **`done:` line's `prio=` tag** — `serve/server.py:8330-8332`: off, the line is the base's (one `print` either
  way, so its stdout interleaving is unchanged).
- **`GET /metrics` `totals.by_priority`** — `serve/metrics.py:501-505`: off, `totals` carries no `by_priority` key
  at all (the buckets still fill internally — harmless, nothing reads them off).

The body's `priority` field, the `X-Saguaro-Priority` header, the per-key map and the config default are **R122,
not P4**, and stay ungated — they predate this feature. `priority_reads_on`'s docstring (`serve/server.py:480`)
records the new ship state; `CHANGELOG.md`'s step-2 and step-4 bullets and `docs/SETTINGS.md`'s
`SAGUARO_PRIORITY_READS` row (the hand-written table, line 286) say the same — G's doc-vs-code mismatch is gone in
both directions: the code now implements the gate the docs claim.

Tests for the gate: `serve/test_priority_reads.py` grew a `PrioReadsOn` mixin (`:45`) that turns the flag on for
the suffix/`Precedence` (`:112`), `MetricsSnapshot` (`:249`) and `HttpWiring` (`:265`) tests — the flag is read
live per decision, so no reload ordering is needed — plus new `PrioReadsOff` (`:312`: suffix left alone, body
priority still read, no `by_priority`) and `HttpWiringOff` (`:351`: unstripped id, no `prio=` tag, no `by_priority`
key — the byte-identical-OFF counterparts). 33 tests.

### Step 3 — the scheduling tests — `58016bba51`
`serve/test_saguaro_fake.py`: two helpers (`ask_first` — one request through the real driver returning its first
token's monotonic time, since what priority changes is *when* a read's first token lands, not the answer;
`log_lines` — the engine's own request-log lines) and three tests:

- `test_priority_on_a_high_read_goes_before_a_longer_normal_one` — the plan's spec: flag on, two requests, the
  high one's first token earlier. A 3000-token high arriving into a 4000-token normal read under way, chosen so
  #656's shorter-waiter rule stays quiet (the high prompt is not under half) — only the new level cuts. Asserts the
  high's first token lands first, the normal one shows a `YIELDED` part-way (`at > 0`, keeping what it read) and
  its resend continues at that spot (`reused=<at>`), nothing re-read.
- `test_priority_off_the_high_read_waits_its_turn` — the same two requests with the flag unset: the normal read
  runs on, its first token first, no `YIELDED` at all, both answers still right.
- `test_off_engine_lines_match_the_recorded_transcript` — re-runs the recorded scenario (plus the 500-token low
  after) with the flag off and requires the engine's lines byte-for-byte equal to
  `serve/fixtures/priority-reads-off-transcript.txt`.

`SAGUARO_PRIORITY_READS` joined the suite's `KNOBS` so every test's env save/restore covers it.

## Scope decision: driver-side wiring now, engine-internal gap scheduling stays owed

The brief's behaviour has two halves. **(a) Queue level** — a high request's read goes first; a lower-priority read
in flight is paused, keeping what it read, when a high arrives. That is what step 1 wires, in the driver
(`serve/qfn_engine.py`), where the reads are actually scheduled on the serve side; it is observable end to end
through the existing BGEN/BYIELD protocol with no wire-format change. **(b) Gap scheduling** — while a high
decodes or reads, a lower-priority read runs only in gaps (smaller chunk + decode share, `priority_reads.hpp`'s
pure `decide()`), paused reads keep their place, and the engine's log lines are tagged per level. That half needs
(a) the `decide()` call site in the 26 913-line `engines/qfn/src/program/generate.cpp` live read loop, and (b) a
per-request level field on BGEN — a wire-protocol change whose parse side cannot be verified without a real engine.
Neither can be built or run in this worktree (no HIP/CUDA toolchain; no GPU work allowed), and blind-wiring a
wire-format change against an unverifiable parser is worse than the honest deferral the review accepted for (b)
(`ref/REVIEW-RESULT.md` F2). So (a) ships here — fully tested — and (b) stays the card-box follow-up
(`ref/REPORT-p4-priority-reads.md`'s "Left for the manager" items 2-4, now with the queue half done). The plan's
test spec ("ON reorders reads by priority on saguaro-fake, the high one's first token earlier") is exactly (a).

**Stale run-brief instruction, noted per the standing rule:** the brief says "never edit `serve/qfn_engine.py` by
hand: change `engines/qfn/serve/server.py` and run `tools/saguaro/extract_qfn_engine.py`". Neither path exists in
this tree — commit `3b064de7d9` ("QFN: serve/qfn_engine.py is the source; delete Strata's dead server") made
`serve/qfn_engine.py` the source; the file's own header says "This file is the source: edit it directly." Direct
edits to `serve/qfn_engine.py` are therefore the correct (only) path here, as in the int-14f record.

## Files

- `serve/qfn_engine.py` (step 1 — the wiring; the source of truth, edited directly)
- `serve/server.py` (step 2 — the two suffix call sites, the `done:` tag; docstring)
- `serve/metrics.py` (step 2 — the `by_priority` key)
- `serve/test_priority_reads.py` (step 2 — `PrioReadsOn` mixin, `PrioReadsOff`, `HttpWiringOff`; 33 tests)
- `serve/test_saguaro_fake.py` (step 3 — `ask_first`, `log_lines`, three tests; 8 tests)
- `serve/fixtures/priority-reads-off-transcript.txt` (prep — the OFF transcript)
- `config/env_reads_allow.txt` (steps 1-2 — pairs for `serve/qfn_engine.py` and
  `serve/test_priority_reads.py`, regenerated with `tools/check_env_ban.py --write`)
- `CHANGELOG.md`, `docs/SETTINGS.md` (step 2 — the docs now match the code, G)
- this report

One correction to a step-3 commit message's parenthetical: it says the test file's read of the setting "is
allowlisted" — it is not, and need not be. `tools/check_env_ban.py` counts literal `.get("SAGUARO_…")`-style
reads; `serve/test_saguaro_fake.py` only assigns, pops and saves/restores through a dynamic key loop, so no
allowlist entry is owed for it (unlike `serve/test_priority_reads.py`, which has a literal `.get` and is listed).
The lint re-run after step 3 confirms: rc 0, "3148 reads, all in the allowlist (2290 pairs)".

## Tests run (CPU only, one suite at a time, `/opt/llm/saguaro/.venv/bin/python -m unittest`)

- `serve.test_qfn_admit_order` → **4 OK** (the admission order the level ordering plugs into)
- `serve.test_qfn_rank_sched` → **32 OK** (rank ordering still takes precedence; wait-entry shapes compatible)
- `serve.test_saguaro_fake` → **8 OK** (the five base tests unchanged and passing, incl. the #656 give-way; the
  three new ones also verified individually)
- `serve.test_priority_reads` → **33 OK** (suffix/precedence, metrics snapshot, HTTP wiring — on and off)
- `serve.test_priority` → **101 OK** (the canonical R122 suite; one pre-existing flake —
  `ServicePreempts.test_a_cancel_while_paused_leaves_the_line` failed the first full run and passes alone, with
  its class, and on re-run: a timing window on `svc.fifo.locked()` on a path `ask()` bypasses — it calls `svc.run`
  with sampling directly, never `check_request` — unrelated to these changes)
- `tools.test_check_env_ban` → **11 OK**; `tools.test_cfg7_completeness` → **15 OK**
- `tools/check_env_ban.py` lint → **rc 0** (re-run after step 3, see the correction above)
- `py_compile` clean on every edited file.

**Not run here** (no GPU / no toolchain — the manager's, listed in `ref/REPORT-p4-priority-reads.md`): the C++
suite incl. `priority_reads_test`, and any engine build. `serve/test_turn_metrics.py` was checked and does not
touch the gated `metrics()` path (turn records, not `totals.by_priority`).

## The card check owed: ON vs OFF TTFT of a high-priority request behind a long read

The plan requires this report to carry the owed card check. It needs a built engine, so it is written here as a
runnable procedure with pass criteria:

**Setup.** The box's normal build, model loaded, server up; `SAGUARO_ADMIT_SHORT_FIRST` and ranks at defaults (the
check is about levels, not those rules). Both runs send the same two requests at the same spacing: **A** = a long
prompt (~4000 tokens) at normal priority, started first; **B** = a ~3000-token prompt at `high`, sent ~0.15 s
after A's read is under way (server log shows A's `BGEN` line). Use the **body's `"priority": "high"`** for B in
*both* runs — not a `":high"` model-id suffix: with the flag off the suffix is no longer stripped (step 2, F3), so
an OFF run with a suffixed id would test the model-switch path instead. Measure B's time-to-first-token
client-side (the `done:` line's read/queue times are the cross-check).

**Run OFF** (`SAGUARO_PRIORITY_READS` unset): expect B to queue behind A's read —
TTFT_high(OFF) ≈ A's remaining read + B's own read — and no `YIELDED` line in the engine log.

**Run ON** (`SAGUARO_PRIORITY_READS=1`): expect A to give way at its next chunk boundary (engine log
`YIELDED … reused=<at>`), B's read admitted first, and TTFT_high(ON) ≈ B's own read — materially shorter. A must
complete with its resend continuing at `<at>` (nothing re-read) and its own TTFT grown by the pause.

**Pass:** TTFT_high(ON) < TTFT_high(OFF) by roughly A's remaining read time; both answers correct; the OFF run's
engine lines show no yield; with ON, nothing re-reads. **Caveat for reading the numbers:** ON behaviour today is
the queue level only (a) — gap-chunk scaling (b) is not wired, so a decoding high does not slow lower reads'
chunks on the box yet; this check verifies queue priority, not gap scheduling.

## Known limitations

1. **Level ordering is new-waiters-only** (mirroring `SAGUARO_ADMIT_SHORT_FIRST`): a resumed read's place is the
   epoch's (`after_epoch`), so a high arriving after a yield-resume cycle does not jump the resumed read. Stated
   in `_admit_next`'s docstring; changing it would re-order reads mid-flight, a bigger behaviour change than the
   brief asks for.
2. **The read queue sees the request's level, not a conversation override**: review nit N1's divergence applies
   here too — `stat.fifo_prio` (the Monitor conversation-priority path, `serve/server.py:7240-7242`) moves after
   `req["_priority"]` is stamped, so a conversation-priority request's read is queued at the request's level. The
   bucket and the read queue agree with each other (both the request's level), and the 8-agent agent/model-id path
   is unaffected. Feeding `fifo_prio` into the queue level is a follow-up if the owner wants Monitor priorities to
   steer reads.
3. **Engine-internal gap scheduling (b) is still owed** — `decide()`'s call site, the BGEN level field, tagged
   engine log lines (the prior report's items 2-4). Until then `by_priority`'s read tok/s measures queue-scheduled
   reads, not gap-scaled ones.

## Open questions

1. Card-box follow-up timing for (b): the decision unit is CPU-tested and waiting; it needs a build-and-run box
   and the BGEN wire change (a Python+C++ pair, unverifiable without the engine).
2. Is the queue-level half (a) enough for the owner's 8-agent run, or do the night's numbers need (b) before they
   mean anything? (Prior report's Q6, narrowed: the `prio=`/`by_priority` split now reflects real queue
   scheduling.)
3. The flaky `ServicePreempts.test_a_cancel_while_paused_leaves_the_line` (pre-existing, timing on
   `svc.fifo.locked()`): worth a deterministic rework at some point; untouched here.