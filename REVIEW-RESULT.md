VERDICT: FIX-FIRST

# REVIEW-RESULT p3-mem-thread-pregrow (re-review after the second fix pass) - a `mem` worker thread backs growth ahead of need, off the decode step

Scope: `git diff 5520717704b80c208e41882a11a2ca208be4ae9c..HEAD` on `saguaro/q1-p3-mem-thread-pregrow` -
10 files, +1823/-368: `runtime/mem/include/saguaro/mem/mem_worker.hpp` (new, 467 lines),
`runtime/mem/include/saguaro/mem/pregrow_wiring.hpp` (new, 135 lines),
`runtime/mem/tests/mem_worker_test.cpp` (new, 533 lines), `engines/qfn/src/program/grow_path.hpp` (+28),
`engines/qfn/tests/core/grow_path_test.cpp` (+57), `runtime/mem/include/saguaro/mem/host_arena.hpp`
(comments only), `CMakeLists.txt` (+11, the test seat), `REPORT-p3-mem-thread-pregrow.md`, `FIX-REPORT.md`,
and this `REVIEW-RESULT.md`. Against `PLAN-p3-mem-thread-pregrow.md`, `REPORT-p3-mem-thread-pregrow.md`,
`FIX-REPORT.md` and the two prior `REVIEW-RESULT.md` records (at `860b71ae8a` and `d2c5ac4394`, replaced
here; both live in git history). The plan names no PLAN-UPDATE / RCA as binding (verified: none on disk,
none in any branch's history - `git log --all -- "*PLAN-UPDATE*" "*AMENDMENT*"` is empty, the plan text
unamended). CPU-only review: no GPU, no engine, no `nvidia-smi`; the only test module run is the
plan-named `mem_worker_test`.

This is the third review of the branch: the first (`860b71ae8a`) was FIX-FIRST on item 3's deferral with
findings M1/N1/N2/N3; the fix pass landed M1/N1/N2 and recorded the rest (`872323269c`, `89500e8897`,
`1ee4fc014f`, `c7efba256a`); the second re-review (`d2c5ac4394`) was FIX-FIRST on the same single driver
(item 3), reserving the disposition to the manager. This pass answers that review with three commits:
INFO-1 (`e2f3cf8b5c` - the INFO facts now carry the SPEC metric names), item 3's engine half
(`59c914aa71` - `PregrowWiring`, the handler that runs the arena's ensures and the growth's VMM maps on
the worker thread, pinned by 22 new checks and mutation-checked), and the FIX-REPORT record (`461470e55a`).

**The verdict is FIX-FIRST on the binding conformance rule alone (VER-6, ref/SPEC-saguaro.md:293; brief,
Ken 12-15): plan item 3 - "HostArena's `ensure_ahead()` and the VMM maps of growth move onto this
thread" - is still not landed at the call sites.** The coder's FIX-REPORT says so in as many words ("the
two engine call sites ... are NOT moved"), and a required item deferred is FIX-FIRST whatever the reason
given. This is the second consecutive FIX-FIRST on this driver, and the review wants to be explicit about
what that now means: **the coder has exhausted this worktree.** The handler exists, compiles under
`maya_warnings`, is pinned and mutation-checked (independently re-verified here); the remaining gap -
instantiating it and moving `generate.cpp:18931-18932` - cannot be compiled, let alone run, in a tree
with no toolkit (evidence re-verified below), and `layer.cpp:1317`'s PREFIX shape must not move at all.
The disposition - land the rewiring where a toolkit exists (now pure instantiation on top of the landed
handler), or re-scope the plan text - is the **manager's** single call, not new coder work. No further
coder action is demanded or possible in this tree.

Everything else is closed and re-verified here: the mechanism is sound (locks, threads, stdout,
feature-OFF, generated file - all below), the fix pass's commits are sound (INFO-1's rename is exact and
the M1 pin follows it; the wiring's PREFIX refusal is enforced and pinned), and no existing test was
changed, weakened or turned to refusal anywhere in the diff (the test changes are pure additions:
numstat shows 0 deleted lines across both test files).

## Plan conformance

| # | Plan item | State |
| --- | --- | --- |
| 1 | `runtime/mem/include/saguaro/mem/mem_worker.hpp`: one thread, a job queue (back/unback/remap/arena ensure_ahead), completion posted back to the serve loop; never touches a stream the step is using | done (`065fb58f4a`). Re-verified: all four job kinds (mem_worker.hpp:63-68); `Job` carries no stream field at all (mem_worker.hpp:85-96) - the structural form of the rule; completions drained by the serve loop (mem_worker.hpp:210-219); one worker thread per instance, joined in `stop()`/dtor, which drains the queue before joining (mem_worker.hpp:221-231, :261-282) |
| 2 | In the step (the slot-fit region's growth check from p3-grow-path): per-row watermark post (<= 0.2 us), step only compares `pos + window <= backed_hi`; `saguaro_grow_stall_total` counted only on a real wait; export `saguaro_step_host_seconds` per step class (INFO facts -> /metrics; no Monitor change) | done at the glue layer (`eef15d03ba`), pinned (`872323269c`) and renamed to the SPEC metric names (`e2f3cf8b5c`): `PregrowGate::check` is exactly ARCH 2.2's two lines (mem_worker.hpp:330-349), `GrowPath::growth()` delegates to it (grow_path.hpp:155-159), `StepHostClock::info_facts` emits `saguaro_step_host_seconds_decode` / `saguaro_step_host_seconds_prefill` / `saguaro_grow_stall_total` (mem_worker.hpp:436-452), pinned against the server parser's exact shape (mem_worker_test.cpp:105-135 mirrors serve/server.py:1886-1891 - re-read token-for-token, exact; server.py:7026 spreads the info keys into `/metrics`, re-verified). Caveats carried: the slot-fit glue is itself still unwired into the engine (inherited base state, p3-grow-path's deferred wiring the manager accepted - item 3's wiring class, not a new deferral), so nothing posts or emits at runtime yet; the <= 0.2 us/row budget is `step_overhead`'s to measure after the fold |
| 3 | HostArena's `ensure_ahead()` and the VMM maps of growth move onto this thread | **missing - deferred by the coder (the FIX-FIRST driver, second consecutive).** Delivered this pass: `PregrowWiring` (`59c914aa71`, pregrow_wiring.hpp) - the ONE handler the engine instantiates: arena_ensure range/PIECES (`grain > 0`) -> `HostArena::ensure_ahead(ptr, bytes, grain)` on the worker's thread; arena_ensure chunk -> `ensure_ahead(node, bytes)` on the worker's thread; arena_ensure range with `grain == 0` (the PREFIX shape) -> REFUSED (`ok=false`, pregrow_wiring.hpp:103) - the ARCH 2.3 rule is now enforced by the handler, not only documented by the builders; back/unback/remap -> the engine's injected VMM hook on the worker's thread, refused-not-lost without one (pregrow_wiring.hpp:117-123). Pinned by 22 checks (mem_worker_test.cpp:425-529, 85 total) and mutation-checked - independently re-verified by this review below. Not delivered: the call sites - `engines/qfn/src/program/generate.cpp:18931-18932` (`session_host_arena_ensure` in slot_admit_fit's tail, re-read at this HEAD) and `engines/qfn/src/core/layer.cpp:1317` (`qsa_host_arena_ensure`, the PREFIX shape that must not move) still run their ensures inline, and nothing in the engine instantiates `PregrowWiring` (whole-tree grep: included by `mem_worker_test.cpp` only). The FIX-REPORT records the why-not and the concrete finisher remainder; the manager decides finish-vs-rescope (evidence below) |
| 4 | CPU tests on gpu::fake: jobs run off the caller's thread, stall counted only when the watermark is crossed, shutdown drains. Run ONLY those + `step_overhead` | done for the test itself (`01dc426ebc`, extended `872323269c`, `59c914aa71`): `mem_worker_test` covers the plan's list plus drop-on-full-queue, both arena shapes, the INFO-facts pin and the wiring pin (mem_worker_test.cpp:166-529). Re-verified by this review: `ctest -R "^mem_worker_test$"` 1/1 passed, "85 checks passed" on 10 back-to-back direct runs, 0 failures; the wiring's PREFIX-refusal pin mutation-checked by this review (below). The `step_overhead` run **cannot be satisfied on this branch**: `tests/perf/` does not exist here (re-verified) - the plan assumed `saguaro/q1-p3-step-overhead` (`0ea3c250f8`) folded in first; disclosed (report open question 1). Plan/tree mismatch for the manager, not a coder omission |
| - | REPORT with "Rules checked" (PERF-9, OBS-3) + CB2 G3 (grow_stall 0, step host seconds) | done (`7966756c9a`, amended `1ee4fc014f`, `e2f3cf8b5c`; FIX-REPORT `461470e55a`): the report carries both sections and correctly does not claim the G3 numbers (they need the real engine on real hosts) |

## The FIX-FIRST driver - item 3's call sites: evidence re-verified at this HEAD

- **The call sites are unchanged and still inline.** `generate.cpp:18931-18932`: the loop and the inline
  `strata::core::session_host_arena_ensure(...)` in slot_admit_fit's tail (the comment at :18929 already
  saying p3-mem-thread-pregrow moves it); `layer.cpp:1317`: `qsa_host_arena_ensure`'s definition - the
  PREFIX shape that cycles a standing registration under the pool gate with the device quiet and must
  stay on the caller's thread (the rule mem_worker.hpp:124-130 records and the builders and the handler
  both correctly refuse to post). 0-line diff on both files across the whole range (re-verified).
- **Nothing in the engine instantiates the handler.** Whole-tree grep (excluding scratch/ and .git/):
  `pregrow_wiring.hpp` / `PregrowWiring` appear only in the header itself and `mem_worker_test.cpp`.
  `mem_worker.hpp` is included by `pregrow_wiring.hpp`, the test and `grow_path.hpp`; `grow_path.hpp` is
  included by `grow_path_test.cpp` only. No engine TU references any of the new symbols - which is also
  exactly why feature-OFF is byte-identical (below).
- **The rewiring cannot be compiled in this worktree** (re-verified): `which` finds only `g++`, `cmake`,
  `ninja` - no `nvcc`, no `hipcc`, no `clang++`; the engine's binary target `maya`
  (`add_executable(maya src/program/generate.cpp)`, CMakeLists.txt:1045) sits inside
  `if(MAYA_ENABLE_CUDA OR MAYA_ENABLE_HIP)` (CMakeLists.txt:739), and the existing `scratch/build` (all
  three backends OFF per CMakeCache) has **0** `generate.cpp` entries in its `compile_commands.json`;
  the gpu::fake stub is incomplete for `generate.cpp` by design (the base FIX-REPORT F1 counted 81
  stub-gap errors under `-fsyntax-only`). Landing production rewiring that cannot be compiled, let alone
  run, unattended is not a change anyone can stand behind - the base FIX-REPORT F1's reasoning
  (`5520717704`, the identical rewiring at the identical two call sites, deferred there too and accepted
  in the base review), which this review cites approvingly.
- **The disposition is the manager's, unchanged from the prior review.** Route (a): land the rewiring
  where a toolkit exists - the fix pass shrank this to its mechanical remainder (the handler exists, is
  compiled and is pinned, so the finisher inherits a verified contract: instantiate one `PregrowWiring`
  beside the serve loop, attach the gate, post the safe shapes at `generate.cpp:18931-18932`, keep the
  PREFIX shape on the caller's thread, bracket the steps with `StepHostClock` and emit its facts under
  the SPEC names). Route (b): re-scope the plan text to what a CPU-only branch can deliver. Neither is
  coder work; the FIX-FIRST verdict is the conformance signal, not a demand for the impossible.

## What this review re-verified (CPU only, one at a time)

- **`mem_worker_test` - the plan-named module (item 4).** Built current at HEAD (binary newer than every
  source; `cmake --build` no-op), `ctest --test-dir scratch/build -R "^mem_worker_test$"` **1/1 passed**
  (0.01 s), then the binary run directly 10 times: "85 checks passed" every time, 0 failures - the
  threading assertions are not flaky. Outputs under `scratch/review_r3_run*.txt`.
- **The wiring's PREFIX-refusal pin, mutation-checked by this review** (the coder's mutation was
  self-reported; the prior review independently mutation-checked M1; this review does the same for
  `59c914aa71`): a scratch copy of `pregrow_wiring.hpp` with the `grain == 0` refusal line removed
  (`scratch/mut_r3/`, no repo file touched - `git status` clean afterwards), compiled with the mutated
  include path taking precedence, **FAILS at the pin** ("FAIL: wiring: the PREFIX shape (grain == 0) was
  REFUSED by the handler", rc 1); the control built with the same command line from the unmutated tree
  passes (85 checks, rc 0). The test really exercises the change.
- **`grow_path_test` rebuilt clean** (rc 0, `maya_warnings`) after the INFO-1 rename touched the
  header it includes. **Not run** - the plan's Run-ONLY list names `mem_worker_test` + `step_overhead`
  only, and `step_overhead` does not exist on this branch (`tests/perf/` absent, re-verified).
- **No test weakened, no refusal introduced.** `git diff --numstat` over the range: both test files are
  pure additions (57/0 and 533/0, zero deleted lines); every existing check in `grow_path_test.cpp` is
  untouched.
- **Locks: no nested acquire of a non-reentrant lock.** `MemWorker` has one mutex (`mu_`); the handler
  runs OUTSIDE it (mem_worker.hpp:274-275), so a long job never makes the step wait on `post()` and a
  handler that takes another lock (the wiring's `HostArena::ensure_ahead` takes the arena's own mutex)
  never nests with `mu_`; `post()` drops-and-counts on a full queue instead of blocking
  (mem_worker.hpp:193-206); `stop()` drains before joining (mem_worker.hpp:221-231, pinned by the
  200-job shutdown test); the gate/clock counters are non-atomic but the single-serve-loop use is
  documented (carried INFO-2, no action demanded - atomics would tax the PERF-9 per-row hot path).
  `PregrowWiring` adds no lock, no thread, no stream (a `Job` carries no stream - the structural rule
  holds through the handler); its dtor stops the worker before the captured arena/hook die (declared
  last, destroyed first - pregrow_wiring.hpp:128-132, correct).
- **Threads and stdout.** The worker prints nothing (`MemWorker`, `PregrowGate`, `StepHostClock`,
  `PregrowWiring` contain no I/O - `snprintf` into a local buffer only), so no stdout interleaving is
  possible from the worker; the test prints once, on the caller's thread, at the end.
- **Feature-OFF is byte-identical.** All changes are additive; `generate.cpp`, `layer.cpp`,
  `engines/qfn/include/strata/core/*` and `serve/` have 0-line diffs across the range; no engine TU
  includes `mem_worker.hpp` / `pregrow_wiring.hpp` / `grow_path.hpp` (whole-tree grep above);
  `CMakeLists.txt` adds only the `mem_worker_test` target (CMakeLists.txt:2346-2356); the engine's
  compiled path is unchanged.
- **Generated file: untouched.** `serve/qfn_engine.py` 0-line diff (no hand-edit, no generator run
  needed - the emission point is still unwired, so no engine behaviour changed); `serve/server.py`
  0-line diff (its parser was only READ; the INFO-facts mechanism was verified real at
  serve/server.py:1886-1891 and :7026).
- **No paths outside the repo, no secrets.** Regex scan of the full diff for `/data/`, `/home/`, `/tmp/`,
  `/opt/` and key-ish tokens: the only hits are the reports' own prose about this scan.
- **The report's factual claims spot-checked and exact**: the server parser mirror (token-for-token),
  the `maya` target gating (CMakeLists.txt:739/:1045), the 0-entry `compile_commands.json`, the call
  sites (generate.cpp:18931-18932, layer.cpp:1317), the stale comments it declines to edit
  (layer.cpp:825/:1309, generate.cpp:18929, layer.hpp:474/:488, session.hpp:148 - all re-read, all
  saying "p3-mem-thread-pregrow moves it to the mem thread", left as-is on the recorded rationale).

## Findings by severity

**FIX-FIRST (the single driver):**

- **F1 - plan item 3 is not landed at the call sites; deferred by the coder** (see the section above and
  the conformance table). Per VER-6 and the brief's binding rule, a required item missing or deferred is
  FIX-FIRST whatever the reason given; the reason here is honest, re-verified, and identical in class to
  the base's own accepted deferral. The coder owes nothing further in this tree; the manager decides
  finish-vs-rescope. This is the second consecutive FIX-FIRST on this driver - the manager's disposition
  is now the only thing standing between this branch and a merge verdict.

**INFO (no action demanded):**

- **I1 (carried INFO-2/N3)** - the gate/clock counters are plain non-atomic fields, safe under the
  documented single-serve-loop-thread use; correctly not actioned (atomics would tax the PERF-9 hot path).
- **I2 (carried INFO-3)** - `grow_path.hpp` is still unwired into `generate.cpp` (inherited base state,
  accepted); item 3's wiring class.
- **I3** - the stale engine comments (layer.cpp:825/:1309, generate.cpp:18929, layer.hpp:474/:488,
  session.hpp:148) promise what the call sites do not yet do; deliberately left with the recorded
  rationale (editing them without moving the calls would make them wrong in the other direction). They
  become true exactly when the manager lands the rewiring - keep them in the finisher's checklist.
- **I4 (observation only)** - `MemWorker::stop()` called from inside a handler would join its own thread
  (`std::system_error`). No caller in the tree or plan does this (shutdown is the serve loop's), and no
  past review flagged it; noted only so the finisher's wiring does not invent such a path.
- **I5 (carried)** - the literal Prometheus text-format rows for the two metric families remain owed
  only if the Monitor ever wants them as such; no consumer in this tree reads these keys today, and the
  `/metrics` contract is met by name through the INFO-facts channel (report open question 4, answered).

## GPU / toolkit work owed to the manager (never run here - the cards serve other work)

1. **The engine's CUDA/HIP/Metal builds WITH item 3's call sites rewired** (the finisher's remainder,
   FIX-REPORT): instantiate one `PregrowWiring` (main()/session state) with the engine's `host_arena()`
   and its VMM map hook; attach the gate (`GrowPath::pregrow().set_worker(&worker)`);
   `generate.cpp:18931-18932` posts the safe-shape arena-ensure jobs instead of the inline
   `session_host_arena_ensure` (wait path kept for refusals); `layer.cpp:1317`'s PREFIX shape stays on
   the caller's thread under the pool gate; bracket the steps with `StepHostClock` and emit its
   `info_facts` (SPEC names, `e2f3cf8b5c`) on the INFO line at the step boundary. Then the toolkit build.
2. **A real-backend run of the worker**: a real VMM `back` map off the step (through `PregrowWiring`'s
   hook), a real `cudaHostRegister` (`HostArena::ensure_ahead`, both shapes) off the step, and the
   PREFIX-cycle shape staying on its thread.
3. **CB2 G3** (`tools/maya_bench.py` + `needle_bench.py`, real engine on real hosts): `grow_stall == 0`
   and `saguaro_step_host_seconds` per step class - the report correctly does not claim these.
4. **`tests/perf/step_overhead`** (the plan's Run-ONLY list's second entry): needs
   `saguaro/q1-p3-step-overhead` (`0ea3c250f8`) folded in first (int-p3c), then the PERF-9 <= 0.2 us/row
   budget and the 2x-budget CI failure line can be checked against this branch.
5. **`grow_path_test`'s first run** (never run on this branch, per the Run-ONLY list) and re-running the
   M1/N1/wiring pins with the finisher's wiring in place.

## Review-process conformance

CPU only: no GPU, no CUDA/HIP test binary, no engine started, no `nvidia-smi`; the GPU work is listed
above. Stayed inside the worktree: relative paths only; `scratch/` (gitignored) for the build runs and
the mutation check - `git status` clean after, no repo file touched. Ran the plan's test module
(`mem_worker_test`) one at a time - the only module run; `grow_path_test` was rebuilt, not run, per the
Run-ONLY list. Did not edit `serve/qfn_engine.py` (untouched) or any code at all - this review wrote only
this `REVIEW-RESULT.md` (named-path commit; the prior records live in git history at `860b71ae8a` and
`d2c5ac4394`). No sub-agents. No `cd`/`cd ..`, no `git stash`, no `pkill -f`/`pgrep -f`. No attribution
lines.

Rules checked: PERF-9, OBS-3 (ref/SPEC-saguaro.md:221, :205); VER-6 (ref/SPEC-saguaro.md:293) for the
review's own conformance format; ARCH 2.1/2.2/2.3/2.4/5.6 (ref/ARCH-saguaro.md) as the plan's own refs.