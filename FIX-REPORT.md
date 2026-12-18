# FIX-REPORT - response to the fourth review of `saguaro/q1-p3-mem-thread-pregrow` (REVIEW-RESULT.md at `1ab8403031`)

This is the record the run brief asked for: every finding in REVIEW-RESULT.md (the fourth review - the record of
the third fix pass), and for each one **what I changed or why not**.

**What this run changed: no code, and why.** The review's verdict is FIX-FIRST on exactly one item (plan item 3's
call sites, finding **F1**), and the review itself declares that item unlandable by the coder in this tree and
reserves its disposition to the manager, in as many words: "the coder has exhausted this worktree, and no further
coder action is demanded or possible in it ... the disposition - route (a) land the rewiring where a toolkit exists
... or route (b) re-scope the plan text ... - is the **manager's** single call ... a fourth coder round on the same
tree would add nothing." The review has **no nit-severity findings**: all five INFO findings (I1-I5) carry the
review's own "no action demanded" / "correctly not actioned" / "deliberately left" / "observation only"
dispositions, which I re-verified below and record per finding. Every piece of evidence that makes F1 unlandable
here was re-verified at this HEAD by this run (no toolkit, `maya` gated behind a GPU backend, the call sites
unchanged, `PregrowWiring` included by the test only), and the plan-named test module ran green. Landing production
rewiring that cannot be compiled, let alone run, would be a blind landing the review cites approvingly deferred in
the base (`5520717704` F1) - so this run landed nothing blind. What it did instead: re-verified every load-bearing
claim, ran `mem_worker_test` green (ctest 1/1; "85 checks passed" direct, rc 0), and carried the manager's worklist
forward exactly (the GPU/toolkit section at the end).

The prior FIX-REPORT (the third fix pass's record) lives in git history at `f3c4fd3875`; this file replaces it, as
each has replaced its predecessor. Commits this pass: this file only - a named-path add, never `git add -A`; no
Co-Authored-By / Claude-Session / Assisted-by lines. There are no code commits because no code changed; every
finding's disposition below is "not changed, and why".

---

## F1 (the FIX-FIRST driver) - plan item 3's call sites: NOT changed; the review reserves the disposition to the manager

**The finding.** "plan item 3 - 'HostArena's `ensure_ahead()` and the VMM maps of growth move onto this thread' -
is still not landed at the call sites ... The coder owes nothing further in this tree - its `f3c4fd3875` record is
accurate in every claim this review checked - and the manager decides finish-vs-rescope."

**What I changed: nothing - and why not.** The handler half of item 3 is already landed and was mutation-checked
*independently by this review* (`59c914aa71`, `PregrowWiring` in `runtime/mem/include/saguaro/mem/pregrow_wiring.hpp`:
both safe arena-ensure shapes run `HostArena::ensure_ahead` on the worker's thread, the PREFIX `grain == 0` shape is
REFUSED by the handler - the ARCH 2.3 rule enforced, not only documented - back/unback/remap run the engine's
injected VMM hook or are refused-not-lost; pinned by 22 checks, 85 total). The remaining gap is engine
instantiation plus the two call sites, and every piece of evidence that makes it unlandable here was re-verified at
this HEAD by this run, not carried:

- **The call sites are unchanged and still inline** (re-read at this HEAD): `engines/qfn/src/program/generate.cpp:18931-18932`
  - the inline `strata::core::session_host_arena_ensure(...)` in slot_admit_fit's tail (the comment at :18929
    already saying p3-mem-thread-pregrow moves it); `engines/qfn/src/core/layer.cpp:1317` - `qsa_host_arena_ensure`'s
    definition, the PREFIX shape that cycles a standing registration under the pool gate with the device quiet and
    **must stay on the caller's thread** (the rule mem_worker.hpp:124-130 records; the builders and the handler both
    correctly refuse to post it). Neither file has a 0-line diff across the whole range.
- **Nothing in the engine instantiates the handler** (whole-tree grep re-run, excluding scratch/): `pregrow_wiring.hpp`
  / `PregrowWiring` appear only in the header itself and `mem_worker_test.cpp` (:32, :426, :456, :521). No engine TU
  references any of the new symbols - which is also exactly why feature-OFF is byte-identical.
- **The rewiring cannot be compiled in this worktree** (all re-verified at this HEAD): `which` finds only `g++`,
  `cmake`, `ninja` - no `nvcc`, no `hipcc`, no `clang++`; `add_executable(maya src/program/generate.cpp)` sits
  inside `if(MAYA_ENABLE_CUDA OR MAYA_ENABLE_HIP)` (re-checked by scanning CMakeLists.txt's if/endif structure -
  the only target that compiles `generate.cpp`); `scratch/build`'s CMakeCache has all three backends OFF
  (`MAYA_ENABLE_CUDA/HIP/METAL:BOOL=OFF`) and **0** `generate.cpp` entries in its `compile_commands.json`; the
  gpu::fake stub is incomplete for `generate.cpp` by design (the base FIX-REPORT F1 counted 81 stub-gap errors
  under `-fsyntax-only`).
- **The review itself forecloses coder action on this driver.** It states the deferral's reason is "honest,
  re-verified at this HEAD, and identical in class to the base's own accepted deferral" (the base FIX-REPORT
  `5520717704` deferred the identical rewiring at the identical two call sites, and the base review accepted it,
  cited "approvingly" here), that "the coder has exhausted this worktree", and that "a fourth coder round on the
  same tree would add nothing". VER-6 (ref/SPEC-saguaro.md:293) forbids landing what cannot be verified: landing
  production rewiring that cannot compile here, unattended, is not a change anyone can stand behind - the review's
  own words from the third round, re-affirmed here.

So the disposition is what the review says it is: the **manager's** single call - route (a) land the rewiring where
a toolkit exists (the finisher inherits a verified contract: instantiate one `PregrowWiring` beside the serve loop
with the engine's `host_arena()` and its VMM hook, attach the gate (`GrowPath::pregrow().set_worker(&worker)`),
post the safe shapes at `generate.cpp:18931-18932` instead of the inline ensure (wait path kept for refusals),
keep the PREFIX shape on the caller's thread under the pool gate, bracket the steps with `StepHostClock` and emit
its facts under the SPEC names - `e2f3cf8b5c`), then the toolkit build; or route (b) re-scope the plan text to what
a CPU-only branch can deliver. Neither is coder work in this tree.

## I1 (carried) - non-atomic gate/clock counters: NOT changed; the review says so itself

**The finding.** The counters are plain non-atomic fields (mem_worker.hpp:362-368, :460-464), safe under the
documented single-serve-loop-thread use (mem_worker.hpp:396); "correctly not actioned - atomics would tax the
PERF-9 per-row hot path."

**What I changed: nothing.** The review demands no action and gives the reason (the <= 0.2 us/row budget is the
hot path's); making them atomic would trade a measured budget for a hazard no caller in the tree or plan creates.
The single-serve-loop use is documented at the declaration.

## I2 (carried) - `grow_path.hpp` unwired into `generate.cpp`: NOT changed; inherited base state, same unlandability class as F1

**The finding.** `grow_path.hpp` is still included by its test only; "inherited base state, item 3's wiring class,
not a new deferral."

**What I changed: nothing.** Wiring the glue into the engine is the same rewiring class as F1 - it lives in
`generate.cpp`, which cannot compile here (evidence above) - and the review classifies it as inherited, not a new
deferral. It folds into route (a)'s finisher work with F1.

## I3 - the six stale engine comments: NOT changed; the review's recorded rationale stands

**The finding.** layer.cpp:825/:1309, generate.cpp:18929, engines/qfn/include/strata/core/layer.hpp:474/:488,
engines/qfn/include/strata/core/session.hpp:148 promise what the call sites do not yet do; "deliberately left with
the recorded rationale (editing them without moving the calls would make them wrong in the other direction)."

**What I changed: nothing.** The review's rationale is correct and this run re-affirms it: the comments become true
exactly when the finisher lands the rewiring, and editing them now would invert the error. Kept on the finisher's
checklist (review's GPU/toolkit item 7).

## I4 (observation only) - `MemWorker::stop()` from inside a handler would self-join: NOT changed; no caller exists

**The finding.** `stop()` called from a handler would join its own thread (`std::system_error`); "No caller in the
tree or plan does this ... Noted only so the finisher's wiring does not invent such a path."

**What I changed: nothing.** Observation only; no caller exists in the tree or the plan, and the review demands no
code change. Recorded on the finisher's checklist (review's GPU/toolkit item 7): the wiring must never call
`MemWorker::stop()` from inside a handler.

## I5 (carried) - literal Prometheus text-format rows: NOT changed; no consumer in this tree

**The finding.** "the literal Prometheus text-format rows for the two metric families remain owed only if the
Monitor ever wants them as such; no consumer in this tree reads these keys today, and the `/metrics` contract is met
by name through the INFO-facts channel."

**What I changed: nothing.** The contract is met (serve/server.py:7026 spreads the info keys into the `/metrics`
engine section - re-verified in the prior pass, 0-line diff on serve/ across the range); adding rows no consumer
reads would be unrequested surface change.

---

## Verification this pass (CPU only, one at a time)

- **`mem_worker_test` - the plan-named module (item 4), the only module run.** Build current at HEAD
  (`cmake --build scratch/build --target mem_worker_test`, no-op rebuild), `ctest --test-dir scratch/build -R
  "^mem_worker_test$" --output-on-failure` **1/1 passed** (0.01 s, `scratch/fixrun_r6_ctest.txt`), then the binary
  run directly: "mem_worker_test: 85 checks passed", rc 0 (`scratch/fixrun_r6_run1.txt`). `git status` clean after
  - scratch/ only, no repo file touched.
- **`step_overhead` - still unsatisfiable on this branch**: `tests/perf/` does not exist (re-verified: `ls` fails);
  the plan assumed `saguaro/q1-p3-step-overhead` (`0ea3c250f8`) folded in first (int-p3c). Plan/tree mismatch,
  disclosed, carried forward (review's GPU/toolkit item 5).
- **`grow_path_test` - NOT run**, per the plan's Run-ONLY list (`mem_worker_test` + `step_overhead` only); the
  review rebuilt it clean at this HEAD (maya_warnings, rc 0) and its first run is owed to the manager (item 6).
- **No GPU, no engine, no `nvidia-smi`, no CUDA/HIP test binary** - the cards serve other work; all GPU/toolkit
  work is listed for the manager below. Relative paths only; stayed inside the worktree; no sub-agents; no
  `cd`/`cd ..`, no `git stash`, no `pkill -f`/`pgrep -f`; `serve/qfn_engine.py` untouched (0-line diff; no hand
  edit, no generator run needed - the emission point is still unwired).

## GPU / toolkit work owed to the manager (never run here - the cards serve other work)

1. **The disposition on F1** - the manager's single call: route (a) land the rewiring where a toolkit exists (the
   finisher inherits the landed, pinned, mutation-checked `PregrowWiring` handler - pure instantiation plus the two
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
5. **`tests/perf/step_overhead`** (the plan's Run-ONLY list's second entry): needs
   `saguaro/q1-p3-step-overhead` (`0ea3c250f8`) folded in first (int-p3c), then the PERF-9 <= 0.2 us/row budget
   and the 2x-budget CI failure line can be checked against this branch.
6. **`grow_path_test`'s first run** (never run on this branch, per the Run-ONLY list) and re-running the M1/N1/
   wiring pins with the finisher's wiring in place.
7. **The finisher's checklist from the INFO findings**: the six stale comments (I3) become true exactly when the
   rewiring lands - keep them until then; and the wiring must never call `MemWorker::stop()` from inside a handler
   (I4: that would be a self-join).

Rules checked: PERF-9, OBS-3 (ref/SPEC-saguaro.md:221, :205); VER-6 (ref/SPEC-saguaro.md:293) for this report's
own conformance format; ARCH 2.1/2.2/2.3/2.4/5.5/5.6.