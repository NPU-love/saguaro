# REPORT-paul-oom-followups (the three items paul-oom-140b6 left open, D-054)

Branch saguaro/q1-paul-oom-followups on saguaro/q1-paul-oom-140b6 (395aea08c): 1587b33c1 (item 1),
94dec3394 (item 2, dead - replaced by the review-fix commit, see Item 2), dd901e027 (item 3); FIX-REPORT.md maps
the review's findings to commits. CPU only: no engine run, no GPU binary. The changed TU
(engines/qfn/src/program/generate.cpp) compile-checked with nvcc 13.1 -arch=sm_75, rc 0 after each item
(the full link is the manager's card run).

## Item 1 - the mem.host_give kv_host_unpinned line says what the step does (1587b33c1)

The step's only effect is the host arena's pin pause: qsa_set_host_unpin -> host_arena().set_pin_paused
(layer.cpp:1412-1413), and pin_paused's one reader is the arena's registration
(runtime/mem/include/saguaro/mem/host_arena.hpp:539). With the arena off (the default - host_arena_on(),
layer.cpp:1312-1319: SAGUARO_KV_HOST_ARENA=1 or dedicated mode) the flag has no reader and the pool path
keeps registering new K/V host copies (layer.cpp:1409-1411: "the pool path's own registrations ... are
unchanged - their growth waits under pressure, never refuses"). The old line ("new K/V host copies stay
swappable (pageable, bounce-staged)") promised copies the pool path never makes - Paul's config.

Fix: the line now says what really happens per config (generate.cpp:25911-25929) - arena on: the old, true
note; arena off: "no-op: the host arena is off, new K/V host copies stay pinned (the pool path's growth
waits under pressure and never refuses - D-019's grow refusal)".

Why not make the step real on the pool path (the plan preferred that if small): the host copy is the
authoritative K/V for the cells past the VRAM ring and is read host->VRAM at read time; a registration-free
(pageable) copy can only be read through a bounce staging, the arena's bounce ring is the only implementation
of it (HostArena's bouncing()/bounce_ring_bytes() have no engine-side consumer), and the pool path's
grow-in-place registration is what D-019's arithmetic stands on. Wiring a staged read path into the pool path
is not small - the plan's fallback (print the truth) is what landed.

## Item 2 - the host clear's tier regrow is capped and off the serve thread (review M1; replaces 94dec3394)

94dec3394 relaxed park_tick's quiet guard so the tier could give "during a read". The review (M1) showed that
code unreachable: in_prompt_read / adm_active are written only by the serve thread, inside the read's own pump
(adm_read, the concurrent-read path, piped_decode), and park_tick runs only on the serve thread outside those
windows - the tick never runs mid-read. Its mechanism text here ("the reader thread sets in_prompt_read while
the serve thread beats park_tick") was wrong. The fix commit removes that gate (the old quiet guard is back,
allow_unpin=true as before) and fixes what really crossed the floor.

What crossed the floor (ref-b8/paul-b8-longctx-server.log, the beta.8 OOM at 438,752 tokens):
* During the reads the tier was empty: the ledger shows "the expert RAM tier 0.00" on every answer from
  04:28:01 to 04:31:33. The grows' "gave 0.00 GiB back (4.64 asked)" at 04:31:34 are right - nothing was left
  (the 4.56 GiB at 04:31:09 was the park pool's 4.59). A read-time give had nothing to give.
* Episode 1: the 04:31:39 pressure_host_exit (the monitor's clear) is drained by the next park_tick after the
  read, and foreign_host_tick's clear called hbroker->regrow(): Broker::regrow offers the tier all of
  MemAvailable, ExpertRamEvictable::offer -> take_back_round -> FileExpertSource::restore_resident re-reads the
  whole trimmed set synchronously on the serve thread, with no reserve, no guarantee cap and no stop. Log:
  "stall 11818 ms: park tick" ending 04:32:09.223 (began ~04:31:57.4, right after the read), the floor crossed
  inside it (mem.pressure_host_enter cause=floor, 1.92 GB available, 04:32:05.235), sched.resume (printed after
  regrow returns) at 04:32:09.186, then the next ticks give 3.6 GiB back and leave "0.88 of its 5.69 GiB" -
  the tier went 0.00 -> ~4.5 GiB inside that one stall.
* Episode 2 (the kill): pressure_host_exit at 04:32:40, the next tick after the refill (04:32:45) re-pins
  0.88 -> its 5.69 target into the 5.31 GiB the 04:32:12 ledger showed; floor at 04:32:48.258 (1.96 GB), the
  engine killed by 04:32:56 - no sched.resume line, no tick line, no first token: the serve thread was still
  inside restore_resident.
  (The "mid-read" look in run 3/b8 was the server's progress line "reading the prompt: N-4 of N tokens": the
  engine's read had ended; the tick runs between the read and the first token.)

Fix (generate.cpp, foreign_host_tick's clear): no hbroker->regrow(). The clear asks the tier's own background
take-back (take_back_request, the PLAN-repin-off-batch thread, 64 MiB steps, cancelled by any give) for one
round of host_grow::clear_take_back_bytes(SAGUARO_EXPERT_TIER_TAKE_GIB, live, target, available, need_left,
reserve) - the new pure helper in host_grow_room.hpp: at most one round toward the target, cut by round 2's
take_back_cap (never into D-019's reserve nor the K/V's room to the guaranteed context). It sets gb_last_take
so park_tick's calm branch (same cap, rate-limited) takes the rest. Skipped after a swap-out storm, as before
(rocm-pressure-swap). On Paul's numbers the cap leaves the tier nothing (5.31 + 0.88 GiB < 8.79 GiB K/V room
to 449,955 cells + 4 GiB reserve): the tier stays trimmed, experts read from the files - D-054's slow path,
not the OOM (decode was 100 % VRAM hits on Paul anyway). On a roomy box it regrows in 4 GiB rounds.

Not changed: the grow's own give-way (host_make_room -> host_relief, the read's thread) stays the only
read-time lever, which is right - the tick cannot run there and the tier is empty by then on Paul.

Tests: host_grow_room_test (52 checks, +14) drives a fake tier + fake MemAvailable through both b8 episodes:
the old regrow ends at 0.27 / 0.50 GiB free (under the 2.5 GiB floor), clear_take_back_bytes asks 0 on Paul
and 4 GiB rounds up to the target on a 96 GiB box, every landed round leaving reserve + K/V room.
serve/test_paul_kv_180k_2.py's item 2 pin now checks hbroker->regrow() is gone, the capped background ask,
the restored quiet guard, and that read_live / "mid-read under the host reserve" are gone.

## Item 3 - the ledger's "other" is named and counted (dd901e027)

Run 3 (ref/paul-run3-server.log, 127 ledger lines): "other" grew 2.57 -> 5.63 GiB over the first conversation
(306 -> 195,963 tokens, ~15 KiB a token average), stepwise (+0.19-0.25 GiB every other turn). The holders:

* Turn-save staging (the growth's bulk): the session folder's write-behind queue holds the captured
  SessionLogTurn images - turn_capture (generate.cpp:14504-14537: session_log_capture, then
  sdir->write_turn queues at session_dir.cpp:613, the writing one counted at :682; SessionDir::pending_bytes()
  at session_dir.cpp:1343-1350 is the folder's own count). A whole capture holds the conversation's whole K/V
  once more (session_log_capture's from=0 tail, session_log.cpp:538-548) plus the running state (~240 MB a
  turn rewrites, session_log.hpp:27-29), queued for the write-behind delay (~100 s in run 3). The
  whole/delta cadence matches the stepwise growth: whole captures land every other turn (306, 8133, 23811,
  39430, 55065, 70692, 86337 tokens - log:252,265,329,373,478,523,607), the deltas drop as "went-on"
  (15966, 31610, 47238, ...). TurnHold::adopt_cap (generate.cpp:14246, set at 14526) holds the last whole
  capture too, but a continuing request's begin() clears it (14255) before the answer-done ledger line, so
  pending_bytes is the live measure at ledger time. (pending_bytes also counts the folder's other queued
  writes - spill jobs; run 3 had none.)
* The PLE row cache (secondary): the resident rows in Direct mode - ple_table.row_cache_rows() *
  row_bytes() (engines/qfn/src/kernels/ngram.cpp:479-482, 490). Grew from 0.07 GiB at load to ~11.5M rows (~0.77 GiB), gave
  784.86 MiB back at 01:03:20 (log:371).

Fix - counted, not freed (the images are what the write-behind design holds until the writer lands them;
freeing them early would stall the save or force a whole recapture on the serve thread):

* Ledger (generate.cpp:17614-17631): two new columns, "the turn saves" (sdir->pending_bytes()) and "the PLE
  rows"; "other" is now what no holder explains.
* Host guarantee (generate.cpp:18057-18085): the per-cell image term counts TWO conversation images - the
  park pool's (round 2) and the turn save's whole capture (image = kv_host_one_conv + kv_host_one_conv) -
  and the line names both terms. Paul's numbers: per-cell 33.0 -> 43.3 KiB (copy 22.7 + two images of
  10.3), so the logs' room (14.16 GiB, 449,955 x 33.0 KiB on b8's load line) holds ~343K cells (run 3's
  450,812 -> ~343K likewise; host_grow_room_test's own figure set gives 434,697 -> ~326K), of the configured
  1,048,576 - the load WARNING then names it (CTX-3: decided at setup, never mid-conversation). All <= the
  438,752 b8 reached before the kill. The running state beside each capture is not per-cell: it rides the D-019 reserve.
  host_grow_room.hpp's `image` comment records the two-image caller; the arithmetic is unchanged.

Disclosed: the 2.57 GiB baseline at the first ledger (306 tokens, nothing queued) is engine-load RAM (host
pool metadata, session state, allocator residue) - no holder names it; the residual after the two named
columns is what the next card run's "other" shows.

## Tests (CPU, one at a time)

* serve/test_paul_kv_180k_2.py: 16 checks OK (base 14 + the item 2 pin, rewritten by the review fix, + the
  item 3 pin); serve/test_paul_kv_giveway.py: 16 checks OK.
* host_grow_room_test: 52 checks passed (38 + the item 2 episodes); kv_ctx_guarantee_test: 23 checks OK;
  giveback_policy_test: 38 checks.
* engines/qfn CPU build (Ninja, -DSAGUARO_BUILD_CONVERSATION_TESTS=ON, scratch/build-cpu): 291 targets,
  ctest 89/89 passed.
* generate.cpp: nvcc 13.1 -arch=sm_75 -c, rc 0 (review fix too); g++ -std=c++20 -fsyntax-only over the
  fake CUDA headers, rc 0.

## Card checks left to the manager (GPU - not run here)

* The full CUDA link of the strata target (ninja) and the HIP/Mac build check (the changes are
  platform-generic C++ in generate.cpp plus one comment in host_grow_room.hpp).
* Paul gate long-ctx, run 3's config: the ledger's new columns ("turn saves", "PLE rows") against the
  "other" residual - the item 3 split confirmed or corrected (expect "other" not to reach zero); item 2:
  after each pressure_host_exit no "stall N ms: park tick" of seconds, no tier re-pin into the floor (no
  pressure_host_enter cause=floor right after a sched.resume), sched.resume printed promptly, the ledger's
  tier column staying at what the cap allows (0 on Paul past the K/V's room, file-read experts); the host
  guarantee line's two-image term (per-cell
  ~43.3 KiB, H ~331,000, the WARNING naming lower --max-context); the kv_host_unpinned no-op line under
  pressure (arena off); no "killed process" in dmesg; decode speed vs run 3.
* NOT here (per the plan): the planner's "1 x 1048576 guaranteed" disagreement - needs a D-entry from Ken.