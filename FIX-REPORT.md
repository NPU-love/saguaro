# FIX-REPORT - response to REVIEW-RESULT.md on branch `saguaro/q1-p3-mem-thread-pregrow`

This is the record the run brief asked for: every finding in REVIEW-RESULT.md, and for each one **what I changed or
why not**.  The review's verdict is FIX-FIRST, driven by the single blocking conformance item (plan item 3's
deferral - the engine rewiring); the review itself frames that item's resolution as the **manager's** call
("the manager - not this review - decides the rescope"), and the identical class of rewiring at the identical call
sites was already deferred at this base by the manager's own FIX-REPORT (`5520717704`, F1) - which this review cites
as "honest and code-supported".  This run fixed everything that is safe and CPU-verifiable here (**M1, N1, N2** -
three commits, each named-path), records **N3** (the review demands no action) and the **item-3 why-not** with the
evidence re-verified at this HEAD, and lists the GPU work for the manager at the end.  No GPU was touched.

Commits, in order (each `git add` named the file, never `git add -A`; no attribution lines):

| commit | finding | what it does |
|---|---|---|
| `872323269c` | **M1** | StepHostClock's INFO facts pinned against serve/server.py's parser shape - 13 checks in the plan-named `mem_worker_test` |
| `89500e8897` | **N1** | `GrowPath::growth()`/`pregrow()` pinned - 12 checks in `grow_path_test` (built, not run, per the Run-ONLY list) |
| `1ee4fc014f` | **N2** | the report's stale-comment paths and two line counts made exact |
| (this file) | item 3 (the FIX-FIRST driver), N3, step_overhead | the why-not record, + the GPU work owed |

---

## The FIX-FIRST driver - plan item 3 (the engine rewiring): NOT landed blind - the manager's finish-vs-rescope call, with the why-not re-verified at this HEAD

**The finding.** REVIEW-RESULT: plan item 3 ("HostArena's `ensure_ahead()` and the VMM maps of growth move onto this
thread") was explicitly deferred by the coder - REPORT's own words "step 3 is half-landed", "the rewiring is owed" -
and a required item deferred is FIX-FIRST whatever the reason (VER-6).  Delivered: the job kinds, the two safe-shape
builders (`mem_worker.hpp:136-158`), the ARCH 2.3 quiet-point doc block, and the test proving `ensure_ahead` runs on
the worker's thread in both shapes.  Not delivered: the call sites - `engines/qfn/src/program/generate.cpp:18931-
18932` (`session_host_arena_ensure` in `slot_admit_fit`'s tail, re-read at this HEAD: the loop at :18931, the inline
call at :18932) and `engines/qfn/src/core/layer.cpp:1317` (`qsa_host_arena_ensure`, the PREFIX shape that must not
move, definition re-read at :1317) - and no engine handler posts/maps the growth's VMM maps on the worker.

**What I changed: nothing in the rewiring - and why not.**  This is the same call the base's FIX-REPORT (`F1`)
faced at the same two call sites, and the review reserves it explicitly: "the manager - not this review - decides
the rescope: either item 3's requirement is the delivered mechanism (then re-scope the plan text) or the wiring
lands with the engine build."  Both branches are the manager's; the fixer lands neither the blind wiring nor a
unilateral plan re-scope.  The evidence behind the why-not, re-verified at this HEAD:

1. **The rewiring cannot be compiled here.**  No `nvcc`, no `hipcc`, no `clang++` on this machine (re-checked:
   `which` finds only `g++`, `cmake`, `ninja`).  The engine's binary target `maya` (`add_executable(maya
   src/program/generate.cpp)`, CMakeLists.txt:1045) sits inside `if(MAYA_ENABLE_CUDA OR MAYA_ENABLE_HIP)`
   (CMakeLists.txt:739), so the CPU-only configure does not build it - re-verified: the existing
   `scratch/build` (MAYA_ENABLE_CUDA=OFF, MAYA_ENABLE_HIP=OFF, MAYA_ENABLE_METAL=OFF) has **0** `generate.cpp`
   entries in its `compile_commands.json`.  And the gpu::fake stub is incomplete for `generate.cpp` **by design**
   (the base FIX-REPORT F1 counted 81 stub-gap errors under `-fsyntax-only` - the most a CPU tree can do is parse
   around them).  Landing production rewiring that cannot even be compiled, let alone run, is not a change I can
   stand behind unattended (the base F1's reasoning, which this review cites approvingly).

2. **The rewiring is more than two lines.**  It needs a `MemWorker` instance in the engine with a handler wired to
   the HostArena and the growth's VMM maps, completions drained by the serve loop at the step boundary, and the
   refuse-path (queue full / stopped -> the step waits, counted).  None of that exists: `grow_path.hpp` itself is
   still unwired into `generate.cpp` - the inherited p3-grow-path state its review accepted (REPORT open question 3,
   re-cited by this review as "item 3's wiring class, not a new deferral").  A blind landing would be unverifiable
   on every axis at once.

3. **The precedent is accepted.**  The base FIX-REPORT (`5520717704`, F1) declined the same class of rewiring at the
   same call sites for the same reasons, and this review cites that record as the honest pattern - "the manager's
   own FIX-REPORT 5520717704 F1" - rather than as a deficiency.  Repeating the pattern here, with the evidence
   re-verified, is the consistent action.

**What I did instead - the safe, CPU-verifiable half of the finisher's work.**  The review's GPU-work item 5 asks
for "M1/N1's pins (StepHostClock fact format, `GrowPath::growth` glue coverage) with the finisher's wiring": both
pins are now **landed** (`872323269c`, `89500e8897`), so the finisher inherits a verified contract - the fact string
is pinned against the server parser's exact shape, and the glue's delegation is pinned.  The rewiring itself is
engine code only a real toolkit can compile; the concrete plan for it:

1. Instantiate ONE `MemWorker` in the engine (main()/session state) with a handler dispatching on `JobKind`:
   `arena_ensure` chunk -> `HostArena::ensure_ahead(node, bytes)`; `arena_ensure` range ->
   `HostArena::ensure_ahead(ptr, bytes, grain)` (PIECES only - the builders already refuse `grain == 0`);
   `back` -> the growth's VMM map (ARCH 2.3: mapping new memory needs no quiet point); completions drained by the
   serve loop at the step boundary (`drain()`), refusals counted as stalls.
2. `generate.cpp:18931-18932` (`slot_admit_fit`'s tail): post the arena-ensure jobs (the `arena_ensure_chunk_job`
   shape - safe: no standing-registration cycle) instead of the inline `session_host_arena_ensure`, keeping the
   wait path for when the worker refuses.
3. `layer.cpp:1317` (`qsa_host_arena_ensure`, PREFIX shape): **must not move** - `mem_worker.hpp:124-130`'s rule
   (PREFIX cycles a standing registration to a superset, which can MOVE the device aliases the kernels hold; it
   needs the device quiet and the pool's gate).  It stays on the caller's thread under the pool gate, exactly as
   the review's GPU-work item 1 states.
4. Attach the gate where the worker is built: `GrowPath::pregrow().set_worker(&worker)` - the step's growth check
   then posts back jobs through it (ARCH 2.2); `StepHostClock`'s `begin/end` bracket the step's host work.
5. The emission point: print `"INFO " + StepHostClock::info_facts(&gate)` on the engine's INFO line at the step
   boundary - the fact shape is now pinned (`872323269c`), so every token survives serve/server.py's parser and
   reaches `/metrics` (serve/server.py:1886-1891, :7026) with no server change.
6. Build with a real toolkit (CUDA/HIP/Metal), then the GPU list below.

**The stale comments stay as-is** (`layer.cpp:825`, `:1309`, `generate.cpp:18929`,
`engines/qfn/include/strata/core/layer.hpp:474`, `:488`, `engines/qfn/include/strata/core/session.hpp:148`): the
report's own rationale stands (editing them without moving the calls would make them wrong in the other direction),
and the review verified they match ARCH 2.3's text.

**The path forward (the manager's call, as the review frames it).**  Either (a) finish the rewiring on this branch
where a toolkit is available, following the plan above (both pins now landed), then run CB2; or (b) re-scope the
plan text explicitly (item 3's requirement is the delivered mechanism, the wiring lands with the engine build).

---

## M1 (MEDIUM, coverage gap on a named plan item): FIXED - `872323269c`

**The finding.** `StepHostClock` - the whole `saguaro_step_host_seconds` export half of plan item 2 - was
exercised by **no test**, and its `info_facts` string is the contract with `serve/server.py`'s INFO parser
(:1886-1891: a `kv` without `=` - or with an empty key - is silently skipped; the value is stored `int(v)` when
all digits, else the string) and the `/metrics` spread at :7026: a malformed fact would drop from `/metrics` with
no error anywhere (OBS-3).  The review asked the finisher to pin the fact keys/values against the parser's shape
before the emission point is wired.

**What I changed.** `runtime/mem/tests/mem_worker_test.cpp` (the plan-named module) gains 13 checks:

- `parse_info_facts` mirrors the server's parser token-for-token (split on whitespace, partition on the FIRST `=`,
  the `if not eq or not k: continue` skip rule, the `int(v) if v.lstrip("-").isdigit()` value rule) and counts the
  tokens it would drop; every fact string the clock emits must have `dropped == 0` - the OBS-3 silence pinned away.
- The keys: `step_host_decode_s` and `step_host_prefill_s` and nothing else with no gate handed in; `grow_stall_total`
  as the third fact when a gate is - carrying the gate's counter **all digits** (the parser's `int(v)` path - how
  `/metrics` gets a number, not a string, for it).
- The values: whole tokens parse as doubles and round-trip to the clock's own seconds (within the `%.9f` rounding,
  1e-9 tolerance), with real spun duration (two decode + one prefill bracketed steps, seconds and mean > 0); an
  `end()` without a `begin()` counts nothing.

**Verified (CPU only).**  Rebuilt under `maya_warnings` clean; `ctest --test-dir scratch/build -R "^mem_worker_test$"`
**1/1 passed**; direct run **"63 checks passed"** (50 at the review + 13).  **Mutation check** - the pin bites:
mutating the fact key format (`step_host_%s_sec`) makes the test FAIL at the key pin (rc 1); the reverted header
passes again (the mutation was reverted before committing; `git status` clean afterwards).

---

## N1 (LOW, no pin over the new glue surface): FIXED - `89500e8897`

**The finding.** `GrowPath::growth()`/`pregrow()` (`grow_path.hpp:155-165`) had no test: `grow_path_test.cpp`
unchanged, the plan's Run-ONLY list naming neither it nor any glue extension - the delegation is one line and
`PregrowGate` is tested directly, but the glue's own surface was pinned by nothing.

**What I changed.** `engines/qfn/tests/core/grow_path_test.cpp` gains `test_step_growth_gate` (12 checks),
**thread-free** - no `MemWorker` is constructed, so the seat's link line and CMakeLists are untouched:

- With no worker attached (the default until the engine attaches one) `growth()` is the pure compare: a backed row
  returns `kBacked` with nothing posted or counted; a row past the backing returns `kStall` and the gate counts it
  **exactly once** (the figure exported as `saguaro_grow_stall_total`, PERF-9); the counter does not move again for
  a backed row.  The verdict moves with `pos`/`window`/`backed_hi` - **the delegation pin**: `growth()` forwards
  the caller's figures to `PregrowGate::check`.
- `pregrow()` is the engine's one wiring point: the same gate object through the const and non-const accessors;
  `set_worker(nullptr)` round-trips (compare-only shape); the watermark and back ask start at `kPreGrowCells` (the
  plan's 4096) and the back ask is settable through the accessor.
- The check never asks the broker (the give-order log stays empty - the claim-side and backing-side growth are
  independent).

The post path through an attached worker is `PregrowGate`'s own behaviour, pinned in `mem_worker_test` (run, 63
checks) - the glue adds no logic there.

**Verified.**  `grow_path_test` **rebuilt** under `maya_warnings` clean (rc 0, zero warnings) - and **not run**: the
plan's Run-ONLY list (item 4: the mem worker's CPU tests + `step_overhead`) names neither `grow_path_test` nor any
glue extension; the step-2 commit (`eef15d03ba`) and the review itself held the module to the same built-not-run
standard.  First run is owed to the manager's batch (below).

---

## N2 (LOW, report accuracy): FIXED - `1ee4fc014f`

**The finding.**  The report's stale-comment list gave `include/strata/core/layer.hpp:474`, `:488` and
`include/strata/core/session.hpp:148`; the real paths are `engines/qfn/include/strata/core/...` (line numbers
correct at those paths).  The touched-files table's line counts were off by one (`mem_worker.hpp` 460 not 459;
`mem_worker_test.cpp` 285 not 284).

**What I changed.**  Corrected in place: the three paths in open question 2 (line numbers re-verified at the real
paths - `layer.hpp:474`/`:488` and `session.hpp:148` carry the "p3-mem-thread-pregrow moves it to the mem thread"
comments at exactly those lines), the table's two counts, and the step-4 section's "284 lines" (now 285).  The
counts describe each step's delivery **as reviewed**; the cause of the off-by-one is that both files carry no
trailing newline, so `wc -l` reads one low.  `mem_worker_test.cpp` has since grown with M1's pin (419 lines, 63
checks - recorded here, not chased in the report).  No content of the report's findings, steps or conclusions is
touched.  No tests run (a report-only change).

---

## N3 (LOW, observation, no action demanded): NOT actioned - as the review states

**The finding.**  `PregrowGate`'s counters (`seq_`, `grow_stall_total_`, `posts_`) and `StepHostClock`'s state are
plain non-atomic fields - safe under the documented design (the serve loop is the only caller, one step of a class
in flight at a time), and `MemWorker` itself is properly locked; the single-threaded use is a convention, not a
structure.  The review: "The header's 'the serve loop is the only poster' note covers it in prose; **fine as
designed**", and "no action demanded".

**What I changed: nothing.**  The review demands no action, and the code is right as designed: making the gate's
counters atomic would put an atomic RMW on the per-row hot path PERF-9 budgets (the gate's whole cost is two
compares plus, rarely, one non-blocking `post()`), to guard a race the design excludes - the serve loop is the only
caller by ARCH 2.1's threading rule, stated in prose at `mem_worker.hpp:164-169`.  A future multi-threaded caller
of `GrowPath::growth()` would need the same single-writer discipline the rest of the runtime's step state uses.

---

## `step_overhead` (the plan's Run-ONLY second entry): not runnable on this branch - the manager's fold

`tests/perf/` does not exist here (the review verified; re-confirmed: no `tests/perf/` in the tree).  It lives on
branch `saguaro/q1-p3-step-overhead` (`0ea3c250f8`), folded by int-p3c.  Plan/tree mismatch for the manager, not a
coder omission (REPORT open question 1, cited by the review).  Not run here; the PERF-9 <= 0.2 us/row budget check
is owed after the fold (GPU-work item 4).

---

## Verification summary (CPU only, one at a time)

* **`mem_worker_test`** - the plan-named module (item 4) - rebuilt under `maya_warnings` clean;
  `ctest -R "^mem_worker_test$"` **1/1 passed**; direct run **"63 checks passed"**; mutation check (mutated key ->
  FAIL rc 1, reverted -> pass).  The only test module run.
* **`grow_path_test`** - rebuilt clean (rc 0, zero warnings), **not run** per the plan's Run-ONLY list (N1 above).
* **No other test module run.**  No GPU: no CUDA/HIP test binary, no engine started, no `nvidia-smi`.
* `serve/qfn_engine.py` and `serve/server.py` **untouched** (0-line diff; the server's parser was only READ, to
  mirror it in M1's pin).  No hand-edit of any generated file.  No `SAGUARO_*` env read added.  No Monitor/web
  change (OBS-1).
* Stayed inside the worktree: relative paths only; `scratch/build` (gitignored) reused for the builds and the
  mutation check; no `cd`/`cd ..`; no `git stash`; no sub-agents; no questions asked (the item-3/N3 decisions are
  decided and recorded above).  Named-path adds only, never `git add -A`; no Co-Authored-By / Claude-Session /
  Assisted-by lines.  This FIX-REPORT replaces the p3-grow-path record of the same name, which lives in git history
  at `5520717704` (the same pattern this review's own record followed at `aedddf33d0`).

## GPU work left for the manager (never run here - the cards serve other work)

Carried from the review's list, updated for this run:

1. **The engine's CUDA/HIP/Metal builds WITH item 3's rewiring landed** (`generate.cpp:18931-18932` moved to posted
   `arena_ensure` jobs; `layer.cpp:1317`'s PREFIX shape kept on the caller's thread under the pool gate; an engine
   handler that maps the growth's VMM memory on the worker - the concrete plan above) - the mechanism here is
   unwired until then.
2. **A real-backend run of the worker**: a real VMM `back` map off the step, a real `cudaHostRegister`
   (`HostArena::ensure_ahead`) off the step, and the PREFIX-cycle shape staying on its thread.
3. **CB2 G3** (`tools/maya_bench.py` + `needle_bench.py`, real engine on real hosts): `grow_stall == 0` and
   `saguaro_step_host_seconds` per step class - the report correctly does not claim these.
4. **`tests/perf/step_overhead`** (the plan's Run-ONLY list's second entry): needs `saguaro/q1-p3-step-overhead`
   (`0ea3c250f8`) folded in first (int-p3c), then the PERF-9 <= 0.2 us/row budget and the 2x-budget CI failure line
   can be checked against this branch.
5. **The review's item-5 pins**: M1's fact-format pin and N1's glue coverage are **landed by this run**
   (`872323269c`, `89500e8897`); what remains is the first run of `grow_path_test` (never run on this branch, per
   the Run-ONLY list) and re-running both pins with the finisher's wiring.

## Run-brief conformance

CPU only - no GPU, no CUDA/HIP test binary, no engine started, no `nvidia-smi`; the GPU work is listed above.
Stayed inside the worktree (relative paths only; `scratch/build` for the builds, which is gitignored).  Ran the
plan's test module (`mem_worker_test`) one at a time - the only module run; `grow_path_test` was built, not run,
per the Run-ONLY list.  Did not edit `serve/qfn_engine.py` (untouched) and did not hand-edit any generated file.
No sub-agents.  No questions asked (the item-3/N3 decisions are decided and recorded here).  No `cd`/`cd ..`, no
`git stash`.  Committed after each fix, named paths only (never `git add -A`); no Co-Authored-By / Claude-Session /
Assisted-by lines.