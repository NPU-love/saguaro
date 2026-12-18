# REPORT-layer-pause-reuse-zero (written by the manager from the Opus agent's hand-back, 12-18; the harness blocked its own write)

## Cause - not a P3/1.4 regression: the same code is in v1.3.10 and v1.3.11
- The cut read went through the slot-admit path (`adm_read`, generate.cpp), the `--batch` default since a84985b2bc (v1.3.6).
  engine-1.4.log: "slot 0: its admission was cancelled during the read (10017 ms)" with no "(keeps N)"; the resumed request
  went to slot 4 with 0 reused.
- generate.cpp:23086 (v1.3.11 :22693) wires BSTOP (`adm_bstop` :21813 / :21385) to `sp.should_stop`; prefill.cpp:3696
  (v1.3.11 :3729) ends the run "cancelled" and returns false WITHOUT the stop position (the give-way hook at :3700 / :3733
  stops at the same chunk boundary and does report it).
- The G10 cancel branch (870dc9960f), generate.cpp:23264-23323 (v1.3.11 :22902-22964), can only restore the deepest
  checkpoint <= j.at (:23285 / :22924); j.at is the run's start (0); no message checkpoint (prefix < 8192 floor), the turn
  checkpoint is past the cut, grid checkpoints off -> kept 0, slot ended, read restarts from 0. Breaks SPEC LIFE-5.
- Second hole: a BSTOP arriving after the last chunk launched is lost (no stop check after the read): the slot is admitted
  (BRA 1) and decodes for a request that is gone while the resumed request reads from 0 elsewhere (G4 run 1 engine.log).

## Fix - a44957dcd5
- New include/strata/program/read_stop.hpp: at_chunk, before_run, run_end, end_of, kept.
- adm_read: should_stop unset; stop_at_chunk fires on a stop or a give-way, so the stopped run reports its position (j.at
  exact); no further run (message ckpt -> turn ckpt -> end) starts once a stop is in; one last adm_lines() after the reader
  joins catches a late BSTOP. A stopped read keeps j.at and answers `BRA <b> 0 cancel kept=<j.at>` via one shared
  keep_where_stopped lambda (covers a chunk-end stop and a read that finished before the stop landed - no longer admitted).
  The old cancel branch is reached only by a run that FAILED with a stop pending. Server unchanged (already books kept=).
  SAGUARO_SLOT_ADMIT_MULTI path untouched (already kept what it read).
- New log line: "its read was stopped at <j.at> of <n> tokens (... ms read) (keeps <j.at> read: G10)".

## Tests
- read_stop_test (new): 37 checks, 0 bad - the 12-18 shape (48,061 tokens, 4,096 chunks, stop at 28,672: old wiring keeps 0,
  fix keeps 28,672, the resume reads 19,388), a stop at every chunk end, around a message checkpoint, after the last chunk
  (keeps 48,060), a read cut twice (every token read once), refusals (pictures, tainted slots, never the last token).
- layer_pause_test: 60 checks, 0 bad. generate.cpp.o compiles rc 0, 0 warnings (nvcc 13.1, sm_75, Ninja; the known
  tq.cuh duplicate-output Ninja bug patched by hand in build-check/ - fixed separately by 228ea5398f).
- Not run: serve suites (no serve change), a full build/ctest, anything on a GPU.

## layer_pause.sh - 14605633b4
- Prompt sized with the server's tokenizer (POST /api/tokens) to within 2 % of TOKENS; NTOK replaces the estimate.
- Cuts drawn only inside the read (NTOK/4 .. min(3/4 NTOK, NTOK - 2 CHUNK)), sorted; a last-chunk cut fails as test timing.
- REQUIRE_LAYER (default 1); REQUIRE_LAYER=0 checks M > 0, the legs sum to the prompt, the answer matches uninterrupted.
- The between-layers pause (P125j) has NEVER passed on record and cannot on the production --batch config: since v1.3.6 every
  --batch read goes through adm_read, where the layer stop is never armed (only the main loop's leg, v1.3.11 :27750,
  1.4 :28042). Porting P125j into adm_read is a feature, not this fix.

## For the card re-check
REQUIRE_LAYER=0 CFG=<Qwen4 cfg> tools/card_tests/layer_pause.sh: each cut "continued: M of N" with M = that cut's chunk end,
legs sum to the prompt. Unmeasured: card state exactly at the stop position on a 4-card layer split; whether 1.4's
engine-owned slot placement (D-003) changes the server's slot choice for the resume.
