VERDICT: FIX-FIRST

# REVIEW-RESULT p3-grow-path - admission and growth through ClaimBook + Broker; memory never ends an answer

Scope: `git diff 90e6c055921b4fa4e485f9c1a789ec3f406d2f1b..HEAD` on `saguaro/q1-p3-grow-path` - 5 files, +810/-7:
`engines/qfn/src/program/generate.cpp` (+30/-7, the slot-fit region), `engines/qfn/src/program/grow_path.hpp` (new,
the glue), `engines/qfn/tests/core/grow_path_test.cpp` (new, the glue's CPU test), `CMakeLists.txt` (+15, the test
seat), `REPORT-p3-grow-path.md` (+296). Reviewed against PLAN-p3-grow-path.md and REPORT-p3-grow-path.md. The
verdict is FIX-FIRST on the binding conformance rule alone: the plan's numbered steps 2, 3 and 4 are required items
the coder explicitly did not do (REPORT section 1's own table: step 2 "the `generate.cpp` rewiring NOT done", step 3
"NOT done", step 4 "the claim-per-admission line NOT done"), and a required item missing or deferred by the coder is
FIX-FIRST whatever the reason (REVIEW-BRIEF; SPEC VER-6). The delivered work - step 1's live-bug fix and the tested
glue foundation - is sound: I found no blocking or major code defect in it (M1 below is a latent design gap in the
unwired glue, M2/N1-N3 are observations and nits). The deferral reasons in REPORT section 5 are honest and
code-supported (the interim admission retry is underdetermined, the conversation evictables' byte accounting is
engine-specific, `pool_cells` is a live figure, and the rewiring regresses-risk Paul's 164K/180K reads with no
CPU-only way to check), and the glue + test are the right foundation for the finisher - but the plan is binding and
the call is the manager's: finish steps 2-4 on this branch, or re-scope the plan explicitly. CB2 (the plan's exit)
cannot run until the wiring lands.

## Findings (by severity)

Blocking:

- **F1 (plan conformance - the FIX-FIRST driver).** PLAN steps 2, 3 and 4 are missing (deferred by the coder,
  REPORT section 1's table and section 5): step 2 - `slot_admit_fit` still carries the drop loop and the
  expert-first `slot_fit(b, upto + 1, true, all_quiet, 0)` give (generate.cpp:18853, the drop loop ~18862-18880)
  instead of the broker's order (D-002/Q7); step 3 - no `ClaimBook::grow` at the step boundaries, `slot_fit`
  unchanged; step 4 - the claim-per-admission log line does not exist (the broker's `mem.give` line per give is
  pre-existing from p3-broker-lib and unwired - confirmed live in the glue test's output). What landed is step 1
  (`e08d7e9453`) and the glue foundation + its test (`48007cdf32`). Per the review brief and VER-6 this is
  FIX-FIRST whatever the reason given; the reasons are recorded above and in REPORT section 5, and REPORT section 7
  is a concrete, sound plan for the finisher. The manager decides: complete the wiring here, or re-scope.

Major: none in the delivered code.

- **M1 (MEDIUM, latent in the unwired glue - flag now so the finisher does not inherit it silently).**
  `GrowPath::grow`'s kNeedsRoom path (grow_path.hpp:115-121) asks the broker and returns `kBacked`, but the grown
  claim is never booked in the `ClaimBook`: `ClaimBook::grow` does not book on kNeedsRoom
  (runtime/conv/include/saguaro/conv/claims.hpp:118-123 - pinned by runtime/conv/tests/claims_test.cpp:183 "a
  needs_room step does not move the claim"), and ClaimBook has no book-after-grant API. For a wired conversation
  that hits kNeedsRoom: `charged_cells()`/`free_cells()` (claims.hpp:137-139) stay stale forever, the claim never
  grows, and the glue's `kAtMaxContext` (grow_path.hpp:118) becomes unreachable for it - masked at runtime by the
  engine's own `length` verdict (generate.cpp:19595, 19687-19688, untouched) and by the broker's free-bytes guard,
  but the bookkeeping is wrong and other conversations' admission maths would read an inflated free pool. The glue
  test does not pin post-grant claim state (grow_path_test.cpp:222-240 checks the decision only). This is not a
  deviation from the plan as written (step 3: "beyond it the same broker call") - it is a design gap in the
  plan/claims-lib interaction the wiring (steps 2-3) must resolve: a book-after-grant API on ClaimBook, or the
  engine re-admitting with updated figures, or pool accounting moved wholly to the broker.

Low / nits:

- **M2 (LOW, scope observation on step 1).** Two paths still end a RUNNING answer `vram` for memory: the YaRN-move
  failure (generate.cpp:19287, `slot_end(b, "vram", true)` under SAGUARO_YARN_ELASTIC) and `end_slots_vram` when a
  window finds no VRAM on its stage (generate.cpp:19952-19963, `slot_end(b, "vram", false)`). Plan step 1 and Q13
  scope the fix to `slot_grow_or_end`, so this is not a conformance miss - but the plan's title "memory never ends
  an answer" is not yet true engine-wide, and the Q13 class (a 503 after output) can still occur through these two.
  The report does not mention them; steps 2-4's wiring does not touch them either. The manager should decide whether
  a later P3 job covers them.
- **N1 (NIT, step 1).** The `ram_reclaim` early return (generate.cpp:19002-19004, `if (q == 2) { ram_short = true;
  return 2; }`) waits without saying BWAIT - a slot held for the pipeline to drain emits no protocol line, so the
  server's 10 s heartbeat carries it no reason. Pre-existing wait path (unchanged by the diff; it said no line
  before either), and plan step 1's emission is implemented on the shortfall path that used to end
  (generate.cpp:19023-19026). Worth covering when the wiring lands.
- **N2 (NIT, test/report attribution).** REPORT section 4 lists "cost breaks ties inside a rank only" among the
  glue test's pins, but grow_path_test.cpp:130-153's assertions (the order log records ranks only, :123-126 and
  :146-151; `releases()` counts) cannot tell cheap-before-dear apart - both orderings pass. The property IS pinned,
  one level down, at the broker (runtime/mem/tests/broker_test.cpp:137-157, the log lines carry the byte counts:
  600 cheap before 200 dear inside rank 3), so there is no coverage gap - only the glue test's own comment
  (:147-152) and the report's attribution overstate what its checks pin.
- **N3 (NIT, report mechanics).** REPORT sections 1 and 11 say "REPORT-*.md is on the repo's info/exclude" and
  "committed with `-f`" - but `.git/info/exclude` is empty, `.gitignore` carries no REPORT/REVIEW pattern, and
  REPORT-p3-grow-path.md was added by `8279981fd8` as a normal tracked file (`git check-ignore` rc 1). Harmless
  mis-statement about house mechanics; the file is tracked and visible. (The same wording stands in int-p3b's
  records; the exclude may have differed when they were written.)

## What I verified (CPU only, read-only review)

* **The full diff, read line by line** (5 files above). Step 1's correctness: `BSlot::bwait_mem`'s lifecycle is
  sound - set once per wait (generate.cpp:19023-19026), cleared when the wait is served (:19009) and when the turn
  ends (`slot_end`, :18971); all four admission paths reset the slot (`sl = BSlot{}` or a fresh struct) before
  re-activating it (generate.cpp:20543, 22854/22869, 23049/23050, 23687/23691), so a stale flag cannot leak into a
  new request; the single caller (pump, generate.cpp:20164) treats `return 2` as held exactly as the busy-card wait,
  and `return 1` no longer occurs with nothing depending on it (the caller checks `== 2` only; ended slots were
  skipped via `!sl.active`). The `length` end for max_context alone is untouched (generate.cpp:19595, 19687-19688).
* **The BWAIT line's other side exists and closes**: `BWAIT <slot> memory` matches the QE parser and its documented
  reasons (serve/qfn_engine.py:712-717, 1919-1963), and QE clears `pause_waiting` on BT/BDONE/BRE/BRA
  (serve/qfn_engine.py:1504, 1511-1522) - the wait's lifecycle is closed server-side. `serve/qfn_engine.py` and
  `serve/server.py`: 0-line diff (the generator rule is trivially satisfied).
* **Behaviour with the feature OFF is unchanged**: there is no feature flag and none is needed - the new code fires
  only on the memory-shortfall path that used to end the slot (generate.cpp:19015-19034); the backed path (`r == 0`)
  and the busy-card path (`r == 2`) are byte-identical in behaviour (the only addition on the backed path is the
  harmless same-thread flag clear at :19009). The glue is NOT wired: `grow_path.hpp` is included by nothing but its
  test, and generate.cpp carries no ClaimBook/Broker/GrowPath reference - zero runtime impact until steps 2-3 land.
* **Locks / threads / stdout**: no new locks; the BWAIT line goes through `protocol_printf` - one `write(2)` per
  line to the dup'd protocol fd, lock-free by design (engines/qfn/include/strata/platform/protocol_out.hpp:7-13,
  87-125); `bwait_mem` is touched only on the serve-loop thread (the single `slot_grow_or_end` caller is the pump,
  generate.cpp:20164; every `slot_end` caller is pump context); the stderr log lines use `fprintf(stderr)` as before.
  No interleaving hazard added.
* **Tests**: no test file was changed or deleted - the only test change is the addition of `grow_path_test`. No
  assertion weakened, no test flipped from answered to refused. The one existing source pin over the edited function
  - serve/test_paul_kv_giveway.py:267 (`slot_fit(b, need, false, quiet, 0)` in slot_grow_or_end) - still resolves
  (generate.cpp:19001, 19006; both occurrences intact), and its other assertions anchor text the diff does not
  touch. No engine_lines host test anchors the changed region: I checked all nine engine_lines-based modules; the
  nearest (serve/test_batch_admit_fallback.py's EngineSpeaksIt) anchors the admission classification and the BADM
  line (generate.cpp:29937 region, unchanged) - consistent with REPORT sections 4 and 6. And no test pinned the old
  `ram`/`vram`/`length` end of `slot_grow_or_end` (independent search: `slot_end(b, ram`, `ends at %lld tokens`,
  `ram ? "ram"`, BDONE ram/vram pins - only the QE-side mapping tests exist, serve/test_qfn_vram_finish.py and
  serve/test_vram_refusal.py, which pin `raise_bad_finish`/`engine_refusal` on words a BDONE/BADM already carries;
  untouched) - so step 5's "update any test that pinned..." is vacuously satisfied, as the report claims.
* **The plan's test module, re-run one at a time (CPU only)**: `grow_path_test` - built fresh
  `g++ -std=c++20 -Wall -Wextra -Werror` (rc 0, zero warnings), run rc 0: "31 checks passed", equal to REPORT
  section 4's count; the run's `mem.give{from_owner,bytes,for_conv,rank}` lines confirm one line per give and the
  table's rank order 1->3->5->7 whatever the registration order (plan step 4's broker half; MEM-7/D-002). The
  coder's CMake evidence (scratch/p3-grow-path/cmake_build.txt: the target built; cmake_cfg.txt: configure rc 0)
  stands; my direct build is independent of it.
* **generate.cpp CPU syntax check (corroboration of REPORT section 4)**: `g++ -std=c++20 -fsyntax-only` with the
  gpu::fake stubs - 81 errors, every one a missing-CUDA-symbol stub gap (`cudaGraphExec_t`, `cudaPeekAtLastError`,
  `cudaDeviceGetPCIBusId`, `cudaStreamWaitEvent`, ...) or the STRATA_VERSION macro, at lines outside the diff; a
  line-number scan confirms NONE inside the edited regions (17093-17104, 18936-18943, 18968-18971, 19006-19035; the
  nearest hits are 16778/19337, both stub gaps). The report's count (77) vs mine (81) is cascade counting; the
  conclusion is the same: the edited code is syntax-clean, the full toolkit build is the manager's (REPORT section
  8). Logs under scratch/review-p3-grow-path/ (gitignored).
* **No secrets, no paths outside the repo**: the full diff scanned - no absolute path outside the worktree, no
  credential of any shape. The report's hostnames (mangonel, mortar, Paul, the Mac) are the manager's card hosts,
  house style.
* **GPU work owed to the manager** (listed in REPORT section 8, carried here per the brief): the engine's CUDA +
  HIP gfx906 + Metal builds of generate.cpp with step 1 (and later steps 2-4); CB2 - GM on every host, G1, and G3's
  resume / lone-chat-after-a-neighbour / decode-during-a-65K-read arms with Q7's order-change numbers
  (`saguaro_return_after_give_total`, resume TTFT) - all blocked on the wiring landing; `pin_budget_test` and the
  GPU-toolkit ctest seats unchanged from the base. None run here; I ran no CUDA/HIP binary, no engine, no
  nvidia-smi.

## Plan conformance

PLAN-p3-grow-path.md's numbered items, each done (commit) or missing. The plan names no PLAN-UPDATE or RCA as
binding; its references (ref/SPEC-saguaro.md CTX-1/CTX-2/MEM-5/MEM-6/MEM-7/SCHED-3, ref/ARCH-saguaro.md 2.2/5.3/5.4,
ref/DECISIONS.md D-001/D-002, ref/P3-BREAKDOWN.md Q7/Q13, the six branch REPORTs) are checked against below. The
plan's "arch-next/" paths are stale - the documents live under ref/ in this worktree.

| # | item | state |
|---|------|-------|
| 1 | FIRST COMMIT (Q13, live CTX-1): `slot_grow_or_end` never ends a decoding slot `ram`/`vram`/`length` for memory - emits `BWAIT <slot> memory` (protocol writer) and retries at the next settle; `length` stays for max_context alone (CTX-2) | done - `e08d7e9453`; verified above (the BWAIT emission at generate.cpp:19023-19026, the flag lifecycle, the untouched max_context verdicts; the Q13 503-after-output path is closed for this route) |
| 2 | Admission: `slot_admit_fit` via `ClaimBook::admit` -> `Broker::grow` for the claim's bytes per card and host; the broker walks free -> ranks 1..7; the drop loop (~G:18473-18500) and the expert-first `slot_fit(..., 0)` give (~G:18466-18471) replaced by the broker's order (D-002; Q7: say so in the report); `needs_pause` -> BWAIT and retry; `wait_vision` -> BWAIT vision | missing - deferred by the coder (REPORT sections 1, 5): only the glue library landed (`48007cdf32`: GrowPath::admit + the decision mapping + its test); `slot_admit_fit` is untouched - the expert-first give (generate.cpp:18853) and the drop loop (~18862-18880) are still there, and no broker call runs in the engine. Q7's "say so in the report" is done (REPORT section 10) and must be repeated by the finisher |
| 3 | Growth: `ClaimBook::grow` at each step boundary; inside the claim nothing waits; beyond it the same broker call; `slot_fit` (~G:17739) keeps only the backing call the broker's releases feed | missing - deferred (REPORT section 1: "NOT done"); `slot_fit` (generate.cpp:18127) and the growth path are unchanged. M1 above is the design gap the finisher must resolve while doing this |
| 4 | Log: one `mem.give` line per give (broker), the claim per admission; no Monitor change | missing - the broker's `mem.give` line per give exists (pre-existing, p3-broker-lib; confirmed live in the glue test's output) but is not wired into the engine, and the claim-per-admission line does not exist (REPORT section 1). The no-Monitor-change half is kept (OBS-1: no Monitor/web file in the diff) |
| 5 | Tests: a CPU test of the glue with fake evictables (order, wait instead of end, claim growth); update any test that pinned an `ram`/`vram` end of a running answer to pin the wait instead (CTX-1/D-001, a strengthening); run ONLY those + the tools/engine_lines.py host tests that cover these lines | done - `48007cdf32`: `grow_path_test` (31 checks, re-run rc 0 above) pins order (ranks 1..7 whatever the registration order and costs - the cost tie-break itself is pinned at broker_test.cpp:137-157, N2), wait-instead-of-end (kWaitMemory/kWaitVision, the only end kAtMaxContext) and claim growth (inside the claim the broker is not asked; beyond it the broker is asked; at max the `length` end). The "update any test" clause is vacuously satisfied - no test pinned the old end (verified independently above; the report's search is confirmed), and its proposed source pin is recorded as open question 4 (REPORT section 9). The run clause is kept: I ran only the plan's module, one at a time, and verified no engine_lines host test covers the changed lines |
| 6 | REPORT-p3-grow-path.md with "Rules checked" + the CB2 steps (GM on every host; G1; G3 incl. resume and lone chat after a neighbour, decode during a 65K read) | done - `8279981fd8`: the report carries a Rules-checked section (section 10) and the CB2 steps listed for the manager (section 8). Note: the CB2 steps are GPU work the manager owes once the wiring lands - they cannot run on this tree because steps 2-4 are missing (F1); the report's own rows say so |

Conformance summary: items 1, 5, 6 done; items 2, 3, 4 missing (deferred by the coder, with reasons and a
finisher's plan on record) - hence FIX-FIRST (VER-6: a required item missing or deferred makes the verdict
FIX-FIRST, never MERGE / MERGE-WITH-NITS). No test was changed from answered to refused and no assertion weakened
(the whole test diff is one added file), so that FIX-FIRST clause does not additionally apply; the manager takes
this forward on the missing-items rule alone.

Rules checked: CTX-1, CTX-2, MEM-5, MEM-6, MEM-7, SCHED-3, OBS-1, VER-6 (ref/SPEC-saguaro.md); D-001, D-002
(ref/DECISIONS.md); Q7, Q13 (ref/P3-BREAKDOWN.md) - the review checked the diff against each: CTX-1/Q13 (step 1's
wait closes the named route; M2 records the two routes it does not), CTX-2 (the max_context verdicts untouched),
MEM-5 (the glue maps wait_vision to kWaitVision), MEM-6 (the claim maths and the inside-the-claim no-wait pinned by
the test), MEM-7/D-002 (the table's order walked, the rank read from config, one log line per give), SCHED-3 (the
glue's admit never refuses), OBS-1 (no Monitor/web change), VER-6 (this table + the rules line).

## Run-brief conformance

Read-only review: REVIEW-RESULT.md is the only file written; no code, test or config edited; the int-p3b record it
replaces lives in git history at `90e6c05592`. Committed with a named-path add (never `git add -A`); no
Co-Authored-By / Claude-Session / Assisted-by lines. CPU only: no GPU, no CUDA/HIP test binary, no engine started,
no nvidia-smi; the GPU work owed to the manager is listed above (carried from REPORT section 8). Stayed inside the
worktree, relative paths only; no cd / cd .., no git stash; all build/log artifacts under scratch/review-p3-grow-path/
(gitignored). Ran only the plan's test module (`grow_path_test`), one at a time. No sub-agents; no questions asked.