VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT - p3-pregrow-wiring (the rewiring review)

Read-only review of `git diff be862213df2ab2f42e7740fe83e78f70cdd91fea..HEAD` (4 commits `c0af512455`,
`55d0c2a7d8`, `b3c4499c43`, `08a3f592b4`; 5 files, +144/-40) against PLAN-p3-pregrow-wiring.md and
REPORT-p3-pregrow-wiring.md, with every load-bearing claim re-verified first-hand at this HEAD, CPU only
(no GPU binary, no engine, no nvidia-smi; relative paths only; scratch/ for every log; the plan's named
module run one at a time).

The rewiring the plan's sentence names is done and verified: one PregrowWiring instantiated at serve
setup with the engine's host_arena() and its VMM map hook, the step's gate attached, the growth site's
safe-shape posting kept as landed, the PREFIX shape untouched, the growth boundary bracketed with
StepHostClock and emitted on an INFO line, the feature OFF by default with the OFF path behaviour- and
byte-identical. No FIX-FIRST driver: every plan item is done, no test file is in the diff (nothing
weakened, nothing turned from answered to refused), no generated file changed, no outside-repo path or
secret in the diff. The findings below are all INFO/NIT-class and mostly the report's own disclosed open
questions, carried to the manager.

## What this review re-verified itself (not carried on trust)

- **The wiring's shape**: `pregrow_wiring()`'s construction line (engines/qfn/src/core/layer.cpp:1336)
  now passes `&qsa_pregrow_vmm` (layer.cpp:1323) in place of the base's null hook; the hook refuses
  every job (`return -1`), which is behaviourally identical to the null hook's refusal
  (runtime/mem/include/saguaro/mem/pregrow_wiring.hpp:120-122: null -> refused, negative -> ok=false).
  The refusal reasoning rests on a re-grepped fact: `qsa_kv_elastic_grow` has exactly one production
  call site (engines/qfn/src/program/generate.cpp:11466; definition layer.cpp:1819), the serve loop's -
  the worker may never call it (unlocked `g_pools` walk, device sync, device memset; the comment at
  layer.cpp:1312-1322 states this).
- **The instantiation + gate attachment** (engines/qfn/src/program/generate.cpp:18854, :18869-18875):
  `pregrow_wired = strata::core::host_arena_on()`; the claim book + broker + GrowPath glue are built
  beside the slots (generate.cpp:18862-18868), and gated on the switch the wiring is taken and
  `pregrow_glue.pregrow().set_worker(&pw.worker())` attaches the gate (generate.cpp:18874). The glue is
  inert until p3-grow-path's live wiring (nothing calls admit()/grow() - whole-file grep); ClaimBook's
  construction is throw-free at these options: "qfn" is in the compiled table
  (include/saguaro/config/tuning_table_generated.hpp:58) and both figures are clamped
  (generate.cpp:18862-18865; claims.hpp:67-74's throws need pool_cells < 0 or bytes_per_cell <= 0).
- **The step boundary** (generate.cpp:18983-18997): clock begin -> bounded-batch drain -> the arena
  ensures -> idle settle -> clock end -> one INFO line via `protocol_printf`. The drain is the sole
  consumption site now: qsa_host_arena_ensure's tail drain is removed (the pieces tail is
  layer.cpp:1452-1458, post + inline fallback, no drain), and the sole caller chain is re-grepped:
  generate.cpp:18991 (slot_admit_fit's tail) -> session.cpp:217-223 (session_host_arena_ensure) ->
  layer.cpp:1354 (qsa_host_arena_ensure) - all serve-loop thread, so the serve loop is the only poster
  and the only drainer (MemWorker's rule) and the backlog stays bounded by what was posted since the
  last boundary. No early return sits between begin (generate.cpp:18983) and end (:18994).
- **The posting half kept as landed** (the base's `dded2cf010`): the tail posts each piece's safe-shape
  job with grain = kHostPiece = kSplitCopyBytes = 2 MiB > 0 (layer.cpp:737,
  engines/qfn/include/strata/kernels/split_copy.hpp:15), so the handler's safe path runs, never its
  grain-0 refusal; a refused post falls back to the identical inline ensure (layer.cpp:1456-1457) -
  today's behaviour exactly.
- **The PREFIX shape is untouched**: the prefix branch (layer.cpp:1360-1438) is 0 code lines in the
  diff (only comments around it); it stays on the caller's thread under the pool's gate with the device
  quiet (layer.cpp:1387-1392), and the handler refuses a grain-0 range job as well
  (pregrow_wiring.hpp:100-107).
- **Feature OFF byte-identical**: `host_arena_on()` false -> (a) serve setup skips the wiring
  (generate.cpp:18869) so the magic static is never constructed - no thread; (b) qsa_host_arena_ensure
  early-returns at layer.cpp:1356 before the tail - no post, no drain; (c) the boundary's begin/drain/
  end/INFO are all gated on `pregrow_wired` (generate.cpp:18983, :18984, :18993) - none runs. The glue
  objects are constructed but inert: ClaimBook is pure bookkeeping (claims.hpp:65-74), Broker holds a
  lambda (runtime/mem/include/saguaro/mem/broker.hpp:70), GrowPath holds references + a null-worker
  PregrowGate (engines/qfn/src/program/grow_path.hpp:95-96, :187), StepHostClock is POD
  (mem_worker.hpp:397-465) - no thread, no I/O, no device touch, no behaviour change on any path.
- **Locks / threads / stdout**: MemWorker's one mutex `mu_` is never nested - post() is non-blocking
  and drops+counts on a full queue (mem_worker.hpp:193-206), drain() is non-blocking (:210-219), the
  handler runs OUTSIDE the mutex (:274-275), stop() releases before join (:223-231). The new boundary
  drain (generate.cpp:18984-18989) takes `mu_` with NO engine lock held - the lock order the tail's old
  drain had (g_host_mu -> mu_, layer.cpp:1357 under the post at :1456) is simplified, one-way as
  before: the worker's handler takes only the arena's own mutex, never g_host_mu or mu_, so no cycle
  and no non-reentrant acquire. Lifetime: `~PregrowWiring` drains then joins (pregrow_wiring.hpp:72),
  `worker_` declared last so it is stopped before the hook and the arena reference die
  (pregrow_wiring.hpp:128-132); the wiring is a function-local static over the leaked host_arena()
  (the base review's record), so the reference cannot dangle and the join happens at exit, after the
  serve loop has ended. The gate holds a `MemWorker*` into the static; the glue (and the gate) dies
  with the serve scope, before the wiring - no use-after-free. stdout: the INFO line goes through
  protocol_printf -> protocol_write, one write(2) per line on the dup'd fd
  (engines/qfn/include/strata/platform/protocol_out.hpp:109-124) - lines cannot interleave; the worker
  does no I/O anywhere (the handler is memory-only; `StepHostClock::info_facts` builds strings only,
  mem_worker.hpp:436-452), so no worker-thread stdout.
- **The server contract, re-checked at this HEAD**: the engine prints `INFO k=v ...` with the SPEC
  metric names (saguaro_step_host_seconds_decode / saguaro_step_host_seconds_prefill /
  saguaro_grow_stall_total - mem_worker.hpp:441, :447); serve/server.py parses any `INFO ` line's
  k=v pairs (serve/server.py:1886-1891) and spreads the info keys into the engine section of /metrics
  verbatim (serve/server.py:7026) - no server change, as the plan asked.
- **The CMakeLists crossing**: `runtime/conv/include` added to the strata target's PRIVATE includes
  (engines/qfn/CMakeLists.txt:1321, inside the CUDA/HIP block beside the tree's other crossings; the
  includes are generate.cpp:76-77); `runtime/mem/include` is already on the tree's directory scope
  (engines/qfn/CMakeLists.txt:41). Header-only - nothing to link; the first configure that exercises
  the line is the manager's CUDA build.
- **Generated files / serve / tests untouched**: `serve/qfn_engine.py`, `serve/server.py`,
  `engines/qfn/src/core/session.cpp`, `engines/qfn/src/program/grow_path.hpp` and all of `runtime/`
  are 0-line diffs across the range (`git diff --stat` over those paths: empty) - no hand-edit of the
  generated file, no generator run owed, and no test file changed (nothing weakened, no test turned
  from answered to refused). No outside-repo path or secret in the diff (grep over the whole diff:
  none).
- **The -fsyntax-only claim reproduced independently**: generate.cpp, layer.cpp AND session.cpp all
  pass `g++ -std=c++20 -fsyntax-only` with the fake's include paths + `-Iruntime/conv/include` +
  `-DSTRATA_VERSION="0.0.0"` at rc 0, 0 errors (logs scratch/rev/{generate,layer,session}.err, all 0
  bytes). This is parse + type verification, NOT link verification and NOT a run - this tree has no
  nvcc/hipcc/clang++ (the CUDA build is owed to the manager; REPORT:144-164 lists the exact commands).
- **The plan-named test module**: `ctest --test-dir scratch/build -R "^mem_worker_test$"` 1/1 passed
  (the CPU fake build, MAYA_ENABLE_CUDA=OFF, was already up to date at this HEAD - ninja "no work to
  do"); the binary run directly: "mem_worker_test: 85 checks passed", rc 0. The wiring the engine now
  instantiates is the one those 85 checks pin (the 22 wiring checks + the PREFIX-refusal pin the
  reviews mutation-checked twice). The engine's own TUs are not linked by any CPU test - the rewiring
  is compile-verified only; the first real link check is the manager's (N5 below).
- **REPORT untracked, as the plan's deliverable line says**: `git check-ignore` confirms
  REPORT-p3-pregrow-wiring.md (and the PLAN) are covered by the repo's info/exclude; `git status`
  clean before and after this review (scratch/ only).
- **The six stale comments are now true** (the base review's I3 / the report's step 4): layer.cpp's
  host_arena_on comment (layer.cpp:1263-1271), layer.cpp's qsa_host_arena_ensure doc (layer.cpp:1339-
  1353) + the tail's rule comment (layer.cpp:1441-1451), layer.hpp's host_arena() and
  qsa_host_arena_ensure docs (engines/qfn/include/strata/core/layer.hpp:476-516), session.hpp's
  session_host_arena_ensure doc (engines/qfn/include/strata/core/session.hpp:145-150), generate.cpp's
  growth-site comment (generate.cpp:18964-18982) - each states the landed state, re-read at this HEAD.
- **The plan's "item 2" reading** (the report's PLAN-reading paragraph, REPORT:12-19): the base
  REVIEW-RESULT's owed-list item 2 is the toolkit build, not the rewiring; the rewiring is that
  review's item 7 (the finisher's checklist: the VMM hook at the construction line, the gate
  attachment, StepHostClock bracketing + emission, the tail-drain's supersession, the six comments,
  the I4 rule). The plan's own sentence describes the rewiring exactly and this run did exactly that
  sentence - the reference ambiguity is carried as N4, not a coder defect. The finisher's checklist's
  I4 rule (no stop()-from-handler; a new caller must run on the serve loop and drain at its step
  boundary) is recorded in the tail's comment (layer.cpp:1450-1451).

## Findings, by severity

### N1 (the manager's design call - the VMM hook refuses today; disclosed, not a defect)

The hook (layer.cpp:1323) refuses every back/unback/remap job until the engine has a worker-safe VMM
map act (the elastic pool's grow/shrink walk `g_pools` unlocked, end in a device sync + memset -
layer.cpp:1312-1322). This is behaviourally identical to the base's null hook (both refuse), it is the
finisher's checklist's "the VMM hook at pregrow_wiring()'s construction line" answered with the honest
state of the tree, and the plan's sentence ("with the engine's host_arena() and its VMM map hook")
does not require the hook to perform a map that cannot exist worker-safe yet. Refused jobs are refused,
not lost (pregrow_wiring.hpp:32-34's contract). PLAN-p3-conv-owned-kv's conversation windows are the
hook's landing place (the report's open question 1). If the manager wants the hook to act today, a
worker-safe map act must land first - a design call, not a wiring one.

### N2 (inherited - the glue is inert)

Nothing in production calls `GrowPath::admit()`/`grow()` (p3-grow-path's own unwired-glue class, the
base review's I2): the gate attachment (generate.cpp:18874) is ready, but the gate never posts until
the live wiring lands, so `saguaro_grow_stall_total` stays 0 and the back jobs never flow. Disclosed
(the report's open question 4); the attachment is the plan's requirement and is done.

### N3 (disclosed - the boundary placement and the step-class taxonomy)

The plan says "bracket the steps ... at the step boundary"; this tree's engine has no single
decode-step function, so the boundary landed at the growth site the plan itself names (slot_admit_fit's
tail - the one production path that posts arena-ensure jobs). The prefill class stays 0.0 until the
reader's step is bracketed (the report's open questions 2/3). Both are disclosed; the bracket +
emission the plan requires are done, under the SPEC's own metric names.

### N4 (INFO - the plan's "item 2" reference is ambiguous)

The plan's "Read its REVIEW-RESULT.md ('GPU / toolkit work owed to the manager', item 2)" names the
base review's owed-list item 2, which is the toolkit build - not a rewiring. The plan's own sentence
(the binding part) describes the rewiring exactly, and the report's reading paragraph (REPORT:12-19)
records the interpretation and executes it. A plan-text ambiguity for the manager's record, not a
coder defect: every element of the sentence is done (see the conformance table).

### N5 (carried - no link/run verification of the engine TUs is possible here)

The CPU tests pin the runtime mechanism (mem_worker_test's 85 checks) but do not link the engine's
TUs; the rewiring is verified by -fsyntax-only only (reproduced, rc 0, 0 errors). The CUDA build is
the first real link check and is owed to the manager with the exact commands (REPORT:149-156); the
engines/qfn CMakeLists crossing (engines/qfn/CMakeLists.txt:1321) is exercised by that configure. No
toolkit exists in this tree (which finds only g++/cmake/ninja) - a tree constraint, carried from the
five prior reviews, honestly disclosed.

### N6 (carried - the SPEC/ARCH docs are absent from this worktree)

`ref/` and `plans/` do not exist in this tree (`git ls-files`: 0 files under either) - the base
review's I6. The SPEC rule ids (PERF-9, OBS-3) and ARCH rules (2.1-2.4) are cited from the report's
and the base review's records, not re-readable here; the metric names and the INFO mechanism were
re-checked against the code and serve/server.py instead (above).

### N7 (trivial)

`info_facts` ends with a trailing space before the "\n" (mem_worker.hpp:444 + generate.cpp:18995) -
the server's parser splits on whitespace (serve/server.py:1889), harmless. The INFO line's frequency
is one per growth boundary (admission/grow events, bounded by conversations); the report's open
question 5 offers a one-line throttle if the Monitor wants it. The step-host-seconds keys arrive as
string values in the server's info dict (serve/server.py:1891's int-if-digit rule) - the base review
already accepted this mechanism ("met by name"); carried, not new.

## GPU / toolkit work owed to the manager (listed, none run here)

1. The CUDA/HIP toolkit build (REPORT:149-156's exact commands) - the first real link check of the
   rewiring and the first configure of the engines/qfn CMakeLists crossing.
2. The real-backend worker run with the feature ON (SAGUARO_KV_HOST_ARENA=1): pieces-mode registration
   observed off the step, the refusal fallback, the step-boundary drain, the worker's thread starting
   at serve setup and joining at exit (REPORT:170-172).
3. The INFO line's arrival at /metrics (the three metric names; no server change expected - the
   parser/spread re-checked here at serve/server.py:1886-1891/:7026).
4. CB2 G3 numbers (grow_stall 0, step host seconds) - collectable at the growth boundary now; the
   prefill class stays 0 until the reader's step is bracketed (N3).
5. `grow_path_test`'s first run + the pins re-run (rebuilt clean on the base, not run here - the plan
   names mem_worker_test only).
6. `step_overhead` after the `0ea3c250f8` fold (tests/perf absent on this branch - carried from the
   prior reports, a plan/tree mismatch).
7. N1's disposition: accept the refusing hook as the honest state, or route a worker-safe VMM map act
   (PLAN-p3-conv-owned-kv) to the hook.

## Plan conformance

| Item | Requirement (PLAN-p3-pregrow-wiring.md, the binding sentence) | Status |
| --- | --- | --- |
| 1 | instantiate one PregrowWiring (main()/session state) with the engine's host_arena() and its VMM map hook | done (`c0af512455` the hook at the construction line, layer.cpp:1323/:1336; `55d0c2a7d8` the instantiation at serve setup, generate.cpp:18854/:18873 - N1 the hook's refusal is the manager's design call, disclosed) |
| 2 | attach the gate (GrowPath::pregrow().set_worker(&worker)) | done (`55d0c2a7d8`, generate.cpp:18874; the glue inert until p3-grow-path's live wiring - N2, inherited I2) |
| 3 | generate.cpp's inline session_host_arena_ensure at the growth site posts the safe-shape arena-ensure jobs instead (wait path kept for refusals) | done (landed on the base by `dded2cf010`, kept as landed: layer.cpp:1452-1458 posts each piece's grain-2-MiB job, a refused post falls back to the identical inline ensure - today's behaviour exactly; the plan's reading paragraph, REPORT:12-19) |
| 4 | layer.cpp's PREFIX shape stays on the caller's thread under the pool gate | done (unchanged: the prefix branch layer.cpp:1360-1438 is 0 code lines in the diff; the handler refuses a grain-0 job as well, pregrow_wiring.hpp:100-107) |
| 5 | bracket the steps with StepHostClock and emit its info_facts on the INFO line at the step boundary | done (`b3c4499c43`, generate.cpp:18983-18997 at the growth boundary slot_admit_fit's tail - the plan's own named site; the SPEC metric names; N3 the placement/taxonomy disclosure) |
| 6 | feature OFF by default (the switch the handler already has) | done (`host_arena_on()` exported, layer.cpp:1272 + layer.hpp:475; every new path gated - generate.cpp:18854/:18869/:18983/:18984/:18993, layer.cpp:1356; OFF is byte-identical, re-verified above) |
| 7 | CPU build + ctest + the plan's CPU tests | done (the CPU fake build up to date at this HEAD; `ctest -R "^mem_worker_test$"` 1/1 + "85 checks passed" re-run here; the three engine TUs -fsyntax-only rc 0 reproduced, scratch/rev/) |
| 8 | the CUDA build's exact cmake command listed in REPORT (the manager runs it) | done (REPORT:149-156; N5 the first real link check owed) |
| 9 | REPORT-p3-pregrow-wiring.md untracked | done (git check-ignore: covered by the repo's info/exclude; git status clean) |

No PLAN-UPDATE / RCA is named by the plan or present in the worktree. The finisher's checklist (the
base review's owed-list item 7, which the plan's sentence describes): the VMM hook done (item 1), the
gate attachment done (item 2), StepHostClock bracketing + emission done (item 5), the tail-drain's
supersession done (`08a3f592b4`, layer.cpp:1452-1458 no longer drains; generate.cpp:18984-18989 takes
the consumption over), the six comments done (re-read at this HEAD, above), the I4 rule recorded
(layer.cpp:1450-1451), I6 carried (N6).

## Rules checked

PERF-9, OBS-3 (SPEC-saguaro.md - the docs are absent from this worktree, N6; the ids are carried from
the report's and the base review's records, and the metric names + the INFO mechanism were re-checked
against the code and serve/server.py:1886-1891/:7026); ARCH 2.1/2.2/2.3/2.4 (the worker's no-stream
rule, the post rule, the PREFIX-on-the-caller rule, the budget table - all re-verified against
mem_worker.hpp / pregrow_wiring.hpp / layer.cpp above); VER-6 for this review's own format.

Process: REVIEW-RESULT.md the only file written and committed (named-path add, never `git add -A`); no
code edited, no test run beyond the plan-named module; no GPU/engine/nvidia-smi; relative paths only;
scratch/ for every log (git status clean after); no sub-agents; no questions asked; no Co-Authored-By
/ Claude-Session / Assisted-by lines.