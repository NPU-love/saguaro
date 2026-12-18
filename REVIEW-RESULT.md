VERDICT: FIX-FIRST

# REVIEW-RESULT p3-mem-thread-pregrow (re-review after the fix pass) - a `mem` worker thread backs growth ahead of need, off the decode step

Scope: `git diff 5520717704b80c208e41882a11a2ca208be4ae9c..HEAD` on `saguaro/q1-p3-mem-thread-pregrow` -
9 files, +1489/-365: `runtime/mem/include/saguaro/mem/mem_worker.hpp` (new, 460 lines),
`runtime/mem/tests/mem_worker_test.cpp` (new, 419 lines), `engines/qfn/src/program/grow_path.hpp` (+28),
`engines/qfn/tests/core/grow_path_test.cpp` (+57, the N1 pin), `runtime/mem/include/saguaro/mem/host_arena.hpp`
(comments only), `CMakeLists.txt` (+11, the test seat), `REPORT-p3-mem-thread-pregrow.md`, `FIX-REPORT.md`,
and this `REVIEW-RESULT.md`. Against `PLAN-p3-mem-thread-pregrow.md`, `REPORT-p3-mem-thread-pregrow.md`,
`FIX-REPORT.md` and the prior `REVIEW-RESULT.md` (at `860b71ae8a`, replaced here; that record lives in git
history). The plan names no PLAN-UPDATE / RCA as binding (verified: none on disk, none in this branch's
history, the plan text unamended). CPU-only review: no GPU, no engine, no `nvidia-smi`; the only test run
is the plan-named `mem_worker_test`.

This is a re-review of the fix pass that answers the prior FIX-FIRST. That verdict's single driver was plan
item 3's deferral (the engine rewiring), with findings M1/N1/N2/N3. The fix pass landed M1 (`872323269c`),
N1 (`89500e8897`), N2 (`1ee4fc014f`), recorded N3 and item 3's why-not in `FIX-REPORT.md` (`c7efba256a`),
and landed nothing else. **The verdict is FIX-FIRST on the binding conformance rule alone (VER-6,
ref/SPEC-saguaro.md:293; brief, Ken 12-15): plan item 3 - "HostArena's `ensure_ahead()` and the VMM maps
of growth move onto this thread" - is still not landed.** The coder's own FIX-REPORT says so in as many
words ("NOT landed blind - the manager's finish-vs-rescope call"), and a required item deferred is
FIX-FIRST whatever the reason given. The reason is honest and this review re-verified it at this HEAD
(evidence below); the precedent is the base's own FIX-REPORT (`5520717704`, F1 - the identical class of
engine rewiring at the identical two call sites, deferred there too); and the disposition - land the
rewiring where a toolkit exists, or re-scope the plan text - is the **manager's** single call, not new
coder work. Nothing further is owed coder-side: landing production rewiring that cannot be compiled, let
alone run, in this CPU-only tree would be worse than the recorded deferral.

Everything else is closed and re-verified here: the fix pass's three commits are sound (M1's pin was
independently mutation-checked by this review; N1's compiles warning-free; N2's corrections are exact),
the delivered mechanism is sound (locks, threads, stdout, feature-OFF, generated file - all below), and
no existing test was changed, weakened or turned to refusal anywhere in the diff (the test changes are
pure additions: zero deleted lines across both test files).

## Plan conformance

| # | Plan item | State |
| --- | --- | --- |
| 1 | `runtime/mem/include/saguaro/mem/mem_worker.hpp`: one thread, a job queue (back/unback/remap/arena ensure_ahead), completion posted back to the serve loop; never touches a stream the step is using | done (`065fb58f4a`). Re-verified: all four job kinds (mem_worker.hpp:63-68); `Job` carries no stream field at all (mem_worker.hpp:85-96) - the structural form of the rule; completions drained by the serve loop (mem_worker.hpp:210-219); one worker thread per instance, joined in `stop()`/dtor |
| 2 | In the step (the slot-fit region's growth check from p3-grow-path): per-row watermark post (<= 0.2 us), step only compares `pos + window <= backed_hi`; `saguaro_grow_stall_total` counted only on a real wait; export `saguaro_step_host_seconds` per step class (INFO facts -> /metrics; no Monitor change) | done at the glue layer (`eef15d03ba`) and now pinned (`872323269c`): `PregrowGate::check` is exactly ARCH 2.2's two lines (mem_worker.hpp:330-349; ref/ARCH-saguaro.md:192, :195), `GrowPath::growth()` delegates to it (grow_path.hpp:155-159), `StepHostClock::info_facts` emits the facts (mem_worker.hpp:430-445) and the M1 pin parses them against the server parser's exact shape (mem_worker_test.cpp:349-415). Caveats carried: the slot-fit glue is itself still unwired into the engine (inherited base state, p3-grow-path's deferred wiring the manager accepted - that is item 3's wiring class, not a new deferral), so nothing posts or emits at runtime yet; the literal Prometheus rows under the `saguaro_*` names are owed (report open question 4); the <= 0.2 us/row budget is `step_overhead`'s to measure after the fold |
| 3 | HostArena's `ensure_ahead()` and the VMM maps of growth move onto this thread | **missing - deferred by the coder (the FIX-FIRST driver).** Delivered: the job kinds, the two safe-shape builders (mem_worker.hpp:136-158), the ARCH 2.3 quiet-point doc block (mem_worker.hpp:109-130), updated host_arena.hpp comments, and a test proving `ensure_ahead` runs on the worker's thread in both shapes (mem_worker_test.cpp:277-347). Not delivered: the actual call sites - `engines/qfn/src/program/generate.cpp:18931-18932` (`session_host_arena_ensure` in slot_admit_fit's tail) and `engines/qfn/src/core/layer.cpp:1317` (`qsa_host_arena_ensure`, the PREFIX shape that must not move) still run their ensures inline, and no engine handler posts/maps the growth's VMM maps on the worker. The FIX-REPORT records the why-not and the concrete finisher plan; the manager decides finish-vs-rescope (evidence and the path forward below) |
| 4 | CPU tests on gpu::fake: jobs run off the caller's thread, stall counted only when the watermark is crossed, shutdown drains. Run ONLY those + `step_overhead` | done for the test itself (`01dc426ebc`) and extended by M1 (`872323269c`): `mem_worker_test` covers the plan's list plus drop-on-full-queue, both arena shapes and the INFO-facts pin (mem_worker_test.cpp:164-415). Re-verified by this review: `ctest -R "^mem_worker_test$"` 1/1 passed, "63 checks passed" on 5 back-to-back direct runs, 0 failures. The `step_overhead` run **cannot be satisfied on this branch**: `tests/perf/` does not exist here (re-verified) - the plan assumed `saguaro/q1-p3-step-overhead` (`0ea3c250f8`) folded in first; disclosed (report open question 1). Plan/tree mismatch for the manager, not a coder omission |
| - | REPORT with "Rules checked" (PERF-9, OBS-3) + CB2 G3 (grow_stall 0, step host seconds) | done (`7966756c9a`, amended `1ee4fc014f`): the report carries both sections and correctly does not claim the G3 numbers (they need the real engine on real hosts) |

## The FIX-FIRST driver - item 3's deferral: evidence re-verified at this HEAD

- **The call sites are unchanged and still inline** (re-read): `generate.cpp:18931-18932` (the loop and
  the inline `session_host_arena_ensure` in slot_admit_fit's tail, the comment at :18929 already saying
  p3-mem-thread-pregrow moves it) and `layer.cpp:1317` (`qsa_host_arena_ensure`'s definition - the PREFIX
  shape that cycles a standing registration and must stay on the caller's thread under the pool gate, the
  rule mem_worker.hpp:124-130 records and the builders correctly refuse to post).
- **The rewiring cannot be compiled in this worktree** (re-verified): no `nvcc`, no `hipcc`, no `clang++`
  (`which` finds only `g++`, `cmake`, `ninja`); the engine's binary target `maya`
  (`add_executable(maya src/program/generate.cpp)`, CMakeLists.txt:1045) sits inside
  `if(MAYA_ENABLE_CUDA OR MAYA_ENABLE_HIP)` (CMakeLists.txt:739), so the CPU-only configure does not build
  it; `scratch/build` (all three backends OFF per CMakeCache) has **0** `generate.cpp` entries in its
  `compile_commands.json`; and the gpu::fake stub is incomplete for `generate.cpp` by design. Landing
  production rewiring that cannot be compiled, let alone run, unattended is not a change anyone can stand
  behind - the base FIX-REPORT F1's reasoning, which this review cites approvingly.
- **The precedent is accepted**: the base FIX-REPORT (`5520717704`, F1) declined the same class of
  rewiring at the same call sites for the same reasons, and the prior review cites that record as the
  honest pattern. The fix pass repeating it - with the evidence re-verified and a concrete finisher plan
  (FIX-REPORT.md: worker instantiation, the two call sites with the chunk shape posted and the PREFIX
  shape kept, gate attachment, the emission point now pinned by M1, toolkit build, CB2) - is the
  consistent action, not a deficiency.
- **No PLAN-UPDATE / AMENDMENT / RCA exists** rescoping item 3 (verified: none on disk under any name,
  the plan text unamended), so the binding rule has nothing to route around: the deferral stands as the
  FIX-FIRST driver.

The manager's disposition is one of two routes, both the manager's: **(a)** land the rewiring on a branch
with a real toolkit (the concrete plan is in FIX-REPORT.md, and both pins M1/N1 are now landed so the
finisher inherits a verified contract), then run CB2; or **(b)** re-scope the plan text explicitly (item 3's
requirement is the delivered mechanism; the wiring lands with the engine build). Until one of the two
happens, the branch does not merge.

## Fix-pass verification (new this round)

**M1 (the prior review's MEDIUM) - closed, `872323269c`, verified.** `StepHostClock`'s INFO-fact string -
the whole `saguaro_step_host_seconds` export half of plan item 2 - was exercised by no test; it is now
pinned by 13 checks in the plan-named `mem_worker_test` (mem_worker_test.cpp:349-415, counted). The
`parse_info_facts` mirror (mem_worker_test.cpp:113-131) was checked token-for-token against the real
server parser (serve/server.py:1886-1891: split on whitespace, partition on the FIRST `=`, `if not eq or
not k: continue`, the value stored `int(v) if v.lstrip("-").isdigit() else v`) and the `/metrics` spread
(serve/server.py:7026, the `**{...info...}` into the engine section) - the mirror matches, including the
silent-skip rule that makes a malformed fact vanish without an error (OBS-3). Pinned: the keys
`step_host_decode_s`/`step_host_prefill_s` and nothing else with no gate handed in; `grow_stall_total` as
the third fact, all digits (the parser's `int(v)` path - how `/metrics` gets a number); the values
round-tripping to the clock's own seconds within the `%.9f` rounding (1e-9) with real spun duration; an
`end()` without a `begin()` counting nothing; every emitted token surviving the parse (`dropped == 0`).
**Mutation-checked by this review** (scratch/ only, no repo file touched): mutating the fact-key format
(`step_host_%s_s` -> `step_host_%s_sec`) in a scratch copy of the header makes the test FAIL at the key
pin (rc 1, "FAIL: facts: the keys are step_host_decode_s and step_host_prefill_s"); the unmutated copy
passes (63 checks, rc 0). The pin bites.

**N1 (the prior review's LOW) - closed, `89500e8897`, verified.** `GrowPath::growth()`/`pregrow()`
(grow_path.hpp:155-164) are now pinned by `test_step_growth_gate` (grow_path_test.cpp:344-388, 12 checks
counted): with no worker attached `growth()` is the pure compare (a backed row `kBacked` with nothing
posted or counted; a row past the backing `kStall` counted exactly once - PERF-9's figure; the counter
does not move again for a backed row), the verdict moves with `pos`/`window`/`backed_hi` (the delegation
pin: `growth()` forwards the caller's figures to `PregrowGate::check`, grow_path.hpp:158), `pregrow()` is
the one gate through the const and non-const accessors, `set_worker(nullptr)` round-trips, the watermark
and back ask start at `kPreGrowCells` (the plan's 4096) and the back ask is settable, and the check never
asks the broker. Thread-free (no `MemWorker` constructed, the seat's link line untouched) and compiled
with `-Wall -Wextra` at the target's exact flags: rc 0, zero warnings. Built, **not run** - the plan's
Run-ONLY list (item 4) names neither it nor any glue extension; the first run is owed to the manager's
batch (below).

**N2 (the prior review's LOW) - closed, `1ee4fc014f`, verified.** The report's stale-comment list now
names `engines/qfn/include/strata/core/layer.hpp:474`, `:488` and `engines/qfn/include/strata/core/
session.hpp:148` - re-verified: all three carry the "p3-mem-thread-pregrow moves it to the mem thread"
comment at exactly those lines. The touched-files table's counts (460/285) match the editor counts; the
off-by-one's cause is real - both files carry no trailing newline, so `wc -l` reads 459/418 (verified).

**N3 (the prior review's LOW, no action demanded) - correctly not actioned.** The gate's and clock's
plain non-atomic counters (mem_worker.hpp:362-368, 447-457) are safe under the documented design - the
serve loop is the only caller, one step of a class in flight at a time (mem_worker.hpp:164-169) - and
the FIX-REPORT's why-not (atomics would tax the PERF-9 per-row hot path for a race the design excludes)
is sound. Carried as an observation only.

**No test weakened, no refusal introduced.** The diff's test changes are pure additions - zero deleted
lines across `mem_worker_test.cpp` (new file) and `grow_path_test.cpp` (+57, one new function and one new
`main()` call) - so the "answered -> refused/fails" FIX-FIRST trigger does not engage, and no existing
assertion moved.

## Re-verified this round (CPU only, the plan's modules one at a time)

- **`mem_worker_test`** (the plan-named module): rebuilt under the target's flags (up to date),
  `ctest --test-dir scratch/build -R "^mem_worker_test$"` **1/1 passed** (0.03 s), then the binary run 5
  times back to back - "63 checks passed", rc 0 every time (the threading assertions are not flaky).
- **`grow_path_test`**: rebuilt clean (rc 0) and a direct `-Wall -Wextra -O3` compile of the committed
  source produced zero warnings - **not run**, per the plan's Run-ONLY list.
- **`step_overhead`**: `tests/perf/` is absent - the plan's Run-ONLY second entry is unsatisfiable on this
  branch (needs `0ea3c250f8` folded, int-p3c). Not run; disclosed, a plan/tree mismatch.
- **Feature OFF is byte-identical**: `mem_worker.hpp` is included by nothing in the engine build - only
  `grow_path.hpp` (itself included only by `grow_path_test.cpp`) and the new test; no engine TU references
  `PregrowGate`/`MemWorker`/`StepHostClock`/`GrowPath::growth` (the `pregrow`/`pregrow`-case hits in
  generate.cpp/layer.cpp are the task name inside pre-existing comments and the pre-existing `SlotPregrow`
  mechanism - generate.cpp and layer.cpp have a 0-line diff); `host_arena.hpp` is comments-only;
  `CMakeLists.txt` adds only the new test target. The engine's compiled path is unchanged.
- **Locks / threads / stdout**: one mutex (`mu_`) in `MemWorker`; `post`/`drain`/`stop`/the counter
  accessors each take it once, never nested; the handler runs **outside** it (mem_worker.hpp:274-275), so
  a long job never blocks `post()` and a handler cannot deadlock on the non-reentrant mutex; `post()`
  drops and counts on a full queue instead of blocking (mem_worker.hpp:197-199, pinned by the test's
  full-queue section, mem_worker_test.cpp:230-247); `stop()` sets `stopping_`, notifies, joins, and
  `run()` drains before returning (mem_worker.hpp:223-231, 261-282 - pinned by the 200-job shutdown
  section, mem_worker_test.cpp:249-275). The worker prints nothing (its only `snprintf` calls build the
  INFO string in a buffer, mem_worker.hpp:435, :440), so no stdout line interleaving with the serve loop
  is introduced; the test's only output is its final one-line summary.
- **Generated file**: `serve/qfn_engine.py` and `serve/server.py` have a 0-line diff; the report's
  server claims were re-verified in place (INFO `k=v` parsing at serve/server.py:1886-1891, the spread of
  all info keys into the `/metrics` engine section at serve/server.py:7026), so the "INFO facts ->
  /metrics, no Monitor change" mechanism is real and `serve/` was correctly left untouched (no hand-edit
  of the generated file, no generator run needed).
- **No secrets, no outside-repo paths** in the diff (regex scan for `/data`, `/tmp`, `/opt`, key-ish
  tokens: the only hits are this review's own prose); all paths in the code and reports are repo-relative.
- **Plan refs**: PERF-9 at ref/SPEC-saguaro.md:221 and OBS-3 at :205 (verified in place); ARCH 2.2's two
  step lines at ref/ARCH-saguaro.md:192, :195 match the gate's compares exactly; ARCH 2.4's budget table
  at :225 and the per-class reporting at :241; ARCH 2.3's "Mapping new memory ... needs no quiet point"
  at :210 (the doc block's reasoning matches). **INFO**: the plan's `arch-next/p3/P3-BREAKDOWN.md` and
  `REPORT-p3-host-arena.md` are absent from this worktree, and the plan's `arch-next/` prefix corresponds
  to `ref/` here - a plan/tree mismatch for the record, not a coder omission.

## Carried observations (no new code findings this round)

- **INFO-1 (carried, disclosed)**: the literal Prometheus rows. The INFO facts reach `/metrics` under
  their own keys (`step_host_decode_s`, `step_host_prefill_s`, `grow_stall_total`); SPEC PERF-9 and
  ARCH :241/:918 name the metrics `saguaro_step_host_seconds` and `saguaro_grow_stall_total`. The report
  discloses the explicit rows as owed (open question 4); the finisher's emission point should use the
  SPEC names or add the rows, so the `/metrics` contract is met by name and not only by value.
- **INFO-2 (carried)**: N3's non-atomic gate/clock counters - safe under the documented single-serve-loop
  design, no action demanded; a future multi-threaded caller of `GrowPath::growth()` would need the same
  single-writer discipline the rest of the runtime's step state uses.
- **INFO-3 (carried)**: `grow_path.hpp` is still unwired into `generate.cpp` (inherited from p3-grow-path,
  accepted in its review), so item 2's gate is not yet on any live path - item 3's wiring class, not a new
  deferral.

## GPU work owed to the manager (not runnable in this CPU-only worktree)

1. The engine's CUDA/HIP/Metal builds **with** item 3's rewiring landed (`generate.cpp:18931-18932` moved
   to posted `arena_ensure` jobs; `layer.cpp:1317`'s PREFIX shape kept on the caller's thread under the
   pool gate; an engine handler that maps the growth's VMM memory on the worker) - the mechanism here is
   unwired until then.
2. A real-backend run of the worker: a real VMM `back` map off the step, a real `cudaHostRegister`
   (`HostArena::ensure_ahead`) off the step, and the PREFIX-cycle shape staying on its thread.
3. CB2 G3 (`tools/maya_bench.py` + `needle_bench.py`, real engine on real hosts): `grow_stall == 0` and
   `saguaro_step_host_seconds` per step class - the report correctly does not claim these.
4. `tests/perf/step_overhead` (the plan's Run-ONLY list's second entry): needs `saguaro/q1-p3-step-overhead`
   (`0ea3c250f8`) folded in first (int-p3c), then the PERF-9 <= 0.2 us/row budget and the 2x-budget CI
   failure line can be checked against this branch.
5. `grow_path_test`'s first run (never run on this branch, per the Run-ONLY list) and re-running the M1/N1
   pins with the finisher's wiring; the emission point (INFO line with the SPEC metric names, INFO-1).

## Process

Read-only review: `REVIEW-RESULT.md` is the only file written (it replaces the prior review record that
lives in git history at `860b71ae8a`); no code edited, nothing else committed; named-path add only. No
GPU/engine/`nvidia-smi`; relative paths only; no `cd`, no `cd ..`, no `git stash`; no sub-agents; no
questions; temp/build artifacts confined to `scratch/` (the mutation check used a scratch copy of the
header plus symlinks - no repo file touched, `git status` clean afterwards); no attribution lines.

Rules checked: PERF-9, OBS-3 (ref/SPEC-saguaro.md:221, :205) - plus VER-6 (ref/SPEC-saguaro.md:293) for
this review's own conformance format; ARCH refs 2.1/2.2/2.3/2.4/5.6 (ref/ARCH-saguaro.md) as the plan
names them. tools/review_lint.py run on this file.
