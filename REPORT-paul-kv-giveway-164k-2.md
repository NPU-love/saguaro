# REPORT - paul-kv-giveway-164k-2: the RCA's binding items A, C and E

Task: `./PLAN-paul-kv-giveway-164k-2.md` - finish items A, C and E of `./ref/RCA-paul-164k-20261215.md`, which the
first job (`./ref/REPORT-paul-kv-giveway-164k.md`) did B (the deep give-way, the load-time plan) and SKIPPED, and
which the review (`76132b8e18`, MERGE-WITH-NITS) flagged as its two MEDIUM items. None deferred: all three are
implemented below, each mapped to a commit and its tests.

Base: this worktree at `76132b8e18`. Branch commits (named paths only, no attribution lines):
- `5179af9abe` - step 1, item A (engine: `engines/qfn/src/program/generate.cpp`, test: `serve/test_paul_kv_giveway.py`)
- `3c6b36891c` - step 2, item C (driver: `serve/qfn_engine.py`, tests: `serve/test_batch_admit_fallback.py`)
- `b2c4736473` - step 3, item E (`src/ds4/ds4_model.cu`, `src/core/glm_multi.cu`, tests: `serve/test_paul_kv_giveway.py`)
- this report.

No GPU was run (the cards serve other work): the engine change is built (full CUDA sm_75 QFN build, below) and
CPU-tested against fake engines and source pins; the card runs are the manager's (listed at the end, with the card
steps item A asks for).

---

## Item A - one owner per conversation's K/V (commit `5179af9abe`)

**The gap** (the first job's open question 1, the review's MEDIUM 2): the admission's slot is fitted from the SAME
per-card slot budget the solo session's VRAM window grew from (`solo_vram_fit`, generate.cpp:17585), and the window
is never trimmed - "the VRAM ring's residency map may name any of its slots" (session.hpp's own note) - so a request
restored into the solo session and then admitted into a slot was charged to the budget twice. On boxes whose K/V fits
between 1x and 2x of budget+give room, the mid-conversation refusal the first job's step 5 promised to end could
still occur.

**The change** (`engines/qfn/src/program/generate.cpp`): the plan's second form - "rests the solo session's VRAM
ring first, with the residency-map restart slot sessions already use":
- `solo_ring_rest` (generate.cpp:17613-17648, next to `solo_vram_fit`, under the same `eslots_on`): the solo
  session's K/V pages go back to the slot budget (`strata::core::qsa_slot_rest` - the slot sessions' own rest,
  `session_slot_rest`'s per-state call), the host copy keeps every cell, and the states it gave pages for start
  their K/V residency over (`conversation_kv_wake` - the restart `slot_trim_restarts_residency` gives a trimmed
  slot, slot_sizing.hpp:59-69). A carved-whole or non-streamed state (kv_mode 0, no slot pool) gives nothing and
  is left alone. One line per card when it rests: "the solo session's VRAM ring rests: N MiB ... go back to the
  slot budget (the admission's slot is the conversation's only charge)".
- `copy_to_slot` calls it BEFORE `slot_admit_fit` (generate.cpp:18385) - so the serial admission AND the BYIELD
  give-way's copy (generate.cpp:26828) both get the one-owner property; a card that cannot rest says so and the
  admission goes on as before (the deep give covers the double charge).
- the takeover handoff's fit rests the ring too (generate.cpp:28933, its save reads the host copies after).
- the "Never trimmed" note at generate.cpp:7541-7544 names the exception.

A later solo read re-stages what it needs from the host copy (a miss, never a wrong byte) - the same contract a
rested slot's wake has. The conversation is never charged twice: after the rest, the slot's fit is the only
budget claim.

**Test**: `serve/test_paul_kv_giveway.py::EngineSpeaksTheGiveway::test_the_admission_rests_the_solo_ring_before_the_fit`
- the rest before the fit pinned on the serial path (the call sits between `copy_to_slot`'s head and its
  `slot_admit_fit`) and on the takeover path; the qsa_slot_rest / conversation_kv_wake restart pinned.

**GPU verification is the manager's** (Paul GPU 1 + mangonel) - the card steps are at the end.

## Item C - no request-time memory refusal within --max-context (commit `3c6b36891c`)

**The gap** (the review's MEDIUM 1, the plan's item C): `_leave_slot`'s "fails: nothing else runs" path raised
EngineOutOfVram / EngineOutOfRam - the request-time memory refusal Ken's 12-15 rule forbids ("a conversation that
can't fit isn't a valid state"; the load-time check rejects any box that cannot physically hold the configured
context, so no legitimate case is left).

**The change** (`serve/qfn_engine.py`):
- `_leave_slot` (serve/qfn_engine.py:2816-2883): the fail path is gone. With nothing running, the request waits
  `NO_ROOM_WAIT_S` (2 s, :2797) for the engine's own give to complete (a settle parking conversations, the RAM
  tier giving, a card still busy), heartbeats out, and is handed back for another slot try (the caller's retry) -
  "the request waits (heartbeats) for room or the engine's own give to complete". The wait never goes silent (a
  heartbeat on every retry, :2875). The elder mechanism, the engine-death check and the `ContextTooLong` check
  (prompt + answer > --max-context, PLAN-room-wait-bound) all stand.
- The refusals left for a conversation within --max-context: none at request time. `EngineOutOfVram` /
  `EngineOutOfRam` remain only for the engine's own device-fault end markers (a DONE / BDONE saying `vram`/`ram`,
  an ERR / BRE saying "no RAM/VRAM is left" - `raise_bad_finish` / `engine_refusal`) and the cancel/degenerate
  guard at the top of `_leave_slot` (cancel set or left <= 0 - not the admission path). ContextTooLong and device
  faults are the only request-time refusals; a test pins that set (below).
- The `generate_batched` docstring and the batch-admit-fallback comment say the same.

**Tests** (`serve/test_batch_admit_fallback.py`):
- `test_a_refusal_with_nothing_running_fails_the_request_honestly` is REPLACED by
  `test_a_refusal_with_nothing_running_is_answered` - the plan's replacement: ram and solo alike, the request
  waits, retries, the answer completes across both admissions (its end the slot's own `stop`), no GEN ever sent.
- `SeveralWithoutRoom` rewritten: the fake gives the room after two refusals (the engine's own give completing) -
  every request is ANSWERED (one alone, and four at once), the engine clean for the next one.
- `test_a_conversation_too_long_for_the_context_is_still_refused_at_once` - ContextTooLong's keeper.
- `test_the_memory_refusal_is_gone_from_the_wait_path` - the source pin of the refusal set: "fails: nothing else
  runs" gone, `_leave_slot`'s body carries exactly one `raise_bad_finish` (the cancel/degenerate guard), the
  ContextTooLong raise and the device-fault markers stay.

## Item E - DS4 and GLM refusal-while-cache-holds paths (commit `b2c4736473`)

The first job's REPORT step 4 listed these; the plan: "fix ... with the same test shape" (the source-pin shape of
step 3's module, their engines not runnable on CPU). Both now give the expert cache down to the SAME working
minimum QFN's admission gives to (floor 0: evicted experts compute from the RAM tier / the file - slower, never
refused).

**DS4** (`src/ds4/ds4_model.cu`):
- `el_deep_take` (ds4_model.cu:11824): when the pool is short and the load-sized take band `[floor, top)` is
  spent, the band's floor steps down (toward the tail's start - every expert slot can go; `el_rmax`'s room is the
  LOAD-sized bound this steps past), what is already given is re-indexed with the floor (its pinned pages `spg`
  and check sums `sum` move), and `el_take`'s take runs again. The load's shape checks stand (DS4_RECENT,
  DS4_COPY_SWAP, a read in flight, DS4_ELASTIC_TAKE=0's opt-out, "no room below the prompt path's"); a
  tensor-parallel group's members step by the SAME room and only where every member's take room was asked at
  load (bl20: a member never gives alone - the head drives the group's give).
- `seq_reserve` (ds4_model.cu:12235-12255): the grow's failure steps the band per card and retries the grow
  before the refusal stands; the refusal now says "the expert cache beyond the load's take room gave all it can".
  This covers every caller (el_room's between-requests loop, el_cover's model guard).
- NOT changed, as listed: the no-VMM path (the pool refuses at init, KV allocated whole - a hardware capability
  path, no give-way exists without VMM), the load-time strict RAM / LOAN GUARD refusals, and el_fill's pool
  sizing (its default covers --max-context).

**GLM** (`src/core/glm_multi.cu`):
- `seq_activate` (glm_multi.cu:852, the item E comment at :862): the fixed part's budget check consults the pool first
  (`el_grow_room` -> `pool_give` - the hand-over `seq_grow`'s granule loop and `seq_reserve_all` already used);
  the refusal stands only where the pool gave all it can ("the expert pool gave all it can").
- `pool_give` (glm_multi.cu:536): the floor (`n_exp_used + kSpares + 2` - a route's experts and the spares)
  steps to the working minimum 0 before any refusal: a route's experts given this far compute from the RAM tier
  or the file (the same `lend_slots` move the first round uses); the last refusal says "every expert slot given -
  the pool is at its working minimum".
- NOT changed, as listed: the load-time "no room for the expert pool" (glm_fast_path.cu's pool sizing).

**Tests**: `serve/test_paul_kv_giveway.py::Ds4GlmGiveway` - two source pins, one per engine, pinning the paths
above (the deep take's step + re-index + group rule + seq_reserve hook + refusal note; the fixed part's
`el_grow_room` consult + the stepped floor + the final refusal's words).

---

## Files

- `engines/qfn/src/program/generate.cpp` - item A (commit `5179af9abe`).
- `serve/qfn_engine.py` - item C (commit `3c6b36891c`). The task brief's workflow line ("change
  engines/qfn/serve/server.py and run tools/saguaro/extract_qfn_engine.py") names files that no longer exist:
  commit 3b064de7d (12-05) deleted `engines/qfn/serve` and the extractor and made `serve/qfn_engine.py` the
  source ("This file is the source: edit it directly", its own header) - the first job's REPORT discloses the
  same; edited directly here.
- `serve/test_batch_admit_fallback.py` - item C's tests (commit `3c6b36891c`).
- `src/ds4/ds4_model.cu`, `src/core/glm_multi.cu` - item E (commit `b2c4736473`).
- `serve/test_paul_kv_giveway.py` - items A and E's pins (commits `5179af9abe`, `b2c4736473`).

## Tests run and their results

Run one at a time, with the venv's python (`/opt/llm/saguaro/.venv/bin/python`), the plan's two modules:

- `serve.test_paul_kv_giveway` - **16 tests, OK** (3.8 s): the 13 of the first job (the hand-over, Paul's rig's
  shape, the refusal-then-retry, two long conversations at once, the engine's deep-give pins, the load-time plan)
  plus `test_the_admission_rests_the_solo_ring_before_the_fit` (item A) and the two `Ds4GlmGiveway` pins (item E).
- `serve.test_batch_admit_fallback` - **14 tests, OK** (10.2 s): the replaced nothing-running test (answered),
  the rewritten SeveralWithoutRoom (both answered), the ContextTooLong keeper, the refusal-set source pin, the
  unchanged wait-for-running / unmarked-BADM / cancel tests, the engine-speaks-it pin and the setup-check scope
  pins.
- `python3 -m py_compile` over `serve/qfn_engine.py`, both test modules, `saguaro.py`, `tools/qwen4_fit.py`: clean.

Build evidence (compiles only - no card touched):
- Full CUDA sm_75 QFN build: `python3 tools/build.py scratch/build-e --arch 75` - **PASS**: the engine compiled
  (8 files, 6:36), `scratch/build-e/qfn/saguaro-qfn` linked (114 MB), **0 warnings in `generate.cpp`**
  (build-engine.log's 276 warning lines are the pre-existing baseline in unrelated kernels - native_mmvq 147,
  iq_kernels 38, native_bf16 32, layer.cpp 5, ...). llama.cpp fetched at the pin into the gitignored
  `third_party/llama.cpp`.
- `src/ds4/ds4_model.cu` and `src/core/glm_multi.cu` compile clean with nvcc sm_75 (`-c`, no link, no GPU run;
  scratch/ds4-compile.log, scratch/glm-compile.log empty). They are not linked into the QFN build (separate
  engines - the manager's DS4/GLM builds should recompile them).
- `g++ -fsyntax-only -std=c++20` over generate.cpp during item A: clean.

Not run, per "run ONLY the test modules the plan names": the adjacent modules the first job listed
(`tools/test_setup_qwen4.py`, `tools/test_setup_qfn.py`, `serve/test_slot_solo.py`, `serve/test_qfn_read_beats.py`,
`serve/test_vram_refusal.py`, `serve/test_qfn_vram_finish.py`) - the last two pin `engine_refusal` /
`raise_bad_finish` (the device-fault markers), which item C leaves untouched.

## GPU tests left to the manager (none run here)

**Item A's card steps** (the plan asks for these; Paul GPU 1 + mangonel):
1. **Paul GPU 1, the bug's rig** (P40, his config: `--max-context 1048576 --kv int8 --kv-resident 32768
   --resident-budget-gib 8`, SAGUARO_ELASTIC_SLOTS/_GIVE=1, no "parallel", Qwen4-35B-A3B UD-Q4_K_XL), with this
   branch's engine: grow one conversation to ~165K (the read, then a turn), expect per admission the line
   `saguaro batch: the solo session's VRAM ring rests: N MiB of its K/V pages on CUDA0 go back to the slot budget
   (the admission's slot is the conversation's only charge)` BEFORE the fit, the start line
   `the guaranteed context is 1048576 of the configured 1048576 cells`, and NO `BADM 0 0 solo` /
   `batch admission failed` / "try it again" - the answer completes.
2. **The same, then 200K** (continue past 200K, and a restore from the session file): same expectations - and
   the restored conversation's first turn after the restore completes coherently (the solo session's K/V
   re-staged from the host copy after its rest: the continuation is correct, not zeros).
3. **The two-cards shape** (mangonel or any split rig, `--batch 2`): both admissions rest their cards' solo rings
   (one line per card) and both conversations complete.
4. **A second request continuing the conversation** (the slot idle): it goes on in the slot or re-reads into the
   rested solo session without error - the residency restart is the risk point (a wrong byte would show as a
   nonsensical continuation; `SAGUARO_QFN_RESIDENCY` / the KV verify hooks if available).

**Item C's card steps**: on any rig, a refusal-then-retry under load (the first job's step 4): a request whose
first admission the card refuses while another runs goes on in the slot on the retry; with nothing running, the
driver now says `waits for the engine's own give to complete` and the retry answers it - no `EngineOutOfVram`
503 for a conversation within the context.

**Item E's card steps**:
- **DS4** (the DS4 box): a conversation grown past the pool budget + the load's take room (DS4_ELASTIC_BUDGET_MB
  small, DS4_ELASTIC_CONV_TOKENS at the configured --max-context) - expect `the take band steps down ... MB` and
  the conversation backed (never `the pool has X MiB free, too little`); with DS4_CHECK_ELASTIC=1, every granule
  that comes back byte-identical across the step (the re-index path is new code, never run on a card); the
  decode after the deep take works (the taken experts compute from the RAM tier / the file - slower, no refusal).
- **GLM** (the GLM box): two conversations at once with the budget short - the second conversation's fixed part
  activates via the pool's give (`the expert cache gives down to its working minimum` when the first round
  empties); the decode after a full give works (a route's experts from the RAM tier / the file); the prompt path
  still reads beside a fully-given pool (the tail borrow interacts - the card run confirms).

**The builds**: the DS4 and GLM engines (maya-ds4 / maya_engine) were NOT built here (only their touched files
compile-checked); the manager's P40-class (sm_61) / production builds if the hotfix ships there.

**The adjacent CPU modules** listed above (not plan-named, so not run here).

## Open questions

1. **Item A's rest is best-effort, by state kind.** A state with kv_mode 0 (the whole K/V in VRAM, no host copy -
   `--kv-resident 0` without --kv-grow) gives nothing: its pool is not the budget's, and there is no host copy to
   live on. The one-owner property needs the streamed K/V (Paul's config: `--kv-resident 32768` -> mode 1). With
   SAGUARO_KV_RESIDENT_ELASTIC=1 the K/V pool arrays live in the window's own VmmRange, not the budget's slot
   pool - the rest gives nothing there either (the window's ceiling is sized by its own bounds). Both are
   off-default / not Paul's shape; the card runs (steps 1-4) are on the streamed default.
2. **Item A's mechanism is new on the solo session.** The rest (`qsa_slot_rest`) and the restart
   (`conversation_kv_wake`) are the slot sessions' own, card-proven primitives - but their use on the solo
   session (and the re-index of nothing, there) has run on no card yet. The card steps above are the verification;
   a failure would show as a refused or nonsensical continuation after a rest (open question 1's shapes aside).
3. **Item C's wait can in principle outlast a physically-short box.** An engine started with a --max-context its
   card cannot hold (the setup check refuses such a config, but the engine itself only warns at start) now waits
   forever instead of failing - and after ROOM_ELDER_TRIES/WAIT it becomes an elder new requests wait behind. Ken
   12-15's ruling makes this the intended shape ("a conversation that can't fit isn't a valid state"); noted so
   the manager can rule if an operator-facing escape is ever wanted (the setup check is the escape).
4. **Item C's refusal-set classification.** The DONE / BDONE `vram`/`ram` markers and the ERR/BRE "no RAM/VRAM is
   left" texts still raise EngineOutOfVram / EngineOutOfRam - classified here as DEVICE faults (the engine's own
   word that the card/RAM is physically exhausted after every give), so the pinned set is "ContextTooLong +
   device faults" per the plan. The review note asks the diff to be checked against items A, C, E by name - if
   the manager reads those markers as request-time memory refusals to delete too, the change is the same shape
   (wait-and-retry) on their paths; they were left because after the deep give + item A they cannot fire on a box
   the setup passes.
5. **Item E's DS4 deep take needs quiet cards.** A take runs only with no read in flight and the cards quiet
   (el_take_solo's own gates); a take that cannot run now leaves the shortfall to el_room's next round (the
   between-requests loop retries). During a decode (el_cover), a short pool with busy cards can still end the
   window until the next quiet moment - the card run (step E-DS4) confirms the decode-time grow gets its room.
6. **Item E's GLM deep give evicts a route's experts.** Below the floor, a token's experts may compute from the
   RAM tier or the file (~20 ms disk reads when the tier is full) - the RULE's "slower, never refused", but the
   throughput figure on a fully-given pool is unmeasured; the prompt path's tail borrow beside a fully-given pool
   is the other unverified interaction (card step E-GLM).
7. **Carried from the first job** (unchanged here): the setup's interactive scale-down with the user's
   confirmation (its check refuses with the numbers and the context that fits); the existing setup tests
   (`tools/test_setup_qwen4.py`, `tools/test_setup_qfn.py`) re-run by the manager; the review's nits (the
   guarantee line's order vs the ELASTIC_IDLE top-up; the two setup callers' asymmetric room pricing).
8. **The RCA's items D and F are the manager's** (the release-gate step, the process rules) - not this task.

## Housekeeping

- Stayed inside the worktree (relative paths only; the one absolute path is the venv's python); nothing was read,
  listed or written outside it. No GPU: no CUDA/HIP test binary, no engine run, no nvidia-smi - the builds
  compile, they do not run the cards.
- `scratch/` (the build tree, the compile logs) and `third_party/llama.cpp` (gitignored, fetched at the pin) stay
  out of the commits; the report itself is force-added past the shared exclude that names REPORT* files - the
  house way the earlier task reports were committed.
- Commits: `5179af9abe` (item A), `3c6b36891c` (item C), `b2c4736473` (item E), this report - each on its named
  paths, `git add` of the changed files only, no attribution lines.
- No sub-agents, no questions asked; every step of the plan carried (A, C, E - none deferred; D and F are the
  manager's per the RCA).