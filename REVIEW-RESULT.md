VERDICT: FIX-FIRST

# REVIEW-RESULT p3-grow-path (re-review after the fix round) - admission and growth through ClaimBook + Broker; memory never ends an answer

Scope: `git diff 90e6c055921b4fa4e485f9c1a789ec3f406d2f1b..HEAD` on `saguaro/q1-p3-grow-path` - 8 files, +1301/-122.
Code: `engines/qfn/src/program/generate.cpp` (+50/-7, the slot-fit region: step 1 + N1), `engines/qfn/src/program/
grow_path.hpp` (new, the glue + M1's book-after-grant), `engines/qfn/tests/core/grow_path_test.cpp` (new, the glue's
CPU test + M1/N2's additions), `runtime/conv/include/saguaro/conv/claims.hpp` (+24, M1's `book_grant`), `CMakeLists.txt`
(+15, the test seat). Docs: `REPORT-p3-grow-path.md`, `FIX-REPORT.md` (the fix round's record), this `REVIEW-RESULT.md`.
Reviewed against PLAN-p3-grow-path.md and REPORT-p3-grow-path.md, **including the fix round that followed the prior
review** (`aedddf33d0`): M1 `de94731668`, N1 `0f8b6d75a0`, N2 `d35c01770d`, N3 `fe2ed44f8b`, FIX-REPORT `5520717704`.
Read-only: this file is the only thing written; no code, test or config edited; nothing else committed.

The verdict is FIX-FIRST on the binding conformance rule alone (REVIEW-BRIEF §"Plan conformance"; SPEC VER-6): the
PLAN's numbered steps 2, 3 and 4 - the `generate.cpp` rewiring that runs admission and growth through ClaimBook +
Broker - are required items the coder explicitly deferred (REPORT section 1's own table; FIX-REPORT F1 "NOT landed").
A required item missing or deferred is FIX-FIRST whatever the reason given. The deferral reasons are honest and
code-supported (REPORT section 5; FIX-REPORT F1: the rewiring cannot be compiled CPU-only in this environment and it
rewrites the tested give paths that make Paul's 164K/180K reads land), and REPORT section 7 is a sound finisher plan -
but the plan's core is not landed, so this cannot be a merge verdict. The manager's call: land the wiring here (it
needs a GPU toolkit to verify) or re-scope the plan explicitly. The delivered work is sound: every fix in the round is
correct (verified below, file:line), I found no new blocking or major code defect, and the plan's test module re-runs
clean (37 checks). CB2 (the plan's exit) cannot run until the wiring lands.

## The fix round - each prior finding verified

- **M1 (the prior review's MEDIUM, latent in the unwired glue) - FIXED, correct (`de94731668`).** The prior finding:
  `GrowPath::grow`'s `kNeedsRoom` path asked the broker and returned `kBacked` but never booked the grown claim, so
  `charged_cells()`/`free_cells()` went stale forever and `kAtMaxContext` became unreachable for that conversation. The
  fix lands the review's first option: `ClaimBook::book_grant` (runtime/conv/include/saguaro/conv/claims.hpp:137-148)
  grows the claim by `answer_reserve` capped at `max_context` - exactly the step `grow()` would have booked - charging
  `charged_cells_`; idempotent at max_context; throws on an unadmitted conversation like `grow()`. `GrowPath::grow` now
  books on a granted outcome and only then (engines/qfn/src/program/grow_path.hpp:120-128: a `wait_vision`/`needs_pause`
  books nothing, the claim stays put until the bytes are really there). Verified consistent end to end: the broker
  returns `granted` only when it freed the full `need_bytes` (runtime/mem/include/saguaro/mem/broker.hpp:104-106,
  `given >= missing`), and `book_grant` books the same increment `grow()` computed (`target - claim_cells`,
  claims.hpp:116 vs :144) - no double-booking (`grow()` does not book on `kNeedsRoom`, claims.hpp:123, untouched), no
  stale claim. `grow()` itself is unchanged, so claims_test's "a needs_room step does not move the claim" pin stands
  (verified by reading; claims_test is not a plan-named module, so I did not re-run it). The prior review's gap - "the
  glue test does not pin post-grant claim state" - is filled: `test_claim_growth_books_after_grant`
  (grow_path_test.cpp:254-281) pins `claim_of` growing to max_context, `charged_cells` reflecting the booking, and
  `kAtMaxContext` reachable on the next step. By design and documented (claims.hpp:126-136): `book_grant` does not
  re-check `pool_cells`, so `charged_cells_` can exceed `pool_cells_` (`free_cells()` negative) - the broker is the
  authority on the bytes; `pool_cells` itself is the live figure the plan leaves open (REPORT open question 2), which
  the finisher must resolve. Not a defect; the dependency is recorded.
- **N1 (the prior review's nit) - FIXED, correct (`0f8b6d75a0`).** The prior finding: `slot_grow_or_end`'s `q == 2`
  early return (the pipeline-drain wait) held the slot without saying BWAIT, so the 10 s heartbeat carried it no
  reason. The fix emits `BWAIT <slot> memory` there too, gated by `sl.bwait_mem` and cleared on grow / `slot_end`
  exactly as the shortfall wait (generate.cpp:19008-19015 vs :19034-19037) - both holds of the function now say the
  same line once per wait. The two `slot_fit(b, need, false, quiet, 0)` calls the edit does not touch are intact
  (generate.cpp:19001, :19017), so the one source pin over the function (serve/test_paul_kv_giveway.py:267, "slot_grow_or_end
  (x2)") still resolves. The reason word "memory" is apt (the arm is inside `qsa_host_pin_failed()` - RAM short, an idle
  conversation would give once the pipeline drains). No lifecycle change (still `return 2`).
- **N2 (the prior review's nit, test attribution) - FIXED, correct (`d35c01770d`).** The prior finding: REPORT section 4
  credited the glue test with pinning "cost breaks ties inside a rank only," but its checks (rank-only order log,
  `releases()` counts) could not tell cheap-before-dear apart. The fix makes the attribution true: `FakeEvictable` counts
  the bytes it gave (`released_bytes`, additive - grow_path_test.cpp:67,76,84) and `test_cost_tiebreak_inside_rank` pins
  the order by those bytes (cheap==100 && dear==50: grow_path_test.cpp:161-162). Verified meaningful: the broker takes
  the cheapest cost first inside a rank (`stable_sort` by `cost_per_byte`, broker.hpp:229-232), and my fresh run's
  `mem.give` log shows the rank-3 gives as bytes=100 then bytes=50 - cheap first. A strengthening; no check removed.
- **N3 (the prior review's nit, report mechanics) - FIXED, with one residual mis-statement (`fe2ed44f8b`).** The prior
  finding: REPORT sections 1/11 said REPORT-*.md is on the repo's info/exclude and was committed with `-f`. The fix
  corrects both places: the report is a normal tracked file, not gitignored in this worktree (verified: `git check-ignore
  REPORT-p3-grow-path.md` rc 1, `git ls-files` tracks it, `8279981fd8` added it normally). Residual (trivial): the
  corrected header's parenthetical and the N3/FIX-REPORT commit messages still say "a linked worktree's effective
  exclude lists FIX-REPORT.md" - but `git check-ignore -v FIX-REPORT.md` is rc 1 (not ignored) and `git ls-files` tracks
  it, so that clause does not bear out in this tree either. It is a git-mechanics aside in a report parenthetical and
  commit messages, not code, and does not touch the N3 target (REPORT-*.md's own status, now correct). Noted for
  accuracy; no action needed.

## Findings still open (by severity)

Blocking:

- **F1 (plan conformance - the FIX-FIRST driver; carried, NOT landed).** PLAN steps 2, 3 and 4 are missing (deferred by
  the coder, REPORT sections 1 and 5; FIX-REPORT F1 "NOT landed"): step 2 - `slot_admit_fit` still carries the
  expert-first `slot_fit(b, upto + 1, true, all_quiet, 0)` give (generate.cpp:18853), the drop loop (:18854-18884) and
  the `ram_reclaim` loop (:18892-18896) instead of the broker's order (D-002/Q7); step 3 - no `ClaimBook::grow` at the
  step boundaries, `slot_fit` keeps its give logic; step 4 - the claim-per-admission log line does not exist (the
  broker's `mem.give` line per give is pre-existing from p3-broker-lib and unwired - confirmed live only in the glue
  test's output). Verified directly: generate.cpp carries zero references to `ClaimBook`/`Broker`/`GrowPath` (grep -c
  = 0) and does not include `grow_path.hpp` (only grow_path_test.cpp does), so the glue is unwired and has no runtime
  effect. What landed is step 1 (`e08d7e9453`, +N1), the glue foundation + its test (`48007cdf32`, +M1/N2), and the
  report (`8279981fd8`, +N3). Per the review brief and VER-6 this is FIX-FIRST whatever the reason given; the reasons
  are recorded above and in REPORT section 5, and REPORT section 7 / FIX-REPORT are a concrete, sound plan for the
  finisher. The manager decides: complete the wiring here, or re-scope. Q7's "say so in the report" is done (REPORT
  section 10) and must be repeated by the finisher.

Major: none in the delivered code. (The prior review's M1 was the only major/medium; it is fixed and verified above.)

Low / nits:

- **M2 (LOW, scope observation on step 1 - carried, still present, accurately recorded as NOT fixed).** Two paths
  outside step 1's `slot_grow_or_end` scope still end a RUNNING answer `vram` for memory: the YaRN-move failure
  (`slot_end(b, "vram", true)`, generate.cpp:19298, under SAGUARO_YARN_ELASTIC) and `end_slots_vram` when a window
  finds no VRAM on its stage (`slot_end(b, "vram", false)`, generate.cpp:19973, lambda :19963, called :20241). FIX-REPORT
  records M2 as NOT fixed and frames it as the manager's scope decision (the same class of untestable engine rewiring as
  F1; outside the plan's step-1/Q13 scope, which names `slot_grow_or_end`). That framing is accurate - it is not a
  plan-conformance miss (no numbered item names these paths) - but the plan's title "memory never ends an answer" is not
  yet true engine-wide, and the Q13 503-after-output class can still occur through these two. For the manager, not this
  job; a later P3 job should decide.
- **N4 (LOW, log volume, step 1 - new).** The memory-shortfall wait logs "waits at N tokens" to stderr on EVERY settle
  a slot stays short (generate.cpp:19041), ungated by `bwait_mem` - unlike the `BWAIT` protocol line the server reads,
  which is correctly once-per-wait (:19034-19037). Step 1 turned the old once-only "ends at" log into a per-settle one,
  so a slot that waits through many settles under sustained pressure accumulates stderr lines. This is diagnostic
  stderr (not the protocol pipe; no line interleaving - each is a whole `fprintf` line), and the `BWAIT` the
  server/heartbeat consumes is gated, so it is not blocking and is consistent with the codebase's verbose stderr style
  (`kmem_note`, `slot_mem_note`); the manager may want to gate it or accept it. (The `q == 2` arm N1 touched has no
  such stderr line - only the gated BWAIT.)
- **N3-residual (NIT - see the fix-round section above).** The "exclude lists FIX-REPORT.md" clause in the corrected
  report header and the N3/FIX-REPORT commit messages is contradicted by `git check-ignore -v` (rc 1). Trivial,
  git-mechanics only, no action needed.

## What I verified (CPU only, read-only review)

* **The full diff, read line by line** (code files above), including the fix round. Step 1 + N1's correctness:
  `BSlot::bwait_mem`'s lifecycle is sound - set once per wait (generate.cpp:19012 q==2, :19036 shortfall, both gated by
  `if (!sl.bwait_mem)`), cleared when the wait is served (:19020, `r == 0`) and when the turn ends (`slot_end`,
  :18971); a slot is re-activated only after it is inactive, and every ending goes through `slot_end` (:18945 "Every
  ending of a slot"), and the admission failure paths reset the whole struct (`sl = BSlot{}`, e.g. :20548), so a stale
  flag cannot leak into a new request (the prior review verified the four admission paths; N1 does not change the
  flag's lifecycle). The single caller (pump, generate.cpp:20175) treats `return 2` as held exactly as the busy-card
  wait. The `length` end for max_context alone is untouched (the verdict's own `sl.p + 2 > o.max_context`). M1's
  `book_grant` is additive and consistent with `grow()`'s increment (verified above against broker.hpp's granted
  semantics).
* **The BWAIT line's other side exists and closes**: `BWAIT <slot> memory` matches the QE parser and its documented
  reasons (serve/qfn_engine.py:712-717, `SLOT_LINES`/`PAUSE_LINES`; `_pause_line` :1918-1962 parses `BWAIT <slot>
  <reason>`, records `pause_waiting`, feeds `last_pause`/the 10 s heartbeat, and de-dups on an unchanged reason at
  :1957-1959 - consistent with the engine's once-per-wait gate), and QE clears `pause_waiting` on BT/BDONE/BRE/BRA
  (serve/qfn_engine.py:1504, 1511-1522) - the wait's lifecycle is closed server-side. `serve/qfn_engine.py` and
  `serve/server.py`: 0-line diff (verified) - the generated file was not touched, so the source+generator rule is not
  engaged; the BWAIT side is p3-line-protocol's, already present.
* **Behaviour with the feature OFF is unchanged**: there is no feature flag and none is needed - the glue is unwired
  (generate.cpp has 0 ClaimBook/Broker/GrowPath references; `grow_path.hpp` is included only by its test), so it has
  zero runtime effect. Step 1's changes fire only on the memory-shortfall path that used to END the slot (the intended
  Q13/CTX-1 fix); the backed path (`if (backed) return 0`, :18998) and the busy-card wait (`if (r == 2) return 2`,
  :19025) are byte-identical in behaviour (the only addition on the backed path is the harmless same-thread flag clear
  at :19020). N1 adds a line only to the q==2 memory hold. No other behaviour changes.
* **Locks / threads / stdout**: no new locks - the glue (grow_path.hpp) and `book_grant` (claims.hpp) are pure
  bookkeeping; the BWAIT line (step 1 and N1's new emission) goes through `protocol_printf` -> `protocol_write`, a
  plain lock-free `write(2)` per line (include/maya/platform/protocol_out.hpp:7-13, 88-124: "the writers are plain
  write(2) calls and need no lock"); `bwait_mem` is touched only on the serve-loop thread (the single
  `slot_grow_or_end` caller is the pump, :20175); the stderr log lines use `fprintf(stderr)` as before. No interleaving
  hazard added.
* **Tests really exercise the change; no test weakened**: the fix round only ADDED code - `ClaimBook::book_grant`
  (additive, `grow()` untouched), `FakeEvictable::released_bytes` + a new tie-break check (grow_path_test.cpp:161-162),
  and `test_claim_growth_books_after_grant` (grow_path_test.cpp:254-281). No test was changed from "answered" to
  "refused/fails" and no assertion weakened (the brief's second FIX-FIRST driver does not apply). The one existing
  source pin over the edited function (serve/test_paul_kv_giveway.py:267) still resolves (generate.cpp:19001, :19017,
  both intact). No engine_lines host test covers the changed region: no `tools/` file anchors `slot_grow_or_end`/
  `BWAIT`/`bwait_mem`, and `test_batch_admit_fallback.py` (engine_lines-based) anchors the admission classification +
  the BADM printf (both present, grep -c 1 each), not the changed region - so the plan's "engine_lines host tests that
  cover these lines" set is empty and none was run beyond `grow_path_test` (consistent with REPORT sections 4/6 and
  FIX-REPORT). And no test pinned the old `ram`/`vram`/`length` end of `slot_grow_or_end` (the prior review's
  independent search stands), so step 5's "update any test" clause is vacuously satisfied.
* **The plan's test module, re-run one at a time (CPU only)**: `grow_path_test` - built fresh
  `g++ -std=c++20 -Wall -Wextra -Werror` (rc 0, zero warnings), run rc 0: **"37 checks passed"** (31 at the prior
  review, +5 M1's book-after-grant, +1 N2's byte pin), equal to FIX-REPORT's count. The run's
  `mem.give{from_owner,bytes,for_conv,rank}` lines confirm one line per give, the table's rank order 1->3->5->7
  whatever the registration order (plan step 4's broker half; MEM-7/D-002), and N2's rank-3 byte split (100 cheap then
  50 dear). Logs under scratch/review-p3-grow-path/ (gitignored).
* **generate.cpp syntax**: not re-compiled here (it is not a plan-named test module, and the repo has no CPU build of
  it). The prior review's and the N1 commit's `g++ -fsyntax-only` over the gpu::fake stub stand: 81 errors, every one a
  missing-CUDA-symbol stub gap or the STRATA_VERSION macro, none in the edited regions; N1's edit is inside the
  already-checked region and reuses the existing `protocol_printf`. The full CUDA/HIP/Metal toolkit build is the
  manager's (REPORT section 8).
* **No secrets, no paths outside the repo**: the code diff carries no absolute path outside the worktree and no
  credential; the only diff line matching a path/secret pattern is a report bullet ASSERTING the scan is clean. The
  report's hostnames (mangonel, mortar, Paul, the Mac) are the manager's card hosts, house style. Temp files and build
  logs are under scratch/ (gitignored, verified).
* **GPU work owed to the manager** (REPORT section 8 + FIX-REPORT, carried per the brief): the engine's CUDA + HIP
  gfx906 + Metal builds of generate.cpp with step 1 + N1 (and, when the wiring lands, steps 2-4); CB2 - GM on every
  host (the BWAIT/heartbeat path end to end), G1 (normal load + short conversation - the happy path unchanged), and G3's
  resume / lone-chat-after-a-neighbour / decode-during-a-65K-read arms with Q7's order-change numbers
  (`saguaro_return_after_give_total`, resume TTFT) - all blocked on the wiring landing; the live Q13 proof (a
  conversation that grows into a full card WAITS and is answered, never ended ram/vram/length with tokens out);
  `pin_budget_test` and the GPU-toolkit ctest seats unchanged from the base. None run here; I ran no CUDA/HIP binary,
  no engine, no nvidia-smi.

## Plan conformance

PLAN-p3-grow-path.md's numbered items, each done (commit) or missing. The plan names no PLAN-UPDATE or RCA as binding;
its references (ref/SPEC-saguaro.md CTX-1/CTX-2/MEM-5/MEM-6/MEM-7/SCHED-3, ref/ARCH-saguaro.md 2.2/5.3/5.4,
ref/DECISIONS.md D-001/D-002, ref/P3-BREAKDOWN.md Q7/Q13, the six branch REPORTs) are checked against below. (The
plan's "arch-next/" paths are stale - the documents live under ref/ in this worktree, verified present.)

| # | item | state |
|---|------|-------|
| 1 | FIRST COMMIT (Q13, live CTX-1): `slot_grow_or_end` never ends a decoding slot `ram`/`vram`/`length` for memory - emits `BWAIT <slot> memory` (protocol writer) and retries at the next settle; `length` stays for max_context alone (CTX-2) | done - `e08d7e9453`, strengthened by N1 `0f8b6d75a0` (the q==2 hold says BWAIT too). Verified above: the BWAIT emission (generate.cpp:19034-19037, :19008-19015), the flag lifecycle, the untouched max_context verdicts; the Q13 503-after-output route through `slot_grow_or_end` is closed (M2 records two routes it is not) |
| 2 | Admission: `slot_admit_fit` via `ClaimBook::admit` -> `Broker::grow` for the claim's bytes per card and host; the broker walks free -> ranks 1..7; the drop loop + the expert-first `slot_fit(..., 0)` give replaced by the broker's order (D-002; Q7: say so in the report); `needs_pause` -> BWAIT and retry; `wait_vision` -> BWAIT vision | missing (deferred) - only the glue library landed (`48007cdf32`: GrowPath::admit + the decision mapping + its test); `slot_admit_fit` is untouched - the expert-first give (generate.cpp:18853), the drop loop (:18854-18884) and the ram_reclaim loop (:18892-18896) are still there, and no broker call runs in the engine (F1). Q7's "say so in the report" is done (REPORT section 10) and must be repeated by the finisher |
| 3 | Growth: `ClaimBook::grow` at each step boundary; inside the claim nothing waits; beyond it the same broker call; `slot_fit` keeps only the backing call the broker's releases feed | missing (deferred) - the glue's `grow()` exists (grow_path.hpp:115-130, + M1's book-after-grant) but is unwired; `slot_fit` and the engine's growth path are unchanged and keep their give logic (F1). M1 (now fixed) was the design gap the finisher resolves while doing this |
| 4 | Log: one `mem.give` line per give (broker), the claim per admission; no Monitor change | missing (deferred) - the broker's `mem.give` line per give exists (pre-existing, p3-broker-lib; confirmed live only in the glue test's output) but is not wired into the engine, and the claim-per-admission line does not exist (REPORT section 1; FIX-REPORT §7 item 6). The no-Monitor-change half is kept (OBS-1: no Monitor/web file in the diff) |
| 5 | Tests: a CPU test of the glue with fake evictables (order, wait instead of end, claim growth); update any test that pinned an `ram`/`vram` end of a running answer to pin the wait instead (CTX-1/D-001, a strengthening); run ONLY those + the tools/engine_lines.py host tests that cover these lines | done - `48007cdf32`, strengthened by M1 `de94731668` (book-after-grant) + N2 `d35c01770d` (cost tie-break pinned by bytes): `grow_path_test` (37 checks, re-run rc 0 above) pins order (ranks 1..7 whatever the registration order and costs), wait-instead-of-end (kWaitMemory/kWaitVision, the only end kAtMaxContext), claim growth (inside the claim the broker is not asked; beyond it the broker is asked and the grant is booked; at max the `length` end). The "update any test" clause is vacuously satisfied - no test pinned the old end (verified). The run clause is kept: I ran only the plan's module, one at a time, and verified no engine_lines host test covers the changed lines |
| 6 | REPORT-p3-grow-path.md with "Rules checked" + the CB2 steps (GM on every host; G1; G3 incl. resume and lone chat after a neighbour, decode during a 65K read) | done - `8279981fd8` (+N3 `fe2ed44f8b`): the report carries a Rules-checked section (section 10) and the CB2 steps listed for the manager (section 8). The CB2 steps are GPU work the manager owes once the wiring lands - they cannot run on this tree because steps 2-4 are missing (F1); the report's own rows say so |

Conformance summary: items 1, 5, 6 done; items 2, 3, 4 missing (deferred by the coder, with reasons and a finisher's
plan on record - REPORT section 5/7, FIX-REPORT F1) - hence FIX-FIRST (VER-6: a required item missing or deferred makes
the verdict FIX-FIRST, never MERGE / MERGE-WITH-NITS). No test was changed from answered to refused and no assertion
weakened (the fix round only added code), so that FIX-FIRST clause does not additionally apply; the manager takes this
forward on the missing-items rule alone.

Rules checked: CTX-1, CTX-2, MEM-5, MEM-6, MEM-7, SCHED-3, OBS-1, VER-6 (ref/SPEC-saguaro.md); D-001, D-002
(ref/DECISIONS.md); Q7, Q13 (ref/P3-BREAKDOWN.md) - the review checked the diff against each: CTX-1/Q13 (step 1's wait
closes the named route through `slot_grow_or_end`; M2 records the two routes it does not), CTX-2 (the max_context
verdicts untouched), MEM-5 (the glue maps wait_vision to kWaitVision), MEM-6 (the claim maths and the inside-the-claim
no-wait pinned by the test; M1 keeps the booked claim true after a broker grant), MEM-7/D-002 (the table's order walked,
the rank read from config, one log line per give, the cost tie-break inside a rank now pinned by bytes), SCHED-3 (the
glue's admit never refuses), OBS-1 (no Monitor/web change), VER-6 (this table + the rules line).

## Run-brief conformance

Read-only review: REVIEW-RESULT.md is the only file written; no code, test or config edited; the prior review record it
replaces lives in git history at `aedddf33d0`. Committed with a named-path add (never `git add -A`); no Co-Authored-By /
Claude-Session / Assisted-by lines. CPU only: no GPU, no CUDA/HIP test binary, no engine started, no nvidia-smi; the GPU
work owed to the manager is listed above (carried from REPORT section 8 + FIX-REPORT). Stayed inside the worktree,
relative paths only; no cd / cd .., no git stash; all build/log artifacts under scratch/review-p3-grow-path/
(gitignored, verified). Ran only the plan's test module (`grow_path_test`), one at a time. No sub-agents; no questions
asked.