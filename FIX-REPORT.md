# FIX-REPORT - response to REVIEW-RESULT.md on branch `saguaro/q1-p3-mem-thread-pregrow`

This is the record the run brief asked for: every finding in REVIEW-RESULT.md, and for each one **what I changed or
why not**. The review's verdict is FIX-FIRST on the single binding conformance item (plan item 3's deferral - the
engine rewiring), and the review itself reserves that item's disposition to the **manager** ("the disposition - land
the rewiring where a toolkit exists, or re-scope the plan text - is the manager's single call, not new coder work";
"landing production rewiring that cannot be compiled, let alone run, in this CPU-only tree would be worse than the
recorded deferral"). This run therefore did the two things this tree CAN stand behind: it fixed the cheap carried nit
(**INFO-1**, the `/metrics` names), and it landed the CPU-verifiable **engine half** of item 3's rewiring - the ONE
handler (`PregrowWiring`) that runs the arena's ensures and the growth's VMM maps on the `mem` thread - compiled,
pinned and mutation-checked here. The two engine call sites (`generate.cpp:18931-18932`, `layer.cpp:1317`) are NOT
moved: the review's own evidence (re-verified at this HEAD below) says that landing is unverifiable here, and
`layer.cpp:1317`'s PREFIX shape must not move at all. No GPU was touched.

Commits, in order (each `git add` named the file, never `git add -A`; no attribution lines):

| commit | finding | what it does |
|---|---|---|
| `e2f3cf8b5c` | **INFO-1** | the INFO facts carry the SPEC metric names (`saguaro_step_host_seconds_decode` / `saguaro_step_host_seconds_prefill` / `saguaro_grow_stall_total`), M1's pin updated with them, REPORT's open question 4 answered |
| `59c914aa71` | **item 3 (the FIX-FIRST driver), the half that is landable here** | `PregrowWiring` - the engine's ONE handler, CPU-pinned (22 new checks, 85 total) and mutation-checked |
| (this file) | item 3's call sites, INFO-2, INFO-3, step_overhead, the GPU list | the why-not records and the work owed to the manager |

---

## The FIX-FIRST driver - plan item 3: HALF LANDED (the handler), the call sites NOT landed blind - the manager's disposition, with the evidence re-verified at this HEAD

**The finding.** REVIEW-RESULT: plan item 3 - "HostArena's `ensure_ahead()` and the VMM maps of growth move onto
this thread" - is the sole FIX-FIRST driver. Delivered at the review's HEAD: the job kinds, the two safe-shape
builders, the ARCH 2.3 doc block, and the test proving `ensure_ahead` runs on the worker's thread in both shapes.
Missing: "the actual call sites - `generate.cpp:18931-18932` ... and `layer.cpp:1317` ... still run their ensures
inline, and **no engine handler posts/maps the growth's VMM maps on the worker**."

**What I changed - the handler, which is the half this tree can compile and prove.** New
`runtime/mem/include/saguaro/mem/pregrow_wiring.hpp` (`59c914aa71`): `PregrowWiring` is the ONE `MemWorker` the
engine instantiates (the review's finisher-plan item 1), with a handler dispatching on `JobKind`:

- `arena_ensure`, range/PIECES (`ptr`, `grain > 0`) -> `HostArena::ensure_ahead(ptr, bytes, grain)` - on the
  worker's thread;
- `arena_ensure`, chunk -> `HostArena::ensure_ahead(node, bytes)` - on the worker's thread (the handler shape the
  review verified at the old `mem_worker_test.cpp:314-315`, kept exact);
- `arena_ensure`, range with `grain == 0` (the **PREFIX** shape) -> **REFUSED** (`ok=false`): the review's rule -
  the PREFIX cycle can MOVE the device aliases the kernels hold, so it stays on the caller's thread under the pool
  gate - is now enforced by the handler as well as documented by the builders, so a mis-posted PREFIX job can never
  race the kernels even if a caller forgets;
- `back` / `unback` / `remap` -> the engine's injected `VmmHook` (the growth's VMM maps - ARCH 2.3: "Mapping new
  memory ... needs no quiet point"); no hook -> refused, not lost (the step's growth waits at the next compare,
  counted).

It is header-only like the rest of `runtime/mem`, adds no lock, no thread and no stream of its own (a `Job`
carries no stream - the structural rule holds through the handler), and the engine's remaining item-3 work is pure
instantiation: build one `PregrowWiring` beside the serve loop, `GrowPath::pregrow().set_worker(&wiring.worker())`,
bracket the steps with `StepHostClock`, drain at the boundary. **Pinned** by 22 new checks in the plan-named
`mem_worker_test` (85 total): the gate posts back jobs through the wiring's worker and the VMM hook runs on the
WORKER's thread with the job's cells; both arena shapes run `ensure_ahead` off the step (`chunk_count` /
`adopted_registered` / `register_count` move); the PREFIX shape is refused and registers nothing; a hookless wiring
refuses back jobs instead of losing them. **Mutation-checked** (scratch only, no repo file touched): removing the
`grain == 0` refusal from a scratch copy of the header makes the test FAIL at the refusal pin (rc 1, "FAIL: wiring:
the PREFIX shape (grain == 0) was REFUSED by the handler"); the unmutated copy passes (85 checks, rc 0).

**What I did NOT change - the two call sites - and why not.** The rewiring at the call sites cannot be compiled,
let alone run, in this worktree, and the review says landing it blind "would be worse than the recorded deferral".
The evidence, re-verified at this HEAD:

1. **No toolkit.** `which` finds only `g++`, `cmake`, `ninja` - no `nvcc`, no `hipcc`, no `clang++`.
2. **The engine target is not built CPU-only.** `maya` (`add_executable(maya src/program/generate.cpp)`,
   CMakeLists.txt:1045) sits inside `if(MAYA_ENABLE_CUDA OR MAYA_ENABLE_HIP)` (CMakeLists.txt:739); the existing
   `scratch/build` (all three backends OFF) has **0** `generate.cpp` entries in its `compile_commands.json`.
3. **The gpu::fake stub is incomplete for `generate.cpp` by design** (the base FIX-REPORT F1 counted 81 stub-gap
   errors under `-fsyntax-only`), so even a syntax check of the call-site region is not a verification anyone can
   stand behind unattended.
4. **`layer.cpp:1317` must not move at all.** `qsa_host_arena_ensure`'s PREFIX shape cycles a standing
   registration under the pool gate with the device quiet - the review's GPU-work item 1 states it stays on the
   caller's thread; there is nothing to land there, and `PregrowWiring`'s refusal is the belt-and-braces for it.
5. **The precedent and the disposition are the manager's.** The base FIX-REPORT (`5520717704`, F1) deferred the
   identical rewiring at the identical call sites and this review cites that record approvingly; the review's two
   routes - (a) land where a toolkit exists, (b) re-scope the plan text - are both the manager's single call, and
   this run lands neither the blind wiring nor a unilateral plan re-scope. What it did instead is shrink route (a)
   to its mechanical remainder: the handler exists, is compiled and is pinned, so the finisher inherits a verified
   contract instead of writing the handler under toolkit pressure.

**The finisher's concrete remainder** (route (a)): instantiate one `PregrowWiring` in the engine (main()/session
state) with the engine's `host_arena()` and its VMM map hook; attach the gate where the worker is built
(`GrowPath::pregrow().set_worker(&worker)`); at `generate.cpp:18931-18932` post the arena-ensure jobs
(`PregrowWiring::post_arena_ensure_chunk/range` - the safe shapes) instead of the inline `session_host_arena_ensure`,
keeping the wait path for when the worker refuses; keep `layer.cpp:1317`'s PREFIX shape on the caller's thread under
the pool gate; bracket the steps with `StepHostClock` and print its `info_facts` (now under the SPEC names,
`e2f3cf8b5c`) on the engine's INFO line at the step boundary; then the toolkit build and the GPU list below.

**The stale comments stay as-is** (`layer.cpp:825`, `:1309`, `generate.cpp:18929`,
`engines/qfn/include/strata/core/layer.hpp:474`, `:488`, `engines/qfn/include/strata/core/session.hpp:148`): the
prior FIX-REPORT's rationale stands (editing them without moving the calls would make them wrong in the other
direction), and this review verified they match ARCH 2.3's text.

---

## INFO-1 (carried observation, the literal `/metrics` rows): FIXED - `e2f3cf8b5c`

**The finding.** The INFO facts reached `/metrics` under their own keys (`step_host_decode_s`,
`step_host_prefill_s`, `grow_stall_total`) while SPEC PERF-9 and ARCH 2.4/:918 name the metrics
`saguaro_step_host_seconds` and `saguaro_grow_stall_total`: "the finisher's emission point should use the SPEC
names or add the rows, so the `/metrics` contract is met by name and not only by value."

**What I changed.** `StepHostClock::info_facts` now emits the SPEC names: `saguaro_step_host_seconds_decode`,
`saguaro_step_host_seconds_prefill` (the flat INFO fact channel cannot carry a Prometheus label, so the step class
rides as a key suffix - ARCH 2.4's "per step class") and `saguaro_grow_stall_total`. `serve/server.py` spreads the
info keys into `/metrics` verbatim (`serve/server.py:7026`), so the contract is met **by name** with no server
change - exactly the option INFO-1 offered first. M1's pin was updated to the new keys in the same commit (the
parser-shape conformance is unchanged: whitespace split, first-`=` partition, silent skip, the `int(v)` digits
path), and the REPORT was made exact with it: step 1's bullet, the OBS-3 section, the PERF-9 "both names" line,
and open question 4 (answered - only literal Prometheus text-format rows, which no consumer in this tree reads,
remain owed). Verified: `mem_worker_test` rebuilt, ctest 1/1, "63 checks passed" on two direct runs;
`grow_path_test` rebuilt clean (not run, per the Run-ONLY list).

---

## INFO-2 (N3's non-atomic gate/clock counters): NOT actioned - as the review states

**The finding.** The counters are plain non-atomic fields - safe under the documented single-serve-loop design,
"no action demanded; a future multi-threaded caller ... would need the same single-writer discipline".

**What I changed: nothing.** The review demands no action, and the code is right as designed: atomics would put an
atomic RMW on the per-row hot path PERF-9 budgets (<= 0.2 us/row) to guard a race the design excludes. The new
`PregrowWiring` adds no counters of its own - it exposes `MemWorker`'s already-locked ones - so it changes nothing
here either.

---

## INFO-3 (`grow_path.hpp` still unwired into `generate.cpp`): NOT actioned - inherited, item 3's wiring class

**The finding.** The glue is still not on any live path - "inherited from p3-grow-path, accepted in its review ...
item 3's wiring class, not a new deferral."

**What I changed: nothing.** The wiring class is the manager's disposition (above); `PregrowWiring` is likewise
instantiation-and-call-site work that needs the toolkit build. Both are recorded in the finisher's remainder and the
GPU list, not landed blind.

---

## `step_overhead` (the plan's Run-ONLY second entry): not runnable on this branch - the manager's fold

`tests/perf/` does not exist here (re-verified at this HEAD: `ls tests/perf` -> No such file or directory). It
lives on branch `saguaro/q1-p3-step-overhead` (`0ea3c250f8`), folded by int-p3c. Plan/tree mismatch for the
manager, not a coder omission. Not run here; the PERF-9 <= 0.2 us/row budget check is owed after the fold.

---

## `grow_path_test` (the N1 pin): rebuilt, NOT run - per the plan's Run-ONLY list

The INFO-1 rename touched `mem_worker.hpp`, which `grow_path.hpp` includes, so the N1 pin's compile was
re-verified: `grow_path_test` rebuilt clean (rc 0) after the rename. **Not run** - the plan's Run-ONLY list (item
4) names `mem_worker_test` + `step_overhead` only, and this run's brief says run ONLY the plan-named modules. The
first run stays in the manager's batch below.

---

## Verification summary (CPU only, one at a time)

* **`mem_worker_test`** - the plan-named module (item 4) - rebuilt under `maya_warnings` after each commit;
  `ctest --test-dir scratch/build -R "^mem_worker_test$"` **1/1 passed** both times; "63 checks passed" (INFO-1
  commit, two direct runs), then **"85 checks passed"** (wiring commit, three back-to-back direct runs), 0
  failures. The only test module run.
* **Mutation check** (the wiring's PREFIX-refusal pin, scratch only): mutated scratch copy of `pregrow_wiring.hpp`
  (refusal removed) -> test FAILS at the refusal pin, rc 1; unmutated control -> 85 checks, rc 0. No repo file
  touched (`git status` clean afterwards; the mutation lived under `scratch/mut_wiring/`).
* **`grow_path_test`** - rebuilt clean (rc 0), **not run** per the plan's Run-ONLY list.
* **No other test module run.** No GPU: no CUDA/HIP test binary, no engine started, no `nvidia-smi`.
* `serve/qfn_engine.py` and `serve/server.py` **untouched** (0-line diff; the server's parser was only READ). No
  hand-edit of any generated file; no generator run needed (the emission point is still unwired, so no engine
  behavior changed).
* **Feature-OFF is preserved**: `pregrow_wiring.hpp` is included by nothing in the engine build - only
  `mem_worker_test.cpp`; no engine TU references `PregrowWiring`; `generate.cpp`/`layer.cpp` have a 0-line diff;
  the engine's compiled path is unchanged.
* Stayed inside the worktree: relative paths only; `scratch/build` and `scratch/mut_wiring/` (gitignored) for the
  builds and the mutation check; no `cd`/`cd ..`; no `git stash`; no sub-agents; no questions asked (the
  item-3/INFO-2/INFO-3 decisions are decided and recorded above). Named-path adds only, never `git add -A`; no
  Co-Authored-By / Claude-Session / Assisted-by lines. This FIX-REPORT replaces the prior record of the same name,
  which lives in git history at `c7efba256a`.

## GPU work left for the manager (never run here - the cards serve other work)

1. **The engine's CUDA/HIP/Metal builds WITH item 3's call sites rewired**: instantiate one `PregrowWiring`
   (main()/session state) with the engine's `host_arena()` and its VMM map hook; attach the gate
   (`GrowPath::pregrow().set_worker(&worker)`); `generate.cpp:18931-18932` posts the safe-shape arena-ensure jobs
   instead of the inline `session_host_arena_ensure` (wait path kept for refusals); `layer.cpp:1317`'s PREFIX shape
   stays on the caller's thread under the pool gate; the emission point prints `StepHostClock::info_facts` (SPEC
   names, `e2f3cf8b5c`) on the INFO line at the step boundary. The handler itself is landed and pinned
   (`59c914aa71`) - the finisher inherits it, not a blank page.
2. **A real-backend run of the worker**: a real VMM `back` map off the step (through `PregrowWiring`'s VMM hook),
   a real `cudaHostRegister` (`HostArena::ensure_ahead`, both shapes) off the step, and the PREFIX-cycle shape
   staying on its thread.
3. **CB2 G3** (`tools/maya_bench.py` + `needle_bench.py`, real engine on real hosts): `grow_stall == 0` and
   `saguaro_step_host_seconds` per step class - the report correctly does not claim these.
4. **`tests/perf/step_overhead`** (the plan's Run-ONLY list's second entry): needs `saguaro/q1-p3-step-overhead`
   (`0ea3c250f8`) folded in first (int-p3c), then the PERF-9 <= 0.2 us/row budget and the 2x-budget CI failure
   line can be checked against this branch.
5. **`grow_path_test`'s first run** (never run on this branch, per the Run-ONLY list) and re-running the M1/N1
   pins plus the new wiring pin with the finisher's wiring in place.

## Run-brief conformance

CPU only - no GPU, no CUDA/HIP test binary, no engine started, no `nvidia-smi`; the GPU work is listed above.
Stayed inside the worktree (relative paths only; `scratch/` for the builds and the mutation check). Ran the
plan's test module (`mem_worker_test`) one at a time - the only module run; `grow_path_test` was rebuilt, not run,
per the Run-ONLY list. Did not edit `serve/qfn_engine.py` (untouched) and did not hand-edit any generated file. No
sub-agents. No questions asked (the item-3/INFO-2/INFO-3 decisions are decided and recorded here). No `cd`/`cd ..`,
no `git stash`. Committed after each fix, named paths only (never `git add -A`); no Co-Authored-By / Claude-Session
/ Assisted-by lines.