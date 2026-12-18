VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT - p3-grow-path, round 4 (read-only review of `git diff 90e6c05592..HEAD`)

Reviewed `90e6c055921b4fa4e485f9c1a789ec3f406d2f1b..HEAD` (`da99b0ccd2`) against PLAN-p3-grow-path.md,
REPORT-p3-grow-path.md and FIX-REPORT.md (round 3).  This round lands the five fix commits that answer the
round-3 review: **F1** (`4ff2c8e524`, the conversations' ranks (3)/(6) dead on the main admission path),
**F2** (`ea4d0452b0`, the host target), **F3** (`7f50498a62`, slot_fit thinned to the backing call),
**N-claims** (`f780e1daa1`, a failed admission releases its claim) and the **spurious-BWAIT nit**
(`957d87ed2a`).  I read the full diff line by line, re-verified each fix against the round-3 finding, ran the
plan's named CPU test module (`grow_path_test`), and re-checked the source-pin anchors.  No code was edited;
this file is the only thing written.  CPU only - no GPU, no engine, no `nvidia-smi`.

**The verdict is MERGE-WITH-NITS.**  The three round-3 FIX-FIRST grounds are all closed: F1 (the correctness
bug) is fixed, and the two conformance clauses the round-3 verdict named (item 2's "and host", item 3's
"slot_fit keeps only the backing call") are now delivered.  Every numbered plan item is done.  What remains
are carried / low findings that are not FIX-FIRST drivers: M2 (two `vram` ends outside step 1's scope, the
manager's call), the `needs_pause` "retry" interim (REPORT 9.1 - the plan scopes the hold-and-retry pause to
p3-pause-engine; see the conformance note and the finding below), a multi-GPU grow observation for CB2, and a
stale comment.  Details, the fix verification and the conformance table follow.

---

## The round-3 findings, verified fixed this round

### F1 (round-3 HIGH, the FIX-FIRST driver) - FIXED and correct: the conversations' ranks (3)/(6) are live on the main admission path

The round-3 bug: `conv_park` opened with `vram_reclaim`'s guard
(`conc_serving || in_prompt_read || adm_active || share_live || cy_held_n > 0`), but `conv_park` runs only
*inside* the admission - `adm_run` sets `adm_active`/`in_prompt_read` (and `conc_serving`, generate.cpp:24436)
before `adm_prepare` -> `slot_admit_fit` -> the Broker's walk -> the ranks (3)/(6) release hook -> `conv_park` -
so the guard returned 0 on its first line every time, on the very path that needs it.  The drop loop was removed
but not replaced.

The fix (`4ff2c8e524`): the guard now keeps only what is genuinely "other work in flight"
(generate.cpp:21460-21462): `grow_quiet()` (i.e. `!pipe_inflight()`, assigned generate.cpp:19790) plus
`share_live || cy_held_n > 0`.  The admission's own `adm_active`/`in_prompt_read`/`conc_serving` no longer
block.  Verified:

* This is the meaningful quiet check, and it is live on the main path: the admission drains the cards before the
  fit (`pipe_drain` at generate.cpp:22559, immediately before `slot_admit_fit` at :22562), and `pipe_drain`
  loops `pump` until `pipe_inflight()` is false (:20612-20617), so `grow_quiet()` is true when the walk runs.
  The other admission call sites are quiet too: the takeover fit drains first (:30046 before :30051), and the
  give_way path runs at a piece boundary where "the pipeline [is] drained - nothing runs during a piece"
  (:28446-28447, :27934).  Where a card is genuinely not quiet, `conv_park` returns 0 and the Broker moves on -
  the safe direction (a wait, never a wrong park).
* It matches the codebase's own precedent: `ram_reclaim`'s `adm_self` mode (generate.cpp:25237-25239) already
  reasons that "the run's own flags ... are set before the fit, and the card is drained there ... so they are
  not 'another read or window in flight'".  `vram_reclaim` (:25340) keeps the full flag guard - it is not the
  admission's release path.
* The admission's own slot is never parked: `conv_cands` marks a candidate busy for `sl.active || sl.reading ||
  sl.partial || slot_waits(b) || b == admit_slot || b == adm_fill || b in grow_park_skip`
  (generate.cpp:18941-18944), and `grow_park_skip` carries the admission's slot `b` and the `keep` slot around
  the walk (:19099-19101, cleared :19104).  So the per-candidate busy set excludes every slot with work of its
  own - the same exclusions the drop loop it replaces had (base: `j == b || j == admit_slot || j == keep ||
  sj.active || sj.reading`), and nothing looser.
* The round-3 releasable/release inconsistency resolves with it: `releasable` reports the bucket's held bytes
  (a pure figure) while `release` (via `conv_park`) answers 0 only when the cards are genuinely not quiet - the
  honest "not now"; the Broker handles a holder that gives nothing and moves on.

### F2 (round-3 MEDIUM, conformance item 2's "and host") - FIXED and correct: the host target is wired

The fix (`ea4d0452b0`), three parts in generate.cpp:

* **The free figure** (generate.cpp:18893-18902): the Broker's free-bytes source answers `Where::host_pinned`
  with `strata::core::available_host_bytes()` (conversation_memory.cpp:372 - `std::optional<uint64_t>`, the
  engine's host free figure, already used by the conversation-cache paths).  An unknown RAM reading answers
  `UINT64_MAX`, so the host walk is a no-op (granted, nothing given) rather than reading "zero free" and
  dropping RAM copies on a box whose RAM cannot be measured - fail-safe, and correct.
* **The target** (generate.cpp:19088-19098): one host `GrowTarget` (`Where::host_pinned`, `kNoDevice`) for the
  claim's bytes the slot's host copies do not already pin.  Units check out: `session_host_backed` is BYTES
  (session.hpp:138, session.cpp:420) and `session_host_backed_cells` is CELLS with -1 = pinned-whole
  (session.hpp:143, session.cpp:198); a pinned-whole stage asks nothing (`< 0` continue), an elastic one asks
  the claim's bytes less what it pins now.  The per-stage shortfalls are summed into one aggregate host target -
  consistent with the claim being the conversation's total cells.
* **The walk** (generate.cpp:19002-19040): rank 1 (`saved_ram_copies`, a host-RAM holder) is reachable - its
  hook answers every non-`device` `Where` (:19005, :19015), so `host_pinned` reaches it (coldest-clean order,
  the unsaved written first - LIFE-11).  The device-only holders answer 0 for the host.  And the Broker checks
  free bytes before it walks (broker.hpp:99-100: `if (free_now >= bytes) return g`), so a healthy box is
  granted with nothing given - the happy path is unchanged.

The round-3 "no engine API yet" premise was indeed wrong - the API exists and generate.cpp already calls it.

### F3 (round-3 MEDIUM, conformance item 3's "slot_fit keeps only the backing call") - FIXED and correct

The fix (`7f50498a62`): `slot_fit` loses its give block (the paul-kv-giveway-164k floor give) and the dead
`floor` parameter (generate.cpp:18146-18196 - a budget short after the fit/rest paths is now `return 1`, the
return-2 busy-card path survives via the rest-candidate check :18171-18177).  All eight call sites drop the
floor argument (verified by grep: `slot_fit(b, upto + 1, true, all_quiet)` x2 at :19127/:19143,
`slot_fit(b, need, false, quiet)` x2 at :19291/:19307, the neighbour step-ahead :19188, the two `adm_prepare`
pre-fits :22556/:22561, the fast-lane eligibility fit :23381).  The working-minimum give rides the Broker's
rank-7 seat sized for 0 (`make_vram_evictable(k, 0)`, generate.cpp:18917-18922) - the guarantee stands, moved
through the table (RULE-context-wins-over-caches, Q7/D-002).  The routine give (`giveway_step` /
`free_to_driver`) is untouched.

The source pin (`serve/test_paul_kv_giveway.py`) is updated to the new mechanism and **strengthened**: it now
pins the admission's Broker walk, the rank-7 seat at working minimum 0, the thinned call sites (x2/x2), and
asserts the fit's floor give is GONE (`assertNotIn("if (!give_on || gv[k].lo <= floor) return 1;")`).  I
verified every anchor resolves by grep: the `assertIn`s count 1/1/2/2/4/1/1/1 and both `assertNotIn`s are 0.
No assertion weakened - the old pin asserted the give's presence, the new one its absence plus the table's
carrier.  (The module is a source-pin test, not an `engine_lines` host test; its re-run is the manager's, as
the FIX-REPORT says - the anchors resolve, which is what a review can check CPU-only.)

### N-claims (round-3 LOW) - FIXED: a failed admission releases its claim

The fix (`f780e1daa1`): the two post-booking failure returns now call `grow_claims.release(ckey)` - the
device-sync failure in the start-over loop (generate.cpp:19163) and the no-room refusal (:19181).  `release` is
idempotent (claims.hpp:153-158: a conversation the book does not hold is a no-op), and a retry re-admits and
re-claims.  The pre-booking device-sync return at the top (:19046-19049) needs nothing (no claim yet).
`charged_cells`/`free_cells` stay true for the next admission's maths.

### Spurious-BWAIT nit (round-3) - FIXED: the wait is said only after the fallback has failed

The fix (`957d87ed2a`): the admission's `BWAIT` block moved below the fit fallback and the `ram_reclaim` loop
and is gated by `!ok` (generate.cpp:19148-19152) - a served-by-fallback admission says nothing; a held one
says its reason once, gated by `bwait_mem`.  The `bwait_mem` lifecycle is unchanged (set once per wait, cleared
on a served fit :19128, on `slot_end` :19238, and by the grow path :19310).  A held admission then takes the
`no_room` -> `BRA` fallback, and QE clears the pause on `BRA`, so the brief wait record self-corrects.

---

## Findings (none is a FIX-FIRST driver)

### M2 - LOW (carried from rounds 2-3, unchanged): two paths still end a RUNNING answer `vram` for memory

The YaRN-move failure (`slot_end(b, "vram", true)`, generate.cpp:19591 - "the rows and the move both want
memory of the card: never `length`") and `end_slots_vram` (`slot_end(b, "vram", false)`, generate.cpp:20269,
"no VRAM for its window on stage ...; the request fails, the engine goes on", called at :20537) still end an
active slot `vram` for memory.  This is outside plan item 1 / Q13's `slot_grow_or_end` scope, so it is **not a
conformance miss** against the numbered items - but the plan's title "memory never ends an answer" is not yet
true engine-wide, and the Q13 503-after-output class can still occur on those two paths.  FIX-REPORT carries it
accurately as the manager's scope decision (landing it blind would be scope creep with distinct semantics).
Carried unchanged; the line numbers moved with this round's edits, the paths are as described.

### REPORT 9.1 - the `needs_pause` "retry" interim (carried open question; the plan scopes the pause to p3-pause-engine)

Plan item 2: "`needs_pause` -> for now BWAIT and retry (p3-pause-engine adds the pause)".  What the code does
on `kWaitMemory`/`kWaitVision` (generate.cpp:19116-19183): run the `slot_fit` fallback, then the `ram_reclaim`
loop, then - only if still not served - say `BWAIT` once, then take the existing `no_room` -> `BRA` fallback
(the server continues the request in the solo/main context, which `test_batch_admit_fallback` pins).  So the
`BWAIT` is delivered and the request stays answered (CTX-1 holds via the solo fallback); what is not delivered
is a true *hold-and-retry of the batch admission*.

I read this as delivered, not a missing item, for three reasons.  (1) The plan's own parenthetical - "p3-pause-
engine adds the pause" - scopes the hold-and-retry *pause* mechanism to a future job; a pause is exactly the
hold-and-retry the admission lacks.  (2) REPORT 9.1 notes the true retry "needs a hold mechanism p3-pause-engine
has not added" - so it is not implementable in this job without inventing that mechanism, and the conservative
interim (BWAIT + the tested `BRA` fallback) keeps the request alive and is "never worse off than today".  (3)
With F1 fixed, the `needs_pause` path is now rare - the table serves the bytes first.  The coder flags the
design choice honestly and the glue's `kWaitMemory`/`kWaitVision` is ready for whichever the manager or
p3-pause-engine picks.  **The manager should be aware of this reading**; if "retry" is read strictly as a
required-now hold-and-retry, this row would flip to FIX-FIRST.  I do not read it that way, for the reasons
above.

### Multi-GPU grow observation - LOW (new, for CB2 G3): the grow path's Broker walk covers the first short card only

`slot_grow_or_end` asks the Broker for the **first** short stage only (`grow_glue.grow(..., eslot_dev(k))` then
`break`, generate.cpp:19277-19287 - "the first short stage asks; the fit that follows is the authority on
backing"), and F3 removed `slot_fit`'s per-card expert-cache floor give.  The base grow path gave the expert
cache on **every** short card (`slot_fit(b, need, false, quiet, 0)` with the per-card floor give inside the
per-stage loop).  So in a layer-split multi-GPU setup where a decoding slot is short on several cards at once,
the table walk (rank 7 expert cache, ranks 3/6 conversations) now runs on the first short card only; the other
short cards fall back to `slot_fit`'s rest-candidate path (`rest_one`, :18175) rather than the table.

This is worth a CB2 G3 look ("decode during a 65K read"), but it is not a driver: the worst case is a **wait**
(`BWAIT`, retried at the next settle) - never a wrong result, CTX-1 holds; single-GPU is unaffected (the first
short card is the only card); the broker's first-card walk frees conversations *and* the expert cache there
(more than the base's expert-cache-only give on that card); and plan item 3's "the same broker call" (singular)
matches the single-call implementation - the plan does not say "per card and host" for growth the way it does
for admission (item 2).  Recorded for the manager; the on-card G3 arm settles whether the per-card coverage
matters in practice.

### Stale comment - trivial nit

generate.cpp:19788-19790 describes `grow_quiet` as "the conversations' evictables park only on quiet cards
(**exactly vram_reclaim's guard**)".  After F1 that is no longer exact: `vram_reclaim` (:25340) still blocks on
the admission's own run flags, while `conv_park` (:21460-21462) no longer does.  Comment only - the code is
right, the gloss is stale.

### Claim-log volume - intended (plan step 4), not a finding

The claim-per-admission stderr line (generate.cpp:19109-19115) is emitted on every admission, including one
fully backed with no wait and no give.  It is required by plan item 4 ("the claim per admission"), so this is
intended.  (Minor: it prints before the N-claims release on a failed admission, so a failed admission's line
reports the claim as charged - a harmless diagnostic inaccuracy, the release follows at :19163/:19181.)

---

## What is correct (verified this round)

* **Step 1 (Q13 / CTX-1) is right and intact.** `slot_grow_or_end` never ends a decoding slot `ram`/`vram`/
  `length` for memory: it says `BWAIT <slot> memory|vision` once (gated by `bwait_mem`) and returns 2
  (generate.cpp:19316-19338); the `length` end stays the verdict's own (`sl.p + 2 > o.max_context`,
  generate.cpp:19902, :19995 - CTX-2), untouched.  N1 (the `q == 2` hold also says `BWAIT`, :19298-19304) and
  N4 (the shortfall detail line rides the once-per-wait gate, :19324-19337) are in.  `bwait_mem`'s lifecycle is
  sound: set once per wait (:19151, :19302, :19326 - each gated by `!bwait_mem`), cleared on a served grow
  (:19310), on `slot_end` (:19238) and on a served admission fit (:19128).
* **Step 3's growth wiring is right.** `ClaimBook::grow` at the step boundary (generate.cpp:19282), `kInside` ->
  `kBacked` with no Broker call (MEM-6), `kNeedsRoom` -> the same Broker call, a granted `kNeedsRoom` booked via
  `book_grant` (M1: grow_path.hpp:120-128, claims.hpp:137-148 - consistent with the Broker's granted semantics,
  broker.hpp:104-106, and `grow()`'s increment; `admit`/`grow`/`release` untouched so `claims_test`'s pins
  stand).  `claim_of`/`grow`/`book_grant` are guarded by `admitted()` (generate.cpp:19277), so none throws on
  the engine path.
* **Step 4's log is right.** One `mem.give` line per give (the Broker's, broker.hpp:256 - confirmed in the test
  run); the claim per admission (generate.cpp:19109); no Monitor change (OBS-1).
* **`grow_path_test` passes.** Fresh `g++ -std=c++20 -Wall -Wextra -Werror` build rc 0 zero warnings; run rc 0,
  **37 checks passed** (equal to FIX-REPORT's count).  The `mem.give` lines confirm one per give, the table's
  1->3->5->7 order, and the rank-internal cost tie-break by bytes (rank 3: 100 then 50).  The test genuinely
  exercises the change: order, wait-instead-of-end (`kWaitMemory`/`kWaitVision`, the only end `kAtMaxContext`),
  claim growth (inside/beyond/at-max, book-after-grant), and the `HookEvictable` face - on fake evictables, no
  GPU/engine.
* **Generated-file rule upheld.** `serve/qfn_engine.py`, `serve/server.py` and
  `tools/saguaro/extract_qfn_engine.py` are 0-line in the diff; the BWAIT/heartbeat side is p3-line-protocol's,
  already present.  No hand-edit of a generated file.
* **No new locks; threads and line interleaving clean.** The Broker is called from the serve loop's thread only
  (its own rule); `give_parallel` joins its threads before the Broker's walk; `conv_park` reuses `vram_reclaim`'s
  existing park calls on the same thread.  No `mutex`/`lock_guard`/`atomic` in the code diff.  Every new line is
  on stderr (`fprintf`) or the protocol pipe (`protocol_printf`'s lock-free `write(2)`); no stdout writes, single
  thread, no interleaving.
* **No test changed from answered to refused; no assertion weakened.** The diff adds `grow_path_test.cpp` and
  `ClaimBook::book_grant` (a new method); the only existing test touched is `test_paul_kv_giveway.py`'s source
  pin, updated to F3's mechanism and **strengthened** (it adds an `assertNotIn`).  No test file regressed.
* **Source-pin anchors over the rewired region resolve** (verified by grep; the full re-runs are the manager's):
  `test_paul_kv_giveway.py` (1/1/2/2/4/1/1/1 in, 0/0 not-in - above); `test_batch_admit_fallback.py:401-402`
  (the admission classification `adm_ram = err.rfind("no RAM is left", 0) == 0;` and the `BADM` printf - both
  present); `test_line_pause.py` is a QE-side fake-line test (imports `serve.qfn_engine`, fakes the engine's
  `BWAIT` lines), unaffected by the engine change and by `serve/qfn_engine.py` being untouched.
* **No secrets, no outside-repo paths** in the code diff (the CMake changes use `${CMAKE_CURRENT_SOURCE_DIR}`/
  `${S}`/`${SAGUARO_ROOT}`, relative).  The engine build sources are registered (`engines/qfn/CMakeLists.txt:
  1299-1300`, `:1317-1320`; `engines/qfn/metal/CMakeLists.txt:152-153`, `:165-167`) - only the toolkit builds
  prove these link (the manager's, below).
* **Behaviour with the feature effectively OFF is unchanged.** There is no flag - the glue is always wired - so
  the relevant check is the happy path: on a healthy box the Broker grants with nothing given (free >= ask,
  broker.hpp:99-100; the host walk is a no-op), no `BWAIT`/`BRA` is emitted, and the protocol output is
  byte-identical; the only addition is the required claim-log stderr line (step 4).  The step-1 wait fires only
  on the path that used to end.

---

## Plan conformance

| plan item | state | commit / evidence |
|---|---|---|
| 1 - `slot_grow_or_end` never ends a decoding slot `ram`/`vram`/`length` for memory; it WAITS (`BWAIT <slot> memory`, retry at the next settle); `length` stays for max_context alone (CTX-1/Q13, CTX-2) | done | `e08d7e9453` + N1 `0f8b6d75a0` + N4 `5b95419a0c`; generate.cpp:19316-19338, length verdicts :19902/:19995 untouched (verified) |
| 2 - admission: `ClaimBook::admit` -> `Broker::grow` for the claim's bytes **per card and host**; broker walks free -> ranks 1..7 over the registered Evictables; `needs_pause` -> BWAIT (interim); `wait_vision` -> BWAIT vision; the drop loop and the expert-first `slot_fit(...,0)` give **replaced by the broker's order** (D-002; Q7 said in the report) | done | wired `4b736da5f0`; F1 `4ff2c8e524` (ranks (3)/(6) live on the admission path - the drop loop's replacement); F2 `ea4d0452b0` (the host target, rank 1 reachable); F3 `7f50498a62` (the expert-first give is the table's rank-7 seat, not the fit's); Q7's order change said in REPORT + FIX-REPORT.  The `needs_pause` interim (BWAIT + the tested `BRA` fallback) is delivered; the hold-and-retry pause is p3-pause-engine's per the plan's own wording - REPORT 9.1 carried for the manager (see the finding above) |
| 3 - growth: `ClaimBook::grow` at each step boundary; inside the claim nothing waits; beyond it the same broker call; **`slot_fit` keeps only the backing call** the broker's releases feed | done | growth `4b736da5f0` + M1 `de94731668` (generate.cpp:19277-19287, grow_path.hpp:115-130); the clause landed by F3 `7f50498a62` (slot_fit thinned to the backing call, generate.cpp:18146-18196; the source pin updated + strengthened) |
| 4 - log: one `mem.give` line per give (broker); the claim per admission; no Monitor change | done | `4b736da5f0`; broker.hpp:256 (pinned by grow_path_test's run), generate.cpp:19109; OBS-1 (no Monitor change) |
| 5 - a CPU test of the glue with fake evictables (order, wait instead of end, claim growth); update any test that pinned an `ram`/`vram` end of a running answer to pin the wait instead; run ONLY those + the `tools/engine_lines.py` host tests that cover these lines | done | `48007cdf32` + M1 + N2; `grow_path_test` 37 checks (re-run this round, rc 0, zero warnings).  The update clause is vacuous - no test pinned an `ram`/`vram` end of a running answer (REPORT section 6, re-confirmed).  The run clause is kept - `grow_path_test` run one at a time; no `engine_lines` host test covers the changed region (re-verified: the only tests naming BWAIT/grow are `test_line_pause.py` (QE-side fake lines) and `test_paul_kv_giveway.py` (source pin), neither an `engine_lines` host test) |
| 6 - REPORT-p3-grow-path.md with "Rules checked" + the CB2 steps (GM on every host; G1; G3 incl. resume, lone chat after a neighbour, decode during a 65K read) | done | `8279981fd8` + N3 + N3-residual; REPORT section 10 (Rules checked), section 8 (CB2: GM/G1/G3 with the three arms); FIX-REPORT lists the CB2 GPU work for the manager, updated for this round |

All six numbered items are done.  The only carried item is the REPORT 9.1 `needs_pause` retry interim, which the
plan's own wording scopes to p3-pause-engine (the finding above spells out why I read it as delivered and where
a stricter reading would flip it).  No numbered item is unlanded, so the verdict is not FIX-FIRST.

## Rules checked

Rules checked: CTX-1, CTX-2, MEM-5, MEM-6, MEM-7, SCHED-3, OBS-1, VER-6 (ref/SPEC-saguaro.md); D-001, D-002
(ref/DECISIONS.md); Q7, Q13 (ref/P3-BREAKDOWN.md).  (The plan cites these under `arch-next/`; in this worktree
they live under `ref/` - all rule ids confirmed present.)

## GPU work owed to the manager (never run here - the cards serve other work; carried from REPORT section 8 + FIX-REPORT)

* The engine's **CUDA + HIP gfx906 + Mac Metal builds** with steps 2-4 and this round's F1/F2/F3: the in-tree
  `-fsyntax-only` check is clean (the error set byte-identical to the pre-edit baseline, all pre-existing stub
  gaps outside the diff), but only the toolkit builds prove it **links** - and the Metal target's new
  `evict_experts.cpp` / `evict_ple_cache.cpp` seats (engines/qfn/metal/CMakeLists.txt:152-153) are exactly the
  kind of thing a link proves.
* **CB2 card batch**: **GM on every host** (mangonel, mortar, Paul, the Mac - the `BWAIT`/heartbeat path end to
  end); **G1** (a normal load + short conversation, the happy path unchanged); **G3** - **resume**, **lone chat
  after a neighbour**, **decode during a 65K read** - plus **Q7's order change** (`saguaro_return_after_give_total`,
  a resume TTFT regression beyond noise to Ken with the numbers).  G3 is the arm that proves F1 (the
  conversations' ranks live during admission now), measures F2's host walk and F3's moved give, and is where the
  multi-GPU grow observation above would surface.
* The live Q13 bug's proof: a conversation that grows into a full card WAITS (`BWAIT memory`) and is answered
  when memory frees - never ended `ram`/`vram`/`length` with tokens already out.
* `pin_budget_test` and the engine's own ctest seats that need a GPU toolkit (unchanged from the base).
* The `test_paul_kv_giveway` / `test_batch_admit_fallback` source-pin modules re-run on the manager's tree
  (their anchors resolve - verified by grep above - but they guard the regions this round rewired).

## Review conformance (run-brief)

Read-only: no code edited, REVIEW-RESULT.md the only file written (named-path add when committed, never
`git add -A`).  Relative paths only; no `cd`/`cd ..`, no `git stash`, no `pkill`/`pgrep`; temp files and command
output under `scratch/review-p3-grow-path-r4/` (gitignored).  Ran only the plan's named CPU test module
(`grow_path_test`), one at a time, built and run under `scratch/`; no GPU, no CUDA/HIP test binary, no engine
started, no `nvidia-smi`.  Did not edit `serve/qfn_engine.py` (untouched) or any generated file.  No sub-agents.
No questions asked.  No Co-Authored-By / Claude-Session / Assisted-by lines.  `tools/review_lint.py` on this
file: OK (verdict line first, Plan conformance table with every numbered item, Rules checked line present).