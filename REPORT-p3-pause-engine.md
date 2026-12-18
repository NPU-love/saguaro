# REPORT-p3-pause-engine - 1.4 P3 item 4: pause a running conversation through the park path, resume with state intact

Base: p3-grow-path (this branch's tip before the run: `5520717704`). CPU only. Branch `saguaro/q1-p3-pause-engine`.
This report is on the repo's info/exclude (line 1727, the house way for REPORT-*.md); the run brief names it, so it is
committed with `git add -f` (named path, never `git add -A`).

## 1. What this run delivered

PLAN-p3-pause-engine.md has four numbered steps plus this report. All four are done and verified on CPU:

| plan step | state | commit |
|---|---|---|
| 1 - the broker's `needs_pause` (p3-grow-path's BWAIT placeholder) asks `sched::displace`: a lower-base-rank victim (inert in P3: everyone is rank 5) or the deadlock break (SCHED-9a); the victim pauses at the next step boundary through the SAME park path as idle conversations (LIFE-8) with its drafter state (DRAFT-3), its BSlot fields staying in memory; `BPAUSE <slot> <cause> <bytes>` out, `sched.pause{conv, by, bytes, cause}` (+ `sched.deadlock_break{...}` for a break) logged | **DONE** | `c0005d3c05` |
| 2 - the slot index stays the paused conversation's (Q8); resume when the broker has room through the same path a saved conversation takes, into the same slot, then `BRESUME <slot> <paused_ms>`; 30 s decoding grace (`config::kResumeGraceS`) before it can be paused again; resumed ones go first in their rank | **DONE** | `8241e68c56` |
| 3 - no token is sent twice; a seeded request draws the same token at the same position across a pause to RAM (Q18, DET-4) | **DONE** (the mechanism + the pin; see section 3) | `8324be9d8b` |
| 4 - the CPU glue test with fake park/restore (order, grace, slot kept, no duplicate token, break picks the most recently admitted), run ONLY it + the park tests | **DONE** (64 checks; three park tests green) | `ce0d0e8360` |

What this run deliberately did NOT do: **no `generate.cpp` rewiring.** The plan's base note says int-p3c folds
p3-grow-path and p3-pause-engine together, and p3-grow-path's own review (REVIEW-RESULT.md) left that wiring to the
finisher/integration. The BWAIT placeholder in `slot_grow_or_end` (generate.cpp:19034-19037) stays exactly as
p3-grow-path left it; `PausePath` is the tested mechanism it will call. The serve side needs nothing: p3-line-protocol
already records `BPAUSE`/`BRESUME`/`BWAIT` (serve/qfn_engine.py:712-717, 1919-1962), keeps the slot record across a
pause (Q8), waits the silence allowance for the BRESUME (SCHED-11) and feeds `/metrics`
(`saguaro_pause_seconds_total{cause}`, `saguaro_paused_bytes{cause}`).

## 2. What changed, per step, with the files

### Step 1 - the pause mechanism  (`c0005d3c05`)

**`engines/qfn/src/program/pause_path.hpp`** (new, header-only, pure like its neighbours `grow_path.hpp` /
`displace.hpp`): `strata::program::PausePath`.

* `PausePath::on_wait(grower)` runs when the grow/admit glue (`GrowPath`) lands on `kWaitMemory` - the Broker's
  `needs_pause`, i.e. free bytes and the table's ranks 1..7 already spent. The table-first order displace.hpp leaves
  to the caller is wired HERE: `DisplaceInput.table_exhausted = true` by construction. It consults
  `saguaro::sched::pick_victim` first (SCHED-9 / MEM-7 step (8): strictly lower base rank - inert in P3, everyone is
  `config::kDefaultRank` 5, live the moment ranks arrive), then `saguaro::sched::deadlock_break` (SCHED-9a / MEM-7
  step (9) / D-030: the most recently admitted grower of the rank). A pick is `kPauseRequested`; neither fires:
  `kHold` - the BWAIT memory wait stands (SCHED-11), retried at the next settle exactly as before.
* The pick is **deferred**: `run_boundary()` runs it at the next step boundary, where no window of the victim is in
  flight (ARCH 2.3's quiet point for the decode set). The `park` hook is the engine's park path (generate.cpp's
  `park_body` - the SAME path idle conversations take, LIFE-8): the VRAM window + host copy go through it with the
  drafter state (DRAFT-3), while the BSlot fields (`x`, `p`, `produced`, `draft`, sampler state) stay in engine
  memory. A refused park (no room for the capture) KEEPS the slot and retries at the next boundary.
* Lines out at the boundary: `BPAUSE <slot> <cause> <bytes>` through the protocol writer (ARCH 1.2; the
  line-protocol report's open question - "p3-pause-engine must print the lines through the protocol writer" - is
  answered by the `emit_line` hook, which the engine wires to `strata::platform::protocol_printf`),
  `sched.pause{conv, by, bytes, cause}`, and for a break `sched.deadlock_break{paused, paused_bytes, waiting,
  waiting_bytes}` with BOTH conversations' sizes (ARCH 5.4, D-030). The cause vocabulary is the serve side's own
  (serve/qfn_engine.py:1921): `memory` for a displacement, `deadlock_break` for the break.
* The victim leaves the active table (LIFE-8: a paused conversation is not in it until it resumes); its slot stays
  reserved (Q8). `track` / `set_growth` / `forget` keep the table; `find` / `paused()` / `is_paused()` are the views.

### Step 2 - the resume  (`8241e68c56`)

* `PausePath::resume_next()` (LIFE-9): resumes the one that paused FIRST ("the paused ones resume in order", ARCH
  5.4's termination argument). The broker-has-room gate: the optional `room` hook (the Broker's / Ledger's view)
  holds the resume until room >= the conversation's held bytes; unset, the caller decides when there is room. The
  `restore` hook is the SAME path a saved conversation takes, into the SAME slot (Q8); a false keeps it paused for
  the next try. On success: `BRESUME <slot> <paused_ms>` (paused_ms from the caller's clock),
  `sched.resume{conv, paused_ms}`, and the conversation re-enters the active table at the FRONT of its rank with
  its resume time stamped - inside `config::kResumeGraceS` (~30 s, D-032/rv-Q3) `pick_victim` skips it, so it gets
  ~30 s of decoding before it can be paused again (the anti-thrash grace).
* `rank_order(rank)`: the front-of-rank order (LIFE-9 / SCHED-9): resumed ones first in resume order, then admission
  order (FIFO within the rank, SCHED-10), id breaking ties. The engine reads it where it orders a rank's queue.
* `forget(conv)`: a conversation whose turn ended (BDONE/BRE) leaves both tables; a pause that ends there never
  counts a BRESUME - the serve side's own rule (qfn_engine.py:1516-1522).

### Step 3 - no token sent twice (Q18, DET-4)  (`8324be9d8b`)

* `PauseConv.produced` + `set_produced` / `produced_of`: the glue keeps the conversation's stream position whole.
  The BSlot fields never leave engine memory; the paused record carries the position unchanged; the resume re-tracks
  the row with it intact - the engine continues AT the paused position and never re-sends a token (Q18). With the
  sampler's counter RNG keyed (seed, request, position) (DET-4, D-039/S-10), a seeded request draws the SAME token
  at the SAME position across a pause to RAM. `produced_of` reads the live row or, while paused, the record. The
  step-4 test pins exactly this against an uninterrupted reference run.

### Step 4 - the glue test  (`ce0d0e8360`)

**`engines/qfn/tests/core/pause_path_test.cpp`** (new; the grow_path_test pattern: fake park/restore hooks, a driven
clock, captured protocol + log lines; no GPU, no CUDA, no engine) + its seat in the top **`CMakeLists.txt`** beside
`grow_path_test` (`runtime/sched/include` added for displace.hpp). 64 checks:

* **order**: needs_pause -> the victim pick (SCHED-9) first; the pick is DEFERRED - nothing parks before
  `run_boundary()`; BPAUSE / sched.pause / sched.deadlock_break go out WITH the boundary; the victim leaves the
  active table; the boundary runs a pause once.
* **the break picks the most recently admitted** (SCHED-9a/D-030) among three equal-rank blocked growers, with both
  conversations' sizes in `sched.deadlock_break`.
* **kHold**: a lone blocked grower is the wait path (SCHED-11), not a break; an unblocked grower beside it is no
  deadlock.
* **grace**: inside `kResumeGraceS` the resumed one is skipped, at exactly the grace it may be displaced again (the
  `>=` boundary displace.hpp pins).
* **no duplicate token (Q18/DET-4)**: a seeded request (the sampler modelled as DET-4's counter keyed on the
  position) paused mid-answer: the run equals the uninterrupted reference, no position is sent twice, the position
  rides the row through the pause, and the same seed at the same position draws the SAME token across it.
* **resume**: into the SAME slot (Q8), in the order the conversations paused, `BRESUME`/`sched.resume` with the
  clock's paused_ms, resumed ones first in their rank (`rank_order`: LIFE-9 + SCHED-10 FIFO).
* **the room gate**: a byte short of the held bytes the resume waits; at it, it goes.
* **a refused park keeps the slot**: nothing paused, nothing said, the row stays; the next boundary retries.
* **the pinned SCHED-9a shape (CB2 G4's CPU half)**: TWO EQUAL-RANK GROWERS INTO A TIGHT (FORCED-STYLE) POOL BOTH
  FINISH - through the REAL `GrowPath` glue (`ClaimBook` + `Broker`): both admissions wait (needs_pause), the break
  pauses the newer, the older's growth is served from the freed bytes and runs to its `kAtMaxContext` end (CTX-2),
  the paused one resumes at the front of its rank into the same slot and finishes too (ARCH 5.4's termination
  argument, D-030).

## 3. Tests run and their results (CPU only, one at a time)

The plan names the glue test + the park tests; nothing else was run.

| test | how | result |
|---|---|---|
| `pause_path_test` | fresh `g++ -std=c++20 -Wall -Wextra -Werror -O1` (includes: engines/qfn/src/program, runtime/conv+mem+sched/include, include) | **64 checks passed**, rc 0 |
| `pause_path_test` | cmake configure (`-DMAYA_BUILD_TESTS=ON`) rc 0; `--target pause_path_test` rc 0, no warnings under `maya_warnings`; `ctest -R ^pause_path_test$` | **1/1 passed** |
| `eidle_park_test` (park) | fresh g++ (same flags), `-I engines/qfn/include` | **all passed**, rc 0 |
| `vram_park_pick_test` (park) | fresh g++ (same flags) | **24 checks OK**, rc 0 |
| `park_policy_test` (park) | fresh g++ WITHOUT `-Werror` (its pre-existing `missing-field-initializers` warnings are not errors in the project's own build, which uses no `-Werror` for this target; the file is untouched) | **76 checks passed**, rc 0 |
| `tools/review_lint.py` | `python3 tools/review_lint.py` | **OK** |

No test was changed or deleted except the added `pause_path_test` + its CMake seat; no assertion weakened. The
`-fsyntax-only` check of `pause_path.hpp` under the same strict flags passed at every step's commit.

## 4. Rules checked

* **LIFE-8** (active -> PAUSED: only after the IDLE ones are out - the table-first order is the Broker's `needs_pause`
  contract; row + VRAM claim released - the victim leaves the active table; the SAME park path as saved conversations -
  the `park` hook is the engine's park path; one log line: who, whom, bytes, cause - `sched.pause`), ref/SPEC-saguaro.md.
* **LIFE-9** (PAUSED -> RESTORING: resumes at the front of its rank with state intact; the 30 s decode grace -
  `rank_order` + `kResumeGraceS`), ref/SPEC-saguaro.md.
* **SCHED-9** (displacement: strictly lower base rank, lowest first then most recently admitted, never equal or
  higher, the grace, front-of-rank resume) - via `pick_victim`, pinned through the glue (deferred pick, lines,
  slot kept).
* **SCHED-9a / D-030** (the equal-rank break: every grower blocked, one rank, the table exhausted, the most recently
  admitted pauses, `sched.deadlock_break` with both sizes; the pinned "two equal-rank growers both finish" - CPU half
  done, GPU half owed, section 6).
* **MEM-7 steps (8)/(9)** (the give-way table exhausted before displacement; the order the displace library pins).
* **DRAFT-3** (the drafter state is a declared state part: parked and restored with the conversation - the `park` /
  `restore` hooks' contract, documented in the header).
* **DET-4 / Q18** (the counter RNG keyed (seed, request, position): the same token at the same position across a
  pause; no token sent twice - pinned by the seeded-run test).
* **ARCH 1.2** (the interim line protocol: `BPAUSE <slot> <cause> <bytes>`, `BRESUME <slot> <paused_ms>` through the
  protocol writer; the serve side already handles them), **ARCH 5.4** (the pause/resume logs' exact fields).
* **D-001** (a pause uses the park/restore path and is logged with bytes and time), **D-032** (base ranks compared,
  the ~30 s anti-thrash grace, no whole-answer immunity).
* **CTX-1 / CTX-2** (in the both-finish test: a memory shortfall waits, never ends; the only end is `kAtMaxContext`).
* **SCHED-10 / SCHED-11** (`rank_order`'s FIFO; `kHold` is the visible wait, not a refusal).

## 5. GPU work owed to the manager (nothing card-side was run here)

No CUDA/HIP test binary, no engine, no nvidia-smi was run - the cards serve other work. The plan names the CB2 G4
steps; they need cards and the wiring (section 6):

1. **CB2 G4, pause/resume on cards**: a running conversation paused through the park path under pressure and
   resumed with state intact - the `BPAUSE`/`BRESUME` lines on the wire, the stream continuing with no duplicated
   token, the heartbeats carrying the cause (SCHED-11), `/metrics`' `saguaro_pause_seconds_total{cause}` /
   `saguaro_paused_bytes{cause}` moving.
2. **CB2 G4, two equal-rank growers into a FORCED TEST config both finish** (SCHED-9a's pinned property on real
   hardware; the CPU simulation is `pause_path_test`'s last test).
3. **The engine builds** (CUDA / HIP gfx906+ / Metal) with the wiring once int-p3c lands it - the glue here is
   header-only and compiles anywhere, but the engine's own build is where the hooks meet `park_body` / the restore.
4. **Q8/Q18 on cards**: a seeded request across a pause to RAM draws the same tokens (the p3-l1-scenarios /
   gpu::fake work carries the full scenario set).

## 6. Open questions

1. **The `generate.cpp` wiring is int-p3c's** (the plan's base note: "int-p3c folds both"). What it must do: call
   `PausePath::on_wait` where `slot_grow_or_end` / the settle's grow lands on `kWaitMemory`; run `run_boundary()`
   from the settle where no window is in flight (the `ram_short` drain arm at generate.cpp:20143 is the existing
   quiet-point shape); wire `park`/`restore` to `park_body` (generate.cpp:14210) and the restore a saved
   conversation takes; `emit_line` to `strata::platform::protocol_printf`; `log_line` to the stderr house logger;
   `room` to the Broker's / Ledger's free-bytes view; `track`/`set_growth`/`forget` from the BSlot lifecycle. The
   claim book stays `GrowPath`'s: on a pause the engine must release the victim's claim (LIFE-8: row + VRAM claim
   released) and re-admit it at the resume - `PausePath` deliberately does not touch claims (the both-finish test
   shows the shape: release on the finisher's end, the paused one's claim re-booked by its own growth).
2. **The cause names**: `memory` (SCHED-9 displacement) and `deadlock_break` (SCHED-9a) - the serve side's documented
   vocabulary (qfn_engine.py:1921). If the manager wants a distinct name for a displacement pause (e.g. `displace`),
   it is one line in `pause_cause_name`.
3. **`rank_order`'s permanence**: a resumed conversation leads its rank until the engine serves it; whether it stays
   "first" after a long decode is the engine's admission decision - the glue only pins the order at resume time.
4. **The break does not gate on the grace** (SCHED-9a names "the most recently admitted one of that rank" with no
   exception; displace.hpp documents it, and this run inherits it). The pick does gate (D-032).
5. **Resume order = pause order** ("the paused ones resume in order", ARCH 5.4). If several ranks pause at once,
   each rank's queue resumes in its own paused order; cross-rank interleaving is the admission side's (SCHED-5/10).
6. **`park_policy_test`'s build flags**: it does not compile under `-Werror=missing-field-initializers` (pre-existing,
   untouched); the project's own build uses no `-Werror` for it. Whoever tightens the flags owes the test two
   initializers.