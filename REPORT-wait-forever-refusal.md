# REPORT-wait-forever-refusal - can a request wait forever for memory that can never come?

The plan's question, answered and fixed: **yes** - on the 1.3.10 base a request whose memory need is past
everything the engine can ever free waited for ever (the int-14a hang: 319 identical retries in
ref/fake-requests.log). The fix bounds the wait: room refusals **in a row with nothing running to give memory
back** end the request with a clear error carrying the numbers, the way a too-long conversation is. This run
reproduced the hang on the merged tree (23 identical cycles in 45 s under timeout) and the fix ends the same
case with the error in ~4.5 s; the plan's test module passes (5 OK).

No GPU was touched: the fix is driver Python, tested against the Python stand-in under the real driver.

## Steps mapped

### Step 0 (disclosed, beyond the plan's letter): the base

The branch carried 1.3.9 + the p40 work; the plan's base is release/1.3.x (v1.3.10) - where the wait-forever
retry lives (paul-kv-giveway-164k-2's RCA item C: a request is never failed for memory) - and the plan's test
file (serve/test_saguaro_fake.py) and the stand-in it drives (models/fake/) live on saguaro/q1-p1-gpu-fake,
merged into saguaro/q1-int-14a where the hang was found. "Everything you need is in the worktree (git history
included)", so both were brought in:

- **654ed1549e** - `remotes/saguaro/release/1.3.x` (d252157ace, Saguaro 1.3.10) merged into the branch.
  Conflicts (2), both keeping both sides: CHANGELOG.md (the 1.3.11 (unreleased) heading with the p40 bullet
  stays on top, the 1.3.10 (2026-12-16) section below) and VERSION (stays 1.3.11-dev - the plan is the 1.3.11
  hotfix; serve/test_update.py's heading pin verified by hand after the resolve). The 1.3.10 line's own
  cleanups ride in as the merge brings them: ref/ leaves the tree (afbbc11d3b + 0d31ba5166 - the shared
  info/exclude's line 39 names ref/, so the worktree keeps the files untracked, the plan's evidence
  ref/fake-requests.log readable), and the two agent working files 1.3.9 committed by mistake leave
  (29b4387f77: scratch/q8il-not-exact/ANALYSIS.md, SWITCH-TABLE.md). The p40 work rides intact (gemm.cu and
  docs/SETTINGS.md auto-merged clean; dense_f32_min_t's kQwen4 gate 640/768/8192 verified after the merge).
- **fcb6b02cd6** - models/__init__.py, models/fake/__init__.py (FakeSpec: the family's facts, logits =
  hash(tokens)), models/fake/saguaro_fake.py (the stand-in: the driver's batch protocol, the card's memory
  accounted - a prompt the card cannot hold is refused `BADM <slot> 0 solo`), serve/test_saguaro_fake.py (the
  real StrataEngine against the stand-in, 5 tests) - taken from saguaro/q1-p1-gpu-fake's tip, byte-identical
  to what int-14a merged (git diff empty) - and the .gitignore's models re-inclusion.

### Step 1 - where a BGEN refusal leads to a retry/wait in v1.3.10, and any bound (file:line)

Analysis only - no files changed (the house deleted a scratch ANALYSIS commit as "by mistake", 29b4387f77, so
the analysis maps here; the working copy is scratch/wfr/ANALYSIS.md, untracked). All line numbers in the
merged tree (serve/qfn_engine.py and engines/qfn/src/program/generate.cpp are byte-identical to release/1.3.x
on this branch):

1. The engine refuses a batch admission: `BADM <slot> 0 solo` (no VRAM / no slot budget) or `BADM <slot> 0
   ram` (no RAM to pin) - generate.cpp:29534 (markers from copy_to_slot's error text :29281-29292 and
   slot_admit_fit's :18521-18534); the queued-admission path answers `BRA <slot> 0 <why>` (generate.cpp:21706).
2. The driver parses it: serve/qfn_engine.py:2085-2088 (`_control`: `BADM ` -> `_ctl_result`).
3. Two wait entry points in generate_batched (serve/qfn_engine.py:2386): the admission read's BADM at
   :2624-2634 and the queued admission's refusal at :2594-2600 - both `room_tries += 1`, then
   `yield from self._leave_slot(...)`, then `again = True`.
4. `_leave_slot` (serve/qfn_engine.py:2816-2883): frees the slot, snapshots `before` = the still-running
   requests (:2830-2835), then three things that are NOT the missing bound:
   - :2836-2837 - the cancel/degenerate guard (`cancel.is_set() or left <= 0`);
   - :2838-2843 - ContextTooLong: `plen + left > ctx`, the conversation cannot fit the CONTEXT even alone -
     a context-length refusal, not a memory one;
   - :2856-2858, :2795-2796 - the elder: after ROOM_ELDER_TRIES=3 refusals or ROOM_ELDER_WAIT_S=60 s new
     requests wait behind it - it does not end THIS request.
   The wait loop (:2853-2881): a request in `before` ending -> return False -> retry (bounded: it ends);
   nothing running -> wait NO_ROOM_WAIT_S=2.0 s (:2797, item C) for "the engine's own give to complete",
   heartbeats out, then retry (:2863-2876) - UNBOUNDED.
5. The retry loop: :2638-2642 (`if again: ... continue`) -> the loop head (:2426) -> pick a slot -> BGEN
   again -> the engine refuses again (its state is unchanged) -> for ever. Each idle cycle: NO_ROOM_WAIT_S +
   a BGEN round-trip + the prompt read again.

What is NOT a bound for this refusal: BGEN_REFUSALS_MAX=6 (:2251, :2555-2569) bounds the OTHER refusal (the
`BGEN:` ValueError, #1994's slot-state mismatch -> GpuBusy); a memory refusal is a clean BADM line and never
touches it. ContextTooLong bounds only the context length. The elder queues, it does not end. NO_ROOM_WAIT_S
paces the retry, never ends it. No server-side bound either: the queue deadline (QueueWaitExpired, :2443-
2445, :2509-2511) is cleared right after the BGEN goes out (:2519-2520), so the room-wait loop runs without
it, and the HTTP layer just streams the heartbeats.

The reproduction (this worktree, the merged tree, CPU-only): `TMPDIR=scratch timeout 45 ... -m unittest
serve.test_saguaro_fake -v` -> rc=124, 23 identical "could not hold this conversation ... waits for the
engine's own give to complete, then tries a slot again" lines in 45 s, the fake's log carrying 23 x `BGEN 0
128 reused=0 refused=solo free=1048576 need=1966080` - the int-14a log's line for line (scratch/wfr/
repro-prefix.log, scratch/wfr/repro-requests.log). test_a_card_too_small_for_the_prompt_refuses_it never
reached its assertion.

**Answer:** in v1.3.10 a BGEN memory refusal leads to an unbounded wait-and-retry loop; the only request-time
refusal on the path is ContextTooLong (context length); there is NO bound - time, attempts, or "need > the
most the engine can ever give" - for a refusal whose need can never be satisfied.

### Step 2 - can the real engine return such a refusal? YES

The batch admission's fit has a hard ceiling, and past it the refusal repeats for ever:

- slot_admit_fit (generate.cpp:18458-18546) gives the expert cache down to its working minimum 0 (:18473,
  paul-kv-giveway-164k), drops the idle slots' conversations saved first (:18474-18499), reclaims the RAM
  tier (:18507-18511) and takes fresh room from the card's free VRAM (slot_fit -> fresh_room ->
  qsa_slot_budget_add, :17760-17763, :17485-17496). When it still fails it refuses (:18521-18534): "no RAM
  is left to pin N cells ...", "no VRAM is left for N cells of context in slot B (the card's expert cache gave
  all it can)", or "the slot budget (SAGUARO_ELASTIC_SLOTS_MIB) has no room for N cells ...". At that moment
  the card has given everything it can: with nothing running, the driver's retry re-runs the identical fit
  against the identical static state and is refused identically - for ever.
- A request within --max-context reaches that state when its conversation's memory need exceeds the card's
  total give-way room. The load-time context guarantee (CTX-3, paul-kv-180k item 3, generate.cpp:7662-7701)
  proves only that the configured context's K/V fits the box's RAM - not that the VRAM-side window (the K/V
  ring's pages, the follow pools ~1285 B/cell, the RoPE rows, the scratch) fits the card. And the admission
  can ask for MORE than the pre-request fit did: when the solo ring cannot rest, "this admission's
  conversation is charged to the slot budget twice (the deep give covers it)" (:18630-18636) - and the deep
  give covers nothing when the cache has nothing left. The solo path's own terminal answer for the same
  window is an ERR with the numbers - "ERR no VRAM is left for this request's context (N tokens)" (:25565,
  :25589) - so the engine itself treats "the card gave all it can" as terminal; the admission path delivers
  it through BADM 0 solo, which the 1.3.10 driver waits on for ever (step 1).
- The driver cannot tell the two BADM 0 solo shapes apart: "the engine's give is still completing" (item C's
  legitimate wait - the retry finds room) and "the card gave all it can and the need is past it" (hopeless).
  Both are a BADM 0 solo with nothing running. 1.3.10 chose to wait for both; the wait is only unbounded in
  the hopeless one - the plan's case.

The consequence the plan names ("the request must get a clear error ... instead of waiting, and a
heartbeat/log line meanwhile") is implemented driver-side in step 3 - the waiting is the driver's, and
ContextTooLong (the plan's model) is itself a driver-side clear error. No engine change was needed for the
fix to work: the bound catches the engine's hopeless refusal whatever the engine says about it. Carrying the
engine's memory numbers (the cells and the card's room - in its stderr log at every refusal, :18521-18534,
:29287-29290) on the BADM line itself is an engine-side protocol change listed below as a follow-up (open
question 2): this CPU-only run cannot card-test it.

### Step 3 - the fix and the test (d07d9fa2c3)

**serve/qfn_engine.py** - the bound:

- generate_batched carries `room_idle` - the refusals IN A ROW with nothing running to give memory back.
  `_leave_slot` bumps it at each idle refusal; a running request ending (its memory coming back) resets it -
  the wait making progress.
- Past `ROOM_IDLE_REFUSALS_MAX = 2` such refusals the request ends with EngineOutOfVram / EngineOutOfRam
  carrying the numbers - the refusal count, the marker (no VRAM / no slot budget vs no RAM to pin), the
  prompt's tokens, the tokens still allowed, the context - "waiting for a slot cannot answer it", the way
  ContextTooLong ends one that cannot fit even alone, plus the way out (a shorter conversation, fewer at
  once, more memory).
- The bound is three idle refusals: item C's own wait says the give completes by the retry (the first idle
  refusal waits and retries - unchanged), a second is the card's "all it can" once more, the third ends it.
  Two is the least that keeps the house's own NO_ROOM fake shape (refuse twice, answer the third -
  serve/test_batch_admit_fallback.py's SeveralWithoutRoom) working.
- The wait's log line now carries the count against the bound ("room refusals with nothing running: N/3 -
  the last ends the request with the numbers, not a wait for ever") - the heartbeat/log line meanwhile; the
  heartbeats are unchanged.
- Untouched: ContextTooLong, the elder mechanism, the cancel/degenerate guard, the device-fault ends
  (raise_bad_finish / engine_refusal), the queued-admission path's protocol.

**serve/test_saguaro_fake.py** - the plan's case asserts the new behaviour:

- `test_a_card_that_can_never_hold_the_prompt_ends_with_the_numbers_not_a_wait` (was `..._refuses_it`): the
  1 MiB card's need past everything the card can free ends with EngineOutOfVram within seconds (asserted
  < 30 s; it hung for 20+ min before), the message carrying the numbers (128 tokens, 262,144 context,
  "waiting for a slot cannot answer it"), the engine's own `free=1048576 need=1966080` in its log, and the
  engine going on for a prompt the card CAN hold.
- `test_an_admission_refused_once_is_waited_out_and_answered_on_the_retry` (was `..._fails_honestly`): the
  knob's one refusal is item C's course - the request is ANSWERED on the retry, not failed (the bound counts
  two, so one is never the end).
- The module's other three tests unchanged. CHANGELOG.md: the bullet under 1.3.11 (unreleased).

## Tests run and their results

Only the plan's test module, one at a time (TMPDIR=scratch so every temp file lands under scratch/):

- **Pre-fix reproduction**: `TMPDIR=scratch timeout 45 /opt/llm/saguaro/.venv/bin/python -m unittest
  serve.test_saguaro_fake -v` -> rc=124 (timeout); 23 identical retry cycles in 45 s; the fake's log: 23 x
  `BGEN 0 128 reused=0 refused=solo free=1048576 need=1966080` (scratch/wfr/repro-prefix.log,
  scratch/wfr/repro-requests.log). The hang, reproduced.
- **Post-fix**: `TMPDIR=scratch ... -m unittest serve.test_saguaro_fake -v` -> **5 OK in 10.0 s** (run twice
  - before and after the error-message polish; both OK; scratch/wfr/test-postfix.log, test-postfix2.log).
  The formerly-hanging case ends in ~4.5 s (two idle waits of NO_ROOM_WAIT_S=2.0, the error on the third
  refusal); the one-refusal case is answered on the retry.
- **Hand checks** (modules NOT run - the plan does not name them): serve/test_batch_admit_fallback.py's
  `test_the_memory_refusal_is_gone_from_the_wait_path` source pins over `_leave_slot` all still hold (the
  forbidden strings absent; `raise_bad_finish` still count 1 in the body; the cancel guard, `raise
  ContextTooLong`, "waits for the engine's own give" and the vram finish all present - checked by running
  the pin's own expressions against the file); serve/test_update.py's VERSION <-> CHANGELOG heading pin
  holds (1.3.11 = 1.3.11-dev); `py_compile` clean on every changed file. The adjacent modules' fake engines
  were read against the bound: test_room_wait_bound's `hold_a_slot` keeps `before` non-empty (its elder and
  cancel waits never count an idle refusal) and GIVE_ROOM/NO_ROOM answer on the retry (at most one idle
  refusal each); test_paul_kv_giveway's one refusal waits with a slot busy; test_lone_in_main's no_room
  bookkeeping is untouched; test_server's "no room to answer" 400 is the server's own budget check, a
  different path; tools/test_release_gate's BADM pins are over generate.cpp, untouched.

## GPU list for the manager

None owed for this fix - it is driver Python, CPU-tested against the stand-in under the real driver; no
engine, no card, no nvidia-smi was touched. Optional card items (the manager's):

1. The real engine's hopeless shape on a card: a conversation whose VRAM window exceeds the card's give-way
   room (e.g. SAGUARO_ELASTIC_SLOTS_MIB small against a long conversation on a small card) - confirm the
   engine refuses `BADM 0 solo` with its stderr numbers, the request now ends with the driver's error within
   seconds (three idle refusals) instead of waiting, and a legitimate item-C wait (the give completing) is
   still answered - the margin question (open question 1).
2. If the BADM-numbers follow-up (open question 2) is taken: the engine change's card A/B.

## Open questions

1. **ROOM_IDLE_REFUSALS_MAX = 2's margin.** Two is the least that keeps the house's own NO_ROOM test shape
   working, and item C's premise (the give completes within NO_ROOM_WAIT_S) says the first idle refusal's
   retry is the give's own course. But a legitimate give that runs past 2 x NO_ROOM_WAIT_S (a slow disk-save
   park, a card still busy) would end with the error instead of the answer. The card item above settles it;
   the constant is one line to raise if the manager wants more margin.
2. **The BADM line carries no memory numbers.** The driver's error carries the request's numbers (the refusal
   count, the marker, the prompt's tokens, the context); the engine's memory numbers (the cells, the card's
   room) are in its stderr log at every refusal. Putting `need=`/`room=` on the BADM (engine + fake + driver)
   would carry them client-side - an engine-side protocol change this CPU-only run cannot card-test; the
   manager's call.
3. **The error's exception type.** It reuses EngineOutOfVram / EngineOutOfRam (the server's existing 400
   path and the tests' taxonomy) with the new wording. A distinct error code the way ContextTooLong carries
   `context_length_exceeded` would be a server-side decision (serve/server.py's error_body reads the
   exception's `code`).
4. **The merge's cleanups.** ref/ left the tree and the two "committed by mistake" agent files went with it
   - the 1.3.10 release owner's own commits (afbbc11d3b, 0d31ba5166, 29b4387f77), riding in as the merge
   brings them. The worktree keeps ref/ untracked (the shared exclude names it), so the plan's evidence stays
   readable. If the manager wants any of it tracked on this branch, that is a decision beyond this plan.
5. **VERSION stays 1.3.11-dev** - the p40 review's flagged merge collision with the sibling 1.3.10 branches:
   the release owner's VERSION + CHANGELOG commit owns the final number.

## Rules checked

- **No GPU**: no CUDA/HIP binary run, no engine, no nvidia-smi - the fix is driver Python, tested against
  the Python stand-in (models/fake/saguaro_fake.py) under the real driver (serve/qfn_engine.py's
  StrataEngine); the engine analysis (step 2) is source reading.
- **Worktree confinement**: relative paths only (the sanctioned /opt/llm/saguaro/.venv/bin/python the one
  absolute path); temp files and command output under scratch/ (TMPDIR=scratch for the test runs); nothing
  read, listed or written outside the worktree (the shared info/exclude was never read - only git's own
  check-ignore output naming it was seen).
- **Commits**: one per numbered step (d07d9fa2c3 for step 3) plus the disclosed step-0 base commits
  (654ed1549e, fcb6b02cd6); named-path adds, never git add -A; no attribution lines (no Co-Authored-By,
  Claude-Session or Assisted-by); no git stash; no cd / cd ..; no pkill/pgrep.
- **serve/qfn_engine.py**: the standing instruction names engines/qfn/serve/server.py +
  tools/saguaro/extract_qfn_engine.py - neither exists on this tree or on release/1.3.x (verified with git
  ls-tree); serve/qfn_engine.py is the source here (the generator's alternatives were deleted by 3b064de7d9;
  every 1.3.10 driver commit edits it directly), so it is edited directly - the stale instruction noted, not
  followed into paths that do not exist.
- **Test modules**: only the plan's (serve.test_saguaro_fake), one at a time - pre-fix under timeout (the
  hang reproduction), post-fix (5 OK); the adjacent modules' pins checked by hand, not run (the plan does
  not name them).
- **Unattended**: no questions asked or permission sought; no sub-agents; every step of the plan carried
  through to this committed report. Steps 1-2 are analysis (no files changed): the house deleted a scratch
  ANALYSIS commit as "by mistake" (29b4387f77), so their mapping rides here and in the step-3 commit message
  rather than in separate commits - the working copy is scratch/wfr/ANALYSIS.md (untracked, scratch/ is
  gitignored).

This report is force-added past the shared info/exclude that names REPORT-*.md (the house way);
PLAN-wait-forever-refusal.md and ref/ stay untracked; scratch/ stays out.