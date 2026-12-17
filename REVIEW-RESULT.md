Verdict: MERGE-WITH-NITS

# REVIEW-RESULT.md - p3-displace-policy

Reviewed `git diff fc5c105a5ef3c95476cce584160f5b90bbf30caf..HEAD` (three commits: `b7a4373dfe`
the policy header, `2d6fafc005` the CPU test + CMake registration, `3aff045201` the report) against
PLAN-p3-displace-policy.md and REPORT-p3-displace-policy.md.  The branch is two new files under a
new `runtime/` home, one additive CMake test registration, and the report: 939 insertions, no
existing code path changed.

## Plan conformance

| # | PLAN item | Status |
|---|---|---|
| 1 | `runtime/sched/include/saguaro/sched/displace.hpp`, namespace `saguaro::sched` | done - `b7a4373dfe` (displace.hpp:28) |
| 1a | input: the active conversations (id, BASE rank, admitted_at, resumed_at, bytes held per device/host, growing and blocked flags), the grower, and whether the broker's table is exhausted | done - `b7a4373dfe` (ConvState displace.hpp:33-45, DisplaceInput displace.hpp:55-61; the list matches the plan's wording field for field) |
| 1b | `pick_victim()`: strictly LOWER base rank only; lowest rank first, then the most recently admitted; skip a conversation within `config::kResumeGraceS` of its resume; never equal or higher | done - `b7a4373dfe` (displace.hpp:81-97; lower-only :87, order :89-92 with a deterministic higher-id tie-break, grace :88 with the boundary at exactly `kResumeGraceS` = eligible, the grower never its own victim :86) |
| 1c | `deadlock_break()`: when EVERY grower is blocked, all share one rank and the table is exhausted, the most recently admitted grower of that rank pauses; returns `sched.deadlock_break{paused, paused_bytes, waiting, waiting_bytes}` | done - `b7a4373dfe` (displace.hpp:132-175; table-first :133, every-blocked :138, one rank :141-142, newest pauses :147-153, the event's four fields exactly as ARCH 5.4 names them :103-110).  The implementation adds a two-growers floor (:146) - a disclosed reading, observation O1 below |
| 1d | the effective (aged) rank is for ADMISSION only and is not an input here | done - `b7a4373dfe` (displace.hpp:14-16, 35-36; no aged field exists anywhere in the input shape) |
| 2 | tests `runtime/sched/tests/displace_test.cpp`: lower-rank-only, order, grace, equal ranks never displaced except by the break | done - `2d6fafc005` (displace_test.cpp:251-351 pick, 353-437 break, 439-452 P3's all-rank-5 shape pinned both ways) |
| 2a | termination property: repeated breaks on G=1, parallel=2 equal-rank growers always leave one that fits a lone-conversation-valid plan (ARCH 5.4 "why this terminates") | done - `2d6fafc005` (displace_test.cpp:459-478 unforced; the simulation asserts the iteration bound, every lone finisher's claim against the pool, break and resume order - displace_test.cpp:136-229) |
| 2b | the same with a FORCED shortfall | done - `2d6fafc005` (displace_test.cpp:479-500 the pinned "two equal-rank conversations growing into a FORCED config both finish", plus the repeated-break cases parallel=3/4 at :501-548) |
| 3 | Run ONLY: displace_test | done - the report's table (REPORT-p3-displace-policy.md:109-121) shows only that module run; this review re-ran only that module (below) |
| 4 | Don't: touch engines/, serve/ | done - the diff's four files are CMakeLists.txt, the report, and the two new `runtime/` files; `git diff --stat` over `serve/` and `engines/` is empty; `serve/qfn_engine.py` untouched (no generated file changed at all) |
| 5 | REPORT-p3-displace-policy.md with "Rules checked" (SCHED-5, SCHED-9, SCHED-9a, SCHED-10 bound, D-030, D-032) | done - `3aff045201` (REPORT-p3-displace-policy.md:123-157; all six rules named, each argued against the code) |

No plan item was left undone and none was deferred by the coder.  No test changed from answered to
refused and no assertion was weakened - the test file is new in full.

## Findings

### Nits (non-blocking)

- **N1 - `pick_victim` leaves `table_exhausted` to the caller.**  `DisplaceInput` carries the
  broker's table-exhaustion flag (runtime/sched/include/saguaro/sched/displace.hpp:58) and
  `deadlock_break` enforces it (displace.hpp:133), but `pick_victim` (displace.hpp:81-97) never
  reads it: called while the give-way table still has entries it would return a victim, against
  SCHED-9's "idle conversations go first ... THEN running conversations" and D-032's "only after
  the whole give-way table".  The contract is documented where the decisions live
  (displace.hpp:17-18) and the report discloses it (REPORT-p3-displace-policy.md:185-189, open
  question 4), and the plan's own spec of the pick does not include the check - so this is not a
  plan violation.  But the asymmetry inside one input struct is a sharp edge for p3-broker-lib:
  either add the one-line guard plus a test here, or make the report's wiring note a hard
  requirement of the p3-broker-lib plan.
- **N2 - the report's simulation narrative is slightly off.**  REPORT-p3-displace-policy.md:94
  says of the parallel=2 unforced run "both grow to 80, both block".  Traced (scratch copy of
  displace_test.cpp with a print in the blocked branch): at the break conv 1 holds 80 and conv 2
  holds 70 - the 10-cell round-robin (runtime/sched/tests/displace_test.cpp:138-146) gives the
  last free cells to the earliest-admitted grower first.  Both do block and every assertion holds;
  the prose is the only thing imprecise.

### Observations for the manager (coder-disclosed, reviewed and agreed - not code findings)

- **O1 - the break requires at least TWO blocked same-rank growers** (displace.hpp:118-122, 146;
  REPORT-p3-displace-policy.md:175-180).  A literal reading of SCHED-9a ("when EVERY growing
  conversation is blocked") includes a lone grower; the implementation refuses it.  I agree with
  the reading: pausing a lone grower frees nothing for anyone and ARCH 5.4's termination argument
  needs a lone conversation left RUNNING, and under the G=1 guarantee the lone-blocked state is
  unreachable anyway (claim <= pool, so free == 0 implies held == pool implies the claim is met -
  the conversation is done, not blocked).  The refusal is tested (displace_test.cpp:393-400).
- **O2 - the resume grace does not gate the break** (displace.hpp:129-131;
  REPORT-p3-displace-policy.md:169-174).  The plan writes the grace rule for `pick_victim` only
  and SCHED-9a names "the most recently admitted one of that rank" with no exception, so a
  just-resumed grower in an equal-rank deadlock still pauses.  If Ken reads D-032's anti-thrash as
  covering the break too, it is one condition plus a test; flagged, not a defect against the plan.
- **O3 - the tuning header's inertness pin does not scan `runtime/`** (REPORT-p3-displace-policy.md:192-198).
  Verified: tools/test_gen_tuning_table.py:222 walks only `src`, `engines`, `serve`, `tools`,
  `include`, so this branch's include of `tuning_table_generated.hpp` from `runtime/sched` does
  not trip the pin and no allowlist update was due here.  P3-BREAKDOWN Q19 assigns the allowlist
  update to p3-claims-lib - if that job extends the scan to `runtime/`, the allowlist must name
  `runtime/sched` or the first integration build fails on this branch's header.
- **O4 - the event's `waiting` naming** (displace.hpp:159-168; REPORT-p3-displace-policy.md:181-184)
  is the implementation's: the passed grower when it is not the one paused, else the
  earliest-admitted grower besides it.  Deterministic, tested (displace_test.cpp:418-428), and the
  spec names no rule for it.

## What this review ran (CPU-only; the plan's named module only, one at a time)

| command | result |
|---|---|
| `g++ -std=c++20 -Wall -Wextra -Werror -O1` build of `displace_test` + run | **60 checks passed** (matches the report) |
| `cmake -B scratch/review-p3/build -DMAYA_BUILD_TESTS=ON` (top-level project is `LANGUAGES CXX`; no CUDA anywhere) | exit 0 |
| `cmake --build scratch/review-p3/build --target displace_test` | exit 0, no warnings in the log |
| `ctest --test-dir scratch/review-p3/build -R ^displace_test$` | **1/1 passed** |
| four independent mutations in `scratch/review-p3/mut/` (equal ranks allowed as victims; the break pausing the earliest; the grace boundary flipped to `<=`; the lone-grower guard removed) | **all four caught** - the tests really exercise the change |
| traced copy of the parallel=2 simulation (N2 above) | conv 1 holds 80, conv 2 holds 70 at the break |

Also checked, all clean: nothing outside `runtime/sched` includes `displace.hpp` (the only
mention is the CMake comment at CMakeLists.txt:405-406), so with the feature OFF every existing
path is byte-identical and the CMake change is additive under `MAYA_BUILD_TESTS`; no threads, no
locks, no stdio in the library (the test prints one line at the end - no interleaving surface);
no paths outside the repo and no secrets in the diff; the generated tuning header and its
generator untouched; each commit touches exactly its own file set; `scratch/` holds all build
output and nothing tracked.

## GPU tests left to the manager

**None owed.**  The diff contains no GPU code, no engine, no CUDA/HIP source and no build change
beyond one CPU test target; the top-level CMake project enables CXX only.  `displace_test` is
pure host code over hand-built tables.  This review ran nothing card-side and no engine.

Rules checked: SCHED-5, SCHED-9, SCHED-9a, SCHED-10, LIFE-8, LIFE-9, MEM-7 steps (8)-(9) (SPEC-saguaro.md, at ref/SPEC-saguaro.md in this worktree); D-030, D-032 (DECISIONS.md); ARCH 5.4 (ARCH-saguaro.md).