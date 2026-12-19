# REPORT-p3-l1-scenarios.md

The record of PLAN-p3-l1-scenarios: the P3 L1 scenario suite on the fakes, the server-side scenarios, the
`@rule` tags and spec.lock's P3 lines.  Base: int-14d (dc22ce06f7).  Three commits, one per plan step,
plus this report:

| step | commit | what |
|---|---|---|
| 1 | 62e900632b | `runtime/tests/p3_scenarios_test.cpp` + its CMake seat - the L1 scenario suite on gpu::fake |
| 2 | 06205e9d99 | `serve/test_p3_scenarios.py` - the server-side scenarios (referenced, not duplicated) |
| 3 | cb712aa011 | `@rule` tags on every P3 test + spec.lock's 18 P3 lines landed, 17 left pending with reasons |

CPU only throughout: no GPU, no CUDA, no engine, no nvidia-smi.  Every run below used
`CUDA_VISIBLE_DEVICES=` (empty) and `TMPDIR=scratch`, the venv python
(`/opt/llm/saguaro/.venv/bin/python`), relative paths only, logs in `scratch/`.

## 1. The scenario -> test -> rule table

The plan's ten L1 scenarios (ARCH 15's L1 list, the P3 exit, P3-BREAKDOWN Q9), each in
`runtime/tests/p3_scenarios_test.cpp` on gpu::fake, plus the two server scenarios in
`serve/test_p3_scenarios.py`.  "Rules" are the rules the test carries (`@rule` tags where they land
in spec.lock); decisions named beside them are the tree's own vocabulary, not rules.

| # | scenario (the plan's words) | test | rules |
|---|---|---|---|
| 1 | the Paul 164K case - a 164K conversation on a 24 GB fake P40 with an 8 GiB resident budget, restored, then a second admitted: answered | `scenario_paul_164k` | CTX-1, MEM-6 (MEM-7's rank-(1) give, PERF-9's arena half, D-001's compiled reserve alongside) |
| 2 | two growing to exhaustion - the claim asks the broker, the broker answers needs_pause, nothing is refused | `scenario_two_growing_to_exhaustion` | MEM-5, CTX-1, CTX-2, MEM-6 |
| 3 | the equal-rank break, forced and unforced | `scenario_equal_rank_break` | SCHED-9a, SCHED-9 (DET-4/Q18's position intact through the PausePath round trip) |
| 4 | a paused resume with no duplicate token | `scenario_paused_resume_no_duplicate_token` | LIFE-8, LIFE-9, DET-4, SCHED-9 (D-032's grace through `pick_victim`) |
| 5 | no refusal outcome anywhere - the three outcome sets pinned at compile time | `scenario_no_refusal_outcome` | CTX-1, MEM-5, MEM-6 |
| 6 | an impossible config rejected with numbers and a suggestion | `scenario_impossible_config` | CTX-3, PLAT-5 (D-041's report-never-refuse) |
| 7 | a dedicated pin failure - the load CONTINUES shared, loudly | `scenario_dedicated_pin_failure` | MEM-11 (D-041) |
| 8 | forced continues shared - runs_shared's one rule | `scenario_forced_continues_shared` | CTX-7 (D-041) |
| 9 | game pressure with continuous heartbeats - the fake foreign process, the give, the reason | `scenario_game_pressure_heartbeats` | MEM-9, SCHED-11 (D-038, D-008; ERR-8's "gpu_busy is gone" named in the scenario) |
| 10 | vision wait + overrun - the loan in flight makes a K/V growth wait, the VOVER is absorbed | `scenario_vision_wait_and_overrun` | MEM-5's one exception, MEM-12, MEM-13 (D-026, D-031) |
| S1 | the unloaded-model wait with the reason | `serve/test_p3_scenarios.py` - the scenario itself REFERENCED from `serve/test_unloaded_wait.py` (run as part of the suite, not duplicated) + the new cross-language reason tie | MEM-9, SCHED-11, ERR-8 (D-038) |
| S2 | CTX-8's three branches | `serve/test_p3_scenarios.py` - REFERENCED from `tools/test_update_check.py`'s `UpdatePlanCheck` (the plan's own words: "reference it, don't duplicate") | CTX-8 (D-033) |

Scenario 10's ">2x" flag: the SERVER's (`serve/server.py`'s `vision_overrun`, pinned by
`serve/test_vision_scale_server.py` - "an encode wanting more than ~2x the stored peak is flagged as a
probable vision bug ... and does not raise the stored peak"); the engine half pinned in C++ is the wait
and the absorption, and the file says so.

Q9's answer, stated once (the plan asked for it in spec.lock too): **P3's L1 is the libraries on
gpu::fake.**  `generate.cpp`'s main() runs on the fakes only after P4 splits it (ARCH 0: P3's code is
libraries called from main()), so the suite drives the P3 libraries the way the engine will call them -
ClaimBook, the Broker over fake evictables, displace, the pause bookkeeping, the planner, the memory
modes, the HostArena, the vision loan - against gpu::fake as the card and the host.  The
engine-integrated behaviour is card G4/GM (P4).  spec.lock's header carries the note.

## 2. What each step did

### Step 1 - `runtime/tests/p3_scenarios_test.cpp` (62e900632b)

98 checks, one binary, ten scenario functions, `main()` returning 0.  The CMake seat follows the
host_arena_test / gpu_fake_test pattern (gpu::fake-based, `maya_gpu_fake maya_warnings
Threads::Threads`, TIMEOUT 120).  Points worth the manager's eye:

* The two `GrowOutcome`/`GrowResult` name collisions (`saguaro::conv` vs `saguaro::mem`) are qualified
  everywhere - the collision is the point: neither API has a refusal.
* Scenario 5 pins the outcome sets at COMPILE time: three exhaustive switches (claim book 3, broker 3,
  glue 4) with no default arm, so a fourth outcome breaks the build.
* Scenario 1's HostArena half uses a refuse-everything `Backend` for the Ledger - proving the arena
  never routes an allocation through it (MEM-1) - and pins `gf::register_count()` across `alloc()`:
  cudaHostRegister never runs on the step path (PERF-9, ARCH 2.4).
* Scenario 2 was restructured during the write: the pool's bytes start FREE (both admissions granted
  from free bytes), then fall to zero with the table dry - the growers' exhaustion is the real
  kNeedsRoom -> needs_pause -> kWaitMemory path, not a contrived one.
* Scenario 6 splits the two halves honestly: ARCH 5.2's own example (8 GB card, 20 GiB of weights) is
  the impossible config - invalid, shortfall, largest term, per-device need-vs-have - while the
  over-allocated-but-runnable Paul config is REPORTED (short_by per line, a suggested valid config,
  the one OVER-ALLOCATED line): refuse only what physically cannot run (PLAT-5), warn and suggest the
  rest (D-041).
* SCHED-3 (admission never refuses, it waits) is pinned behaviourally by scenario 1 but carries NO
  tag: it is `pending: P5` in spec.lock, and a pending rule with a tag fails trace.  The file's header
  says so.

Verified: cmake configure rc 0; `ninja p3_scenarios_test` rc 0 first try; the binary 98 checks OK;
`ctest -R "^p3_scenarios_test$"` Passed (seat #95).

### Step 2 - `serve/test_p3_scenarios.py` (06205e9d99)

The plan's two server scenarios, referenced rather than duplicated:

* **The unloaded-model wait with the reason** (MEM-9's unloaded clause, D-038; SCHED-11): the scenario
  itself is `serve/test_unloaded_wait.py`'s (PLAN-p3-unloaded-wait's test), referenced through
  `load_tests` and run as part of this suite.  The NEW pin is the tie the scenario needs across the
  language boundary: `serve/server.py`'s `CARD_IN_USE` IS the engine's `kWaitReasonCardInUse` as
  written in `runtime/mem/include/saguaro/mem/pressure.hpp` (parsed, compared) - one string both
  halves must share, or the heartbeat and the engine's own reason drift.  The engine's
  `kWaitReasonGame` is "game" (SCHED-11's reason; the BWAIT routing itself is
  `serve/test_line_pause.py`'s, not repeated).
* **CTX-8's three branches**: `tools/test_update_check.py`'s `UpdatePlanCheck`'s three tests (valid ->
  as before; invalid + terminal -> the three D-033 choices, cancel restores; invalid + unattended ->
  stop without asking), also referenced through `load_tests`.

The import is safe the way serve itself is built: `serve/server.py` already puts `ROOT/tools` on
sys.path (line 84), and no `tools/` name shadows a stdlib or serve module (scripted check).  Under CI
the suite runs as `python -m unittest serve.test_p3_scenarios` (5 tests OK) and under discovery
(`discover -s serve -p "test_p3_scenarios.py" -t .`, 5 tests OK) - `load_tests` works both ways.

### Step 3 - tags + spec.lock (cb712aa011)

`@rule` tags on every P3 test - 15 C++ files (line-1 blocks, the house way) and 7 Python files
(inline per test where the house put them, file-level for whole-file rules):

claims_test (CTX-1, CTX-2, MEM-6); broker_test (MEM-5, MEM-7, MEM-9, MEM-12); giveway_order_test
(MEM-7); host_arena_test (PERF-9); mem_worker_test (PERF-9); pressure_test (MEM-9, MEM-11, SCHED-11);
displace_test (SCHED-9, SCHED-9a); lock_test (MEM-11, ERR-12); grow_path_test (CTX-1, CTX-2, MEM-5,
MEM-6, MEM-7); pause_path_test (LIFE-8, LIFE-9, SCHED-9, SCHED-9a, MEM-7, DET-4); evict_experts_test
(MEM-7, MEM-8); memory_modes_test (MEM-11, CTX-7); load_plan_test (CTX-3, ERR-12, PLAT-5);
vlen_loan_test (MEM-5, MEM-7, MEM-9, MEM-12, MEM-13); mem_planner_test (CTX-3, CTX-7, CTX-8);
test_unloaded_wait (MEM-9 + SCHED-11 + ERR-8 on the wait test, SCHED-11 on the deadline test);
test_vision_scale_server (MEM-13, whole file); test_line_pause (SCHED-11 on the four
reason/deadline tests); test_p3_scenarios (SCHED-11 on the reason tie); test_update_check (CTX-8,
whole file); test_setup_plan (CTX-3, PLAT-5, whole file); test_gen_tuning_table (MEM-7 on
GiveWayOrderTests).

Rules deliberately NOT tagged, because a pending rule with a tag FAILS trace (and the test would not
honestly carry the rule): SCHED-3/SCHED-10/ERR-1/ERR-10 (pending P5), CTX-3a/MEM-1/MEM-2/MEM-3/
MEM-4/MEM-10/CFG-1 (pending P2), OBS-3 (the full /metrics coverage is server-side; mem_worker_test
pins one fact family, not the rule), DRAFT-3 (the drafter state's content is engine-side; the
mechanism is pinned), LIFE-2/3/4/6/7/14 + LIFE-I1..I4 (the engine's lifecycle/invariants - no test
yet), SCHED-2 ([G] gate, real hardware), PERS-2/PERS-5 (the save path), OBS-4 (the load's print
sequence - engine-side), PERF-7 (the A/B's 0.5 % measurement - GPU-side).

spec.lock: **18 `pending: P3` lines became pins** - CTX-3, CTX-7, CTX-8 (the three UpdatePlanCheck
branch tests, the plan's reference), MEM-5, MEM-6, MEM-8, MEM-11, MEM-13, LIFE-8, LIFE-9, SCHED-9,
SCHED-9a, SCHED-11, DET-4, ERR-8, ERR-12, PERF-9, PLAT-5.  The header gained the step-1 note (main()
on the fakes only after P4) and the still-pending list with reasons.  No pending line was deleted
without a test (VER-1); no pin was removed or weakened (VER-3).

## 3. Rules checked

`python3 tools/spec/trace.py --check` (the CI hook; log `scratch/trace_step3.txt`):

* **rc 1 - with EXACTLY the two pre-existing failures**: `MEM-14` and `PERF-7a` are DECIDED rules
  with no spec.lock line.  They were failing before this plan's first commit (the same two, one for
  one), they are the manager's Metal items (D-046/D-049, 12-17/12-18), and they are outside this
  plan's P3 scope - no line was invented for them; the phase is the manager's call (open question 1).
* Coverage: **35/131 DECIDED rules carried by a test** (was 17 at the plan's base), 88 pending,
  6 process.  The pending list shrank by exactly the 18 rules this plan landed.
* Every pinned test path exists and carries its tag; no pending rule carries a tag; zero WARNING
  lines (every tag is a valid SPEC rule id).
* The new suite re-run after the tags: `serve.test_p3_scenarios` 5 tests OK; `p3_scenarios_test`
  98 checks OK.  `py_compile` clean on the seven edited Python files (the edits are comment-only;
  the C++ tags are comment-only too and do not touch the build).

Per the plan, ONLY the new suite and trace.py were run - the tagged tests' own suites were not run
here (their tags change nothing they execute; the manager's full ctest + serve + tools runs remain
the authority).

## 4. The pending list left (17 P3 rules, with why)

The same list spec.lock's header carries.  None of these has a test yet; per VER-1 a pending line
leaves only when tests carry the rule, so all 17 stand.

| rule(s) | why still pending |
|---|---|
| LIFE-2, LIFE-3, LIFE-4, LIFE-6, LIFE-7, LIFE-14 | the engine's request-lifecycle transitions (admit/restore/read/decode/idle, poisoned-drop) - their tests are the engine/serve-side integration (P4/P5), not P3's L1 library scope |
| LIFE-I1..I4 | the architecture invariants (one state per conversation; no copy outside the record; every transition logs `conv.transition`; a pinned prefix is not released while borrowed) - proof/review [P] and the engine-side log line |
| SCHED-2 | the lone-conversation solo-speed guarantee - [G] gate, measured on real hardware (P5's scheduler work) |
| DRAFT-3 | the drafter state's CONTENT is engine-side (generate.cpp's park path carries it); the pause mechanism that carries it is pinned (pause_path_test) |
| PERS-2, PERS-5 | the save path's versioned header and the saved-context-is-a-cache migration behaviour - the session/migration territory, not landed in P3's scope |
| OBS-3, OBS-4 | the full /metrics coverage and the load's print sequence - server/engine-side (the grow-stall and step-overhead facts are pinned by mem_worker_test; the line builders by p3_scenarios_test/load_plan_test/memory_modes_test) |
| PERF-7 | the pointer-table A/B's 0.5 % measurement - GPU-side (the manager's card, the release notes); the probe's selection logic is tested by `runtime/mem/tests/binding_test.cpp` (untagged: the measured clause is not landed) |

## 5. Open questions for the manager

1. **MEM-14 / PERF-7a** - DECIDED (D-046/D-049, Metal unify) with no spec.lock line: trace --check's
   two failures, pre-existing, outside this plan.  Add `pending: Pn` lines (which phase?) or pins
   when the Metal tests land - the manager's call; nothing was invented here.
2. **CTX-7's SPEC row vs D-041** - the row still describes `force_config: true` and the FORCED
   label; the tree withdrew force_config (D-041, 12-17: over-allocation is REPORTED, never refused,
   and a failed pin continues SHARED).  This plan pinned CTX-7 in the tree's shape (runs_shared's
   rule + the over-allocation report: p3_scenarios_test, mem_planner_test, memory_modes_test).  The
   SPEC row's refresh belongs to a later round - int-14d's report left force_config's confirmation
   with the manager, and this plan did not re-open it.
3. **`tests/perf/step_overhead.cpp` is not a trace test file** - PERF-9's CI micro-benchmark (the
   2x-budget bar) runs under ctest, but its name matches neither of trace.py's test-file patterns
   (`test_*` / `*_test`), so a tag on it would be invisible.  PERF-9's pin therefore carries the
   rule's library clauses (the arena's no-registration growth, the pregrow gate, the grow-stall
   fact); the budget measurement itself stays with ctest + the gate.  Renaming the file is a
   CMake/CI change beyond this plan's scope.
4. **The referenced tests run twice in CI** - `serve.test_p3_scenarios` pulls the unloaded-wait test
   and the three update-check tests into the serve suite by reference, so CI's serve run executes
   the first once more than before (a few seconds), and the tools tests gain a run inside the serve
   suite.  That is the plan's "reference it" made literal; if the double run is unwanted, the
   references can become existence pins instead (weaker - they would not prove the scenarios pass).
5. **The report's tracking** - committed by name, per the int reports' precedent (the plan says
   "write"; the house commits its records).  `ref/` stays untracked as before.

## 6. GPU owed to the manager (none run here)

* The engine-integrated L1: generate.cpp's main() on the fakes (P4, card G4/GM) - Q9's split.
* MEM-14 / PERF-7a's Metal tests (D-046/D-049) and their spec.lock lines.
* PERF-7's pointer-table A/B (0.5 % of a decode step, per backend, on real cards).
* SCHED-2's solo-speed measurement (real hardware, [G]).
* The full ctest + serve + tools suites on this tree (only the new suite and trace.py were run
  here, per the plan).