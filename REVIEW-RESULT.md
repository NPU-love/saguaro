# REVIEW-RESULT.md - review of saguaro/q1-p3-step-overhead (PLAN/REPORT-p3-step-overhead.md)

VERDICT: MERGE-WITH-NITS

Reviewed `git diff 90e6c055921b4fa4e485f9c1a789ec3f406d2f1b..HEAD` (commits 94a4f006d3, 71f0a2386f,
0ea3c250f8, 9f2b91ed04) against PLAN-p3-step-overhead.md and REPORT-p3-step-overhead.md. CPU only:
rebuilt `tests/perf/step_overhead.cpp` fresh with the documented flags and ran it with
`CUDA_VISIBLE_DEVICES=` - build rc 0, run rc 0, PASS; medians 0.070 / 0.144 / 0.312 us at 1/4/16
rows against the 86.7 us scaled bar (calibration 1653.5 us, scale 0.867x) - matching the report's
five runs. No GPU, no engine, no nvidia-smi touched.

## Plan conformance

The plan names no PLAN-UPDATE or RCA as binding; its three numbered items plus its run/report
requirement are the full list.

| Item | What the plan requires | Status |
|---|---|---|
| 1 | `tests/perf/step_overhead.cpp` on gpu::fake, zero-cost kernels; 10,000 steps at 1/4/16 rows calling exactly the P3 per-step calls (claim/growth comparison per row, broker's anything-queued flag, displacement check with nothing blocked, pre-grow watermark compare, event enqueue); report the median per step; FAIL at 2x the ARCH 2.4 budget (50 us at 16 rows) with the bar scaled by a calibration loop, and say how | done (94a4f006d3) - all five calls present in the measured region in ARCH 2.2's order (tests/perf/step_overhead.cpp:299-335: `ClaimBook::grow`, `Broker::has_queued`, `deadlock_break`, the inline `backed_hi - pos < 4096` compare, `gf::event_record`); median reported per row count; FAIL at 2x50 us x scale (step_overhead.cpp:366-374); the scaling is said: a 2^20-iteration dependent imul+add latency chain timed on the host, divided by the estimated 1907 us mangonel figure, clamped [0.25x, 16x] (step_overhead.cpp:100-110, 85-90) |
| 2 | Assert no ledger mutex taken and no allocation in steady state, counted via the fake backend and a test hook on the Ledger mutex | done (71f0a2386f) - `LedgerMutex` counting hook (runtime/mem/include/saguaro/mem/ledger.hpp:38-62) + `CountingBackend` (step_overhead.cpp:117-169); a setup-time counter-proof that both counters move, then reset (step_overhead.cpp:249-265); both asserted zero across warmup AND the measured loop (step_overhead.cpp:345-355); the test `#error`s without the hook (step_overhead.cpp:35-37), so the assertion cannot silently drop |
| 3 | Register in CMake + CI as a Release-only test | done (0ea3c250f8) - CMakeLists.txt:2287-2305 inside `MAYA_BUILD_TESTS` under `if(CMAKE_BUILD_TYPE STREQUAL "Release")`, links maya_gpu_fake + maya_warnings, hook define, 300 s timeout; .github/workflows/tests.yml:150-155 named step `ctest -R ^step_overhead$` in the cpu-ctest job, which configures `-DCMAKE_BUILD_TYPE=Release` (tests.yml:143) - the seat's condition matches the job |
| run/report | Run ONLY step_overhead; REPORT-p3-step-overhead.md with "Rules checked" (PERF-9) and the measured medians | done (9f2b91ed04) - only step_overhead was run (its own module re-runs are blocked by the plan's Run-ONLY constraint and listed for the manager); the report carries PERF-9 clause by clause and the five runs' medians |

No required item is missing or deferred. No test was changed from "answered" to "refused/fails"; no
assertion was weakened - the additions are strictly additive (the `#error` guard, the counter-proof,
and both steady-state assertions are new).

Rules checked: PERF-9 (ref/SPEC-saguaro.md:221; ARCH 2.4 budget, ref/ARCH-saguaro.md:214-240)

## Correctness / brief checks

- **Feature OFF unchanged.** `LedgerMutex` is `using LedgerMutex = std::mutex` when
  `SAGUARO_MEM_LEDGER_TEST_HOOKS` is off (ledger.hpp:60-62) - the Ledger's `mutable LedgerMutex mu_`
  (ledger.hpp:558) is the same type as before; no production code path changes. The broker's
  `queued_` counter (broker.hpp:128, 158, 286) is maintained on lend/reclaim only, and `has_queued()`
  (broker.hpp:172) has no caller anywhere in the tree outside the new test - no behaviour change with
  the feature off.
- **Counters correct.** `lend()` increments `queued_` only after the validation early-return
  (broker.hpp:121-128); `reclaim()` decrements only after its early-return and on the success path
  (broker.hpp:149, 158) - no drift on failure paths. The `if (queued_ > 0)` guard makes the
  decrement un-underflowable.
- **Locks.** No nested acquire: the Ledger's lock_guard sites are unchanged and `backed()` - the only
  Ledger call the test's broker lambda makes - is lock-free (ledger.hpp:332-336); the Broker has no
  lock of its own (single-threaded contract, broker.hpp:13-14). The hook counts before
  `mu_.lock()`/`mu_.try_lock()`, so a hook-off build is untouched.
- **Threads / stdout.** The test is single-threaded; no interleaving possible.
- **Generated file.** `serve/qfn_engine.py` is not in the diff (nor any generated file) - the
  source+generator rule is not engaged.
- **Tests exercise the change.** Verified by rebuild + run (above): the hook define is mandatory
  (`#error`, step_overhead.cpp:35-37), the counter-proof at setup fails the run if the counters do
  not move, and my run's PASS covers the mutex/alloc assertions at every row count. The kInside
  arithmetic holds: prompt 65536 + 11,000 walked cells < the 98304-cell claim (step_overhead.cpp:66-73).
- **No paths outside the repo, no secrets** in the diff; the CI step reuses `$RUNNER_TEMP/build`
  like its neighbours.

## Findings (by severity)

None rise above nit.

1. **nit** - `LedgerMutex::try_lock` counts a *failed* try_lock as a lock
   (runtime/mem/include/saguaro/mem/ledger.hpp:44-47): the counter increments before the attempt.
   Harmless today (nothing calls `try_lock` on the Ledger), but a future test asserting
   `locks() == 0` after a try_lock attempt would see a false positive. Worth counting only on
   success if the hook ever grows a second consumer.
2. **nit** - `queued_` never shrinks for a loan that is never reclaimed, and `loans_` entries are
   never erased - the same pre-existing shape the report discloses (open question 3;
   runtime/mem/include/saguaro/mem/broker.hpp:127, 158). `has_queued()` stays true until the broker's
   caller cleans up; the semantics ("an un-reclaimed loan is queued work") are the honest ones.
3. **nit** - `kCalibReferenceUs = 1907.0` is an estimate, not a mangonel measurement
   (tests/perf/step_overhead.cpp:83-85). Disclosed as open question 1; until re-anchored, the bar's
   absolute position on CI hosts carries the estimate's error. The scale's *shape* stands regardless.
4. **nit** - the same scaled bar applies at every row count (step_overhead.cpp:370-374, 384); the
   plan names one bar (50 us at 16 rows), so this conforms, but the 1/4-row checks are looser than a
   per-row-count split of ARCH 2.4's table would be. Disclosed as open question 2.
5. **nit** - the failure paths of `run_rows` after event creation return without destroying the
   created events (tests/perf/step_overhead.cpp:236-243, 254-263); the process exits on FAIL anyway,
   so CI impact is nil - cosmetic only.
6. **nit** - the 1-row median sits near the two `steady_clock` reads' floor (~40-60 ns); disclosed
   in the report (open question 4). Not a budget use, just measurement overhead.

## GPU tests owed to the manager

None from this job - the benchmark and both library hooks are CPU-only by construction (gpu::fake is
the device; no engine, no nvidia-smi). The cheap CPU re-runs the report itself lists as owed under
the plan's Run-ONLY constraint: `broker_test`, `mem_ledger_test`, `giveway_order_test` (the two
touched headers' own modules).