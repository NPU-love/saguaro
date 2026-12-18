# REPORT - p3-mem-thread-pregrow (1.4 P3 item 7)

A `mem` worker thread that backs growth ahead of need, off the decode step.
Plan: `PLAN-p3-mem-thread-pregrow.md`. Base: `5520717704` (p3-grow-path review fixes).
Branch: `saguaro/q1-p3-mem-thread-pregrow`. **CPU only** - no CUDA/HIP test binaries, no engine,
no `nvidia-smi`.

All four steps are done and committed. `mem_worker_test` passes under ctest.
Two items the plan assumed are **not satisfiable in this worktree** and are listed under
Open questions / owed: `step_overhead` does not exist here, and the plan's step 3 call sites are
not wired into the engine (see below).

## What changed, per step

### Step 1 - `065fb58f4a` - the `mem` worker thread and the pre-grow gate

New header `runtime/mem/include/saguaro/mem/mem_worker.hpp` (header-only, `#pragma once`,
namespace `saguaro::mem`), matching the `runtime/mem` include-only style of its neighbours:

- `kPreGrowCells = 4096` - the plan's "if backed_hi - pos < 4096 cells".
- `JobKind { back, unback, remap, arena_ensure }` + `job_kind_name()`. **`Job` has no stream
  field at all**, which is the structural form of the plan's "never touches a stream the step is
  using": the worker has no way to name one.
- `Job { kind, conv, where, dev, node, cells, bytes, ptr, grain, seq }` and
  `Completion { kind, conv, ok, done, seq }`.
- `MemWorker` - one thread, one bounded queue. The serve loop is the only **poster**; the worker is
  the only **runner**; the serve loop is the only **drainer** of completions. `post()` never blocks:
  a full queue drops the job and counts it (`dropped()`), because the watermark re-posts at the next
  step, so nothing is lost but a redundant ask. The handler runs **outside** the queue mutex, so a
  long job never makes the step wait on `post()`. `stop()` **drains** before joining.
  Counters: `running / queued / depth / posted / done / dropped / pending_completions`.
- `GrowthCheck { kBacked, kPosted, kStall }` and `PregrowGate` - the plan's two per-row lines
  (ARCH 2.2): the step only **compares** `pos + window <= backed_hi`; when the watermark is crossed
  it posts a back job and returns `kPosted`. `grow_stall_total()` moves **only** when the step must
  actually wait.
- `StepClass { decode, prefill }` + `step_class_name()`, and `StepHostClock` with
  `begin / end / seconds / steps / mean_seconds` and `info_facts(const PregrowGate*)`, which emits
  `saguaro_step_host_seconds_decode`, `saguaro_step_host_seconds_prefill` and
  `saguaro_grow_stall_total` as INFO `k=v` facts (the SPEC metric names, PERF-9 - review fix INFO-1;
  at step 1's commit these were `step_host_decode_s` / `step_host_prefill_s` / `grow_stall_total`).

Verified with `g++ -std=c++20 -Wall -Wextra -Werror` (four defects found and fixed while writing:
a `done_`/`done` name collision, two unhandled enumerators in switches, an enum used as an array
bound, and an enum-vs-`size_t` comparison).

### Step 2 - `eef15d03ba` - the step's growth check runs through the gate

- `mem_worker.hpp`: `PregrowGate` now holds a `MemWorker*` with `set_worker()`. A **null** worker
  (the default) means compare-and-count only - nothing is posted - so the gate is usable, and
  testable, before any worker exists.
- `engines/qfn/src/program/grow_path.hpp` (p3-grow-path's glue, i.e. "the slot-fit region's growth
  check from p3-grow-path"): added `GrowPath::growth(conv, where, dev, pos, window, backed_hi)`
  delegating to `pregrow_.check(...)`, `pregrow()` accessors (const and non-const), and the member
  `saguaro::mem::PregrowGate pregrow_`.

Purely additive over the reviewed glue: the constructor, `admit()` and `grow()` and every existing
accessor are untouched. `engines/qfn/tests/core/grow_path_test.cpp` is unchanged and still
`-fsyntax-only` clean (rc 0); it was **not run**, because the plan's Run-ONLY list does not name it.

### Step 3 - `75216f7520` - the growth's memory work has a path onto the thread

- `mem_worker.hpp`: the two job builders `arena_ensure_chunk_job(node, backed_bytes, conv)` and
  `arena_ensure_range_job(ptr, bytes, grain, conv)`, plus a doc block on ARCH 2.3's quiet points
  recording **what may move** (`arena_ensure` = `HostArena::ensure_ahead`; `back` = the growth's VMM
  map) and **what must not**: the PREFIX shape, `grain == 0`, which cycles a standing registration
  and can move device aliases, so it needs the device quiet and the pool gate.
- `runtime/mem/include/saguaro/mem/host_arena.hpp`: two stale threading comments updated to name the
  worker and its job kinds.

**The engine call sites were not moved.** They are not compilable CPU-only in this tree, and moving
them is engine work this plan cannot verify here:
`engines/qfn/src/program/generate.cpp:18932` (`session_host_arena_ensure` in `slot_admit_fit`'s
tail) and `engines/qfn/src/core/layer.cpp:1317` (`qsa_host_arena_ensure`, whose PREFIX shape is the
one that must not move). Step 3 therefore delivers the **mechanism and the builders**, and the
rewiring is owed (below). Note also that `grow_path.hpp` itself is still unwired into `generate.cpp`
- p3-grow-path deferred that and review accepted it. (Since this step, the engine HALF of the
rewiring has landed - `PregrowWiring`, the handler that runs the arena's ensures and the growth's
VMM maps on the worker - see Post-review additions below; the call sites themselves remain owed.)

### Step 4 - `01dc426ebc` - the CPU test on gpu::fake

New `runtime/mem/tests/mem_worker_test.cpp` (285 lines, 50 checks), following the `host_arena_test`
pattern against `maya_gpu_fake` - no GPU, no CUDA. It covers exactly the plan's list plus the
builders:

- jobs run on the **worker's** thread, not the caller's;
- completions come back through `drain()`, and survive `stop()`;
- the watermark **posts instead of stalling**, and `grow_stall_total()` moves **only** when the step
  must actually wait: steady state (`pos=0, window=100, backed_hi=100000`) returns `kBacked`;
  `pos=99000` returns `kPosted` with `grow_stall_total() == 0`; `pos=99950` returns `kStall` and
  counts exactly once; a null-worker gate never posts;
- a **full queue drops and counts** rather than blocking the step;
- `stop()` drains all 200 posted jobs, and a stopped worker refuses new jobs;
- both arena-ensure shapes (chunk and range/pieces) run `HostArena::ensure_ahead` on the worker's
  thread, so the DMA registration is off the step path.

`CMakeLists.txt`: the `mem_worker_test` seat beside `host_arena_test`'s, linking
`maya_gpu_fake maya_warnings Threads::Threads`, `TIMEOUT 120`.

Three defects were found by the test itself and fixed: the full-queue block never posted the first
job (so the worker never entered its handler); the range job raced on the handler's counter, which
moves *before* the work, now waited on instead via `HostArena::adopted_registered`; and the handler
called the chunk overload for every `arena_ensure` job, ignoring the range job's `ptr`/`grain`.

### Post-review additions (the review fix pass)

Two commits after the four steps above, answering the re-review (`REVIEW-RESULT.md`):

- **INFO-1** (`e2f3cf8b5c`): `StepHostClock::info_facts` now emits the SPEC metric names
  (`saguaro_step_host_seconds_decode` / `saguaro_step_host_seconds_prefill` /
  `saguaro_grow_stall_total`) instead of `step_host_decode_s` / `step_host_prefill_s` /
  `grow_stall_total` - the `/metrics` contract (SPEC PERF-9) is met by NAME, not only by value.
  M1's pin updated with it; `mem_worker_test` still 63 checks, passed.
- **Item 3's engine half** (this commit): new
  `runtime/mem/include/saguaro/mem/pregrow_wiring.hpp` - `PregrowWiring`, the ONE handler the
  engine instantiates: a `MemWorker` whose handler dispatches on `JobKind`. The arena's two safe
  ensure shapes (chunk; range/PIECES) run `HostArena::ensure_ahead` on the worker's thread; the
  PREFIX shape (`grain == 0`) is REFUSED - it may never run on the worker; back/unback/remap run
  the engine's injected VMM hook (no hook: refused, not lost). Pinned by 22 new checks in
  `mem_worker_test` (85 total), mutation-checked (removing the PREFIX refusal fails the pin). The
  engine call sites (`generate.cpp:18932`, `layer.cpp:1317`) remain owed - the rewiring needs a
  real toolkit (open question 2).

## Files touched

| File | Change |
| --- | --- |
| `runtime/mem/include/saguaro/mem/mem_worker.hpp` | new, 460 lines (steps 1-3) |
| `runtime/mem/tests/mem_worker_test.cpp` | new, 285 lines (step 4) |
| `engines/qfn/src/program/grow_path.hpp` | +28 (step 2) |
| `runtime/mem/include/saguaro/mem/host_arena.hpp` | comments only (step 3) |
| `CMakeLists.txt` | +11, the test seat (step 4) |

793 insertions, 6 deletions across 5 files. `serve/` is **untouched** (see below).

## Tests run, and results

The plan says run ONLY the new CPU tests plus `step_overhead`. Run:

- `ctest --test-dir scratch/build -R "^mem_worker_test$"` - **1/1 passed** (0.01 s).
- The same binary 30 times back to back - **0 failures**, so the threading assertions are not
  flaky.
- `grow_path_test` and `host_arena_test` were **built** (not run) to confirm the files touched in
  steps 2-3 still compile. Both built clean.

Not run, and why: `step_overhead` **does not exist in this worktree** - `tests/perf/` is absent
here; it lives on branch `saguaro/q1-p3-step-overhead` (`0ea3c250f8`), folded by int-p3c. It cannot
be run against this branch without merging that branch in first.

## Rules checked

**PERF-9** (`ref/SPEC-saguaro.md:221`, hot-path budget; "Growth is backed ahead of need, off the
step", and "`/metrics` reports `saguaro_step_host_seconds` and `saguaro_grow_stall_total`"):

- *Backed ahead of need, off the step* - **met in mechanism.** The step's per-row work is a compare
  (`PregrowGate::check`), and the backing work is posted to the worker. The test proves the posted
  work - including `HostArena::ensure_ahead` in both shapes - runs on the worker's thread, so the
  DMA registration is off the step path.
- *Takes no ledger lock and no device sync in steady state* - **met by construction.** `Job` carries
  no stream, and `post()` takes only the queue mutex, never the ledger's.
- *At most 0.2 us per row* - **not measured here.** This is a CPU-only worktree with no engine; the
  budget is a CI micro-benchmark obligation and is owed to whoever runs it. The gate's own cost is a
  compare plus, on the rare crossing, one non-blocking `post()`.
- *`/metrics` reports both names* - **met by name** (review fix INFO-1): the INFO facts emit under
  the SPEC metric names and the server spreads them into `/metrics` verbatim. See below.

**OBS-3** (`ref/SPEC-saguaro.md:205`, `/metrics` coverage, incl. "step time and the step's host
overhead (PERF-9)"): `StepHostClock::info_facts()` emits `saguaro_step_host_seconds_decode`,
`saguaro_step_host_seconds_prefill` and `saguaro_grow_stall_total` as INFO `k=v` facts (the SPEC
metric names - review fix INFO-1). `serve/server.py:1886-1891` parses any `INFO k=v` into
`self.info`, and `serve/server.py:7026` spreads all info keys into the `/metrics` engine section -
so **the facts reach `/metrics` with no server change**, which is also what the plan asked for
("INFO facts -> /metrics; no Monitor change"). The `/metrics` contract is therefore met **by name**
(the keys are the SPEC's own), not only by value; no server test module is named by the plan, and
`serve/` was deliberately left untouched.

**CB2 G3** (`grow_stall` 0, step host seconds): **not measurable in this worktree.** G3 is
`tools/maya_bench.py` + `needle_bench.py` running the real engine on real hosts; this is a CPU-only
tree with no engine and no GPU. What can be stated:

- `grow_stall_total` starts at 0 and, per the test, moves **only** when the step must actually wait
  - it does not move on the ordinary watermark crossing, which is the behaviour G3's "grow_stall 0"
  target needs.
- Step host seconds are now *collectable* (`StepHostClock`, per step class), which is the
  prerequisite for the measurement, not the measurement.
- The `grow_stall == 0` and `step host seconds` numbers must be produced by the manager on a real
  host with the engine built. **This report does not claim them.**

## Open questions / owed

1. **`step_overhead` is absent from this branch.** The plan's Run-ONLY list names it, but
   `tests/perf/` does not exist here. Needs `saguaro/q1-p3-step-overhead` merged (int-p3c) before
   the PERF-9 budget can be checked against this branch.
2. **The engine call sites are not moved (step 3 is half-landed - the engine half of the handler
   has since landed, the call sites have not).** `PregrowWiring` (post-review additions below) is
   the engine's handler, CPU-pinned and ready to instantiate, but `generate.cpp:18932` and
   `layer.cpp:1317` still call their ensures inline. Moving them needs the engine built, which this
   CPU-only tree cannot do. Also stale: `layer.cpp:825`, `layer.cpp:1309`, `generate.cpp:18929`,
   `engines/qfn/include/strata/core/layer.hpp:474`, `:488`,
   `engines/qfn/include/strata/core/session.hpp:148` all still say
   "p3-mem-thread-pregrow moves it to the mem thread" - left as-is on purpose, since editing them
   without moving the calls would make the comments wrong in the other direction.
3. **`grow_path.hpp` is still unwired into `generate.cpp`** (inherited from p3-grow-path, accepted
   in its review), so step 2's gate is not yet on any live path.
4. ~~**Prometheus text rows** for `saguaro_step_host_seconds` / `saguaro_grow_stall_total` are
   owed~~ - **answered by review fix INFO-1**: the INFO facts now emit under the SPEC metric names
   (`saguaro_step_host_seconds_decode` / `saguaro_step_host_seconds_prefill` /
   `saguaro_grow_stall_total`), and the server spreads the info keys into `/metrics` verbatim, so
   the contract is met by name. What remains owed is only the literal Prometheus **text-format**
   rows if the Monitor ever wants them as such (no consumer reads these keys in this tree today).
5. **"Step class" is not defined anywhere in the repo** - there is no `StepShape` in this tree. It
   was defined here as `decode` / `prefill`, derived from ARCH 2.1's `mem` row. If the intended
   taxonomy is different (e.g. per-batch-shape, or prefill-vs-decode-vs-vision), `StepClass` needs
   renaming and `StepHostClock` re-cut. **This is the one design call in the plan that was made
   rather than derived** - please confirm.
6. **GPU-side tests are left to the manager**, per the CPU-only constraint: nothing here exercises a
   real CUDA/HIP backend, a real VMM map, or a real device.