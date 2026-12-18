VERDICT: FIX-FIRST

# REVIEW-RESULT p3-mem-thread-pregrow (fifth review - the fourth fix pass's record) - a `mem` worker thread backs growth ahead of need, off the decode step

Scope: `git diff 5520717704b80c208e41882a11a2ca208be4ae9c..HEAD` on `saguaro/q1-p3-mem-thread-pregrow` -
10 files, +1837/-402 (`git diff --numstat`): `runtime/mem/include/saguaro/mem/mem_worker.hpp` (new,
467 lines), `runtime/mem/include/saguaro/mem/pregrow_wiring.hpp` (new, 135 lines),
`runtime/mem/tests/mem_worker_test.cpp` (new, 533 lines), `engines/qfn/src/program/grow_path.hpp`
(+28), `engines/qfn/tests/core/grow_path_test.cpp` (+57), `runtime/mem/include/saguaro/mem/host_arena.hpp`
(comments only), `CMakeLists.txt` (+11, the test seat), `REPORT-p3-mem-thread-pregrow.md`, `FIX-REPORT.md`,
and this `REVIEW-RESULT.md`. Against `PLAN-p3-mem-thread-pregrow.md`, `REPORT-p3-mem-thread-pregrow.md`,
`FIX-REPORT.md` (at `cc8fb1cb7a`) and the four prior `REVIEW-RESULT.md` records (at `860b71ae8a`,
`d2c5ac4394`, `c4408f0722`, `1ab8403031`, replaced here; all live in git history). The plan names no
PLAN-UPDATE / RCA as binding, and none exists: the plan file is unamended (0-line diff across the range),
no PLAN-UPDATE/AMENDMENT file exists on disk or in any branch's history, and the only `*RCA*` pathspec
hits are `docs/ORCA*.md` (the substring match), unrelated model docs. CPU-only review: no GPU, no engine,
no `nvidia-smi`; the only test module run is the plan-named `mem_worker_test`.

Since the fourth review (`1ab8403031`) the branch has exactly one commit, `cc8fb1cb7a`, and it changes no
code: it rewrites `FIX-REPORT.md` (the finding-by-finding record - every finding's disposition "not
changed, and why"). That is precisely what the fourth review said was right and predicted: "the coder has
exhausted this worktree, and no further coder action is demanded or possible in it ... a fourth coder
round on this tree would change nothing." The coder's fifth-round response confirms the prediction - it
landed nothing, re-verified every load-bearing claim at this HEAD (this review re-verified them again -
all exact, below), and carried the manager's worklist forward. The code under review is therefore
byte-identical to what the fourth review verified.

**The verdict is FIX-FIRST on the binding conformance rule alone (VER-6, ref/SPEC-saguaro.md:293; brief,
Ken 12-15): plan item 3 - "HostArena's `ensure_ahead()` and the VMM maps of growth move onto this
thread" - is still not landed at the call sites, and the coder's FIX-REPORT says so in as many words
("the two engine call sites ... are NOT moved", "this run landed nothing blind"). A required item missing
or deferred is FIX-FIRST whatever the reason given.** This is the fourth consecutive FIX-FIRST on this
single driver. The rule admits no exception and no amount of honest deferral records changes it, so this
review says plainly what the rule now means for this branch, as the fourth review did: **the coder has
again exhausted this worktree, no further coder action is demanded or possible in it, and a fifth coder
round would change nothing.** The disposition - route (a) land the rewiring where a toolkit exists (now
pure instantiation on top of the landed, pinned, mutation-checked handler), or route (b) re-scope the
plan text to what a CPU-only branch can deliver - is the **manager's** single call. This FIX-FIRST is the
conformance signal that keeps the loop honest until that call is made; it is not a demand for the
impossible.

Everything else is closed and re-verified here: the mechanism is sound (locks, threads, stdout,
feature-OFF, generated file - all below), the delivered handler is real and its safety pin is enforced
(mutation-checked by this review, independently, at this HEAD), and no existing test was changed,
weakened or turned to refusal anywhere in the diff (both test files are pure additions: numstat 57/0 and
533/0, zero deleted lines; no test changed from "answered" to "refused/fails" - the one refusal behaviour
in the diff, `PregrowWiring` refusing the PREFIX-shape job, is production behaviour the plan's own safety
rule (ARCH 2.3) requires, pinned by a new test, not a weakened one).

## Plan conformance

| # | Plan item | State |
| --- | --- | --- |
| 1 | `runtime/mem/include/saguaro/mem/mem_worker.hpp`: one thread, a job queue (back/unback/remap/arena ensure_ahead), completion posted back to the serve loop; never touches a stream the step is using | done (`065fb58f4a`). Re-verified at this HEAD: all four job kinds (mem_worker.hpp:63-68); `Job` carries no stream field at all (mem_worker.hpp:85-96) - the structural form of the rule; completions drained by the serve loop (mem_worker.hpp:210-219); one worker thread per instance (mem_worker.hpp:181), joined in `stop()`/dtor, which drains the queue before joining (mem_worker.hpp:221-231, :261-282) |
| 2 | In the step (the slot-fit region's growth check from p3-grow-path): per-row watermark post (<= 0.2 us), step only compares `pos + window <= backed_hi`; `saguaro_grow_stall_total` counted only on a real wait; export `saguaro_step_host_seconds` per step class (INFO facts -> /metrics; no Monitor change) | done at the glue layer (`eef15d03ba`), pinned (`872323269c`) and carrying the SPEC metric names (`e2f3cf8b5c`): `PregrowGate::check` is exactly ARCH 2.2's two lines (mem_worker.hpp:330-349; the ARCH text re-read at ref/ARCH-saguaro.md:192-193 - "pos + window <= backed_hi ?  else wait on the pre-grow (counted)" / "backed_hi - pos < 4096 cells ? post a back job to `mem` (off the step)"), `GrowPath::growth()` delegates to it (grow_path.hpp:155-159, accessors :163-164, member :187), `StepHostClock::info_facts` emits `saguaro_step_host_seconds_decode` / `saguaro_step_host_seconds_prefill` / `saguaro_grow_stall_total` (mem_worker.hpp:436-452), pinned against the server parser's exact shape (the mirror at mem_worker_test.cpp:118-135 re-read token-for-token against serve/server.py:1886-1891 - whitespace split, first-`=` partition, silent skip, `int(v)` digits path - exact; serve/server.py:7026 spreads the info keys into the `/metrics` engine section, re-verified). Caveats carried: the slot-fit glue is itself still unwired into the engine (inherited base state, p3-grow-path's deferred wiring the manager accepted - item 3's wiring class, not a new deferral), so nothing posts or emits at runtime yet; the <= 0.2 us/row budget is `step_overhead`'s to measure after the fold |
| 3 | HostArena's `ensure_ahead()` and the VMM maps of growth move onto this thread | **missing - deferred by the coder (the FIX-FIRST driver, fourth consecutive).** Delivered: `PregrowWiring` (`59c914aa71`, pregrow_wiring.hpp) - the ONE handler the engine instantiates: arena_ensure range/PIECES (`grain > 0`) -> `HostArena::ensure_ahead(ptr, bytes, grain)` on the worker's thread; arena_ensure chunk -> `ensure_ahead(node, bytes)` on the worker's thread; arena_ensure range with `grain == 0` (the PREFIX shape) -> REFUSED (`ok=false`, pregrow_wiring.hpp:103) - the ARCH 2.3 rule enforced by the handler, not only documented by the builders (mem_worker.hpp:124-130); back/unback/remap -> the engine's injected VMM hook on the worker's thread, refused-not-lost without one (pregrow_wiring.hpp:117-123). Pinned by 22 checks (mem_worker_test.cpp:425-529, 85 total); the refusal pin mutation-checked - independently, by this review, at this HEAD (below). NOT delivered: the call sites - `engines/qfn/src/program/generate.cpp:18931-18932` (the inline `strata::core::session_host_arena_ensure(...)` in slot_admit_fit's tail, re-read at this HEAD; the comment at :18929 already saying p3-mem-thread-pregrow moves it) and `engines/qfn/src/core/layer.cpp:1317` (`qsa_host_arena_ensure`'s definition, the PREFIX shape that must not move) still run their ensures inline, and nothing in the engine instantiates `PregrowWiring` (whole-tree grep: included by `mem_worker_test.cpp` only). The FIX-REPORT records the why-not (evidence re-verified below) and the concrete finisher remainder; the manager decides finish-vs-rescope |
| 4 | CPU tests on gpu::fake: jobs run off the caller's thread, stall counted only when the watermark is crossed, shutdown drains. Run ONLY those + `step_overhead` | done for the test itself (`01dc426ebc`, extended `872323269c`, `59c914aa71`): `mem_worker_test` covers the plan's list plus drop-on-full-queue, both arena shapes, the INFO-facts pin and the wiring pin (mem_worker_test.cpp:166-529). Re-verified by this review: `ctest -R "^mem_worker_test$"` 1/1 passed, "85 checks passed" on 10 back-to-back direct runs (2 + 8), 0 failures; the wiring's PREFIX-refusal pin mutation-checked by this review (below). The `step_overhead` run **cannot be satisfied on this branch**: `tests/perf/` does not exist here (re-verified) - the plan assumed `saguaro/q1-p3-step-overhead` (`0ea3c250f8`) folded in first; disclosed (report open question 1). Plan/tree mismatch for the manager, not a coder omission |
| - | REPORT with "Rules checked" (PERF-9, OBS-3) + CB2 G3 (grow_stall 0, step host seconds) | done (`7966756c9a`, amended `1ee4fc014f`, `e2f3cf8b5c`; FIX-REPORT `461470e55a`, `f3c4fd3875`, `cc8fb1cb7a`): the report carries both sections and correctly does not claim the G3 numbers (they need the real engine on real hosts); every commit the reports cite exists (18 hashes checked, all present) |

## The FIX-FIRST driver - item 3's call sites: evidence re-verified at this HEAD

Every piece of evidence in the FIX-REPORT's F1 section was re-verified by this review, not carried:

- **The call sites are unchanged and still inline.** `generate.cpp:18931-18932`: the loop and the
  inline `strata::core::session_host_arena_ensure(...)` in slot_admit_fit's tail; `layer.cpp:1317`:
  `qsa_host_arena_ensure`'s definition - the PREFIX shape that cycles a standing registration under
  the pool gate with the device quiet and must stay on the caller's thread (the rule mem_worker.hpp:124-130
  records; the builders and the handler both correctly refuse to post it). 0-line diff on both files
  across the whole range (`git diff --numstat`: neither appears).
- **Nothing in the engine instantiates the handler.** Whole-tree grep (excluding scratch/):
  `pregrow_wiring.hpp` / `PregrowWiring` appear only in the header itself and `mem_worker_test.cpp`
  (:32, :426, :456, :521). `mem_worker.hpp` is included by `pregrow_wiring.hpp` (:43), the test (:31)
  and `grow_path.hpp` (:25); `grow_path.hpp` is included by `grow_path_test.cpp` only (:19). No engine
  TU references any of the new symbols - which is also exactly why feature-OFF is byte-identical (below).
- **The rewiring cannot be compiled in this worktree.** `which` finds only `g++`, `cmake`, `ninja` - no
  `nvcc`, no `hipcc`, no `clang++`; the engine's binary target `maya` (`add_executable(maya
  src/program/generate.cpp)`, CMakeLists.txt:1045) sits inside `if(MAYA_ENABLE_CUDA OR MAYA_ENABLE_HIP)`
  (CMakeLists.txt:739); the existing `scratch/build` (all three backends OFF per CMakeCache:706/:709/:713)
  has **0** `generate.cpp` entries in its `compile_commands.json`; the gpu::fake stub is incomplete for
  `generate.cpp` by design (the base FIX-REPORT F1 counted 81 stub-gap errors under `-fsyntax-only`).
  Landing production rewiring that cannot be compiled, let alone run, unattended is not a change anyone
  can stand behind - the base FIX-REPORT F1's reasoning (`5520717704`, the identical rewiring at the
  identical two call sites, deferred there too and accepted in the base review), which this review cites
  approvingly.
- **The disposition is the manager's, unchanged from the fourth review.** Route (a): land the rewiring
  where a toolkit exists - the fix passes shrank this to its mechanical remainder (the handler exists,
  compiles under `maya_warnings`, is pinned and mutation-checked, so the finisher inherits a verified
  contract: instantiate one `PregrowWiring` beside the serve loop with the engine's `host_arena()` and
  its VMM hook, attach the gate (`GrowPath::pregrow().set_worker(&worker)`), post the safe shapes at
  `generate.cpp:18931-18932` instead of the inline ensure (wait path kept for refusals), keep the
  PREFIX shape on the caller's thread under the pool gate, bracket the steps with `StepHostClock` and
  emit its facts under the SPEC names). Route (b): re-scope the plan text to what a CPU-only branch can
  deliver. Neither is coder work.

## What this review re-verified (CPU only, one at a time)

- **`mem_worker_test` - the plan-named module (item 4).** Build current at HEAD (`cmake --build`),
  `ctest --test-dir scratch/build -R "^mem_worker_test$" --output-on-failure` **1/1 passed** (0.06 s),
  then the binary run directly 10 times: "mem_worker_test: 85 checks passed" every time, 0 failures
  (`scratch/review_r7_run1..8.txt`, `scratch/review_r7_run2.txt`) - the threading assertions are not
  flaky.
- **The wiring's PREFIX-refusal pin, mutation-checked by this review independently** (the coder's
  mutation was self-reported; this review does not take it on trust): a scratch copy of
  `pregrow_wiring.hpp` with the `grain == 0` refusal line removed (`scratch/mut_r7/`, no repo file
  touched - `git status` clean afterwards), compiled with the mutated include path taking precedence,
  **FAILS at the pin** ("FAIL: wiring: the PREFIX shape (grain == 0) was REFUSED by the handler",
  rc 1); the control built from the unmutated tree with the same command line passes (85 checks, rc 0).
  The test really exercises the change.
- **`grow_path_test` rebuilt clean** (rc 0) at this HEAD. **Not run** - the plan's Run-ONLY list names
  `mem_worker_test` + `step_overhead` only, and `step_overhead` does not exist on this branch
  (`tests/perf/` absent, re-verified; needs `0ea3c250f8` folded - plan/tree mismatch, disclosed).
- **No test weakened, no refusal introduced, nothing turned from answered to fails.**
  `git diff --numstat` over the range: both test files are pure additions (57/0 and 533/0, zero deleted
  lines); every existing check in `grow_path_test.cpp` is untouched; the only refusal in the diff is
  `PregrowWiring`'s PREFIX-shape refusal (pregrow_wiring.hpp:103), which is the plan's own safety rule
  (ARCH 2.3) enforced in production and pinned by a new test - not a test behaviour change.
- **Locks: no nested acquire of a non-reentrant lock.** `MemWorker` has one mutex (`mu_`,
  mem_worker.hpp:286); the handler runs OUTSIDE it (mem_worker.hpp:274-275), so a long job never makes
  the step wait on `post()` and a handler that takes another lock (the wiring's `HostArena::ensure_ahead`
  takes the arena's own mutex, on the worker's thread) never nests with `mu_`; `post()` takes `mu_`,
  drops-and-counts on a full queue instead of blocking, notifies outside the lock (mem_worker.hpp:193-206);
  `drain()` is non-blocking (mem_worker.hpp:210-219); `stop()` releases `mu_` before joining
  (mem_worker.hpp:223-231) - no deadlock with the worker's own completion push; the gate/clock counters
  are non-atomic but the single-serve-loop use is documented (carried I1, no action demanded).
  `PregrowWiring` adds no lock, no thread, no stream (a `Job` carries no stream - the structural rule
  holds through the handler); its dtor stops the worker before the captured arena/hook die (declared
  last, destroyed first - pregrow_wiring.hpp:128-132, plus the explicit stop at :72 - correct).
- **Threads and stdout.** One `std::thread` per `MemWorker` (mem_worker.hpp:181), joined in
  `stop()`/dtor; the worker prints nothing - `MemWorker`, `PregrowGate`, `StepHostClock` and
  `PregrowWiring` contain no I/O (`snprintf` into a local buffer only, mem_worker.hpp:436-452), so no
  stdout line interleaving is possible from the worker; the test prints once, on the caller's thread, at
  the end (mem_worker_test.cpp:531).
- **Feature-OFF is byte-identical.** All changes are additive; `generate.cpp`, `layer.cpp`,
  `engines/qfn/include/strata/core/*` and `serve/` have 0-line diffs across the range; no engine TU
  includes `mem_worker.hpp` / `pregrow_wiring.hpp` / `grow_path.hpp` (include graph above);
  `CMakeLists.txt` adds only the `mem_worker_test` target (CMakeLists.txt:2346-2356, inside
  `MAYA_BUILD_TESTS`); `host_arena.hpp` is comments-only; the engine's compiled path is unchanged.
- **Generated file: untouched.** `serve/qfn_engine.py` 0-line diff (no hand-edit, no generator run
  needed - the emission point is still unwired, so no engine behaviour changed); `serve/server.py`
  0-line diff (its parser was only READ; the INFO-facts mechanism verified real at serve/server.py:1886-1891
  and :7026).
- **No paths outside the repo, no secrets.** Regex scan of the full diff for `/data/`, `/home/`,
  `/Users/`, `/root/`, `/tmp/`, `/opt/` and key-ish tokens (`password`, `secret`, `token`, `api_key`,
  `PRIVATE`): the only hits are the reports' own prose about this scan and the test's parser-shape
  comments.
- **The reports' factual claims spot-checked and exact**: the server parser mirror (token-for-token),
  the `maya` target gating (CMakeLists.txt:739/:1045), the 0-entry `compile_commands.json`, the call
  sites (generate.cpp:18931-18932, layer.cpp:1317), the stale comments the coder declines to edit
  (layer.cpp:825/:1309, generate.cpp:18929, layer.hpp:474/:488, session.hpp:148 - all re-read, all
  saying "p3-mem-thread-pregrow moves it to the mem thread", left as-is on the recorded rationale), and
  every commit the REPORT and FIX-REPORT cite (18 hashes, all present). SPEC line numbers verified:
  OBS-3 at ref/SPEC-saguaro.md:205, PERF-9 at :221, VER-6 at :293; ARCH 2.2's step loop at
  ref/ARCH-saguaro.md:192-193, ARCH 2.3's "Mapping new memory ... needs no quiet point" at :210,
  ARCH 2.4's budget rows at :225/:227 and "reports `saguaro_step_host_seconds` per step class" at :241.

## Findings by severity

**FIX-FIRST (the single driver):**

- **F1 - plan item 3 is not landed at the call sites; deferred by the coder** (see the section above and
  the conformance table). Per VER-6 and the brief's binding rule, a required item missing or deferred is
  FIX-FIRST whatever the reason given; the reason here is honest, re-verified at this HEAD, and identical
  in class to the base's own accepted deferral. The coder owes nothing further in this tree - its
  `cc8fb1cb7a` record is accurate in every claim this review checked - and the manager decides
  finish-vs-rescope. This is the fourth consecutive FIX-FIRST on this driver: the manager's disposition
  is now the only thing standing between this branch and a merge verdict, and a further coder round on
  this tree would change nothing (the fifth round just confirmed it).

**INFO (no action demanded):**

- **I1 (carried)** - the gate/clock counters are plain non-atomic fields (mem_worker.hpp:362-368,
  :460-464), safe under the documented single-serve-loop-thread use (mem_worker.hpp:396); correctly not
  actioned - atomics would tax the PERF-9 per-row hot path. (The `MemWorker` counters are all taken under
  `mu_` and are atomic-safe by construction.)
- **I2 (carried)** - `grow_path.hpp` is still unwired into `generate.cpp` (included by its test only);
  inherited base state, item 3's wiring class, not a new deferral.
- **I3** - the six stale engine comments (layer.cpp:825/:1309, generate.cpp:18929,
  engines/qfn/include/strata/core/layer.hpp:474/:488, engines/qfn/include/strata/core/session.hpp:148)
  promise what the call sites do not yet do; deliberately left with the recorded rationale (editing them
  without moving the calls would make them wrong in the other direction). They become true exactly when
  the manager lands the rewiring - kept on the finisher's checklist.
- **I4 (observation only)** - `MemWorker::stop()` (mem_worker.hpp:223-231) called from inside a handler
  would join its own thread (`std::system_error`; the handler runs ON the worker's thread,
  mem_worker.hpp:274-275). No caller in the tree or plan does this (shutdown is the serve loop's;
  `PregrowWiring`'s dtor stops from the owner thread, pregrow_wiring.hpp:72). Noted only so the
  finisher's wiring does not invent such a path.
- **I5 (carried)** - the literal Prometheus text-format rows for the two metric families remain owed
  only if the Monitor ever wants them as such; no consumer in this tree reads these keys today, and the
  `/metrics` contract is met by name through the INFO-facts channel (report open question 4, answered).
- **I6 (new, this review)** - the plan's reference section points at paths this worktree does not have:
  the `arch-next/` prefix (SPEC/ARCH actually live under `ref/`), `arch-next/p3/P3-BREAKDOWN.md`
  (absent from the whole tree - glob empty) and `REPORT-p3-host-arena.md` (absent - glob empty);
  `REPORT-p3-grow-path.md` is present at the root. These are references, not binding PLAN-UPDATEs/RCA
  (the plan names none), and the numbered items - the binding ones - are unaffected, but this is the
  same plan/tree mismatch class as `step_overhead` (item 4): the plan text assumes a tree layout this
  branch does not have. Recorded for the manager alongside the F1 disposition; the finisher's route (a)
  work is unaffected (it cites the landed code, not the absent docs).

## GPU / toolkit work owed to the manager (never run here - the cards serve other work)

1. **The disposition on F1** - the manager's single call: route (a) land the rewiring where a toolkit
   exists (the finisher inherits the landed, pinned, mutation-checked `PregrowWiring` handler - pure
   instantiation plus the two call sites, per the remainder above), or route (b) re-scope the plan text
   to what a CPU-only branch can deliver (I6's absent reference docs would be re-scoped or restored in
   the same pass).
2. **The engine's CUDA/HIP/Metal builds WITH item 3's call sites rewired**: instantiate one
   `PregrowWiring` (main()/session state) with the engine's `host_arena()` and its VMM map hook; attach
   the gate (`GrowPath::pregrow().set_worker(&worker)`); `generate.cpp:18931-18932` posts the safe-shape
   arena-ensure jobs instead of the inline `session_host_arena_ensure` (wait path kept for refusals);
   `layer.cpp:1317`'s PREFIX shape stays on the caller's thread under the pool gate; bracket the steps
   with `StepHostClock` and emit its `info_facts` (SPEC names, `e2f3cf8b5c`) on the INFO line at the step
   boundary. Then the toolkit build.
3. **A real-backend run of the worker**: a real VMM `back` map off the step (through `PregrowWiring`'s
   hook), a real `cudaHostRegister` (`HostArena::ensure_ahead`, both shapes) off the step, and the
   PREFIX-cycle shape staying on its thread.
4. **CB2 G3** (`tools/maya_bench.py` + `needle_bench.py`, real engine on real hosts): `grow_stall == 0`
   and `saguaro_step_host_seconds` per step class - the report correctly does not claim these.
5. **`tests/perf/step_overhead`** (the plan's Run-ONLY list's second entry): needs
   `saguaro/q1-p3-step-overhead` (`0ea3c250f8`) folded in first (int-p3c), then the PERF-9 <= 0.2 us/row
   budget and the 2x-budget CI failure line can be checked against this branch.
6. **`grow_path_test`'s first run** (never run on this branch, per the Run-ONLY list) and re-running the
   M1/N1/wiring pins with the finisher's wiring in place.
7. **The finisher's checklist from the INFO findings**: the six stale comments (I3) become true exactly
   when the rewiring lands - keep them until then; the wiring must never call `MemWorker::stop()`
   from inside a handler (I4: that would be a self-join); and the plan's reference paths (I6) should be
   corrected or the docs restored when route (b) is taken.

## Review-process conformance

CPU only: no GPU, no CUDA/HIP test binary, no engine started, no `nvidia-smi`; the GPU work is listed
above. Stayed inside the worktree: relative paths only; `scratch/` (gitignored) for the build runs and
the mutation check - `git status` clean after, no repo file touched. Ran the plan's test module
(`mem_worker_test`) one at a time - the only module run; `grow_path_test` was rebuilt, not run, per the
Run-ONLY list. Did not edit `serve/qfn_engine.py` (untouched) or any code at all - this review wrote only
this `REVIEW-RESULT.md` (named-path commit; the prior records live in git history at `860b71ae8a`,
`d2c5ac4394`, `c4408f0722` and `1ab8403031`). No sub-agents. No `cd`/`cd ..`, no `git stash`, no
`pkill -f`/`pgrep -f`. No attribution lines.

Rules checked: PERF-9, OBS-3 (ref/SPEC-saguaro.md:221, :205); VER-6 (ref/SPEC-saguaro.md:293) for the review's own conformance format; ARCH 2.1/2.2/2.3/2.4/5.5/5.6 (ref/ARCH-saguaro.md).