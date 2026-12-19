# REPORT-paul-oom-followups (the three items paul-oom-140b6 left open, D-054)

Branch saguaro/q1-paul-oom-followups on saguaro/q1-paul-oom-140b6 (395aea08c): 1587b33c1 (item 1),
94dec3394 (item 2), dd901e027 (item 3). CPU only: no engine run, no GPU binary. The changed TU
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

## Item 2 - the tick gives the tier during a read under the D-019 reserve (94dec3394)

park_tick's expert RAM tier give required a quiet engine (!in_prompt_read && !adm_active among the guards,
old generate.cpp:26103-26104). Paul's run 3 crossed the floor mid-read: the 43 s scheduler pause
(sched.resume paused_ms=43131, ref/paul-run3-server.log:277) spanned the 31,563-token admission read (the
reader thread sets in_prompt_read while the serve thread beats park_tick), where the grow's own give-way
(host_make_room -> host_relief, layer.cpp:1270-1301) was the only one that could move and the tick stood
silent.

Fix (generate.cpp:26121-26133): the gate reads (!read_live || under_reserve) - the quiet rule stands, but
during a read (or admission) with the host under D-019's reserve (the tick's own RAM sample: available <
host_grow::reserve_bytes(limit), max(4 GiB, 10 %)) the tier gives too - consistent with the grow path. The
read-time form never unpins the registration (allow_unpin=false: the read may be mid-DMA on the device
alias - the same limit the grow's give works under, relieve_ram -> relieve_ram_floor(bytes, 0, nullptr,
false), expert_source.cpp:3559-3560); the quiet form is unchanged (allow_unpin=true). The other quiet guards
(conc_serving, share_live, cy_held_n, pipe_inflight) and the (pressed || hard) + gb_fake asks stand. The
give's line appends ", mid-read under the host reserve" when it ran so (generate.cpp:26156).

Disclosed: the grow's own ask level is max(SAGUARO_HOST_GROW_RESERVE_MIB, 10 GiB default, D-019)
(layer.cpp:1271-1282) - wider than the tick's new read-time gate (D-019 alone, the plan's words): during a
read the grow still gives above the reserve line, and the tick's read-time give is the backstop for when the
host is truly short.

Test: serve/test_paul_kv_180k_2.py EngineSourcePins.test_the_tier_gives_during_a_read_only_under_the_reserve
pins the gate, the reserve reading, the no-unpin give and the line (module 16 checks OK).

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
  row_bytes() (ngram.cpp:479-482, 490). Grew from 0.07 GiB at load to ~11.5M rows (~0.77 GiB), gave
  784.86 MiB back at 01:03:20 (log:371).

Fix - counted, not freed (the images are what the write-behind design holds until the writer lands them;
freeing them early would stall the save or force a whole recapture on the serve thread):

* Ledger (generate.cpp:17614-17631): two new columns, "the turn saves" (sdir->pending_bytes()) and "the PLE
  rows"; "other" is now what no holder explains.
* Host guarantee (generate.cpp:18057-18085): the per-cell image term counts TWO conversation images - the
  park pool's (round 2) and the turn save's whole capture (image = kv_host_one_conv + kv_host_one_conv) -
  and the line names both terms. Paul's numbers: per-cell 33.0 -> 43.3 KiB, the guaranteed context
  ~434,697 -> ~331,000 of the configured 450,812 - the load WARNING then names it (CTX-3: decided at setup,
  never mid-conversation). The running state beside each capture is not per-cell: it rides the D-019 reserve.
  host_grow_room.hpp's `image` comment records the two-image caller; the arithmetic is unchanged.

Disclosed: the 2.57 GiB baseline at the first ledger (306 tokens, nothing queued) is engine-load RAM (host
pool metadata, session state, allocator residue) - no holder names it; the residual after the two named
columns is what the next card run's "other" shows.

## Tests (CPU, one at a time)

* serve/test_paul_kv_180k_2.py: 16 checks OK (base 14 + the item 2 and item 3 pins).
* serve/test_paul_kv_giveway.py: 16 checks OK (the guarantee line's pins unchanged).
* host_grow_room_test: 38 checks passed; kv_ctx_guarantee_test: 23 checks OK.
* generate.cpp: nvcc 13.1 -arch=sm_75 compile, rc 0 after each item (the #611-D warnings pre-existing).

## Card checks left to the manager (GPU - not run here)

* The full CUDA link of the strata target (ninja) and the HIP/Mac build check (the changes are
  platform-generic C++ in generate.cpp plus one comment in host_grow_room.hpp).
* Paul gate long-ctx, run 3's config: the ledger's new columns ("turn saves", "PLE rows") against the
  "other" residual - the item 3 split confirmed or corrected; the tier give's "mid-read under the host
  reserve" line when a read runs under the reserve; the host guarantee line's two-image term (per-cell
  ~43.3 KiB, H ~331,000, the WARNING naming lower --max-context); the kv_host_unpinned no-op line under
  pressure (arena off); no "killed process" in dmesg; decode speed vs run 3.
* NOT here (per the plan): the planner's "1 x 1048576 guaranteed" disagreement - needs a D-entry from Ken.