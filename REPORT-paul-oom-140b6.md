# REPORT-paul-oom-140b6 (written by the manager from the Opus hand-back; the harness refused its write)

Branch saguaro/q1-paul-oom-140b6 on v1.4.0-beta.7: de0c8207d, d4f2180ed, e10bcb446. CPU tests + CUDA compile of the
changed files; no engine run.

Cause (beta.7 file:line): (1) generate.cpp:11984-12003 registered max(gib*0.5, ...) = 4.0 of Paul's 8 GiB tier for the
GPU regardless of K/V growth; only 1.69 GiB could ever give way. (2) The K/V grow's relieve_ram (expert_source.cpp:3559,
allow_unpin=false) skips registered slots -> "gave 0.00 GiB back" 272/342; the take-back re-pinned the 1.69. (3)
layer.cpp:1262 host_make_room returns void, the grow pins anyway; Linux lets pins succeed until the OOM killer acts. (4)
kv_host_unpinned only pauses the arena, which Paul does not run. (5) The park pool (up to 8 GiB) and the stdin pre-read
(5.99 GB of a conversation slot 0 already held) took RAM no grow counted. (6) The guarantee lines count no RAM term
(card line 612,866; true host bound ~463K).

Fix: new host_grow_room.hpp (one reserve, D-019 max(4 GiB, 10%)); host_make_room -> bool refuses before the OOM killer
and the existing refused-pin path parks/drops, then the request ends only if nothing is left (D-053/D-054); the
registered share sized beside K/V growth (0 on Paul - CPU-copied, slower, logged); SAGUARO_PARTIAL_PIN_GIB=0 means 0;
grow relief trims the park pool first; a "host RAM: the guaranteed context is H" load line and card lines print
min(card, H); the stdin pre-read skips a conversation a slot holds.
Open: kv_host_unpinned message on arena-off configs; the pressure tick cannot give the tier back during a prompt read;
the planner's "1 x 1048576 guaranteed" disagrees with the host line (planner change + a D-entry).

Tests: host_grow_room_test 22 checks; kv_ctx_guarantee_test 23; serve test_server 253 (new
test_paul_zero_give_refuses_before_the_oom_killer), test_paul_kv_giveway 16, test_paul_kv_180k 18, _2 14.
Card check: Paul gate long-ctx on the same config; registers 0.00 of 8.0 GiB; host guarantee line; min(card,H) target;
no "killed process" in dmesg; record speed vs beta.6.

## Round 2 (Opus, from the hand-back; manager-written)
Run 2 on Paul: no OOM kill, but refused at 368,175 cells vs H = 652,338. Log accounting: the tier was EMPTY at 23:59 (so
0.00 gives were right); faults: (1) the take-back refilled the tier 13x into RAM the K/V needed (tier_take_back_bytes,
ram_giveback_policy.hpp:71, ignores future K/V growth; single rounds re-read 14-16 GiB); (2) the park pool's "gives" freed
no RAM (available did not rise) but counted toward the ask, so the tier was asked for nothing; (3) ~34 KiB/cell of
non-K/V growth; the park pool holds one image of the live conversation per turn (10-11 KiB/token); ~6.2 GiB still unnamed.
Commits d6ab183ee (arithmetic + test), f66976523 (big buffer blocks via mmap/munmap; park_pool_rss_test), 25f808d09
(measured gives; guarantee counts one conversation image per cell -> ~434,697 on Paul, host now binds; take-back capped by
the K/V need at the printed guarantee; a "host RAM ledger" line after every answer with an "other" column).
Tests: host_grow_room_test 38 checks, park_pool_rss_test, the conversation ctests, serve 301 OK; full CUDA link OK.
Card check: Paul long-ctx; host line ~43xxxx incl. "one turn's host image" and CUDA0 equals it; PASS, no refusals/OOM;
pool gives "(X GiB of RAM came back)"; no take-back while growing below the guarantee; ledger "other" column; decode speed.
