# REPORT-p3-step-overhead.md - 1.4 P3 item 7: tests/perf/step_overhead (PERF-9) over the P3 per-step calls

Plan: PLAN-p3-step-overhead.md. Base: int-p3b (90e6c05592). Branch: saguaro/q1-p3-step-overhead. CPU only:
no GPU, no CUDA/HIP toolkit, no engine, no nvidia-smi; everything built and run off gpu::fake
(maya::gpu::fake) and the three P3 A-libraries. Commits: step 1 94a4f006d3, step 2 71f0a2386f,
step 3 0ea3c250f8, this report below.

## What changed

**Step 1 (94a4f006d3) - the benchmark.** New `tests/perf/step_overhead.cpp`: a loop of 10,000 steps
(plus a 1,000-step warmup) at 1, 4 and 16 rows calling exactly what the P3 step adds per step, in
ARCH 2.2's order:

| Call | Library | Steady-state shape |
|---|---|---|
| claim/growth comparison per row | `saguaro::conv::ClaimBook::grow` (runtime/conv) | every call `kInside` (pos inside the claim, MEM-6); the broker is never consulted |
| broker's "anything queued" flag | `saguaro::mem::Broker::has_queued` (runtime/mem) | one integer compare; proven at setup with a lent-then-reclaimed loan |
| displacement check, nothing blocked | `saguaro::sched::deadlock_break` (runtime/sched) | all-running table, `table_exhausted=false` -> `nullopt` |
| pre-grow watermark compare per row | inline, ARCH 2.2's rule | `backed_hi - pos < 4096 cells` -> false; the back job itself is off the step (p3-mem-thread-pregrow) |
| event enqueue per row | `gf::event_record` (gpu::fake) | the token event (ARCH 2.4: <= 0.5 us per row) |

The model is NOT in the measured region (ARCH 2.4: "the budget excludes the drafter and the model");
the fake is configured `kernel_seconds = 0` so any stand-in kernel is zero-cost. The test reports the
median per step at every row count and FAILs at 2x the ARCH 2.4 budget.

One library addition the step needs: `Broker::has_queued()` + the `queued_` counter in
`runtime/mem/include/saguaro/mem/broker.hpp` (lend() increments on a successful loan, reclaim()
decrements on a successful reclaim). ARCH 2.2/2.3's "an idle boundary costs one flag check" had no
home yet; the flag is now the broker's, purely additive, no behaviour change.

**How the bar scales across CI hosts (the plan asks to say how).** The 50 us budget is mangonel's
(E5-2660 v2, AVX1). The test calibrates the host first: a 2^20-iteration dependent `imul`+`add`
chain - latency-bound (~4 cycles per iteration on any x86, so it measures the host's scalar latency,
not its throughput) - timed with the same clock, then divided by `kCalibReferenceUs = 1907 us`
(= 2^20 x 4 cycles / 2.2 GHz, the E5-2660 v2's base clock). `scale = measured / reference`, clamped
to [0.25x, 16x]; the fail bar is `2 x 50 us x scale`, applied at EVERY row count (50 us is the
16-row step's budget; fewer rows can only be faster, so a slow small-row median names a real
regression in the per-step fixed work). The reference is an ESTIMATE, not a mangonel measurement -
open question 1 below.

**Step 2 (71f0a2386f) - the steady-state guarantees asserted.** `runtime/mem/include/saguaro/mem/
ledger.hpp` gains `LedgerMutex`: under `-DSAGUARO_MEM_LEDGER_TEST_HOOKS=1` the Ledger's mutex is a
counting wrapper (relaxed-atomic lock counter, resettable); OFF by default `LedgerMutex` IS
`std::mutex` - production builds pay nothing (verified: a hook-off TU including ledger.hpp +
broker.hpp compiles clean under -Wall -Wextra -Werror). The test gains the `CountingBackend` (the
Ledger's injected backend, every alloc_device/alloc_host/register_host counted - the ledger_test
FakeBackend pattern), a counter-proof at setup (one `ledger.alloc()` moves both counters, then both
reset), and the two assertions across the warmup AND the measured loop: `LedgerMutex::locks() == 0`
and the backend's alloc/reg counts == 0 - PERF-9's "no ledger lock and no device sync in steady
state". The test refuses to build without the hook (#error), so the assertion can never silently
drop out. The broker's free-bytes source is the ledger's lock-free view (`ledger.backed`,
ARCH 2.1: `stat` reads the atomics) - wiring only; the step path never calls grow().

**Step 3 (0ea3c250f8) - the seats, Release only.** CMakeLists.txt registers `step_overhead` inside
the `MAYA_BUILD_TESTS` guard beside the gpu_fake_test block, under an additional
`if(CMAKE_BUILD_TYPE STREQUAL "Release")` (a timing bar means nothing under a debug build; verified
both ways: a Debug configure lists 0 step_overhead tests, the Release configure 1). The target links
maya_gpu_fake + maya_warnings, carries the four runtime includes and `-DSAGUARO_MEM_LEDGER_TEST_
HOOKS=1`, 300 s timeout. `.github/workflows/tests.yml`'s cpu-ctest job gains a named step "PERF-9
step overhead budget (Release-only seat, CPU only)" running `ctest -R ^step_overhead$` before the
full ctest run (the job configures `-DCMAKE_BUILD_TYPE=Release`, exactly the seat's condition; the
full run includes it too).

## Files

- `tests/perf/step_overhead.cpp` (new)
- `runtime/mem/include/saguaro/mem/broker.hpp` (has_queued + queued_)
- `runtime/mem/include/saguaro/mem/ledger.hpp` (LedgerMutex hook)
- `CMakeLists.txt` (the Release-only seat)
- `.github/workflows/tests.yml` (the named CI step)

## Tests run (the plan names ONLY step_overhead; run one at a time, CPU-only)

- `step_overhead`, fresh g++ build (-std=c++20 -O2 -DNDEBUG -Wall -Wextra -Werror, the hook define):
  rc 0, PASS. Five runs in this job (two single, then three consecutive):

  | run | calibration (us) | scale | bar (us) | rows=1 | rows=4 | rows=16 |
  |---|---|---|---|---|---|---|
  | 1 | 1655.0 | 0.868x | 86.8 | 0.081 | 0.140 | 0.314 |
  | 2 | 1652.9 | 0.867x | 86.7 | 0.052 | 0.101 | 0.316 |
  | 3 | 1666.6 | 0.874x | 87.4 | 0.051 | 0.132 | 0.422 |
  | 4 | 1718.8 | 0.901x | 90.1 | 0.084 | 0.171 | 0.496 |
  | 5 | 1656.6 | 0.869x | 86.9 | 0.052 | 0.101 | 0.315 |

  Medians in microseconds; every row count passes with ~200x margin at 16 rows. The 1-row median is
  near the floor of two `steady_clock` reads (~40-60 ns), disclosed as measurement overhead, not
  budget use.
- `ctest -R ^step_overhead$` through the new CMake seat (fresh configure with the cpu-ctest job's
  own flags, `-DCMAKE_BUILD_TYPE=Release -DMAYA_BUILD_TESTS=ON`): configure rc 0, target build
  rc 0, 1/1 passed (test #84).
- The Release-only property: Debug configure lists 0 step_overhead tests (rc 0), Release 1.
- The hook-off production path: a TU including ledger.hpp + broker.hpp without the define compiles
  clean (-Wall -Wextra -Werror, -fsyntax-only, rc 0).

No other test module was run - the plan says "Run ONLY: step_overhead". The two library headers
touched (broker.hpp, ledger.hpp) are purely additive; their own modules (broker_test,
mem_ledger_test, giveway_order_test) were NOT re-run per that constraint - listed for the manager
below as the cheap CPU re-runs this branch leaves owed.

## Rules checked (PERF-9)

SPEC PERF-9 (ref/SPEC-saguaro.md:221): "The runtime's own host work per decode step (commands,
boundary checks, admission, StepPolicy, growth checks, event enqueue) is at most 50 us on mangonel's
AVX1 Xeon at 16 rows with nothing queued, and at most 0.5 % of the step on every host class. It
takes no ledger lock and no device sync in steady state. ... A CI micro-benchmark on `saguaro-fake`
fails at 2x the budget; `/metrics` reports `saguaro_step_host_seconds` and
`saguaro_grow_stall_total`."

- "at most 50 us at 16 rows": measured (0.31-0.50 us on this host at scale ~0.87-0.90x; the bar is
  2x the budget, calibration-scaled - the test fails above it).
- "takes no ledger lock ... in steady state": asserted (the mutex hook's count is 0 across warmup +
  10,000 measured steps at every row count).
- "no device sync": the fake's streams/events are immediate by construction; the run enqueues one
  event per row and never waits on it (nothing is ever in flight - gpu::fake's contract).
- "A CI micro-benchmark on saguaro-fake fails at 2x the budget": delivered (the seat + the CI step,
  Release only).
- The 0.5 %-of-the-step half and the `/metrics` figures (`saguaro_step_host_seconds`,
  `saguaro_grow_stall_total`) are the engine's (p3-mem-thread-pregrow + OBS-3's /metrics rows), not
  this job's - this job is the CI bar only.
- ARCH 2.4's budget table: the per-row costs the table names (growth check, token events, pre-grow
  post) are exactly the per-row calls in the measured region; the fixed phases (drain, quiet-point
  check, admit, StepPolicy.decide) belong to the step loop's own wiring (p3-grow-path and after),
  not to the three A-libraries this job measures.

## GPU tests owed to the manager

None from this job: no GPU code, no engine, no nvidia-smi; the benchmark and both library hooks are
CPU-only by construction (gpu::fake IS the device). The cheap CPU re-runs this branch leaves owed
(its own library headers changed additively; the plan's Run-ONLY constraint kept them unrun):
`broker_test`, `mem_ledger_test`, `giveway_order_test` under the merged tree's ctest.

## Open questions

1. `kCalibReferenceUs = 1907 us` is an ESTIMATE (4 cycles per dependent iteration at the E5-2660
   v2's 2.2 GHz base). Re-anchor it with one calibration run on mangonel and commit the number;
   until then the bar's absolute position on CI hosts carries that estimate's error (the scale's
   shape - slower host, larger bar - stands regardless).
2. The same scaled bar is applied at every row count (the plan's 50 us is the 16-row figure). A
   per-row-count budget (fixed phases + per-row phases, ARCH 2.4's table split) would tighten the
   1/4-row checks; left out as the plan names one bar.
3. `queued_` never shrinks for a loan that is never reclaimed - the same shape as the existing
   `loans_`-never-erased nit from p3-broker-lib's review (f94b63ba99): the flag stays true and the
   map grows for the caller PRs to clean up. The flag's semantics ("a loan not reclaimed yet is
   queued work") are the honest ones; the cleanup is the broker's caller's job.
4. The 1-row median sits near the two `steady_clock` reads' floor (~40-60 ns); if a future job needs
   a trustworthy sub-100 ns figure it should time batches of steps, not single steps.