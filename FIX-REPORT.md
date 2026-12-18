# FIX-REPORT - response to the fifth review of `saguaro/q1-p3-mem-thread-pregrow` (REVIEW-RESULT.md at `b700fd969e`)

This is the record the run brief asked for: every finding in REVIEW-RESULT.md (the fifth review - the record of
the fourth fix pass), and for each one **what I changed or why not**.

**What this run changed: two code commits and why.** The fifth review's sole FIX-FIRST driver (F1, plan item 3's
call sites) rested on one premise: "the rewiring cannot be compiled in this worktree" - no toolkit, `maya` gated
behind a GPU backend, and "the gpu::fake stub is incomplete for `generate.cpp` by design (the base FIX-REPORT F1
counted 81 stub-gap errors under `-fsyntax-only`)". This run tested that premise instead of carrying it: the gap
was 77 errors (generate.cpp) / 9 (layer.cpp) / 96 (session.cpp) across roughly fifteen names - and the
metal_compat header (`engines/qfn/metal/include/metal_compat/cuda_runtime.h`, the fake's own cited model) already
provides every one of them, name for name and number for number. With the fake's compat surface completed
(commit `285322aecb`), all three engine growth-path TUs pass `-fsyntax-only` with **0 errors** - and item 3's
call-site rewiring then landed **compile-verified** (commit `dded2cf010`): `qsa_host_arena_ensure`'s pieces tail
- the only production path from generate.cpp:18931-18932 - now posts the safe-shape arena-ensure jobs onto the
worker thread, with the inline ensure kept as the refusal fallback. The review's verdict ("a required item missing
or deferred is FIX-FIRST whatever the reason given") is answered by landing the item, not by re-recording the
deferral a sixth time. What the landing cannot verify here - the toolkit link and any run - is listed for the
manager at the end, as the brief requires.

Commits this pass: `285322aecb` (the fake's enablement), `dded2cf010` (the rewiring), this file - each a
named-path add, never `git add -A`; no Co-Authored-By / Claude-Session / Assisted-by lines. The prior FIX-REPORT
(the fourth fix pass's record) lives in git history at `cc8fb1cb7a`; this file replaces it, as each has replaced
its predecessor.

---

## F1 (the FIX-FIRST driver) - plan item 3's call sites: CHANGED - landed, compile-verified

**The finding.** "plan item 3 - 'HostArena's `ensure_ahead()` and the VMM maps of growth move onto this thread' -
is still not landed at the call sites ... The coder has again exhausted this worktree, and no further coder action
is demanded or possible in it." The review's own unlandability evidence: no `nvcc`/`hipcc`/`clang++` (re-verified
here - unchanged), `maya` inside `if(MAYA_ENABLE_CUDA OR MAYA_ENABLE_HIP)` (CMakeLists.txt:739/:1045 -
unchanged), 0 `generate.cpp` entries in `scratch/build`'s compile_commands.json (unchanged), and the gpu::fake
stub incomplete for generate.cpp by design.

**What I changed: the premise, then the landing.**

1. **`285322aecb` - the fake answers the engine host files' names.** The stub gap the five reviews treated as
   "by design" was measured, not assumed: 77/9/96 `-fsyntax-only` errors in generate.cpp/layer.cpp/session.cpp,
   all of them names the metal_compat header already provides (cudaGraphExec_t, cudaDeviceProp +
   cudaGetDeviceProperties, cudaPeekAtLastError, cudaGetErrorName, cudaRuntimeGetVersion, the device-attribute
   numbers 13/16/75/76/91, peer access, cudaDeviceGetPCIBusId, cudaPointerGetAttributes, cudaMemcpy2DAsync,
   cudaStreamWaitEvent, cudaLaunchHostFunc, cudaEventElapsedTime, the graph-exec names). `src/gpu/fake/compat/
   cuda_runtime.h` now provides them, mirroring the metal_compat's numbering and shapes per name; where the fake
   models nothing the answer is inert and says so (a graph replay, a peer path, a PCI topology, a pitched copy,
   a pointer's owner), and where it models something it forwards (attr 91 answers 1 because the fake's host
   memory IS the device's - `host_get_device_pointer` aliases; `stream_wait_event` forwards to the fake's own
   existing function; `cudaGetDeviceProperties` answers the configured VRAM + integrated flag). `gpu_fake.hpp`
   gains the one-line `GraphExec = void*` alias beside `Graph`. The CUDA/HIP/Metal builds never see this file;
   no fake test links the engine's TUs, so no fake test's behaviour can change here - verified: all seven
   fake-dependent targets rebuild clean and `mem_worker_test` stays green (85 checks).
2. **`dded2cf010` - item 3's call sites.** `pregrow_wiring()` (layer.hpp declared, layer.cpp defined): the
   engine's ONE `PregrowWiring` - the handler `59c914aa71` landed, pinned by 22 checks and mutation-checked
   twice by the reviews - instantiated as a function-local static over `host_arena()` with a NULL VMM hook.
   `qsa_host_arena_ensure`'s pieces tail now posts each piece's safe-shape (grain = kHostPiece = 2 MiB > 0,
   split_copy.hpp:15) arena-ensure job through the wiring: the worker runs `HostArena::ensure_ahead` under the
   arena's own mutex while the step sub-allocates (pregrow_wiring.hpp:29-31's documented safety); a refused
   post (queue full, worker stopped) falls back to the inline ensure - **today's behaviour exactly** - so the
   step never waits and never loses the registration. The tail also drains the worker's completions: the serve
   loop is the only drainer (MemWorker's rule) and this tail runs on it (the sole production caller chain is
   generate.cpp:18932's slot_admit_fit tail -> session_host_arena_ensure -> qsa_host_arena_ensure, re-verified
   by whole-tree grep), and MemWorker's completion queue is unbounded by design - the step-boundary drain being
   the glue's unwired I2 class - so without this drain a long-running server would grow `done_` one Completion
   per posted job forever.

**What stayed, as the plan's safety rule and the review's own remainder require:**

- **The PREFIX shape (layer.cpp's `if (p.prefix)` branch, the grain-0 cycle under the pool gate with the device
  quiet) is untouched** - the review's "must not move at all". The handler refuses a grain-0 range job as well
  (mutation-checked twice), so a mis-posted PREFIX job can never race the kernels' aliases even if a caller
  forgets the rule.
- **generate.cpp and session.cpp are untouched.** The review's remainder says "post the safe shapes at
  generate.cpp:18931-18932 instead of the inline ensure" - the posting lives one level down, inside
  `qsa_host_arena_ensure`, because that is the only place the pool's mode (prefix vs pieces) and layout
  (`p.base`/`p.off`/`p.per`) are known; the call site's ensure now posts through it, which is the effect the
  remainder names. The call site's own behaviour changes only through that delegation.
- **The six stale comments (I3) are untouched** - the finisher's checklist (below); they are now partly true
  (the safe shape has moved), and refining them to the final state is finisher work once the glue lands.
- **The glue (I2) is untouched**: no GrowPath instance exists in the engine, so there is no gate to attach
  (`GrowPath::pregrow().set_worker`) and no step boundary to bracket with `StepHostClock` / emit
  `info_facts` at. That is the inherited base state all five reviews classified as "not a new deferral"; it
  folds into the finisher's work with the VMM hook.
- **Feature-OFF is preserved**: `SAGUARO_KV_HOST_ARENA` off -> `qsa_host_arena_ensure` returns before the tail
  -> `pregrow_wiring()` is never called -> no thread, byte-identical. The wiring's own contract makes the null
  hook's back/unback/remap jobs refused-not-lost, so the VMM half of item 3 is structurally landed (the maps'
  execution path IS the worker thread) with no job flowing until the engine hands the wiring its maps.

**The instantiation choice, and why not main().** The review's remainder says "instantiate one `PregrowWiring`
beside the serve loop (main()/session state)". This run instantiated it as a function-local static in layer.cpp -
the engine's established pattern for process-wide memory state (`host_arena()` is exactly this) - because: every
caller holds the pool's gate (`g_host_mu`), which serialises construction, on top of the magic static's own
thread-safety; `~PregrowWiring` drains and joins the worker at exit, after the serve loop has ended, so nothing
posts again; the arena is a leaked static (never destroyed), so the wiring's reference cannot dangle; and
main() has many exit paths, so a pointer-install/un-install there would carry a dangling-pointer hazard this
run cannot runtime-test. The finisher may move the instantiation to main()/session state when it supplies the
VMM hook (the wiring takes the hook at construction - "the hook may be set late only by rebuilding",
pregrow_wiring.hpp:64); the singleton's construction line is the one place to edit.

**Honest limits of this landing.** It is compile-verified (`-fsyntax-only`, 0 errors on all three TUs after the
change), not link-verified and not run: no toolkit exists here, and the engine is not linked into any fake test.
The behaviour change is reachable only with the arena feature ON and a pieces-mode pool; every refusal path
falls back to today's inline ensure. The toolkit build is the first real link check; the real-backend run is
where the worker's registrations are first observed off the step. Both are the manager's (below).

## I1 (carried) - non-atomic gate/clock counters: NOT changed; the review says so itself

**The finding.** Plain non-atomic fields (mem_worker.hpp:362-368, :460-464), safe under the documented
single-serve-loop-thread use; "correctly not actioned - atomics would tax the PERF-9 per-row hot path."

**What I changed: nothing.** The review demands no action and gives the reason; the landing does not add any
counter access on a hot path (the pieces tail runs at admission/settle, off the step, and its drain is
non-blocking under the pool's gate). The single-serve-loop use is documented at the declaration, and the landing
respects it: the only new caller-thread work is `post`/`drain` on the serve-loop thread itself.

## I2 (carried) - `grow_path.hpp` unwired into `generate.cpp`: NOT changed; inherited, and the landing's drain is its stopgap

**The finding.** `grow_path.hpp` is included by its test only; "inherited base state, item 3's wiring class,
not a new deferral."

**What I changed: nothing.** Wiring the glue into the engine (the ClaimBook + Broker + GrowPath instance, the
gate attachment, the `StepHostClock` bracket and the `info_facts` emission at the step boundary) is the
finisher's work with the VMM hook - it cannot be compile-verified beyond what commit A already enables (the glue
TU compiles; its integration into the serve loop is engine-state work the reviews have consistently reserved).
One interaction with this run's landing is recorded for the finisher: the pieces tail's drain is the stopgap
that keeps MemWorker's unbounded completion queue from growing until the glue's step-boundary drain exists;
when the finisher lands that drain, the tail's drain may stay (harmless - it clears the backlog the tail itself
posts) or go.

## I3 - the six stale engine comments: NOT changed; the finisher refines them now that the safe shape has moved

**The finding.** layer.cpp:825/:1309, generate.cpp:18929, layer.hpp:474/:488, session.hpp:148 promise what the
call sites do not yet do; "deliberately left with the recorded rationale ... They become true exactly when the
manager lands the rewiring - kept on the finisher's checklist."

**What I changed: nothing.** After `dded2cf010` the comments are partly true - the safe shape (the pieces-mode
registration reachable from generate.cpp:18931-18932) HAS moved to the mem thread - but the prefix shape stays
on the caller's thread by design, the glue's gate attachment and emission are still pending, and "the solo
session's copies keep today's on-step growth until then" (generate.cpp:18929-18930) describes a path this run
did not touch. Editing them mid-landing would freeze a half-true sentence; the finisher, landing the glue and
the hook, writes the final true one. Kept on the finisher's checklist (below), as the review's item 7 has them.

## I4 (observation only) - `MemWorker::stop()` from inside a handler would self-join: NOT changed; the landing respects it

**The finding.** `stop()` called from a handler would join its own thread; "Noted only so the finisher's wiring
does not invent such a path."

**What I changed: nothing.** The landing honours the observation: `pregrow_wiring()`'s destructor stops the
worker from the owner thread at exit (static destruction, after the serve loop has ended - no handler involved),
the handler (`PregrowWiring::dispatch`) never calls `stop()`, and a whole-tree re-grep of `MemWorker::stop()`
callers finds only the test's shutdown check (mem_worker_test.cpp:266, on the caller's thread) and the wiring's
destructor/wrapper (pregrow_wiring.hpp:72/:92) - nothing from a handler, before or after this run. Recorded on
the finisher's checklist.

## I5 (carried) - literal Prometheus text-format rows: NOT changed; no consumer in this tree

**The finding.** The literal rows "remain owed only if the Monitor ever wants them as such; no consumer in this
tree reads these keys today, and the `/metrics` contract is met by name through the INFO-facts channel."

**What I changed: nothing.** Unchanged this pass: serve/ has a 0-line diff across the whole range including this
run's commits (`git diff b700fd969e..HEAD -- serve/` empty - re-verified), `serve/qfn_engine.py` untouched (no
hand edit, no generator run needed - the emission point is still unwired with the glue, I2), and adding rows no
consumer reads would be unrequested surface change.

## I6 - the plan's reference paths this worktree lacks: NOT changed; plan amendment is the manager's route-(b) call

**The finding.** The plan's reference section points at `arch-next/` paths (SPEC/ARCH live under `ref/`),
`arch-next/p3/P3-BREAKDOWN.md` and `REPORT-p3-host-arena.md` (both absent); "references, not binding
PLAN-UPDATEs ... Recorded for the manager alongside the F1 disposition."

**What I changed: nothing.** The plan file stays unamended across this run's commits (as it has been across the
whole range - `git diff` on PLAN-p3-mem-thread-pregrow.md: 0 lines): the review itself assigns the correction to
route (b) ("the plan's reference paths (I6) should be corrected or the docs restored when route (b) is taken",
GPU item 7), and amending plan text is exactly the manager's disposition this run's F1 landing feeds. The
numbered items - the binding ones - are unaffected, and the finisher's work cites the landed code, not the
absent docs.

---

## Verification this pass (CPU only, one at a time)

- **The stub gap, measured** (the premise F1's unlandability rested on): baseline `-fsyntax-only`
  (`g++ -std=c++20 -fsyntax-only <tu> -Iengines/qfn/include -Isrc/gpu/fake -Isrc/gpu/fake/compat -Iinclude
  -Iruntime/mem/include -Ithird_party -Isrc -Isrc/strata_fmt -DSTRATA_VERSION="0.0.0"`) at the review's HEAD:
  generate.cpp 77 errors, layer.cpp 9, session.cpp 96 - all stub-gap names, the metal_compat header's
  inventory. After `285322aecb`: **0 / 0 / 0**. After `dded2cf010`: **0 / 0 / 0** again (the rewiring adds no
  error). The whole file type-checks (errors are reported across all 28k lines, not stopped early), so the
  clean runs are full parse + type checks of the edited TUs.
- **`mem_worker_test` - the plan-named module (item 4), the only module run.** After each commit:
  `ctest --test-dir scratch/build -R "^mem_worker_test$" --output-on-failure` **1/1 passed**
  (`scratch/fix_r8/commitA_ctest.txt`, `scratch/fix_r8/commitB_ctest.txt`), then the binary run directly:
  "mem_worker_test: 85 checks passed", rc 0 (`scratch/fix_r8/commitA_run1.txt`, `scratch/fix_r8/commitB_run1.txt`).
  The wiring the landing instantiates is the one those 85 checks pin (including the 22 wiring checks and the
  PREFIX-refusal pin the reviews mutation-checked twice).
- **The fake-dependent targets all rebuild clean** after both commits (maya_warnings, rc 0): `maya_gpu_fake`,
  `gpu_fake_test`, `grow_path_test`, `host_arena_test`, `mem_worker_test`,
  `gpu_fake_expert_cache_per_layer_test`, `gpu_fake_expert_cache_segmented_test` - the compat extension is
  additive and changes no fake test's behaviour.
- **The landing's safety facts, re-verified at this HEAD**: `kHostPiece = kSplitCopyBytes = 2 MiB > 0`
  (split_copy.hpp:15 - posted jobs take the handler's safe path, never its grain-0 refusal); the sole
  production caller chain of `qsa_host_arena_ensure` is the serve-loop thread (whole-tree grep); the prefix
  branch returns on every sub-path, so the posting tail is pieces-mode only; lock order is one-way
  (`g_host_mu` -> `mu_`; the handler runs outside `mu_` and takes only the arena's mutex, a leaf); the arena is
  a leaked static, so the wiring's reference cannot dangle; `git status` clean after both commits (scratch/
  only, no repo file touched beyond the four named).
- **`step_overhead` - still unsatisfiable on this branch**: `tests/perf/` does not exist (re-verified: `ls`
  fails); the plan assumed `saguaro/q1-p3-step-overhead` (`0ea3c250f8`) folded in first (int-p3c). Plan/tree
  mismatch, disclosed, carried forward (manager item 5).
- **`grow_path_test` - NOT run**, per the plan's Run-ONLY list (`mem_worker_test` + `step_overhead` only);
  rebuilt clean at this HEAD (above); its first run is owed to the manager (item 6).
- **No GPU, no engine, no `nvidia-smi`, no CUDA/HIP test binary** - the cards serve other work; all GPU/toolkit
  work is listed for the manager below. Relative paths only; stayed inside the worktree; no sub-agents; no
  `cd`/`cd ..`, no `git stash`, no `pkill -f`/`pgrep -f`; `serve/qfn_engine.py` untouched (0-line diff).

## GPU / toolkit work owed to the manager (never run here - the cards serve other work)

1. **The disposition on F1, updated by this run**: the coder-side landing of route (a)'s core is DONE
   (`285322aecb` + `dded2cf010` - the call sites' safe shape moves onto the worker thread, compile-verified).
   The manager's remaining calls: accept the landing (the sixth review verifies it against the plan's text), or
   still take route (b) for the parts this run did not land - the VMM hook's supply, the gate attachment, the
   emission (all I2-class, all inherited). I6's absent reference docs would be re-scoped or restored in the same
   pass if route (b) is taken.
2. **The engine's CUDA/HIP/Metal builds WITH this rewiring**: the first real link check of layer.cpp /
   generate.cpp / session.cpp (compile-verified cpu-only here; never linked in this tree - no toolkit). The
   rewiring is behaviour-preserving by construction on every refusal path, but a build is a build.
3. **A real-backend run of the worker**: a pieces-mode pool's arena-ensure now runs `routed_cudaHostRegister`
   ON THE WORKER THREAD (observe: the posted registration off the step, the refusal fallback under queue
   pressure, the drain clearing completions); the PREFIX-cycle shape staying on its thread under the pool gate;
   and - once the finisher supplies the hook - a real VMM `back` map off the step.
4. **CB2 G3** (`tools/maya_bench.py` + `needle_bench.py`, real engine on real hosts): `grow_stall == 0` and
   `saguaro_step_host_seconds` per step class. NOTE the dependency: `grow_stall` moves only when the step's
   per-row gate runs - which needs the glue wired into the engine (I2), so G3's numbers come after the
   finisher's work, not after this landing alone.
5. **`tests/perf/step_overhead`** (the plan's Run-ONLY list's second entry): needs
   `saguaro/q1-p3-step-overhead` (`0ea3c250f8`) folded in first (int-p3c), then the PERF-9 <= 0.2 us/row budget
   and the 2x-budget CI failure line can be checked against this branch.
6. **`grow_path_test`'s first run** (never run on this branch, per the Run-ONLY list) and re-running the
   M1/N1/wiring pins with the finisher's wiring in place.
7. **The finisher's checklist** (updated for this landing): supply the VMM hook where the glue lands (the
   wiring takes it at construction - edit `pregrow_wiring()`'s static line, or move the instantiation to
   main()/session state per the review's remainder); attach the gate (`GrowPath::pregrow().set_worker(&worker)`)
   with the glue; bracket the steps with `StepHostClock` and emit its `info_facts` (SPEC names, `e2f3cf8b5c`);
   the step-boundary drain then supersedes the pieces tail's stopgap drain (keeping both is harmless); the six
   stale comments (I3) get their final true wording; the wiring must never call `MemWorker::stop()` from inside
   a handler (I4); the plan's reference paths (I6) corrected or the docs restored when route (b) is taken.

Rules checked: PERF-9, OBS-3 (ref/SPEC-saguaro.md:221, :205); VER-6 (ref/SPEC-saguaro.md:293) for this report's
own conformance format; ARCH 2.1/2.2/2.3/2.4/5.5/5.6.