# REPORT-p3-broker-lib - PLAN-p3-broker-lib.md (1.4 P3 item 2 (+ item 14): the Broker, the Evictable and the compiled give-way table with its pin)

ref/PLAN-migration.md P3 items 2 + 14, ref/ARCH-saguaro.md 5.3 + 5.8 (and 2.3), ref/SPEC-saguaro.md MEM-5/7/9/12, ref/DECISIONS.md D-002/D-008/D-031, ref/P3-BREAKDOWN.md (p3-broker-lib row, Q17, Q19), ref/REPORT-p2-tuning-gen.md, ref/REPORT-p2-ledger-lib.md.
Four commits (one per step below) plus this report, all on branch `saguaro/q1-p3-broker-lib`. No GPU was used: no CUDA/HIP test binary built or run, no engine, no nvidia-smi; the branch is CPU-only header libraries + CPU tests (item 14: the memory pieces as libraries, `main()` only calls them - nothing here is wired into `main()` yet; p3-grow-path and p3-foreign-pressure are the callers).

## 1. What changed

**Step 1 (ceeb90b905) - the Evictable and the give-way ranks.**

- `include/saguaro/config/tuning_table_generated.hpp` - the compiled give-way table, brought in **byte-for-byte from history** (commit `70faf13921`, the p2-tuning-gen branch; blob hash `e606aa52` verified against the commit). It is a GENERATED file ("do not edit by hand") and was not edited: `config::kGiveWayOrder` (MEM-7's nine steps, first to last), `kRecentS`, the rank weights and the rest arrive as p2-tuning-gen wrote them. The plan's rule "the table is read from there, never retyped" is why: no copy of the order exists in this branch's code.
- `runtime/mem/include/saguaro/mem/evictable.hpp` - ARCH 5.3's `Evictable` exactly: `owner()`, `rank()` (the MEM-7 table position), `releasable(where, dev)`, `cost_per_byte()` (tie-break inside a rank only), `release(where, dev, want, quiet)`, `offer(where, dev, room)`. Plus:
  - `GiveRank` = `int`, one `config::kGiveWayOrder` entry's `rank` - read from the table, never retyped;
  - `kGiveWaySteps` (the table's step count, 9), `kBrokerFirstRank` / `kBrokerLastRank` (1..7 - the broker's range; ranks 8/9 pause rather than give, SCHED-9/SCHED-9a, D-030, and are the scheduler's: p3-displace-policy);
  - `QuietPoint` per ARCH 2.3: `decode_step_end` (the decode set's step end), `layer_boundary` (a reader's next layer boundary), `encode_end` (the vision encode's end - the vision loan's reclaim point, D-031). The broker names the point a release was asked at; the evictable decides what to wait for.

**Step 2 (253f8341ea) - the Broker.**

- `runtime/mem/include/saguaro/mem/broker.hpp` - `saguaro::mem::Broker` (header-only, the ledger.hpp pattern; owned by sched, one thread, no internal lock - ARCH 2.1/5.3):
  - `grow(conv, where, dev, bytes, quiet = decode_step_end)` -> `GrowResult { outcome, want, granted, short_by }`. Free bytes first (an injected `FreeBytesFn` - the Ledger's view in the runtime, a fake in the test), then the table's ranks 1..7 **in the table's order**, cost breaking ties inside a rank only (stable-sorted per rank; registration order never decides). Outcomes: `granted`, `wait_vision` (in-flight loans on the slot hold what is missing - MEM-5's one named exception, D-031), `needs_pause` (the table is exhausted; ranks 8/9 are the scheduler's). **There is no "refused" outcome** - the enum is exactly those three.
  - `lend(Loan)` / `reclaim(LoanId)` (ARCH 5.8): `Loan { lender, borrower, where, dev, bytes, reclaim (the QuietPoint phase), name }`. A loan is in flight from `lend` until `note_quiet(point, where, dev)` marks its reclaim phase - **a loan in flight is not reclaimable** (`reclaim` returns false; `grow` never counts or gives its bytes). `reclaim` at the phase calls the borrower's `Evictable::release` first (ARCH 5.8), then reclaims. Invalid loans (zero bytes, invalid owner, lender == borrower) are refused at `lend` (`kNoLoan`).
  - `external_pressure(where, dev, want)` -> bytes given: walks the **same** table (MEM-9: one mechanism; on mortar the game wins - the pressure thread, p3-foreign-pressure, calls it with everything it wants). Never refuses.
  - `regrow()`: for each slot the broker has seen, the slot's current free bytes are offered to the K/V evictables **first, then the experts** (D-008); nobody else is offered; a slot with no room is not offered.
  - One structured log line per give (MEM-7, ARCH 5.3): `mem.give{from_owner=<name>,bytes=<n>,for_conv=<id|none>,rank=<n>}` on stderr, the house logger's shape; `set_log_sink()` swaps the sink for the test. `for_conv=none` marks a give for a foreign process (`external_pressure`).
  - Diagnostics: `evictable_count()`, `loan_in_flight(id)`.

**Step 3 (a977fbb109) - the fixed Owner set gains `ple` and `drafter` (P3-BREAKDOWN Q17).**

- `runtime/mem/include/saguaro/mem/types.hpp`: `Owner::ple` (PLE rows - MEM-7 rank 4) and `Owner::drafter` (drafter state as a claimed part - DRAFT-3), inserted before `Owner::other` so the catch-all stays last. The per-owner counter arrays are indexed by the enum, so both owners charge, uncharge, peak and appear in `table()` with no further change. No Ken decision needed - Q17: "this is not a rule change".
- `runtime/mem/include/saguaro/mem/ledger.hpp`: `owner_name` carries `"ple"` / `"drafter"`; the name-count `static_assert` still holds (13 owners).
- `runtime/mem/tests/ledger_test.cpp`: the owner_name block pins both names and validity; a new block charges/uncharges each through reserve/commit/unback/release. Nothing outside `runtime/mem` references `Owner::` (checked), and no value is serialized, so the enum shift is inert.

**Step 4 (5b377a9dfb) - the tests + the CMake wiring.**

- `runtime/mem/tests/giveway_order_test.cpp` - pins MEM-7's nine steps (D-002: "a test pins the order"; MEM-7: "The order is pinned by a test; changing it needs Ken"): the test carries **its own copy of the SPEC order** - rank, id, a characteristic phrase of the wording, written from ref/SPEC-saguaro.md MEM-7, not from the table - and compares it entry by entry with `config::kGiveWayOrder`, plus the ids' uniqueness and the broker's 1..7 range against the table's pause steps 8/9. 69 checks. (The generator's own pin, `tools/test_gen_tuning_table.py`, lives on the p2-tuning-gen branch and pins the table against the generator's data; this C++ pin is the plan's deliverable and survives a change of the generator.)
- `runtime/mem/tests/broker_test.cpp` - the Broker on fake evictables (the ledger_test pattern, no GPU): free bytes first; the table's order across ranks (rank 1 before 3 before 7 whatever the costs); cost breaking ties inside a rank only; no refusal outcome; MEM-5's exception (wait_vision when an in-flight loan holds what is missing, partly after rank 7 gives; a too-small loan is not the exception); a loan in flight not reclaimable (refused until `note_quiet` marks its phase; the wrong quiet point does not reclaim; reclaim calls the borrower's `Evictable::release` first with the loan's bytes and quiet point; invalid loans refused); `external_pressure` through the same table with `for_conv=none`; regrow's K/V-then-experts order (recorded) and nobody else; the give path carrying `Owner::ple` at rank 4 (Q17); `remove()`; the exact `mem.give{...}` line per give. 55 checks.
- `CMakeLists.txt` - both registered under `MAYA_BUILD_TESTS` beside `mem_ledger_test` (include dirs `runtime/mem/include` + the top `include/` for the generated table; `maya_warnings`).

## 2. Files

| File | State |
|---|---|
| `include/saguaro/config/tuning_table_generated.hpp` | new (brought in byte-for-byte from `70faf13921`; not edited - generated) |
| `runtime/mem/include/saguaro/mem/evictable.hpp` | new (step 1) |
| `runtime/mem/include/saguaro/mem/broker.hpp` | new (step 2) |
| `runtime/mem/include/saguaro/mem/types.hpp` | +`Owner::ple`, +`Owner::drafter` (step 3) |
| `runtime/mem/include/saguaro/mem/ledger.hpp` | owner_name + the two names (step 3) |
| `runtime/mem/tests/ledger_test.cpp` | +11 checks for the P3 owners (step 3) |
| `runtime/mem/tests/giveway_order_test.cpp` | new (step 4) |
| `runtime/mem/tests/broker_test.cpp` | new (step 4) |
| `CMakeLists.txt` | giveway_order_test + broker_test registered (step 4) |

`engines/`, `serve/`, `serve/qfn_engine.py`, `src/` and every build file except the test registration are untouched. `PLAN-p3-broker-lib.md` and `ref/` stay untracked (the shared exclude); `scratch/` is gitignored.

## 3. Tests run and their results (all CPU-only, one at a time)

| Test | Result |
|---|---|
| `giveway_order_test` via g++ -std=c++20 -Wall -Wextra | 69 checks OK |
| same under -fsanitize=address,undefined (-fno-sanitize-recover) | 69 checks OK |
| `broker_test` via g++ -std=c++20 -Wall -Wextra | 55 checks OK |
| same under -fsanitize=address,undefined (-fno-sanitize-recover) | 55 checks OK |
| `mem_ledger_test` via g++ -std=c++20 -Wall -Wextra -pthread | 130 checks OK (was 119; +11 for the P3 owners) |
| same under -fsanitize=address,undefined | 130 checks OK |
| same under -fsanitize=thread | 130 checks OK |
| cmake configure (MAYA_BUILD_TESTS=ON) + build of the three targets + `ctest -R ^<name>$` each | configured clean, built clean (maya_warnings), 1/1 passed each |
| scratch TUs (`scratch/p3-broker-lib/tu_evictable.cpp`, `tu_broker.cpp`): the headers included and exercised (the table reads 9 steps; grow/lend/reclaim/note_quiet/regrow driven) | clean, correct output |

Only the three modules the plan names were run. No GPU binary was built or run; no engine; no nvidia-smi.

## 4. Rules checked (the plan's list)

- **MEM-5** (context wins; the one named exception): `grow` gives through the table until covered - a request never waits or fails while evictables still hold releasable bytes (tested: the walk exhausts ranks 1..7 before anything else). The one exception is exactly implemented: `wait_vision` only when in-flight loans on the slot hold what is missing (tested full and partial); an active conversation's K/V needs no broker-side protection because it carries no table rank - only the table's steps are ever given through (structural, noted in grow's comment). The counted wait (`saguaro_wait_vision_total`, heartbeats) is the caller's - p3-grow-path / p3-vision-loan-engine count what grow reports.
- **MEM-7** (the give-way table): the broker reads `config::kGiveWayOrder` - the order is never retyped in this branch's code; ranks 1..7 in the table's order; cost breaks ties inside a rank only (tested both directions: a cheap high-rank evictable never preempts a dear low-rank one; inside a rank the cheapest goes first, registration order never deciding); ranks 8/9 are never given through; one structured log line per give `mem.give{from_owner, bytes, for_conv, rank}` (exact strings tested, including `for_conv=none` for foreign pressure). The order's pin is `giveway_order_test` (D-002). The rank 3/6 split by `recent_s` is the evictables' job (p3-evict-conversations reads `config::kRecentS`); the broker only walks the table.
- **MEM-12** (loans): `Loan` carries lender, borrower, bytes and the reclaim phase (ARCH 5.8's struct); `lend`/`reclaim`; reclaim happens at the lender's quiet point (`note_quiet` marks the phase) and the borrower's `Evictable::release` is called first (tested); "a loan in flight is not reclaimable" is enforced in the library, not left to caller discipline (tested, including the wrong-quiet-point case); reclaim is never refused at the phase.
- **MEM-9 API** (foreign pressure): `external_pressure(where, dev, want)` walks the same table - one mechanism (tested: same rank order, same log lines); it never refuses; the mortar policy ("give back everything evictable, pause conversations") is the pressure thread's (p3-foreign-pressure) - the broker provides the mechanism and the bytes-given count. `regrow()` offers memory back: K/V first, then experts (D-008), tested with the offer order recorded; other owners are not offered.
- **D-002** (fixed compiled table; "a test pins the order"; cost only breaks ties; one log line per give): the pin exists (`giveway_order_test`, its own copy of the SPEC order); the table is compiled and read, never retyped; D-002's "~60 s" window stays superseded by D-027 (`kRecentS` in the table, 120 s signed per DECISIONS-ken-p3 Q6).
- **D-008** (foreign pressure through the table; automatic regrow K/V first): both implemented and tested (see MEM-9 API above).
- **D-031** (the vision loan): between encodes there is no loan and rank 7 uses the room (the broker gives nothing when no loan exists - tested); at an encode the broker lends the bytes (`lend` with `reclaim = encode_end`); during the encode the loan is not reclaimable and a K/V growth that needs it waits (`wait_vision` - tested); an overrun is absorbed from the table in order - that absorption is `external_pressure` over the stored peak, p3-vision-loan-engine's call.
- **Q17** (the Owner set): `Owner::ple` and `Owner::drafter` added, named, charged, uncharged, and exercised on the give path (the rank-4 PLE evictable gives, the log line names `ple`).
- **Item 14** (libraries, `main()` only calls them): everything here is a header library under `runtime/mem` with CPU tests from the first commit; no engine, server or `main()` code changed; the callers land with p3-grow-path / p3-foreign-pressure / p3-vision-loan-engine.

## 5. GPU work left for the manager

**None owed.** This branch adds two header libraries, two generated-header imports and three CPU test registrations; no CUDA/HIP/Metal code was written, compiled or run, no engine or server file changed, no card was touched. CI runs the three ctest targets (`giveway_order_test`, `broker_test`, `mem_ledger_test`). For the record: the g++ runs above are plain CPU host compiles.

## 6. Open questions

1. **`note_quiet(point, where, dev)` is an API addition the plan's list does not name.** The plan requires "a loan in flight is not reclaimable", but the library cannot know quiet points passing on its own - ARCH 2.3's quiet points are per-device, per-stream-set events the engine observes. `note_quiet` is the signal (the engine calls it at the encode's end / the lender's quiet point); without it the rule is unenforceable. Flagging in case a different signal was intended (e.g. the engine simply not calling `reclaim` during an encode - the broker's `wait_vision` guard would still hold, but "not reclaimable" would be discipline, not enforcement).
2. **The free-bytes source is injected** (`FreeBytesFn`): p3-grow-path should wire the Ledger's view (per-slot capacity - backed - overheads, readable from `Ledger::table()`); the Ledger has no direct `free(where, dev)` accessor yet - if that job wants one, it is a small addition there.
3. **The tuning header's inertness pin (Q19)**: `tools/test_gen_tuning_table.py` is not on this branch (it lives on p2-tuning-gen and fails once anything outside the generator includes the header). This branch includes it on purpose (the plan: "the table is read from there"), so **the first merger updates the pin's allowlist to runtime/{mem,conv,sched} in a commit that says so** (Q19's own instruction). The generated header's "Nothing reads it yet" banner is stale from that merge on - it is a GENERATED file and was not hand-edited; the generator's data carries the note.
4. **`regrow()` offers the slots the broker has seen** (grow / external_pressure / lend record them). If the pressure thread wants regrow over a declared slot set instead, the API can grow a slot list; flagged for p3-foreign-pressure.
5. **`for_conv=none` is this branch's rendering** of "no conversation" in the give line (MEM-7 names the fields, not the token). If the log parsers or /metrics want a different token, it is a one-line change in `log_give`.
6. **Loans carry no telemetry here**: `saguaro_wait_vision_total` and the heartbeats are counted by the callers from `grow`'s `wait_vision` outcome (ARCH 5.4/5.8 put the counting on the wait path); the broker only reports the outcome and `loan_in_flight`.
7. **The Owner enum values shifted** (`ple`/`drafter` inserted before `other`): nothing outside `runtime/mem` references `Owner::` (checked) and no value is persisted or serialized, so the shift is inert - noted for the record only.