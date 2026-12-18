VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT p3-pause-engine - the pause/resume mechanism at the grow path's tail; the glue CPU test; the engine folding is int-p3c's

Scope: `git diff 5520717704b80c208e41882a11a2ca208be4ae9c..HEAD` on `saguaro/q1-p3-pause-engine` - 4 files,
+1000/-0, all additive: `engines/qfn/src/program/pause_path.hpp` (new, 404 lines, the mechanism),
`engines/qfn/tests/core/pause_path_test.cpp` (new, 395 lines, the glue CPU test), `CMakeLists.txt` (+16, the test
seat under `MAYA_BUILD_TESTS`), `REPORT-p3-pause-engine.md` (+185). Five commits: `c0005d3c05` (step 1),
`8241e68c56` (step 2), `8324be9d8b` (step 3), `ce0d0e8360` (step 4), `eefc5c438b` (the report) - the mapping
matches REPORT section 1's table exactly. Reviewed against PLAN-p3-pause-engine.md and REPORT-p3-pause-engine.md.
The verdict is MERGE-WITH-NITS: every numbered plan item is delivered with a commit, the delivered code is sound
(no blocking defect), and the findings are M1 (a latent design gap in the UNWIRED glue - flag now so int-p3c does
not inherit it silently), L1 and N1. The one boundary the report draws - no `generate.cpp` rewiring, the engine's
folding of the hooks into `park_body`/`protocol_printf`/the broker's room view left to int-p3c - is the plan's own
(base note: "int-p3c folds both"; "CPU only"; the test clause prescribes the fake-hook glue test), and the base
branch carries no broker in the engine at all (PLAN-p3-grow-path's own engine-rewiring steps are the finisher's,
per FIX-REPORT.md), so there is no `needs_pause` landing point in generate.cpp to wire `on_wait` into on this
tree. Unlike PLAN-p3-grow-path - whose numbered steps 2-4 explicitly named `slot_admit_fit`/`ClaimBook::grow`/the
log line and whose coder's own table said "NOT done" (that review's F1) - this plan's numbered items are the
mechanism + the glue test + the report, and every one is done. The report states the boundary explicitly (section
1's "What this run deliberately did NOT do", section 6 item 1's wiring map). M1/L1/N1 are code-quality findings in
the delivered glue, not absent items; the manager should route M1 to int-p3c (or authorise a fix on this branch).

## Findings (by severity)

Blocking: none.

Major:

- **M1 (MEDIUM, latent in the unwired glue - flag now so int-p3c does not inherit it silently).** The deferred
  pick is not re-validated at the boundary. `PausePath::on_wait` (engines/qfn/src/program/pause_path.hpp:208-226)
  records the victim pick as `pending_`; `run_boundary` (:237-266) re-checks only that the victim is still tracked
  (:239-240), never that the pick's conditions still hold. If the state moves between pick and boundary (one
  settle step): room appears (another conversation ends) and one grower's growth is served - the deadlock is
  dissolved, SCHED-9a's firing condition ("every growing conversation is blocked", ref/SPEC-saguaro.md:131) no
  longer holds, yet `run_boundary` still parks the most recently admitted grower and emits `BPAUSE ...
  deadlock_break` - a cause that no longer applies, carried to the client through the SCHED-11 heartbeat
  (serve/qfn_engine.py:1923-1924, `last_pause`). Likewise a later `on_wait` returning `kHold` (:225) does not
  clear an existing `pending_` pick, so a stale pick survives even a kHold. Related residue: `pending_break_` is
  set only on a break pick (:222) and reset only on a successful run (:264) - harmless today because it is read
  only when the pending cause is `kDeadlockBreak` (:257-262), but a fix should clear both together. Impact today:
  none - the glue is unwired (`pause_path.hpp` is included by nothing but its test; generate.cpp carries no
  reference), zero runtime impact. When wired: wasted pause/resume churn plus a protocol/log line whose stated
  cause no longer holds; a theoretical SCHED-9 rank violation only if the engine re-tracks the victim at a
  different base rank between pick and boundary (base rank is admission-fixed under D-032, so unlikely). The fix
  is small and compatible with the existing pins (the tests change no state between `on_wait` and `run_boundary`,
  so a re-check picks the same victim): re-run `pick_victim`/`deadlock_break` inside `run_boundary` against the
  current `displace_view()` and drop the pending pick when it no longer fires - or have int-p3c's boundary
  re-validate before calling `run_boundary`. REPORT section 6 item 1's wiring map is the right place for the
  finisher to carry it.

Low:

- **L1 (LOW, test coverage / report attribution).** The both-finish test does not model the pause-time claim
  release LIFE-8 requires (ref/SPEC-saguaro.md:93 "row and VRAM claim released"; the claim book's own contract,
  runtime/conv/include/saguaro/conv/claims.hpp:150-153 "Release on IDLE or PAUSED"): in
  `test_two_equal_rank_growers_both_finish` (pause_path_test.cpp:328-381) B's ClaimBook claim is never released
  when B pauses (`claims.release` is called only for A at its end, :364) and B resumes without re-admission. The
  report correctly assigns release/re-admit to the engine wiring (REPORT open question 1: "on a pause the engine
  must release the victim's claim (LIFE-8...) and re-admit it at the resume - PausePath deliberately does not
  touch claims"), so this is not a conformance miss - but "the both-finish test shows the shape" overstates
  slightly: the test shows release-on-the-finisher's-end plus re-booking-via-own-growth, not the pause-time
  release/re-admit cycle. The finisher's wiring must add it; a pin would be stronger. Related observation:
  `forget()` on a PAUSED conversation (a pause that ends without a BRESUME - the serve side's own rule,
  serve/qfn_engine.py:1516-1522) is implemented (pause_path.hpp:192-196) but not directly tested (the
  both-finish test forgets only an active conv, pause_path_test.cpp:365); the path is two `erase_if`s, trivial.

Nits:

- **N1 (NIT, comment precision).** `test_resume_order_and_front_of_rank`'s comment (pause_path_test.cpp:285-287)
  says "the resumed ones lead, in resume order", but both resumes land on the same driven-clock tick (no `tick`
  between the two `resume_next` calls, :272-281), so `resumed_at` ties and the resumed pair's visible order is
  admission order (2 before 4; the tie-break at pause_path.hpp:323-324) - resume order would put 4 first. The
  check is deterministic and passes; only the comment names an ordering its inputs cannot exercise (the same
  class as the grow-path review's N2).

## What I verified (CPU only, read-only review)

* **The full diff, read line by line** (4 files above). No production file is touched: generate.cpp,
  serve/qfn_engine.py and serve/server.py carry 0-line diffs; the only non-new file change is CMakeLists.txt's
  test seat.
* **Behaviour with the feature OFF is byte-identical**: there is no feature flag and none is needed -
  `pause_path.hpp` is included by nothing but its test (tree-wide grep), the engine carries no PausePath
  reference, and the CMake addition is a test target under `MAYA_BUILD_TESTS` only. Every engine and serve
  output path is untouched; nothing runs until int-p3c wires it.
* **The generated-file rule is trivially satisfied**: `serve/qfn_engine.py` and `serve/server.py` 0-line diff;
  no generated file in the diff, so nothing to re-extract.
* **Locks / threads / stdout**: the diff adds no lock and no thread. `PausePath` is unsynchronised pure glue
  (like `GrowPath`); the hooks (`park`/`restore`/`room`/`emit_line`/`log_line`/`now_s`) are synchronous calls on
  the caller's thread, and the header claims no thread safety - the engine's wiring must drive it from the
  serve-loop thread as it does GrowPath. When wired, the protocol lines go through the caller's `emit_line` hook
  (the engine wires `strata::platform::protocol_printf` - one lock-free `write(2)` per line,
  engines/qfn/include/strata/platform/protocol_out.hpp, pre-existing); no interleaving hazard is added by this
  diff because nothing is wired.
* **SPEC / ARCH / DECISIONS cross-check**: LIFE-8 (ref/SPEC-saguaro.md:93) - the victim leaves the active table
  (pause_path.hpp:250-252), the `park` hook is the engine's park path (generate.cpp:14210 `park_body`, the SAME
  path idle conversations take), one `sched.pause` log line (:255-256), the pause length at the end via
  `sched.resume`'s `paused_ms` (:297-298); LIFE-9 (:94) - front-of-rank resume (`rank_order`, :313-328) + the
  30 s grace (`config::kResumeGraceS` = 30.0, include/saguaro/config/tuning_table_generated.hpp:34; stamped at
  :303, read through `pick_victim`'s grace check, runtime/sched/include/saguaro/sched/displace.hpp:88); SCHED-9
  (:130) via `pick_victim` (strictly lower base rank, lowest first then most recently admitted, never equal or
  higher - displace.hpp:81-97; inert in P3: everyone is `kDefaultRank` 5); SCHED-9a (:131) via
  `deadlock_break` (every grower blocked, one rank, table exhausted, the most recently admitted pauses, both
  sizes logged - displace.hpp:132-175; the glue wires `table_exhausted = true` by construction,
  pause_path.hpp:214); MEM-7 steps (8)/(9) (:55); DRAFT-3 (:144) - the drafter state is the `park`/`restore`
  hooks' declared contract (pause_path.hpp:121-129); DET-4 (:160) - the `produced` mirror rides the record and
  back (:177-188, :244-252, :299-302) and the test pins the same token at the same position across the pause;
  SCHED-10/11 (:132-133) - `rank_order`'s FIFO within the rank, `kHold` as the visible wait; CTX-1/2 (:35-36) -
  the both-finish test's only end is `kAtMaxContext`. D-001 (a pause uses the park/restore path, logged with
  bytes and time - ref/DECISIONS.md:15), D-030 (:44), D-032 (:46). ARCH 1.2 (ref/ARCH-saguaro.md:140-156):
  `BPAUSE <slot> <cause> <bytes>` / `BRESUME <slot> <paused_ms>` formats match, and the serve side's parser
  handles them (serve/qfn_engine.py:712-717 SLOT_LINES, :1918-1962 `_pause_line`, the cause vocabulary at :1921
  - `memory`/`deadlock_break` as the glue emits, :1516-1522 a pause that ends never counts a BRESUME - the
  glue's `forget()` matches, /metrics `saguaro_pause_seconds_total{cause}`/`saguaro_paused_bytes{cause}` at
  :1922-1923, :1966-1967 and serve/server.py:7209). ARCH 5.4 (:585-597): the log lines match field for field
  (`sched.pause{conv, by, bytes, cause}`, `sched.resume{conv, paused_ms}`,
  `sched.deadlock_break{paused, paused_bytes, waiting, waiting_bytes}`).
* **The plan's engine references**: the BWAIT placeholder stands exactly as p3-grow-path left it
  (generate.cpp:19034-19037; the second BWAIT arm at :19011 is the base's N1 fix); `park_body` at :14210 (the
  report's citation is exact - the plan's ~G:13711 is stale); the `ram_short` drain arm at :20143 (the report's
  citation is exact - the existing quiet-point shape the wiring will use); `struct BSlot` at :17094 (the plan's
  ~G:16605 is stale; the report does not repeat it).
* **The plan's Q8/Q18 references**: P3-BREAKDOWN.md is not present in this worktree (the plan's arch-next/ paths
  are stale and the file is not under ref/ either), so the two questions were checked against the tree's own
  documentation of them: Q8 (the paused conversation keeps its slot index - serve/qfn_engine.py:715-717's own
  words, and the glue keeps the slot in the record and restores into it, pause_path.hpp:83-84, :292-296) and Q18
  (the stream continues with no duplicated token across a pause - ARCH 1.2's clause, ref/ARCH-saguaro.md:153,
  pinned by the seeded-token test).
* **Tests re-run, one at a time (CPU only)**: `pause_path_test` - fresh `g++` (Debian 14.2) `-std=c++20 -Wall
  -Wextra -Werror -O1` with the report's include set: build rc 0, zero warnings; run rc 0, "64 checks passed" -
  equal to the report's count. The CMake seat: the target builds (the coder's log records the actual compile,
  zero warnings; `maya_warnings` is -Wall -Wextra with -Werror only under `MAYA_WERROR`, CMakeLists.txt:256-269)
  and `ctest -R ^pause_path_test$` is 1/1 passed. `eidle_park_test` - fresh g++, all passed, rc 0.
  `vram_park_pick_test` - fresh g++, 24 checks OK, rc 0. `park_policy_test` - fresh g++ without -Werror (its
  pre-existing `missing-field-initializers` warnings are not errors in the project's own build - confirmed: no
  CMake target exists for it and `maya_warnings` gates -Werror behind `MAYA_WERROR`; the file is untouched by
  the diff): 76 checks passed, rc 0; under -Werror its build fails on 14 such warnings, exactly as REPORT
  sections 3 and 6 item 6 disclose. Nothing else was run - the plan's "run ONLY those + park tests" is kept.
* **The both-finish test's arithmetic, hand-checked**: `ClaimBook(50, 1, "qfn")` - "qfn" is in
  `config::kAnswerReserve` (tuning_table_generated.hpp:58, 32768 cells); each admit's claim = min(55, 10 +
  min(5, 32768)) = 15 cells (claims.hpp:82-93); the broker's 0 free bytes + the empty table answer
  `needs_pause` -> `kWaitMemory` (grow_path.hpp:142-150); the break pauses B (most recently admitted, 2.0 > 1.0;
  `waiting` = the caller's grower A - displace.hpp:159-168); A's growth: `kNeedsRoom{40}` -> the broker grants
  from the break's freed bytes -> `book_grant` (the base's M1 API, claims.hpp:130-148) -> `kBacked`; A ends
  `kAtMaxContext` at 55 (CTX-2, the only end); `claims.release(1)` + `forget(1)`; B resumes into the SAME slot 1
  (Q8) and finishes likewise - both finish, SCHED-9a's pinned property on CPU. The grace test's arithmetic
  checks too: `resumed_at` stamped at t=1002.5; +1.0 s -> kHold (1 < 30); +28 s -> kHold (29 < 30); +1 s ->
  kPauseRequested (exactly 30, `>=` admits - displace.hpp:88's boundary, pinned).
* **Test-diff hygiene**: the only test change is the added `pause_path_test.cpp` + its CMake seat (name-status:
  M CMakeLists.txt, A pause_path.hpp, A pause_path_test.cpp, A REPORT-p3-pause-engine.md). No existing test was
  changed or deleted, no assertion weakened, no test flipped from answered to refused. The glue test exercises
  the change for real: all of PausePath's public surface is driven (on_wait, run_boundary, resume_next,
  rank_order, track/set_growth/set_produced/produced_of/forget/is_paused/paused/find/active_count/resumed_at),
  and the last test drives the REAL GrowPath + ClaimBook + Broker glue.
* **No secrets, no paths outside the repo** in the diff (scanned: no absolute path, no credential of any
  shape). The report's hostnames (mangonel, mortar, Paul, the Mac) are the manager's card hosts, house style.
* **The report's house-mechanics claim verified** (the grow-path review's N3 corrected the opposite
  mis-statement; this one is accurate): `REPORT-p3-pause-engine.md` is ignored by the rule at line 1727 of the
  common gitdir's info/exclude (`git check-ignore --no-index`), and it was committed with a named-path `-f`
  (named path, never `git add -A`). `REVIEW-RESULT.md` matches the rule at line 42 but is tracked, and is
  committed the same plain named-path way the prior reviews did.

## Plan conformance

PLAN-p3-pause-engine.md's numbered items plus its report line, each done (commit) or not. The plan names no
PLAN-UPDATE or RCA as binding; its references (ref/SPEC-saguaro.md, ref/ARCH-saguaro.md 1.2/5.4,
ref/DECISIONS.md D-001/D-030/D-032, P3-BREAKDOWN Q8/Q18 - the file itself absent from this worktree, checked
against the tree's own documentation of them, see above) are checked against in the findings. The plan's
arch-next/ paths are stale - the documents live under ref/ in this worktree.

| # | item | state |
|---|------|-------|
| 1 | the broker's `needs_pause` (p3-grow-path's BWAIT placeholder) asks `sched::displace`: a lower-base-rank victim (inert in P3) or the deadlock break (SCHED-9a); the victim pauses at the next step boundary (no window in flight) through the SAME park path as idle conversations (LIFE-8) with its drafter state (DRAFT-3), its BSlot fields staying in memory; `BPAUSE <slot> <cause> <bytes>` out; `sched.pause{conv, by, bytes, cause}` (+ `sched.deadlock_break{...}` for a break) logged | done - `c0005d3c05`: `PausePath::on_wait` + `run_boundary` (pause_path.hpp:208-266), the pick through `pick_victim` then `deadlock_break` (displace.hpp:81-175, `table_exhausted = true` by construction :214), the pick recorded at `on_wait` and the park run at the boundary (:237-266, the refused-park retry :242), the lines through the `emit_line`/`log_line` hooks in the ARCH 1.2/5.4 shapes (:253-261); the engine's folding of the hooks into `park_body`/`protocol_printf` is int-p3c's per the plan's base note - M1 is the flag for that wiring |
| 2 | the slot index stays the paused conversation's (Q8); resume when the broker has room through the same path a saved conversation takes, into the same slot, then `BRESUME <slot> <paused_ms>`; 30 s decoding grace (`kResumeGraceS`) before it can be paused again; resumed ones go first in their rank | done - `8241e68c56`: `resume_next` (:285-306 - the room gate :291, the `restore` hook into the SAME slot :292, `BRESUME`/`sched.resume` :296-298), the grace via `resumed_at` (:303) read through `pick_victim`'s check (displace.hpp:88), `rank_order`'s front-of-rank (:313-328), pause-order resume (:287-289) |
| 3 | no token is sent twice; a seeded request draws the same token at the same position across a pause to RAM (Q18, DET-4) | done - `8324be9d8b`: the `produced` mirror rides the record and back, unchanged (:177-188, :244-252, :299-302); pinned by `test_no_duplicate_token_seeded` against the uninterrupted reference (pause_path_test.cpp:203-249: the run equals the reference, no position sent twice, the same seed at the same position draws the SAME token across it) |
| 4 | CPU tests: a glue test with fake park/restore (order, grace, slot kept, no duplicate token, break picks the most recently admitted); run ONLY those + park tests | done - `ce0d0e8360`: `pause_path_test`, 64 checks, all five plan properties plus the pinned SCHED-9a both-finish shape through the real GrowPath glue; re-run here rc 0 (64 = the report's count), fresh -Werror build clean; only it + the three park tests run (eidle_park_test all passed, vram_park_pick_test 24, park_policy_test 76 - all rc 0, all matching the report) |
| 5 | REPORT-p3-pause-engine.md with "Rules checked" + CB2 G4 steps (pause/resume; two equal-rank growers into a FORCED TEST config both finish) | done - `eefc5c438b`: section 4 carries the Rules-checked list, section 5 carries the CB2 G4 steps as the manager's GPU work (carried into this review below); the report's citations spot-verified exact (generate.cpp:14210, :19034-19037, :20143; serve/qfn_engine.py:712-717, :1516-1522, :1919-1962, :1921) |

Conformance summary: all five rows done with commits. The wiring boundary the report draws is the plan's own and
is argued in full in the scope paragraph above: the base note names int-p3c ("int-p3c folds both"), the plan is
"CPU only", its test clause prescribes the fake-hook glue test as the verification, and the base branch carries
no broker in the engine at all (PLAN-p3-grow-path's engine-rewiring steps are the finisher's per FIX-REPORT.md -
that plan's numbered steps 2-4 explicitly named the engine rewiring and its coder's own table said "NOT done",
which is what made that review FIX-FIRST; this plan's numbered items are the mechanism + the glue test + the
report, and every one is delivered). The report states the boundary explicitly and gives int-p3c a concrete
wiring map (section 6 item 1), so no required item is hidden from the manager. M1/L1/N1 are findings in the
delivered glue, not absent items; the verdict is MERGE-WITH-NITS with M1 routed to the finisher.

Rules checked: LIFE-8, LIFE-9, SCHED-9, SCHED-9a, MEM-7 steps (8)/(9), DRAFT-3, DET-4, SCHED-10, SCHED-11,
CTX-1, CTX-2, OBS-1, VER-6 (ref/SPEC-saguaro.md); D-001, D-030, D-032 (ref/DECISIONS.md); ARCH 1.2/5.4
(ref/ARCH-saguaro.md); Q8, Q18 (P3-BREAKDOWN - the file absent from this worktree, checked against the
serve-side/ARCH documentation of them) - the review checked the diff against each: LIFE-8 (the victim leaves the
table, the park hook is the engine's park path, one sched.pause line, the pause length at the end via
sched.resume; the claim release is the wiring's, L1), LIFE-9 (front-of-rank resume + the 30 s grace, pinned),
SCHED-9/9a (the pick through the pinned displace library; the break's conditions + both sizes; M1 is the
boundary re-validation the wiring must add), MEM-7 (8)/(9) (table_exhausted by construction), DRAFT-3 (the
park/restore hooks' declared contract), DET-4/Q18 (the produced mirror + the seeded-token pin), SCHED-10/11
(rank_order's FIFO; kHold as the visible wait), CTX-1/2 (the only end kAtMaxContext in the both-finish test),
OBS-1 (no Monitor/web change - none in the diff), VER-6 (this table + the rules line).

## GPU work owed to the manager (carried from REPORT section 5 + FIX-REPORT, per the brief - nothing card-side was run here)

1. **CB2 G4, pause/resume on cards**: a running conversation paused through the park path under pressure and
   resumed with state intact - the `BPAUSE`/`BRESUME` lines on the wire, the stream continuing with no duplicated
   token, the heartbeats carrying the cause (SCHED-11), `/metrics`' `saguaro_pause_seconds_total{cause}` /
   `saguaro_paused_bytes{cause}` moving.
2. **CB2 G4, two equal-rank growers into a FORCED TEST config both finish** (SCHED-9a's pinned property on real
   hardware; the CPU simulation is `pause_path_test`'s last test).
3. **The engine builds** (CUDA / HIP gfx906+ / Metal) with the wiring once int-p3c lands it - the glue here is
   header-only and compiles anywhere, but the engine's own build is where the hooks meet `park_body` / the
   restore; M1 must be resolved by that wiring (re-validate the pick at the boundary) and L1's claim
   release/re-admit added.
4. **Q8/Q18 on cards**: a seeded request across a pause to RAM draws the same tokens (the p3-l1-scenarios /
   gpu::fake work carries the full scenario set; ARCH 1.2's QE-replay clause - the serve-side half exists,
   serve/test_line_pause.py, pre-existing and untouched).
5. **The grow-path rewiring itself** (FIX-REPORT.md's F1, steps 2-4): needs a real toolkit to compile and CB2's
   card batch to verify; REPORT-p3-grow-path.md section 7 is the plan, with M1 (the book-after-grant API) now
   landed at the base.

## Run-brief conformance

Read-only review: REVIEW-RESULT.md is the only file written (it replaces the p3-grow-path review, whose record
lives in git history at `5520717704`, the house pattern); no code, test or config edited. Committed with a
named-path add (never `git add -A`); no Co-Authored-By / Claude-Session / Assisted-by lines. CPU only: no
CUDA/HIP test binary, no engine started, no nvidia-smi; the GPU work owed to the manager is listed above.
Stayed inside the worktree, relative paths only; no cd / cd .., no git stash; all build/log artifacts under
scratch/review-p3-pause/ (gitignored). Ran only the plan's named modules (`pause_path_test` + the three park
tests), one at a time, plus `tools/review_lint.py` on this file. No sub-agents; no questions asked.