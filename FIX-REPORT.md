# FIX-REPORT - response to the third review of `saguaro/q1-p3-mem-thread-pregrow` (REVIEW-RESULT.md at `c4408f0722`)

This is the record the run brief asked for: every finding in REVIEW-RESULT.md (the re-review after the second fix
pass, committed at `c4408f0722`), and for each one **what I changed or why not**.

**What this run changed: no code, and why.** The review's verdict is FIX-FIRST on the single binding conformance
item (plan item 3's call sites, finding **F1**) - and the review itself declares that item unlandable by the coder
in this tree and reserves its disposition to the manager: "the disposition - land the rewiring where a toolkit
exists (now pure instantiation on top of the landed handler), or re-scope the plan text - is the **manager's**
single call, not new coder work. No further coder action is demanded or possible in this tree." The review has **no
nit-severity findings**: the prior passes' nits (N1/N2/N3) were closed or carried as INFO, and all five INFO
findings (I1-I5) carry the review's own "no action demanded" / "correctly not actioned" / "deliberately left" /
"observation only" dispositions, which I re-verified below and record per finding. Landing production rewiring
that cannot be compiled, let alone run, in a tree with no toolkit - the review's explicit warning ("landing
production rewiring that cannot be compiled, let alone run, unattended is not a change anyone can stand behind") -
would be a change no one can stand behind, so this run landed nothing blind. What it did instead: re-verified
every load-bearing claim of the review at this HEAD (evidence under each finding and in the verification
summary), ran the plan-named test module green (ctest 1/1; "85 checks passed" on 3 back-to-back direct runs, 0
failures), and carried the manager's worklist forward exactly (the section at the end).

The prior FIX-REPORT (the second fix pass's record) lives in git history at `461470e55a`; this file replaces it,
as each has replaced its predecessor. Commits this pass: this file only - a named-path add, never `git add -A`;
no Co-Authored-By / Claude-Session / Assisted-by lines. There are no code commits because no code changed; every
finding's disposition below is "not changed, and why".

---

## F1 (the FIX-FIRST driver) - plan item 3's call sites: NOT changed; the review reserves the disposition to the manager

**The finding.** "plan item 3 - 'HostArena's `ensure_ahead()` and the VMM maps of growth move onto this thread' -
is still not landed at the call sites ... the coder has exhausted this worktree ... the remaining gap -
instantiating it and moving `generate.cpp:18931-18932` - cannot be compiled, let alone run, in a tree with no
toolkit ... and `layer.cpp:1317`'s PREFIX shape must not move at all."

**What I changed: nothing - and why not.** The handler half of item 3 already landed in the second fix pass
(`59c914aa71`, `PregrowWiring` in `runtime/mem/include/saguaro/mem/pregrow_wiring.hpp`: both safe arena-ensure
shapes run `HostArena::ensure_ahead` on the worker's thread, the PREFIX `grain == 0` shape is REFUSED by the
handler, back/unback/remap run the engine's injected VMM hook; pinned by 22 checks, 85 total, mutation-checked by
the review independently). The remaining gap is engine instantiation plus the two call sites, and every piece of
evidence that makes it unlandable here was re-verified at this HEAD by this run:

1. **The call sites are unchanged and still inline.** `generate.cpp:18931-18932` - the loop and the inline
   `strata::core::session_host_arena_ensure(...)` in slot_admit_fit's tail (the comment at :18929 already saying
   p3-mem-thread-pregrow moves it); `layer.cpp:1317` - `qsa_host_arena_ensure`'s definition, the PREFIX shape that
   cycles a standing registration under the pool gate and must stay on the caller's thread. Both files have a
   0-line diff across the whole range (`git diff --numstat 5520717704..HEAD`: neither appears).
2. **No toolkit.** `which` finds only `g++`, `cmake`, `ninja` - no `nvcc`, no `hipcc`, no `clang++`.
3. **The engine target is not built CPU-only.** `maya` (`add_executable(maya src/program/generate.cpp)`,
   CMakeLists.txt:1045) sits inside `if(MAYA_ENABLE_CUDA OR MAYA_ENABLE_HIP)` (CMakeLists.txt:739); the existing
   `scratch/build` (all three backends OFF per CMakeCache) has **0** `generate.cpp` entries in its
   `compile_commands.json`.
4. **The gpu::fake stub is incomplete for `generate.cpp` by design** (the base FIX-REPORT F1 counted 81 stub-gap
   errors under `-fsyntax-only`), so even a syntax check of the call-site region is not a verification anyone can
   stand behind unattended.
5. **Nothing in the engine instantiates the handler.** Whole-tree grep: `pregrow_wiring.hpp` / `PregrowWiring`
   appear only in the header itself and `mem_worker_test.cpp` (lines 26, 32, 426, 456, 521); `mem_worker.hpp` is
   included by `pregrow_wiring.hpp`, the test, `grow_path.hpp` and `host_arena.hpp` (the last two comment-only /
   glue, no engine TU); `grow_path.hpp` is included by `grow_path_test.cpp` only. Feature-OFF is byte-identical
   and stays so.
6. **The precedent and the disposition are the manager's.** The base FIX-REPORT (`5520717704`, F1) deferred the
   identical rewiring at the identical call sites, and this review cites that record approvingly. The review's
   two routes - (a) land where a toolkit exists (now pure instantiation on the landed, pinned, mutation-checked
   handler), (b) re-scope the plan text - are both the manager's single call; this run lands neither the blind
   wiring nor a unilateral plan re-scope.

**The finisher's concrete remainder** (route (a), carried from the prior record and the review's GPU list):
instantiate one `PregrowWiring` in the engine (main()/session state) with the engine's `host_arena()` and its VMM
map hook; attach the gate where the worker is built (`GrowPath::pregrow().set_worker(&worker)`); at
`generate.cpp:18931-18932` post the safe-shape arena-ensure jobs instead of the inline `session_host_arena_ensure`,
keeping the wait path for refusals; keep `layer.cpp:1317`'s PREFIX shape on the caller's thread under the pool
gate; bracket the steps with `StepHostClock` and emit its `info_facts` (SPEC names, `e2f3cf8b5c`) on the INFO line
at the step boundary; then the toolkit build and the GPU list below.

---

## I1 (carried INFO-2/N3) - non-atomic gate/clock counters: NOT actioned - as the review states

**The finding.** "the gate/clock counters are plain non-atomic fields, safe under the documented
single-serve-loop-thread use; correctly not actioned (atomics would tax the PERF-9 hot path)."

**What I changed: nothing.** The review demands no action and states the code is right as designed: an atomic RMW
on the per-row hot path PERF-9 budgets (<= 0.2 us/row) would guard a race the single-serve-loop design excludes.
`PregrowWiring` adds no counters of its own (it exposes `MemWorker`'s already-locked ones), so it changes nothing
here either.

---

## I2 (carried INFO-3) - `grow_path.hpp` still unwired into `generate.cpp`: NOT actioned - inherited, item 3's wiring class

**The finding.** "inherited base state, accepted ... item 3's wiring class, not a new deferral."

**What I changed: nothing.** Same class and same disposition as F1: wiring the glue into the engine is
instantiation-and-call-site work that needs the toolkit build (evidence above). Recorded in the finisher's
remainder and the manager's list, not landed blind.

---

## I3 - the stale engine comments: NOT changed - deliberately left, all six locations re-verified present

**The finding.** "the stale engine comments (layer.cpp:825/:1309, generate.cpp:18929, layer.hpp:474/:488,
session.hpp:148) promise what the call sites do not yet do; deliberately left with the recorded rationale (editing
them without moving the calls would make them wrong in the other direction). They become true exactly when the
manager lands the rewiring - keep them in the finisher's checklist."

**What I changed: nothing.** The rationale stands and this run re-verified every location at this HEAD:
`layer.cpp:825` and `:1309`, `generate.cpp:18929`, `engines/qfn/include/strata/core/layer.hpp:474` and `:488`,
`engines/qfn/include/strata/core/session.hpp:148` - all still saying "p3-mem-thread-pregrow moves it/the ensure to
the mem thread". Editing them without moving the calls would make them wrong in the other direction. They are kept
on the finisher's checklist below (they become true exactly when the rewiring lands).

---

## I4 - `MemWorker::stop()` called from inside a handler would join its own thread: NOT changed - observation only, carried as the finisher's note

**The finding.** "No caller in the tree or plan does this (shutdown is the serve loop's), and no past review
flagged it; noted only so the finisher's wiring does not invent such a path."

**What I changed: nothing.** Re-verified: `stop()` (mem_worker.hpp:223-231) sets `stopping_`, notifies, and joins
`thread_`; a call from inside the handler (which runs ON `thread_`, mem_worker.hpp:274-275) would be a self-join
(`std::system_error`). No caller in the tree does it - `PregrowWiring`'s dtor stops the worker from the owner
thread (pregrow_wiring.hpp:72), the test stops it from the caller's thread, and the plan's shutdown is the serve
loop's. A behavior guard would add a branch to a verified-correct shutdown path the review demands no action on;
the observation is instead carried into the finisher's checklist below, which is exactly what the review says the
note is for.

---

## I5 - the literal Prometheus text-format rows: NOT changed - owed only if the Monitor ever wants them; no consumer in this tree

**The finding.** "the literal Prometheus text-format rows for the two metric families remain owed only if the
Monitor ever wants them as such; no consumer in this tree reads these keys today, and the `/metrics` contract is
met by name through the INFO-facts channel."

**What I changed: nothing.** Re-verified the channel this run: `StepHostClock::info_facts` (mem_worker.hpp:436-452)
emits `saguaro_step_host_seconds_<class>` / `saguaro_grow_stall_total`, `serve/server.py:1886-1891` splits INFO
lines on whitespace and partitions on the first `=` (silent skip, `int(v)` digits path), and `serve/server.py:7026`
spreads the info keys into `/metrics` verbatim - so the contract is met by name with no server change. Adding
literal text-format rows would mean inventing a format no consumer in this tree reads; that stays with the Monitor
if it ever asks.

---

## `step_overhead` (the plan's Run-ONLY second entry): not runnable on this branch - re-verified, the manager's fold

`tests/perf/` does not exist here (re-verified at this HEAD: `ls tests/perf` -> No such file or directory). It
lives on branch `saguaro/q1-p3-step-overhead` (`0ea3c250f8`), folded by int-p3c. Plan/tree mismatch for the
manager, not a coder omission. Not run here; the PERF-9 <= 0.2 us/row budget check is owed after the fold.

---

## Verification summary (CPU only, one at a time)

* **`mem_worker_test`** - the plan-named module (item 4) and the only module run. Build at HEAD was current
  (`cmake --build scratch/build --target mem_worker_test`: "Built target mem_worker_test", no recompile needed).
  `ctest --test-dir scratch/build -R "^mem_worker_test$" --output-on-failure`: **1/1 passed** (0.00 s,
  `scratch/fixrun_r4_ctest.txt`); then the binary run directly 3 times: "mem_worker_test: 85 checks passed" every
  time, rc 0 (`scratch/fixrun_r4_run1..3.txt`) - the threading assertions are not flaky.
* **`grow_path_test`** - **not run**, per the plan's Run-ONLY list (item 4 names `mem_worker_test` +
  `step_overhead` only); the review rebuilt it clean at this HEAD, and this pass changed no code, so its compile
  state is unchanged. Its first run stays in the manager's batch below.
* **The review's claims re-verified at this HEAD** (all above): the call sites inline and 0-line-diff
  (generate.cpp:18931-18932, layer.cpp:1317), no nvcc/hipcc/clang++, the `maya` target gating
  (CMakeLists.txt:739/:1045), 0 `generate.cpp` entries in `scratch/build/compile_commands.json`, all three
  backends OFF in CMakeCache, `PregrowWiring` referenced by the test only, `tests/perf` absent, the server-parser
  mirror (mem_worker.hpp:436-452 vs serve/server.py:1886-1891/:7026), the six stale comments (I3), `stop()`'s
  join shape (I4), and the test files' pure-addition diffs (numstat: grow_path_test.cpp 57/0, mem_worker_test.cpp
  533/0 - no existing test changed, weakened or turned to refusal).
* **No GPU**: no CUDA/HIP test binary, no engine started, no `nvidia-smi`. The GPU work is listed below.
* **`serve/qfn_engine.py` and `serve/server.py` untouched** (0-line diffs; the server parser was only READ). No
  hand-edit of any generated file; no generator run needed (the emission point is still unwired, so no engine
  behavior changed).
* **Feature-OFF preserved**: no engine TU includes `mem_worker.hpp` / `pregrow_wiring.hpp` / `grow_path.hpp`
  (whole-tree grep above); the engine's compiled path is unchanged; CMakeLists.txt adds only the `mem_worker_test`
  target (CMakeLists.txt:2346-2356).
* Stayed inside the worktree: relative paths only; `scratch/` (gitignored) for the run outputs - `git status`
  clean afterwards, no repo file touched. No `cd`/`cd ..`, no `git stash`, no `pkill -f`/`pgrep -f`. No sub-agents.
  No questions asked (the F1/I1-I5/step_overhead dispositions are decided and recorded above). Named-path adds
  only, never `git add -A`; no attribution lines.

## GPU / toolkit work owed to the manager (never run here - the cards serve other work)

1. **The disposition on F1** - the manager's single call: route (a) land the rewiring where a toolkit exists (the
   finisher inherits the landed, pinned, mutation-checked `PregrowWiring` handler - pure instantiation plus the
   call sites, per the remainder above), or route (b) re-scope the plan text to what a CPU-only branch can deliver.
2. **The engine's CUDA/HIP/Metal builds WITH item 3's call sites rewired**: instantiate one `PregrowWiring`
   (main()/session state) with the engine's `host_arena()` and its VMM map hook; attach the gate
   (`GrowPath::pregrow().set_worker(&worker)`); `generate.cpp:18931-18932` posts the safe-shape arena-ensure jobs
   instead of the inline `session_host_arena_ensure` (wait path kept for refusals); `layer.cpp:1317`'s PREFIX shape
   stays on the caller's thread under the pool gate; bracket the steps with `StepHostClock` and emit its
   `info_facts` (SPEC names, `e2f3cf8b5c`) on the INFO line at the step boundary. Then the toolkit build.
3. **A real-backend run of the worker**: a real VMM `back` map off the step (through `PregrowWiring`'s hook), a
   real `cudaHostRegister` (`HostArena::ensure_ahead`, both shapes) off the step, and the PREFIX-cycle shape
   staying on its thread.
4. **CB2 G3** (`tools/maya_bench.py` + `needle_bench.py`, real engine on real hosts): `grow_stall == 0` and
   `saguaro_step_host_seconds` per step class - the report correctly does not claim these.
5. **`tests/perf/step_overhead`** (the plan's Run-ONLY list's second entry): needs `saguaro/q1-p3-step-overhead`
   (`0ea3c250f8`) folded in first (int-p3c), then the PERF-9 <= 0.2 us/row budget and the 2x-budget CI failure
   line can be checked against this branch.
6. **`grow_path_test`'s first run** (never run on this branch, per the Run-ONLY list) and re-running the M1/N1
   pins plus the wiring pin with the finisher's wiring in place.
7. **The finisher's checklist from the review's INFO findings**: the six stale comments (I3: layer.cpp:825/:1309,
   generate.cpp:18929, layer.hpp:474/:488, session.hpp:148) become true exactly when the rewiring lands - keep
   them until then; and the wiring must never call `MemWorker::stop()` from inside a handler (I4: that would be a
   self-join, `std::system_error`).

## Run-brief conformance

CPU only - no GPU, no CUDA/HIP test binary, no engine started, no `nvidia-smi`; the GPU work is listed above.
Stayed inside the worktree (relative paths only; `scratch/` for the run outputs). Ran the plan's test module
(`mem_worker_test`) one at a time - the only module run; `grow_path_test` was not run, per the plan's Run-ONLY
list. Did not edit `serve/qfn_engine.py` (untouched) or hand-edit any generated file. No sub-agents. No questions
asked (every finding's disposition is decided and recorded here). No `cd`/`cd ..`, no `git stash`, no
`pkill -f`/`pgrep -f`. Committed with named paths only (never `git add -A`); no Co-Authored-By / Claude-Session /
Assisted-by lines.