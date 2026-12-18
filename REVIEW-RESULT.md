VERDICT: FIX-FIRST

# REVIEW-RESULT - p3-grow-path, round 3 (read-only review of `git diff 90e6c05592..HEAD`)

Reviewed `90e6c055921b4fa4e485f9c1a789ec3f406d2f1b..HEAD` (`773224f8b3`) against PLAN-p3-grow-path.md,
REPORT-p3-grow-path.md and FIX-REPORT.md (round 2).  This round lands F1 from the round-2 review - the
`generate.cpp` rewiring (plan steps 2-4, commit `4b736da5f0`) - plus N4 (`5b95419a0c`) and N3-residual
(`99f005d2e9`).  I read the full diff line by line, ran the plan's named CPU test module
(`grow_path_test`), and verified the source-pin anchors over the rewired region.  No code was edited; this
file is the only thing written.  CPU only - no GPU, no engine, no `nvidia-smi`.

The verdict is FIX-FIRST on two independent grounds:

* **A correctness bug (F1):** the conversations' give-way ranks (3)/(6) - the replacement for the drop loop
  the plan requires - are dead on the main admission path, because `conv_park`'s guard is set by the very
  admission that calls it.  The code comments claim the ranks park conversations there; they do not.
* **The binding conformance rule:** plan items 2 and 3 each carry a required clause the coder did not land
  (item 2's "and host"; item 3's "slot_fit keeps only the backing call").  A required item missing or
  deferred is FIX-FIRST whatever the reason given (REVIEW-BRIEF; VER-6; tools/review_lint.py).

The delivered work is otherwise sound and the prior-round fixes hold (step 1's wait, the growth wiring, the
glue and its test, the log lines).  Details and the full conformance table follow.

---

## Findings, by severity

### F1 - HIGH (FIX-FIRST driver, correctness): the conversations' ranks (3)/(6) never fire during the main admission path, so the drop loop's replacement does not replace it

**The mechanism.** Plan step 2 removes the admission drop loop (the loop that parked idle slots' conversations
to free VRAM for the admitting slot) and replaces it with the Broker's order - the conversations' bytes giving
through the table's ranks (3) `idle_vram_old` and (6) `idle_vram_recent`, via `conv_park`.  The comments state
this plainly: generate.cpp:19039-19041 ("The drop loop this replaces parked the idle slots' conversations
itself; the table's ranks (3) idle_vram_old and (6) idle_vram_recent now do it ... through the same park path
(conv_park)") and generate.cpp:19089-19090.

**The bug.** `conv_park` opens with `vram_reclaim`'s guard, generate.cpp:21396:
`if (conc_serving || in_prompt_read || adm_active || share_live || cy_held_n > 0) return 0;`
But `conv_park` is called from inside the admission: `adm_run` sets `adm_active = true` and
`in_prompt_read = true` (generate.cpp:24351-24352, and `conc_serving = true` at :24370 when not
`stage_serving`) **before** it runs `adm_prepare` (generate.cpp:24469, :23656), which calls `slot_admit_fit`
(generate.cpp:22496), which runs the Broker's walk (generate.cpp:19060), which calls the ranks (3)/(6) release
hook (generate.cpp:18958-18972), which calls `conv_park` (generate.cpp:18965).  At that point
`in_prompt_read`/`adm_active` are true by the admission's own hand, so `conv_park` returns 0 on its first
line - every time, on the main admission path.  The guard was copied from `vram_reclaim` (generate.cpp:25274),
where those flags being false means "the engine is idle"; but `conv_park` runs *inside* the admission, where
the admission itself sets them.  The guard reads "this admission is in flight" as "something else is in
flight" and blocks.

**The consequence.** During admission the Broker can free the expert VRAM (the rank-7 second seat,
generate.cpp:18898-18903 - `ExpertVramEvictable::release` has no in-flight guard, evict_experts.cpp:298-310)
but **not** the conversations' VRAM.  The drop loop it replaced had no such guard (only per-slot busy checks)
and parked idle conversations during admission.  So an admission whose expert cache is exhausted and whose
remaining bytes sit in idle conversations' VRAM - exactly Paul's 164K/180K reads, the scenario the drop loop
and the expert-first give exist for (REPORT-p3-grow-path section 5.4: "a wiring that frees less than they did
regresses those reads") - now runs: table exhausted -> `needs_pause` -> `kWaitMemory` -> BWAIT
(generate.cpp:19082-19086) -> the `slot_fit` fallback (generate.cpp:19087, the expert give, already done) ->
the kept `ram_reclaim` loop, which fires only on `qsa_host_pin_failed()` (generate.cpp:19099, RAM-short, not
the VRAM-short case) -> `no_room` -> `BRA`, where it used to succeed by parking the idle conversations.  This
is the regression REPORT section 5.4 warned about, and it is structural, not a maybe: the guard makes the
replacement dead on the path that needs it.  It also means the plan's Q7/D-002 order change (idle
conversations give way *before* any expert) is not realised during admission - only rank 7 (experts) gives,
the opposite of the table's order.

**Why CPU verification did not catch it.** `grow_path_test` drives the glue on fake evictables; `conv_park`
and its guard are engine-side in `generate.cpp` and are not exercised by any CPU test (there is no CPU build
of the engine's admission path).  The `-fsyntax-only` check passes (the guard compiles).  It would surface
only on cards (CB2's G3 resume / lone-chat arms).  The releasable/release hooks are also inconsistent: the
(3)/(6) `releasable` hook (generate.cpp:18942-18957) reports the bucket's held bytes without the guard, while
`release` returns 0 under it - the Broker sees bytes it cannot get (handled gracefully, but it shows the guard
belongs in neither hook alone).

**What a fix looks like.** Either `conv_park` must not treat the admission's own `adm_active`/`in_prompt_read`
as "in flight" (the admission has already drained the cards - `pipe_drain` at generate.cpp:22493 - so
`grow_quiet()`/`pipe_inflight()` is the meaningful quiet check here), or the conversations must give through a
path that is live during admission.  Until then the drop loop is removed but not replaced, and the plan's step
2 ("The drop loop ... [is] replaced by the broker's order") is not delivered on its main path.

### F2 - MEDIUM (conformance, plan item 2): "per card and host" - the host target is not wired

Plan item 2: "`ClaimBook::admit` -> `Broker::grow` for the claim's bytes **per card and host**."  Only device
targets are built (generate.cpp:19049-19056, every `GrowTarget` is `Where::device`); the host target is left
open (FIX-REPORT deviation 4: "the host's free figure has no engine API yet").  The Broker's free-bytes source
also answers 0 for anything but `Where::device` (generate.cpp:18878-18883), and `GrowPath::grow` is called only
with `Where::device` (generate.cpp:19227).  So the host side of the walk never runs on the engine path, and
rank 1 (`saved_ram_copies`, a host-RAM holder, generate.cpp:18981-19019) is registered but unreachable - its
`releasable`/`release` answer 0 for `Where::device` and no host target is ever passed.  RAM-short admissions
are covered by the kept `ram_reclaim` loop (generate.cpp:19099-19103) "as today", so behaviour is preserved -
but the plan's broker-walks-the-host requirement is not implemented.  A required sub-item, missing.

### F3 - MEDIUM (conformance, plan item 3): "slot_fit keeps only the backing call" - slot_fit keeps its give

Plan item 3: "`slot_fit` (~G:17739) **keeps only the backing call** the broker's releases feed."  `slot_fit`
keeps its own give logic and is still called with floor 0 as the admission's and the grow's fallback
(generate.cpp:19087, :19102, :19234, :19250).  The coder states this as deviation 1 (FIX-REPORT: "slot_fit's
give-to-0 stays as a safety net ... the one place the wiring is deliberately not a pure replacement").  The
plan's clause is explicit and is not met: `slot_fit` does more than keep the backing call.  (The growth half of
item 3 - `ClaimBook::grow` at the step boundary, inside the claim nothing waits, beyond it the same broker call
- **is** done: generate.cpp:19221-19231, grow_path.hpp:121-136.)

### M2 - LOW (carried from round 2, unchanged): two paths still end a RUNNING answer `vram` for memory

The YaRN-move failure (`slot_end(b, "vram", true)`, generate.cpp:19534) and `end_slots_vram`
(`slot_end(b, "vram", false)`, generate.cpp:20212, called at :20480) still end a running answer `vram` for
memory.  This is outside plan step 1 / Q13's `slot_grow_or_end` scope, so it is **not a conformance miss**, but
the plan's title "memory never ends an answer" is not yet true engine-wide and the Q13 503-after-output class
can still occur on those two paths.  FIX-REPORT carries it accurately as the manager's scope decision, not
fixed.  Carried unchanged; the line numbers moved with this round's edits, the paths are as described.

### N-claims - LOW: a failed admission leaves its claim booked

`slot_admit_fit` books the claim (generate.cpp:19046) before the Broker's walk; if the admission then fails
(`slot_admit_fit` returns false, generate.cpp:19126), nothing releases it - `grow_claims.release` fires only at
`slot_end` (generate.cpp:19164) and the three park paths (generate.cpp:21427, :25221, :25319), none of which
run on a failed admission.  `charged_cells` is therefore over-counted (and `free_cells` under-counted) for a
slot whose last admission failed, until that slot's next admission replaces the claim (idempotent re-admit,
charges the difference).  Bounded (one claim per slot) and self-healing, and the Broker checks the real free
bytes first, so backing is unaffected - but `free_cells`-reading maths (the `kNeedsRoom` prediction,
claims.hpp:118) is conservative off a stale figure, and the claim-per-admission log line (generate.cpp:19067)
reports it.  Worth a release on the failure path.

### Nits

* **Spurious BWAIT on a served-by-fallback admission.** The admission says `BWAIT` (generate.cpp:19083) *before*
  the `slot_fit` fallback runs; an admission the fallback then satisfies (generate.cpp:19087-19088) has already
  emitted a `BWAIT` the server records as `pause_waiting`.  It self-corrects (the first `BT`/`BDONE` clears it,
  and QE clears the pause on `BRA`), so it is a brief misleading heartbeat, not a stuck state - but emitting the
  wait only after the fallback has failed would be cleaner.
* **Claim-log volume.** The claim-per-admission line (generate.cpp:19067) is emitted unconditionally on every
  admission, including one fully backed with no wait and no give.  It is required by plan step 4 ("the claim per
  admission"), so this is intended, but it is a new stderr line on the happy path.
* **Stale pin comment.** `serve/test_paul_kv_giveway.py:266`'s comment says the admission's
  `slot_fit(b, upto + 1, true, all_quiet, 0)` appears "x3"; the drop-loop removal left it at x2 (generate.cpp:
  19087, :19102).  The pin is `assertIn` (at least once), so the test still passes - comment only.

---

## What is correct (verified this round)

* **Step 1 (Q13 / CTX-1) is right.** `slot_grow_or_end` never ends a decoding slot `ram`/`vram`/`length` for
  memory: it says `BWAIT <slot> memory|vision` once (gated by `bwait_mem`) and returns 2 (generate.cpp:
  19259-19281); the `length` end stays the verdict's own (max_context, CTX-2), untouched.  N1 (the `q == 2`
  hold also says `BWAIT`, generate.cpp:19241-19248) and N4 (the shortfall detail line rides the once-per-wait
  gate, generate.cpp:19267-19279) are in.  `bwait_mem`'s lifecycle is sound: set once per wait, cleared on grow
  (generate.cpp:19253), on `slot_end` (generate.cpp:19182) and on a served admission fit (generate.cpp:19088).
* **Step 3's growth wiring is right** (apart from F3): `ClaimBook::grow` at the step boundary, `kInside` ->
  `kBacked` with no Broker call (MEM-6), `kNeedsRoom` -> the same Broker call, a granted `kNeedsRoom` booked via
  `book_grant` (M1, grow_path.hpp:126-134, claims.hpp:137-148); `kAtMaxContext` left to the verdict (CTX-2).
  `claim_of`/`grow`/`book_grant` are guarded by `admitted()` (generate.cpp:19221), so none throws on the engine
  path.
* **Step 4's log is right.** One `mem.give` line per give (the Broker's, broker.hpp:255-270 - confirmed in the
  test run); the claim per admission (generate.cpp:19067); no Monitor change (OBS-1).
* **`grow_path_test` passes.** Fresh `g++ -std=c++20 -Wall -Wextra -Werror` build rc 0 zero warnings; run rc 0,
  **37 checks passed** (equal to FIX-REPORT's count).  The `mem.give` lines confirm one per give, the table's
  1->3->5->7 order, and the rank-internal cost tie-break by bytes (100 then 50).
* **Generated-file rule upheld.** `serve/qfn_engine.py`, `serve/server.py` and
  `tools/saguaro/extract_qfn_engine.py` are 0-line in the diff; the BWAIT/heartbeat side is p3-line-protocol's,
  already present.  No hand-edit of a generated file.
* **No new locks; threads and line interleaving clean.** The Broker is called from the serve loop's thread only
  (its own rule, broker.hpp:13-14); `give_parallel` joins its threads (generate.cpp:18035) before the Broker's
  walk, so the routine and second expert seats are never used at once; `conv_park` reuses `vram_reclaim`'s
  existing park calls on the same thread.  No new `mutex`/`lock_guard` in the diff.  Every new line is on
  stderr (`fprintf`) or the protocol pipe (`protocol_printf`'s lock-free `write(2)`); no stdout writes, single
  thread, no interleaving.
* **No test changed from answered to refused; no assertion weakened.** The diff adds `grow_path_test.cpp` and
  `ClaimBook::book_grant` (a new method; `admit`/`grow`/`release` untouched, so `claims_test`'s pins stand); no
  existing test file is modified.
* **Source-pin anchors over the rewired region still resolve** (verified by grep; the full re-runs are the
  manager's, per FIX-REPORT): `test_paul_kv_giveway.py:266/267` (`slot_fit(b, upto + 1, true, all_quiet, 0)` x2,
  `slot_fit(b, need, false, quiet, 0)` x2), :268-272, and the :274 `assertNotIn` (0 occurrences);
  `test_batch_admit_fallback.py:401-402` (the admission classification and `BADM`, both present) and its
  qfn_engine.py anchors (serve untouched).
* **No secrets, no outside-repo paths** in the code diff (the only `/...` matches are the conversation-`tokens`
  fields and the stderr lines); the CMake changes use `${CMAKE_CURRENT_SOURCE_DIR}`/`${S}` (relative).
* **The engine build sources are registered.** `engines/qfn/CMakeLists.txt:1299-1300` adds `evict_ple_cache.cpp`
  and the `runtime/conv/include` crossing; `engines/qfn/metal/CMakeLists.txt:152-153` adds `evict_experts.cpp`
  (a disclosed pre-existing Metal gap) and `evict_ple_cache.cpp`.  Only the toolkit builds prove these link (the
  manager's, below).

---

## Plan conformance

| plan item | state | commit / evidence |
|---|---|---|
| 1 - `slot_grow_or_end` never ends a decoding slot `ram`/`vram`/`length` for memory; it WAITS (`BWAIT <slot> memory`, retry at the next settle); `length` stays for max_context alone (CTX-1/Q13, CTX-2) | done | `e08d7e9453` + N1 `0f8b6d75a0` + N4 `5b95419a0c`; generate.cpp:19199-19282 (verified) |
| 2 - admission: `ClaimBook::admit` -> `Broker::grow` for the claim's bytes **per card and host**; broker walks free -> ranks 1..7 over the registered Evictables; `needs_pause` -> BWAIT and retry; `wait_vision` -> BWAIT vision; the drop loop and the expert-first `slot_fit(...,0)` give **replaced by the broker's order** (D-002; Q7 said in the report) | missing | wired `4b736da5f0`, but: host target not wired (F2, generate.cpp:19049-19056); conversations' ranks (3)/(6) dead during admission - the drop loop is removed but not replaced (F1, generate.cpp:21396); the expert-first give is kept as a fallback, not replaced (FIX-REPORT deviation 1); `needs_pause` "retry" is the fit fallback, not a retry (REPORT 9.1).  Q7 is said in the report (done part) |
| 3 - growth: `ClaimBook::grow` at each step boundary; inside the claim nothing waits; beyond it the same broker call; **`slot_fit` keeps only the backing call** the broker's releases feed | missing | growth done `4b736da5f0` (generate.cpp:19221-19231, grow_path.hpp:121-136); but "slot_fit keeps only the backing call" is not done - slot_fit keeps its give (F3, generate.cpp:19087/19234/19250) |
| 4 - log: one `mem.give` line per give (broker); the claim per admission; no Monitor change | done | `4b736da5f0`; broker.hpp:255-270 (pinned by grow_path_test), generate.cpp:19067; OBS-1 (no Monitor change) |
| 5 - a CPU test of the glue with fake evictables (order, wait instead of end, claim growth); update any test that pinned an `ram`/`vram` end of a running answer to pin the wait instead; run ONLY those + the `tools/engine_lines.py` host tests that cover these lines | done | `48007cdf32` + M1 `de94731668` + N2 `d35c01770d`; `grow_path_test` 37 checks (re-run this round, rc 0).  The update clause is vacuous - no test pinned an `ram`/`vram` end of a running answer (REPORT section 6, confirmed).  The run clause is kept - `grow_path_test` run; no `engine_lines` host test covers the changed region (verified: none references BWAIT/claim-log/waits/give-way/mem.give/slot_grow_or_end/bwait_mem/grow_glue/GrowDecision) |
| 6 - REPORT-p3-grow-path.md with "Rules checked" + the CB2 steps (GM on every host; G1; G3 incl. resume, lone chat after a neighbour, decode during a 65K read) | done | `8279981fd8` + N3 `fe2ed44f8b` + N3-residual `99f005d2e9`; REPORT section 10 (Rules checked), section 8 (CB2: GM/G1/G3 with the three arms); FIX-REPORT lists the CB2 GPU work for the manager |

Items 2 and 3 are missing (required clauses the coder did not land, disclosed as deviations).  Per the binding
conformance rule - a required item missing or deferred is FIX-FIRST whatever the reason given - and with the F1
correctness bug on top, the verdict is FIX-FIRST.  The manager decides: land F1-F3 here (fix the `conv_park`
guard, wire the host target, thin `slot_fit`), or re-scope the plan's step 2/3 wording to the delivered
behaviour.

## Rules checked

Rules checked: CTX-1, CTX-2, MEM-5, MEM-6, MEM-7, SCHED-3, OBS-1, VER-6 (ref/SPEC-saguaro.md); D-001, D-002
(ref/DECISIONS.md); Q7, Q13 (ref/P3-BREAKDOWN.md).

## GPU work owed to the manager (never run here - the cards serve other work; carried from REPORT section 8 + FIX-REPORT)

* The engine's CUDA + HIP gfx906 + Mac Metal builds with step 1 / N1 / N4 and steps 2-4: `-fsyntax-only` against
  the real CUDA 13.1 headers is rc 0, but only the toolkit builds prove it **links** - and the Metal target's new
  `evict_experts.cpp` / `evict_ple_cache.cpp` seats (engines/qfn/metal/CMakeLists.txt:152-153) are exactly the
  kind of thing a link proves.
* CB2 card batch: **GM on every host** (mangonel, mortar, Paul, the Mac - the `BWAIT`/heartbeat path end to end);
  **G1** (a normal load + short conversation, the happy path unchanged); **G3** - **resume**, **lone chat after a
  neighbour**, **decode during a 65K read** - plus **Q7's order change** (`saguaro_return_after_give_total`, a
  resume TTFT regression beyond noise to Ken with the numbers).  G3 is the arm that would expose F1 (the
  conversations' ranks dead during admission) and measure the kept fit-give fallback and the derived `pool_cells`.
* The live Q13 bug's proof: a conversation that grows into a full card WAITS (`BWAIT memory`) and is answered when
  memory frees - never ended `ram`/`vram`/`length` with tokens already out.
* `pin_budget_test` and the engine's own ctest seats that need a GPU toolkit (unchanged from the base).
* The `test_paul_kv_*` / `test_batch_admit_fallback` source-pin modules re-run on the manager's tree (their
  anchors resolve - verified by grep above - but they guard the regions this round rewired).

## Review conformance (run-brief)

Read-only: no code edited, REVIEW-RESULT.md the only file written (named-path add when committed, never
`git add -A`).  Relative paths only; no `cd`/`cd ..`, no `git stash`, no `pkill`/`pgrep`; temp files and command
output under `scratch/review-p3-grow-path-r3/` (gitignored).  Ran only the plan's named CPU test module
(`grow_path_test`), one at a time, built and run under `scratch/`; no GPU, no CUDA/HIP test binary, no engine
started, no `nvidia-smi`.  Did not edit `serve/qfn_engine.py` (untouched) or any generated file.  No sub-agents.
No questions asked.  No Co-Authored-By / Claude-Session / Assisted-by lines.  `tools/review_lint.py` on this file:
see the commit message.