VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT - p3-mem-thread-pregrow (sixth review, the fifth fix pass's record)

Read-only review of `git diff 5520717704..HEAD` (14 files, +2139/-406) against
PLAN-p3-mem-thread-pregrow.md (incl. the MANAGER DECISION of 12-18), REPORT-p3-mem-thread-pregrow.md and
FIX-REPORT.md (99a1a0eb43), with every load-bearing claim re-verified first-hand at this HEAD, CPU only
(no GPU binary, no engine, no nvidia-smi; relative paths only; the plan's named modules run one at a time).

Since the fifth review (b700fd969e) the branch has three commits: `285322aecb` (the fake's compat surface
completed, so the engine's growth-path TUs compile-check cpu-only), `dded2cf010` (item 3's call sites
LANDED - the pieces tail of `qsa_host_arena_ensure` posts the safe-shape arena-ensure jobs onto the mem
worker, refusal falls back to the inline ensure) and `99a1a0eb43` (this pass's FIX-REPORT). The fifth
review's FIX-FIRST driver (item 3 not landed) is answered by landing, not by deferral; the manager's
12-18 decision (PLAN:17-20) had re-scoped item 3 to the PregrowWiring handler + pin + tests and routed the
call-site moves to a follow-up (p3-pregrow-wiring) - see M1 for the one scope question that raises, which
is the manager's call, not a coder defect.

## What this review re-verified itself (not carried on trust)

- **The landing (dded2cf010) touches only `engines/qfn/src/core/layer.cpp` (+32/-1) and
  `engines/qfn/include/strata/core/layer.hpp` (+18/-1)** (`git diff --stat`): `pregrow_wiring()`
  (layer.cpp:1316-1319) is a function-local static - a magic static over the leaked `host_arena()`
  (layer.cpp:1287-1304, `new`, never deleted, so the reference cannot dangle) with a NULL VMM hook -
  called from exactly ONE place, the pieces tail (layer.cpp:1428; whole-tree grep). The tail posts each
  piece's safe-shape job (`grain = kHostPiece` = `kSplitCopyBytes` = 2 MiB > 0, layer.cpp:737,
  split_copy.hpp:15) via `post_arena_ensure_range` and, on a refused post, runs the identical inline
  `ensure_ahead` with the same arguments (layer.cpp:1432-1433) - refusal behaviour is today's exactly.
  The tail then drains the worker's completions in bounded batches (layer.cpp:1435-1438; the backlog is
  bounded by what was posted since the last tail, so the loop cannot spin unboundedly).
- **The PREFIX shape is untouched**: the prefix branch (layer.cpp:1339-1417) is 0 lines in the diff, and
  the handler refuses a `grain == 0` range job as well (pregrow_wiring.hpp:100-107), so a mis-posted
  PREFIX job can never run on the worker (pinned by the wiring's 22 checks, mutation-checked in the
  fifth review; the test files are unchanged in this pass).
- **Sole caller chain re-grepped**: generate.cpp:18932 (`slot_admit_fit`'s tail) ->
  session.cpp:217-223 (`session_host_arena_ensure`) -> layer.cpp:1333 (`qsa_host_arena_ensure`) - all
  serve-loop thread, so the serve loop is the only poster and the only drainer, per MemWorker's rule.
  `fork()` appears only in test TUs (grep over engines/qfn/src), never on the serve path, so there is no
  fork-after-post hazard.
- **Feature-OFF byte-identical**: `host_arena_on()` false -> early return (layer.cpp:1335) before the
  tail -> `pregrow_wiring()` never called -> the static is never constructed -> no thread. `serve/`,
  `engines/qfn/src/program/generate.cpp`, `engines/qfn/src/core/session.cpp` are 0-line diffs across the
  whole range; the only engine TUs that changed in this pass are layer.cpp/layer.hpp, and the behaviour
  change is reachable only with the arena feature ON and a pieces-mode pool.
- **The -fsyntax-only claim reproduced independently** (the command recorded at FIX-REPORT:182-184):
  generate.cpp, layer.cpp AND session.cpp all pass `g++ -std=c++20 -fsyntax-only` with the fake's include
  path, `-DSTRATA_VERSION="0.0.0"`, at rc 0 with 0 errors (logs under scratch/rev_r8/). The rewiring is
  compile-verified; it is NOT link-verified and NOT run (no toolkit here - which finds only g++/cmake/ninja).
- **The fake's compat additions (285322aecb) are purely additive and inert**: new names mirroring the
  metal_compat header's numbering/shapes; the one special case added to an existing function
  (`cudaDeviceGetAttribute` answering attr 91, src/gpu/fake/compat/cuda_runtime.h:100-107) keys a name no
  existing fake consumer could have used before (91 was not in the enum at the base); no fake test links
  the engine's TUs. All fake-dependent targets rebuild clean at this HEAD (maya_gpu_fake, gpu_fake_test,
  both expert-cache tests, grow_path_test, host_arena_test, mem_worker_test - rc 0; built only, not run,
  per the plan's Run-ONLY list).
- **Locks / threads / stdout**: one mutex (`mu_`), never nested - `post()` is non-blocking and drops +
  counts on a full queue (mem_worker.hpp:193-207), the handler runs OUTSIDE the mutex
  (mem_worker.hpp:274-278), `drain()` is non-blocking (:210-218), `stop()` releases before join (:221-230).
  The only lock order the landing adds is g_host_mu (held by the tail) -> mu_ (post/drain), one-way: the
  worker's handler takes only the arena's own mutex, never g_host_mu or mu_, so no cycle. The handler
  runs `HostArena::ensure_ahead` under the arena's mutex - the same mutex the inline path always took, so
  no new lock order against the Ledger either. One thread per worker, joined in `stop()`/dtor;
  `~PregrowWiring` drains then joins (pregrow_wiring.hpp:72), `worker_` declared last so it is stopped
  before the arena reference and hook die (pregrow_wiring.hpp:128-132). No I/O anywhere in the four types
  (`StepHostClock::info_facts` builds strings only, mem_worker.hpp:436-451), so no stdout interleaving.
- **The plan-named test module**: `ctest --test-dir scratch/build -R "^mem_worker_test$"` 1/1 passed;
  the binary run 5 more times back to back - "85 checks passed" every time, 0 failures (the threading
  assertions are not flaky). `grow_path_test` and `host_arena_test` rebuilt clean (not run, per the
  Run-ONLY list). `step_overhead` remains unsatisfiable on this branch (`tests/perf/` absent - the plan
  assumed `0ea3c250f8` folded; disclosed in the report, a plan/tree mismatch, carried as INFO below).
- **No test weakened**: both test files are pure additions over the base (grow_path_test.cpp +57/-0,
  mem_worker_test.cpp +533/-0) and are UNCHANGED in this pass (the three new commits touch no test file).
  No test turned from answered to refused; the one refusal in the diff (the handler's PREFIX-shape
  refusal) is the plan's own ARCH 2.3 safety rule enforced in production and pinned by a new test.
- **Generated files / serve**: `serve/qfn_engine.py` and `serve/server.py` are 0-line diffs across the
  whole range (no hand-edit of the generated file, no generator run owed); the INFO-facts mechanism the
  report claims reaches `/metrics` by name was re-checked at mem_worker.hpp:436-451 against
  serve/server.py's parser (:1886-1891) and spread (:7026). No secrets and no outside-repo paths in the
  diff. `git status` clean before and after this review (scratch/ only).
- The plan's reference section still points at `arch-next/` paths this worktree lacks (SPEC/ARCH live
  under `ref/`); references, not binding PLAN-UPDATEs - carried as INFO (I6), as in the fifth review.

## Findings, by severity

### M1 (the manager's single call - the landing exceeded the 12-18 re-scope's routing)

The manager's decision (PLAN:17-20) re-scoped item 3 for this branch to "the PregrowWiring handler, its
safety pin and tests (all landed and verified)" and routed "moving the two call sites ... [as] a separate
follow-up, p3-pregrow-wiring, whose CUDA build the manager runs". The coder did not stop at the
re-scoped half: `285322aecb` made the engine's growth-path TUs compile-check cpu-only and `dded2cf010`
landed the call sites HERE, on this branch, compile-verified but not link-verified and not run (no
toolkit exists here; the FIX-REPORT records this honestly, FIX-REPORT:100-104, and poses the disposition
to the manager: accept the landing, or route it to the follow-up). This is NOT a FIX-FIRST driver, for
three reasons: (a) the manager's decision says "Do not FIX-FIRST on item 3 again", and item 3's
re-scoped requirement (handler + pin + tests) is fully landed and pinned (59c914aa71); (b) the landing
is additive, behaviour-preserving on every refusal path, and every safety fact above re-verifies;
(c) the brief's FIX-FIRST trigger is a required item missing or deferred, and nothing is missing or
deferred - item 3 is over-delivered, not under. What remains is the manager's scope call: accept
`dded2cf010` on this branch (then p3-pregrow-wiring becomes redundant or reduces to the VMM hook + gate
attachment), or move the landing to the follow-up where the manager runs the CUDA build. The coder has
done everything a coder pass can do here; no further coder action is demanded.

### INFO (carried, none blocking)

- **I1** - gate/clock counters non-atomic (mem_worker.hpp:362-368, :460-464 per FIX-REPORT): the
  documented single-serve-loop design; the fifth review said no action and the landing adds no hot-path
  counter access (the tail's post/drain take mu_ inside MemWorker). Correctly not actioned.
- **I2** - `grow_path.hpp` still unwired into generate.cpp (inherited from p3-grow-path, accepted in its
  review): the gate's live attachment and the StepHostClock bracketing + emission remain the finisher's.
  The tail's drain (layer.cpp:1435-1438) is recorded by the coder as this pass's stopgap for the
  completion backlog until the glue's step-boundary drain takes consumption over.
- **I3** - stale comments deliberately left (layer.cpp:1324-1325, generate.cpp:18928-18929 and the four
  others listed in REPORT open question 2): with the pieces tail now posted, "p3-mem-thread-pregrow moves
  it to the mem thread" is partly true; the finisher writes the final wording with the glue.
- **I4** - `stop()`-from-handler would self-join: re-verified no caller in the tree (whole-tree grep: the
  test's shutdown check + the wiring's dtor/wrapper only, nothing from a handler). Observation carried.
- **I5** - literal Prometheus text-format rows for `saguaro_step_host_seconds` / `saguaro_grow_stall_total`
  are owed only if the Monitor wants them as such; `/metrics` is met by name (the INFO facts emit under
  the SPEC's own keys and the server spreads them verbatim).
- **I6** - the plan's reference section points at `arch-next/` paths this worktree lacks (SPEC/ARCH under
  `ref/`; `arch-next/p3/P3-BREAKDOWN.md` and REPORT-p3-host-arena.md absent): plan/tree mismatch, same
  class as step_overhead, recorded for the manager with the M1 disposition.
- **I7 (new, trivial)** - `src/gpu/fake/compat/cuda_runtime.h` still ends without a trailing newline
  (pre-existing style; the diff inherits it). Cosmetic.
- **step_overhead** - the plan's Run-ONLY list names it; `tests/perf/` does not exist on this branch (the
  plan assumed `0ea3c250f8` folded via int-p3c). Unsatisfiable here, disclosed, not a coder omission; it
  becomes runnable only after the fold. Carried, as in the five prior reviews.

## GPU / toolkit work owed to the manager (listed, none run here)

1. The M1 disposition: accept `dded2cf010` on this branch, or route it to p3-pregrow-wiring.
2. The toolkit build (CUDA/HIP) - the first real link check of the rewiring (this tree has no
   nvcc/hipcc/clang++).
3. The real-backend worker run: pieces-mode registration observed off the step, the refusal fallback,
   the tail's drain.
4. CB2 G3 numbers (`grow_stall` 0, step host seconds) - noting its dependency on the glue's gate
   attachment (I2).
5. `step_overhead` after the `0ea3c250f8` fold.
6. `grow_path_test`'s first run + the M1/N1/wiring pins re-run with the finisher's wiring.
7. The finisher's checklist: the VMM hook at `pregrow_wiring()`'s construction line (layer.cpp:1317's
   null hook), the gate attachment, StepHostClock bracketing + emission, the tail-drain's supersession,
   the six comments (I3), the I4 rule, I6.

## Plan conformance

| Item | Requirement (PLAN-p3-mem-thread-pregrow.md) | Status |
| --- | --- | --- |
| 1 | `mem_worker.hpp`: one thread, job queue (back/unback/remap/arena ensure_ahead), completions to the serve loop, never touches a stream the step uses | done (`065fb58f4a`; metric-name rename `e2f3cf8b5c`) - `Job` carries no stream at all, the structural form of the requirement |
| 2 | the step's growth check: per-row watermark compare, post instead of stall, `saguaro_grow_stall_total` + `saguaro_step_host_seconds` per step class as INFO facts | done at the glue layer (`eef15d03ba`, `872323269c`, `e2f3cf8b5c`): `PregrowGate` + `GrowPath::growth()` + `StepHostClock::info_facts` under the SPEC names; the live attachment is the inherited unwired-glue class (I2), the same state p3-grow-path's review accepted |
| 3 | HostArena's `ensure_ahead()` and the VMM maps of growth move onto this thread - RE-SCOPED 12-18 to the PregrowWiring handler + safety pin + tests, call-site moves routed to follow-up p3-pregrow-wiring | done - the re-scoped half landed and pinned (`59c914aa71`, 22 checks, mutation-checked); the coder additionally landed the call sites on this branch (`285322aecb` + `dded2cf010`, compile-verified, refusal-fallback behaviour-preserving, all facts re-verified above) - the scope question is M1, the manager's single call, per the manager's own "Do not FIX-FIRST on item 3 again" |
| 4 | CPU tests on gpu::fake (jobs off the caller's thread, stall counted only on watermark crossing, shutdown drains); run ONLY those + step_overhead | done (`01dc426ebc`, `872323269c`, `59c914aa71`; 85 checks, re-run here ctest 1/1 + 5 direct runs 0 failures); the step_overhead run is unsatisfiable on this branch (`tests/perf/` absent - plan assumed `0ea3c250f8` folded; plan/tree mismatch, disclosed, carried as INFO) |
| 5 | REPORT with "Rules checked" (PERF-9, OBS-3) + CB2 G3 | done (REPORT-p3-mem-thread-pregrow.md "Rules checked" section; FIX-REPORT.md; CB2 G3 stated as not measurable here, numbers owed to the manager's real-host run) |

No PLAN-UPDATE / AMENDMENT / RCA is named by the plan or present in the worktree; the manager's 12-18
decision in the plan text is the only amendment-class instruction and is honoured (item 3 is not
FIX-FIRST-ed again).

## Rules checked

PERF-9, OBS-3 (ref/SPEC-saguaro.md:221, :205); VER-6 for this review's own format (ref/SPEC-saguaro.md:293);
ARCH 2.1/2.2/2.3/2.4/5.5/5.6 (ref/ARCH-saguaro.md). tools/review_lint.py run on this file: OK.

Process: REVIEW-RESULT.md the only file written and committed (named-path add, never `git add -A`); no code
edited; no GPU/engine/nvidia-smi; relative paths only; scratch/ for the runs (git status clean after); no
sub-agents; no questions asked; no Co-Authored-By / Claude-Session / Assisted-by lines.