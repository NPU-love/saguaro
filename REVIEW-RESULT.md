VERDICT: FIX-FIRST

# REVIEW-RESULT p3-mem-thread-pregrow - a `mem` worker thread backs growth ahead of need, off the decode step

Scope: `git diff 5520717704b80c208e41882a11a2ca208be4ae9c..HEAD` on `saguaro/q1-p3-mem-thread-pregrow` -
6 files, +978/-6: `runtime/mem/include/saguaro/mem/mem_worker.hpp` (new, 460 lines),
`runtime/mem/tests/mem_worker_test.cpp` (new, 285 lines), `engines/qfn/src/program/grow_path.hpp` (+28),
`runtime/mem/include/saguaro/mem/host_arena.hpp` (comments only), `CMakeLists.txt` (+11, the test seat),
`REPORT-p3-mem-thread-pregrow.md`. Against `PLAN-p3-mem-thread-pregrow.md` and
`REPORT-p3-mem-thread-pregrow.md`. The plan names no PLAN-UPDATE / RCA as binding. CPU-only review:
no GPU, no engine, no `nvidia-smi`; the only test run is the plan-named `mem_worker_test`.

The verdict is the binding conformance rule alone (brief, Ken 12-15): the coder's own report says
**step 3 is half-landed** - "Step 3 therefore delivers the mechanism and the builders, and the
rewiring is owed" (REPORT section "Step 3"; open question 2) - i.e. a required plan item explicitly
deferred, which is FIX-FIRST whatever the reason given. The deferral reason is honest and code-
supported (the two engine call sites are not compilable CPU-only in this tree, and the identical
class of rewiring at the same two call sites was already deferred at this very base by the
manager's own FIX-REPORT, `5520717704`, F1), and the manager - not this review - decides the
rescope: either item 3's requirement is the delivered mechanism (then re-scope the plan text) or
the wiring lands with the engine build. The delivered code itself is sound: no blocking, no major
code defect found in it (findings M1/N1 are coverage and report-accuracy items).

## Plan conformance

| # | Plan item | State |
| --- | --- | --- |
| 1 | `runtime/mem/include/saguaro/mem/mem_worker.hpp`: one thread, job queue (back/unback/remap/arena ensure_ahead), completion posted back to the serve loop; never touches a stream the step is using | done (`065fb58f4a`). All four job kinds present (mem_worker.hpp:63-68); `Job` carries no stream field at all (mem_worker.hpp:85-96) - the structural form of the rule; completion queue drained by the serve loop (mem_worker.hpp:210-219) |
| 2 | In the step (the slot-fit region's growth check from p3-grow-path): per-row watermark post (<= 0.2 us), step only compares `pos + window <= backed_hi`; `saguaro_grow_stall_total` counted only on a real wait; export `saguaro_step_host_seconds` per step class (INFO facts -> /metrics; no Monitor change) | done at the glue layer (`eef15d03ba`): `PregrowGate::check` is exactly ARCH 2.2's two lines (mem_worker.hpp:330-349; ref/ARCH-saguaro.md:185-197), `GrowPath::growth()` delegates to it (grow_path.hpp:155-159), `StepHostClock::info_facts` emits the facts (mem_worker.hpp:430-445). Caveats: the slot-fit glue is itself still unwired into the engine (inherited base state, p3-grow-path's deferred wiring the manager accepted), so nothing posts or emits at runtime yet - that is item 3's wiring class, not a new deferral; and `StepHostClock` has zero test coverage (finding M1) |
| 3 | HostArena's `ensure_ahead()` and the VMM maps of growth move onto this thread | **missing - deferred by the coder** (REPORT section "Step 3": "the rewiring is owed"; open question 2: "step 3 is half-landed"). Delivered: the job kinds, the two safe-shape builders (mem_worker.hpp:136-158), the ARCH 2.3 quiet-point doc block, updated host_arena.hpp comments, and a test proving `ensure_ahead` runs on the worker's thread in both shapes. Not delivered: the actual call sites - `engines/qfn/src/program/generate.cpp:18931-18932` (`session_host_arena_ensure` in slot_admit_fit's tail) and `engines/qfn/src/core/layer.cpp:1317` (`qsa_host_arena_ensure`, the PREFIX shape that must not move) still run their ensures inline, and no engine handler posts/maps the growth's VMM maps on the worker. FIX-FIRST driver; the manager decides finish-vs-rescope (the reason - engine not compilable CPU-only here - is the same one the base's own FIX-REPORT records for the same call sites) |
| 4 | CPU tests on gpu::fake: jobs run off the caller's thread, stall counted only when the watermark is crossed, shutdown drains. Run ONLY those + `step_overhead` | done for the test itself (`01dc426ebc`): `mem_worker_test` covers the plan's list plus drop-on-full-queue and both arena shapes (mem_worker_test.cpp:98-281). Re-verified by this review: built clean under `maya_warnings`, `ctest -R "^mem_worker_test$"` 1/1 passed, "50 checks passed", 5 further direct runs with 0 failures. The `step_overhead` run **cannot be satisfied on this branch**: `tests/perf/` does not exist here (verified) - the plan assumed `saguaro/q1-p3-step-overhead` (`0ea3c250f8`) folded in first; disclosed in the report (open question 1). Plan/tree mismatch for the manager, not a coder omission |

## Findings

**M1 (MEDIUM, coverage gap on a named plan item).** `StepHostClock` - the whole `saguaro_step_host_seconds`
export half of plan item 2 - is exercised by **no test**: `mem_worker_test.cpp` never constructs one, and
`grow_path_test.cpp` is unchanged (not in the diff). The plan's own item-4 test list omits it, so this is a
plan gap, not a coder deviation - but the `info_facts` string (mem_worker.hpp:430-445) is the contract with
`serve/server.py`'s INFO parser (serve/server.py:1886-1892: a `kv` without `=` is silently skipped), and a
malformed fact would drop from `/metrics` with no error anywhere (OBS-3). The finisher should pin the fact
keys/values (`step_host_decode_s`, `step_host_prefill_s`, `grow_stall_total`) - ideally against the parser's
shape - before the emission point is wired.

**N1 (LOW, no pin over the new glue surface).** `GrowPath::growth()` / `pregrow()` (grow_path.hpp:155-165)
have no test: `grow_path_test.cpp` is unchanged and the plan's Run-ONLY list named neither it nor any glue
extension. The delegation is one line and `PregrowGate` is tested directly, and the file still compiles
(this review rebuilt `grow_path_test` clean, did not run it per the plan), but the glue's own surface is
pinned by nothing. Same finisher class as M1.

**N2 (LOW, report accuracy).** The report's stale-comment list gives `include/strata/core/layer.hpp:474`,
`:488` and `include/strata/core/session.hpp:148`; the real paths are `engines/qfn/include/strata/core/...`
(line numbers verified correct at those paths). The touched-files table's line counts are off by one
(mem_worker.hpp 460 not 459; mem_worker_test.cpp 285 not 284). Harmless; noted so the record is exact.

**N3 (LOW, observation, no action demanded).** `PregrowGate`'s counters (`seq_`, `grow_stall_total_`,
`posts_`) and `StepHostClock`'s state are plain non-atomic fields (mem_worker.hpp:362-368, 447-457). Safe
under the documented design - the serve loop is the only caller, one step of a class in flight at a time -
and `MemWorker` itself is properly locked; but the gate's single-threaded use is a convention, not a
structure, and a future multi-threaded caller of `GrowPath::growth()` would race silently. The header's
"the serve loop is the only poster" note covers it in prose; fine as designed.

No blocking or major code defects. Specifically checked and sound:

- **Locks**: one mutex (`mu_`) in `MemWorker`; `post`/`drain`/`stop`/counters each take it once, never
  nested; the handler runs **outside** it (mem_worker.hpp:274-275), so a long job never blocks `post()`,
  and a handler that calls back into the worker cannot deadlock on the non-reentrant mutex. `stop()` sets
  `stopping_` under the lock, `notify_all`, joins; `run()` drains (processes until the queue empties) before
  returning (mem_worker.hpp:261-282) - pinned by the test's 200-job shutdown section
  (mem_worker_test.cpp:183-209). Full queue drops + counts instead of blocking (mem_worker.hpp:197-199),
  pinned by the test (mem_worker_test.cpp:164-181).
- **Threads / stdout**: one worker thread per `MemWorker`, created in the ctor, joined in `stop()`/dtor;
  the worker prints nothing, so no stdout interleaving with the serve loop is introduced; the test's only
  output is its final one-line summary.
- **Feature OFF is byte-identical**: every change is additive - the two headers are included by nothing in
  the engine build (`grow_path.hpp` is included only by its own test; no `pregrow`/`StepHostClock`/
  `MemWorker` reference in `generate.cpp` or `layer.cpp` beyond the pre-existing stale comments at
  layer.cpp:825, 1309, generate.cpp:18929); `host_arena.hpp` is comments-only; `CMakeLists.txt` adds only
  the new test target. The engine's compiled path is unchanged.
- **Generated file**: `serve/qfn_engine.py` and `serve/server.py` have a 0-line diff; the report's server
  claims verified in place - INFO `k=v` parsing at serve/server.py:1886-1892 and the spread of all info keys
  into the `/metrics` engine section at serve/server.py:7026 - so the "INFO facts -> /metrics, no Monitor
  change" mechanism is real, and `serve/` was correctly left untouched (no hand-edit of the generated file).
- **Tests exercise the change**: `mem_worker_test` pins the plan's three properties plus more - job ran on
  the worker's thread not the caller's (mem_worker_test.cpp:106-109), completions return through `drain()`
  and survive `stop()` (111-117, 198-201), steady state returns `kBacked` with no post/stall (130-133),
  under-watermark posts and does NOT stall (137-141), a non-fitting row returns `kStall` and counts exactly
  once (144-147), null-worker never posts (155-161), and both `arena_ensure` shapes run
  `HostArena::ensure_ahead` on the worker's thread against gpu::fake (211-281, with the report's three
  found-and-fixed defects' fixes visible: first job posted before the spin wait, `adopted_registered`
  waited on instead of the pre-work counter, range job honouring `ptr`/`grain`). No existing test was
  changed, deleted or weakened anywhere in the diff.
- **Report's call-site claims verified**: generate.cpp:18929-18932 (inline `session_host_arena_ensure` in
  slot_admit_fit's tail, comment already saying p3-mem-thread-pregrow moves it), layer.cpp:1305-1320
  (`qsa_host_arena_ensure`, PREFIX shape under the pool gate with the device quiet - the shape the new
  builder correctly refuses to post, mem_worker.hpp:124-130), and ARCH 2.3's "Mapping new memory (pre-grow,
  VMM map into unused VA) needs no quiet point" at ref/ARCH-saguaro.md:210 - the doc block's reasoning
  matches the architecture text.
- **No secrets, no outside-repo paths** in the diff (regex scan for /data, /tmp, /opt, key-ish tokens:
  clean); all paths in the code and report are repo-relative.

## GPU work owed to the manager (not runnable in this CPU-only worktree)

1. The engine's CUDA/HIP/Metal builds **with** item 3's rewiring landed (`generate.cpp:18931-18932`,
   `layer.cpp:1317` moved to posted `arena_ensure` jobs; the PREFIX shape kept on the caller's thread
   under the pool gate; an engine handler that maps the growth's VMM memory on the worker) - the
   mechanism here is unwired until then.
2. A real-backend run of the worker: a real VMM `back` map off the step, a real `cudaHostRegister`
   (`HostArena::ensure_ahead`) off the step, and the PREFIX-cycle shape staying on its thread.
3. CB2 G3 (`tools/maya_bench.py` + `needle_bench.py`, real engine on real hosts): `grow_stall == 0` and
   `saguaro_step_host_seconds` per step class - the report correctly does not claim these.
4. `tests/perf/step_overhead` (the plan's Run-ONLY list's second entry): needs
   `saguaro/q1-p3-step-overhead` (`0ea3c250f8`) folded in first (int-p3c), then the PERF-9 <= 0.2 us/row
   budget and the 2x-budget CI failure line can be checked against this branch.
5. M1/N1's pins (StepHostClock fact format, `GrowPath::growth` glue coverage) with the finisher's wiring.

## Process

Read-only review: `REVIEW-RESULT.md` is the only file written (it replaces the p3-grow-path review record
that lives in git history at `aedddf33d0`); no code edited, nothing else committed; named-path add only.
No GPU/engine/`nvidia-smi`; relative paths only; no `cd`, no `cd ..`, no `git stash`; no sub-agents; no
questions; temp/build artifacts confined to `scratch/` (the existing `scratch/build` was reused for the
plan-named test run); no attribution lines.

Rules checked: PERF-9, OBS-3 (ref/SPEC-saguaro.md:221, :205) - plus VER-6 for this review's own conformance
format; ARCH refs 2.1/2.2/2.3/2.4/5.6 (ref/ARCH-saguaro.md) as the plan names them. tools/review_lint.py
run on this file.