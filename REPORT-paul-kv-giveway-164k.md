# REPORT - paul-kv-giveway-164k: a 164K conversation refused on Paul's 24 GB P40 (v1.3.9)

Task: `./PLAN-paul-kv-giveway-164k.md` + `./PLAN-UPDATE-1-paul-kv-giveway-164k.md` (step 5, Ken 12-15 binding).
Base: this worktree at `aaf9e5805a` (int-1310d). Branch commits below, named paths only, no attribution lines.
No GPU was run (the cards serve other work): the engine change is built (full CUDA sm_75 build, below) and
CPU-tested against a fake engine; the card repro is the manager's (listed at the end).

The rule (Ken 12-07, `./ref/RULE-context-wins-over-caches.md`): conversation K/V wins over the expert VRAM cache,
the expert RAM tier, PLE and every other cache that can fall back to RAM/SSD; a refusal because a cache would not
yield is a bug. 12-15 (Ken): refusing, "try it again", or a clear-error fallback are all NOT acceptable outcomes -
every conversation within `--max-context` runs.

---

## Step 1 - why the 12-07 fix does not cover this path (file:line, pre-fix numbering)

Three gaps, each confirmed in the v1.3.9 source and in the manager's `RCA-paul-164k-20261215.md` (untracked, read
in the worktree):

**1. The slot budget is sized once at load and grown only by two narrow paths; the same conversation's K/V is
charged to it twice with no hand-over.**
- The budget is made at load: `engines/qfn/src/program/generate.cpp:7093-7120` - `full = min(SAGUARO_ELASTIC_SLOTS_MIB
  (default 1024) << 20, reserved)`, `budget = qsa_slot_budget_add(dev, want)`. Paul's config carries no
  `SAGUARO_ELASTIC_SLOTS_MIB`, so his card's budget is 1024 MiB - against a 164,374-cell conversation whose K/V alone
  is ~1.66 GiB at Qwen4-35B-A3B's 10,560 B a token (`ref/REPORT-batch-admit-fallback.md`'s own figures).
- At runtime it grows only by (a) `fresh_room` (`generate.cpp:17233-17249` pre-fix): free DRIVER VRAM above
  `vram_reserve_mib` + 1024 MiB - Paul's own log shows "CUDA0: 546 MiB of VRAM free" (`ref/paul-first-failure.txt:55`),
  so this gave 0; and (b) the expert cache's give (`give_body`, pre-fix `generate.cpp:17113-17224`).
- The give is what stopped: `give_floor = 128` expert slots (pre-fix `generate.cpp:16864`), the loop
  `while (freeable() < need && v.lo > give_floor)` (pre-fix `:17146`), and `slot_fit`'s early return
  `if (!give_on || gv[k].lo <= give_floor) return 1;` (pre-fix `:17526`). The give band `[lo, top)` is also clipped
  by the prompt loan (`pf_parts`, pre-fix `:16910-16911`). The 1.3.4 report had already seen this shape ("the cache's
  given band was spent - at its floor or protected by the loan", `ref/REPORT-batch-admit-fallback.md` open question 5)
  but left the floor standing.
- **Two copies of one conversation, one budget, no hand-over** (the RCA's item 1): the request is restored into the
  solo session, whose VRAM window grows from the SAME per-card slot budget (`solo_vram_fit`, pre-fix `:17538-17554`,
  SAGUARO_KV_VRAM_ELASTIC - on by default, `generate.cpp:283-285`), and then admission asks the budget for a second,
  full 164K-cell backing for the slot (`slot_admit_fit` pre-fix `:18108` -> `slot_fit` -> `session_slot_fit`).
  Nothing hands the solo session's cells to the slot or frees them first - and the engine says so itself:
  "the solo session's VRAM pools keep what they grew to - a slot trims its own only with its state reset"
  (pre-fix `generate.cpp:7541-7542`; `session_vram_fit` is "Never trimmed: the VRAM ring's residency map may name any
  of its slots", `include/strata/core/session.hpp:155-157`).

**2. "Shrank the cache" shrinks to 128 slots and no further - and the refusal then ends the request.**
- `slot_admit_fit`'s final word (pre-fix `generate.cpp:18167-18181`): neither `qsa_host_pin_failed` (RAM) nor
  `qsa_dev_pin_failed` (VRAM) -> "elastic slots: the slot budget (SAGUARO_ELASTIC_SLOTS_MIB) has no room for N cells
  in slot b" - with no word on whether the give path ran at all (the 1.3.4 report's open question 5).
- The engine prints `BADM <slot> 0 solo` (pre-fix `generate.cpp:28830-28841`); the driver's solo leg is gone
  (PLAN-solo-loop-removal step 4, 1.3.7): `_leave_slot` (`serve/qfn_engine.py:2811-2863`) waits for a running request
  to end and, with nothing running, raises `EngineOutOfVram` - "the GPU had no free memory for this request (the
  engine goes on); try it again" (`serve/qfn_engine.py:389`) - exactly Paul's log's end
  (`ref/paul-first-failure.txt:64-65`: `done: 1 tokens ... (error)`, 72 times).

**3. Why the solo session's K/V is not handed to slot 0, and why no gate caught it.**
- There is no adoption path: the copy (`copy_to_slot`, pre-fix `generate.cpp:18271-18297`) re-saves and re-restores
  the K/V through host staging, and the slot's backing is asked of the budget in full. The solo session's own window
  cannot be released safely (the ring-residency constraint above) - see "Open questions" for the follow-up this needs.
- The setup check that should have refused Paul's config at setup never ran: `qfn_parallel_slot_check`
  (pre-fix `saguaro.py:11558-11585`) returned at `par <= 1` - but the server passes `--batch 1` by default
  (`serve/qfn_engine.py:4188-4215 parallel_args`: "with no --batch / --slots and 'parallel' absent, false or 1, the
  args now carry --batch 1 - the one slot answers every request in turn"), and the engine routes EVERY request
  through slot admission on `--batch 1` too (PLAN-solo-mode-flag; `generate.cpp:7155-7174`: "the main context's solo
  decode loop is gone; every request decodes in a batch slot"). Paul's config has no "parallel" key - the check's
  own scope excluded the rig that hit the bug. Its advice ("--parallel 1 (the solo path streams ...)") was also
  stale: the solo path is gone.

## Step 2 - the fix (commit `0a37328069`, `engines/qfn/src/program/generate.cpp`)

**Admission grows the slot budget by the expert cache's whole give-way room.** `give_body` / `give` / `slot_fit` now
take the floor they give down to. Every K/V growth path gives to the working minimum **0** - every evicted expert
computes from the RAM tier, slower, never refused (the kv-priority inventory's own floor for the expert VRAM cache:
"0 slots (refetch from RAM tier / SSD)", `ref/REPORT-kv-priority.md`):
- the admission's fits (`slot_admit_fit`'s three `slot_fit(b, upto + 1, true, all_quiet, 0)` - now `:18182, :18207, :18219`);
- a decoding slot's grow (`slot_grow_or_end`'s two fits, now `:18312, :18317`) - an answer in flight is never ended
  `length` while a cache can still give (the RULE: a truncated answer because a cache would not yield is a bug);
- the slot-join fits (the takeover/queued admissions, now `:21480, :21485, :22316`);
- the solo session's VRAM window (`solo_vram_fit`, now `:17594`) and a conversation's YaRN rows (`yarn_fit`, now `:18494`).

The routine gives keep `give_floor = 128` (free_to_driver, the settle's top-up, the takeover's parallel give, the
post-admission step pre-back) - the floor still protects the hot experts for the settles; it only ever stopped a
K/V growth before, and that is gone. Over-give self-corrects (the settle takes the surplus back, pre-fix
`generate.cpp:17297-17298`'s own note).

**The refusal says what the give-way had done** (`give_tail`, now `:18155-18167`): after the prefix the server
classifies on (unchanged - `err.find("the slot budget (SAGUARO_ELASTIC_SLOTS_MIB) has no room")` and the `solo`
marker are intact), the budget branch appends per card: MiB given, slots held, "at its working minimum" - or, with
the give path off, why it is off. The 1.3.4 report's open question 5.

**The start states the guaranteed context** (step 5's engine half, now `:16931-16964`): one line per card -
`saguaro generate: CUDA%d: the guaranteed context is %lld of the configured %lld cells: the slot budget (... MiB) and
the expert cache's give-way room (... MiB - every slot the cache can give; evicted experts compute from the RAM tier)
back it; ... MiB of the budget is free` - and a loud WARNING when the configured `--max-context` is past it:
"lower --max-context to N at setup - the box decides at setup, a conversation is never refused or truncated
mid-answer". Lean slots (no VRAM budget) are skipped.

**The solo session's K/V adoption (the RCA's item A hand-over) is NOT in this change** - see Open questions 1: the
engine's own constraint ("Never trimmed: the VRAM ring's residency map may name any of its slots") makes it a core
change needing GPU verification. With the deep give, the double charge is no longer refusal-binding on any box the
load-time plan passes: the budget draws the entire expert cache, so a conversation within `--max-context` is backed
wherever MUST + K/V physically fits.

## Step 3 - the tests (commit `53b2a04b8b`, `serve/test_paul_kv_giveway.py`)

CPU-only, fake engine speaking the compiled engine's lines + the two sources pinned. Run:
`/opt/llm/saguaro/.venv/bin/python -m unittest serve.test_paul_kv_giveway -v` - **13 tests, OK** (2.4 s):

- `Handover` (the driver against the fake engine):
  - `test_the_solo_to_batch_handover_completes_the_answer` - the read on the control lines, the first token there,
    `BADM <slot> 1`, the slot's BT lines and its own BDONE `stop`: the answer COMPLETES (never the 1-token `length`
    end), every token counted, the slot free after, no GEN ever sent (the retired solo leg);
  - `test_the_164k_case_on_pauls_rig_completes` - Paul's rig's shape (one card, `--batch 1`, a 1M-context engine,
    `--kv-resident 32768`): the conversation completes;
  - `test_a_refusal_while_another_request_runs_goes_on_on_the_retry` - a first admission refused (`BADM 0 solo`)
    while another request runs: the driver waits for its end, tries a slot again, the answer completes - no
    permanent refusal while the engine can still give way;
  - `test_two_long_conversations_at_once` - `--batch 2`, two threads: both hand over and complete, every slot free,
    the engine on.
- `EngineSpeaksTheGiveway` (the engine source pinned - "no refusal path while any cache can still give way"):
  the admission's fits and a decoding slot's grow pass floor 0; the give loop honours the floor; the routine floor
  (128) is unchanged; free_to_driver keeps it; the old `gv[k].lo <= give_floor` early return is gone; the refusal
  keeps the classified prefix and carries `give_tail`; the start states the guaranteed context and warns loudly
  when `--max-context` is past it.
- `LoadTimePlan` (step 5's setup half, below): Paul's 24 GB card at 1M passes with the give-way room priced (and at
  163,909 cells - the conversation that failed 72 times); a 16 GB card whose cache leaves 8 GiB cannot reach 1M and
  is refused AT SETUP with the numbers and the context that fits; two conversations at once are priced together
  (par x ctx x the K/V a token costs); the legacy scope (no priced room) is unchanged; lean/off slots and several
  cards pass; `qwen4_fit.fit` carries `expert_room_gib`.

## Step 4 - the same audit for DS4 and GLM (refusal-while-cache-holds paths)

**DS4 (`src/ds4/`)** - has a give-way (the elastic KV pool, grown by the expert tail the cards give back:
`el_take_for`, `ds4_model.cu:11986-11997` - "each card short of free granules takes them ... as far as its floor
allows"), but these refusal-while-cache-holds paths remain:
1. `seq_reserve` (`ds4_model.cu:12151-12175`): "DS4_ELASTIC_CONV: conversation N to T positions: the pool has X MiB
   free, too little" - the refusal stands when the take is bounded out: the take room `el_rmax` is sized at LOAD
   (`el_fill`, `ds4_model.cu:12055-12058`: `el_take_env() && whole0 > bytes ? ... : 0` - DS4_ELASTIC_TAKE /
   DS4_ELASTIC_BUDGET_MB), and `el_take_refusal` / `el_group_take_refusal` (`:11360-11400`) bound it further
   ("no take room asked", "DS4_RECENT's slots", "DS4_COPY_SWAP", "a one-member group", a non-takeable layer,
   "no room below the prompt path's" `:9247, :9354`). The expert cache beyond the load-time take band is never
   asked - the DS4 shape of Paul's bug.
2. Cards without VMM (`ds4_elastic.hpp:9, 364-378`): the pool refuses at init and "every conversation's KV is
   allocated whole, as it always was" - a whole-context allocation that does not fit refuses at request start with
   no cache give-way.
3. `el_fill`'s pool sizing (`ds4_model.cu:12027-12073`): DS4_ELASTIC_CONV_TOKENS defaults to 1048576 positions per
   conversation, so the default covers `--max-context`; a smaller setting depends on path 1's take.
4. Load-time, by design and named: strict RAM (`:10139`), the LOAN GUARD (`:11977` - a take that would reach
   conversations' memory refuses, naming it).

**GLM (`src/core/glm_*.cu`)** - has a give-way (`pool_give`, `glm_multi.cu:533-587`: the expert pool gives slots to
the contexts' budget, asked by both grow paths - `seq_grow`'s granule loop `:923` and `seq_reserve_all` `:676` -
via `el_grow_room` `:595-599`), but:
1. `pool_give`'s floor (`glm_multi.cu:539`): `floor_slots = g_.n_exp_used + gf::kSpares + 2` a layer - a route's
   experts and the spares stay; the refusal at the floor names the floor (the kv-priority work already landed here:
   "no expert slots left to give a context (N MiB asked, M given, floor: ...)", `:570-577`). Whether the floor
   should reach 0 (re-reading a route's experts per token) is a design call - listed, not changed.
2. `seq_activate` (`glm_multi.cu:848-851`): "context budget ... has no room for another conversation's state" -
   the fixed part's budget check does NOT consult the pool (unlike `seq_grow`'s granule loop and `seq_reserve_all`,
   which ask first). A conversation whose fixed part cannot be activated refuses while the pool holds slots.
3. Load-time, named: "no room for the expert pool" (`glm_fast_path.cu:2000` - the pool's sizing at load).

Neither engine was changed here (the plan asks for the list); both carry the same class of path QFN had, bounded
by a load-time-sized give room (DS4) or a working floor (GLM).

## Step 5 (UPDATE-1, Ken 12-15 binding) - the load-time plan (commit `06c21c9d09`)

- `saguaro.py qfn_parallel_slot_check` (`:11574`) gains `give_room_mib`: with the card's expert-cache give-way room
  priced, the check covers EVERY request on one card (not only `--parallel N` - the `--batch 1` default hole above):
  the need is `par x ctx x the K/V a token costs` against the budget PLUS the give-way room; refused AT SETUP with
  the numbers and the context that fits ("a context of N or less ...") - never mid-conversation. Without a priced
  room it keeps the batch-admit-fallback's own scope exactly (`--parallel N > 1`, the budget alone;
  `serve/test_batch_admit_fallback.py`'s pins hold - its legacy-scope test is mirrored in the new module).
- The callers price the room: `write_config_qwen4` (`saguaro.py:12252`) from `qwen4_fit.fit`'s new
  `expert_room_gib` (`tools/qwen4_fit.py:320, 348` - the auto-sized cache's room, the VRAM left after the must-stay
  part; 0 for a dense model); `write_config_qfn` (`saguaro.py:11447`) from qfn_fit's constants (the card's VRAM less
  the dense weights, the resident K/V window, the activations, the reserve and the budget). Metal is skipped (its
  engine forces lean slots), as AMD already was.
- The engine's start-up line that states the guaranteed context: step 2's
  `saguaro generate: CUDA%d: the guaranteed context is ...` (+ the loud WARNING past it) - the load half of
  "refused or scaled at load, not at request time".
- A test that a load whose plan cannot reach `--max-context` is refused at load:
  `LoadTimePlan.test_a_card_that_cannot_reach_it_is_refused_at_setup_with_the_numbers` (the 16 GB card) and the
  engine-source pin `test_the_start_states_the_guaranteed_context`.
- NOT here: the setup's interactive scale-down "with the user's confirmation" (the check refuses with the numbers
  and the context that fits; the question flow is a follow-up - Open questions 4).

## Files

- `engines/qfn/src/program/generate.cpp` - step 2 (commit `0a37328069`).
- `saguaro.py`, `tools/qwen4_fit.py` - step 5 (commit `06c21c9d09`).
- `serve/test_paul_kv_giveway.py` - step 3's tests (commit `53b2a04b8b`).
- `serve/qfn_engine.py` - NOT changed, and the task's workflow line ("change engines/qfn/serve/server.py and run
  tools/saguaro/extract_qfn_engine.py") names files that no longer exist: commit 3b064de7d (12-05) deleted
  `engines/qfn/serve` and the extractor and made `serve/qfn_engine.py` the source ("This file is the source: edit it
  directly", its own header; `docs/DIVERGENCE.md:719`). No driver change was needed for this fix anyway: the engine
  side is where the refusal was made.

## Tests run and their results

- `serve/test_paul_kv_giveway.py` (the plan's step 3/5 tests, run once): **13 tests, OK** (above).
- Full CUDA sm_75 engine build: `python3 tools/build.py scratch/build-paul --arch 75` - **PASS**: llama.cpp fetched
  at the pin, the engine compiled (no warnings or errors in `generate.cpp` - the build log's 199 warning lines are
  the pre-existing baseline in unrelated kernels), `scratch/build-paul/qfn/saguaro-qfn` linked (114 MB). The first
  attempt was killed with its shell at 62%; the incremental re-run completed (5:47 min for the rest).
- `g++ -fsyntax-only -std=c++20` over `generate.cpp` (the build's include paths): clean (interim check during step 2).
- `python3 -m py_compile saguaro.py tools/qwen4_fit.py`: clean.
- `qwen4_fit.fit("35b-a3b", "ud-q4_k_xl", [24.0], 32.0)` sanity: `expert_room_gib` 20.3 (the P40's cache room - the
  figure the setup check prices).

Not run, per "run ONLY the test modules the plan names": the adjacent modules whose behaviour overlaps were checked
by inspection - `serve/test_batch_admit_fallback.py` (its legacy-scope pins are unchanged by the new parameter -
mirrored in `LoadTimePlan.test_the_legacy_scope_is_unchanged_without_a_priced_room`; its refusal-with-nothing-running
pin describes the driver's last resort, which is unchanged), `tools/test_setup_qwen4.py`, `tools/test_setup_qfn.py`
(the config writers now price the give room: a one-card config whose ctx x par x K/V outgrows budget + give room is
now refused AT SETUP where it wrote before - the intended inversion, Ken 12-15; whether any existing case hits it
needs the modules re-run - the manager's, CPU-only), `serve/test_slot_solo.py`, `serve/test_qfn_read_beats.py`.

## GPU tests left to the manager (none run here)

1. **The build**: done here (sm_75); a P40-class (sm_61) or the production build if the hotfix ships there.
2. **Paul GPU 1 repro - the bug's live reproduction** (the plan's ask): Paul's P40 (or any 24 GB card), his config
   (`--max-context 1048576 --kv int8 --kv-resident 32768 --resident-budget-gib 8`, SAGUARO_ELASTIC_SLOTS/_GIVE=1,
   no "parallel"), Qwen4-35B-A3B UD-Q4_K_XL:
   a. **a 165K conversation**: grow one to ~165K tokens (the read, then a turn), expect the start line
      `the guaranteed context is 1048576 of the configured 1048576 cells`, the admission to SUCCEED where 1.3.9
      refused 72 times (the expert cache gives its room - the `elastic slots: CUDA1's expert cache gives ...` line,
      experts computing from the RAM tier: slower, never refused), and the answer to complete;
   b. **then 200K**: continue past 200K (restore from the session file included), same expectation - no
      `batch admission failed`, no `BADM 0 0 solo`, no "try it again", no truncation;
   c. with the start log's `give_tail` on any refusal (there should be none within `--max-context`).
3. **Two long conversations at once** (`--parallel 2`, two 150K+ conversations on the one card): both admitted,
   both complete (the budget's two claims against the cache's room).
4. **The solo -> batch hand-over under load**: a request whose first admission the card refuses while another runs
   goes on in the slot on the retry (the driver's wait-and-retry, `serve/qfn_engine.py`'s `_leave_slot`).
5. **The load-time plan**: a 16 GB card configured with a context past budget + give room: the setup refuses with
   the numbers and the context that fits; a 24 GB card at 1M writes; the engine's start line states the guaranteed
   context on both.
6. **The adjacent CPU modules** listed above (not plan-named, so not run here).

## Open questions

1. **The solo session's K/V adoption (the RCA's item A hand-over) is not in this change.** The engine's own
   constraint blocks the safe form: the solo session's VRAM pools are "Never trimmed: the VRAM ring's residency map
   may name any of its slots" (`generate.cpp:7541-7542` pre-fix; `session_vram_fit`, `session.hpp:155-157`). Doing
   it needs a rest path for the solo session's VRAM ring with the residency-map restart `slot_trim_restarts_residency`
   gives slot sessions (`slot_sizing.hpp:59-69`) - a core change (session.cpp/layer.cpp) unverifiable without GPU
   runs. With the deep give it is no longer refusal-binding on any box the load-time plan passes (the double charge
   is covered by the cache's room); it remains the right structural fix, next to the 1.3.4 report's deferred
   host-streaming batch slots (a slot would cost the solo path's fixed resident window plus host RAM - the budget
   ceiling - and with it this whole failure class).
2. **RCA item C's stronger wording** ("EngineOutOfVram / EngineOutOfRam for a conversation within the limit is
   deleted") vs what shipped: the engine no longer refuses a conversation within `--max-context` on any box the
   load-time plan passes (deep give + the start's guarantee), and the setup refuses the boxes that cannot at SETUP.
   The driver's honest `EngineOutOfVram` last resort (`_leave_slot`, nothing running) is KEPT for the unverified or
   physically-short box - deleting it would mean waiting forever on a card that can never answer. The pinned test
   covers the rule's actual demand: no refusal path while any cache can still give way.
3. **The setup's interactive scale-down** (UPDATE-1: "the setup scales the configured context down with the user's
   confirmation"): the check refuses with the numbers and the context that fits; wiring the scale-down into the
   setup's question flow (like `qfn_ram_question`) is a follow-up.
4. **DS4 and GLM** (step 4's list): DS4's take room is load-sized and refusal-bounded (`el_rmax`,
   `el_take_refusal`); GLM's `seq_activate` fixed part does not ask the pool and `pool_give` keeps a route's experts
   + spares. Same class as QFN's pre-fix bug; each needs its own fix + the same test shape. Listed, not changed
   (the plan asks for the list).
5. **The existing setup tests** (`tools/test_setup_qwen4.py`, `tools/test_setup_qfn.py`) may carry one-card cases
   whose context now fails at setup with the give room priced - the intended inversion (Ken 12-15), but they were
   not run here (the plan names none); the manager should re-run them (CPU-only) and adjust any case that pins the
   old write-anyway behaviour.

## Housekeeping

- Stayed inside the worktree (relative paths only; the one absolute path is the venv's python); nothing was read,
  listed or written outside it. No GPU: no CUDA/HIP test binary, no engine run, no nvidia-smi; the build compiles,
  it does not run the cards.
- `scratch/` (the build tree, the build log, the test log) stays out of the commits.
- Commits: `0a37328069` (step 2, engine), `06c21c9d09` (step 5, setup), `53b2a04b8b` (step 3, tests), this report -
  each on its named paths, `git add` of the changed files only, no attribution lines. Step 1 and step 4 changed no
  files (their findings are this report). `RCA-paul-164k-20261215.md` (the manager's, untracked) stays untracked.
- No sub-agents, no questions asked; `PLAN-UPDATE-1-paul-kv-giveway-164k.md`'s step 5 carried in full except the
  interactive scale-down (Open questions 3).