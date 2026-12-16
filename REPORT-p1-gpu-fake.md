# REPORT-p1-gpu-fake.md

Job: PLAN-p1-gpu-fake.md (PLAN-migration P1 item 8: `gpu::fake` + `models/fake` + `saguaro-fake`, including NUMA
nodes and a TTM limit on the fake host; port two existing GPU-only tests - the admission/give-way ones - to run on
the fake).  Base: 03991d8aa7 (int-1310e review, MERGE).  Run: unattended, CPU-only, no GPU.

Commits (one per plan item, plus this report):

| Step | Commit | What |
|---|---|---|
| 1 | 62c87b76c3 | gpu::fake: the fake device backend + the compat shim + its unit test |
| 2 | 68184f2ca4 | models/fake + the saguaro-fake engine stand-in + the serve test |
| 3 | feac2d4e64 | the two GPU-only expert-cache tests run on gpu::fake (+ the two fake fixes the porting flushed out) |
| 4 | (this report) | REPORT-p1-gpu-fake.md |

## 1. What changed, mapped to the plan's items

### Item 1 - gpu::fake (commit 62c87b76c3, fixes in step 3)

A fake device backend behind the same interface the engines' memory code calls: the CUDA runtime's device-memory
names.  The Metal build already proves the shape (metal/include/metal_compat/cuda_runtime.h forwards every cudaX
to one runtime); src/gpu/fake/compat/cuda_runtime.h + cuda.h forward the same names to the fake, so engines/qfn's
expert_cache.cpp and vmm.cpp - the admission and the give-way's segment machinery - compile and run unchanged on a
CPU-only box.  ARCH's `gpu::fake` is `maya::gpu::fake` in today's tree (the top-level project's namespace); it
moves with the runtime when the unified build lands (P2/P3).

What the fake provides (src/gpu/fake/gpu_fake.hpp/.cpp, ~860 lines):

- **a configurable VRAM size**: every device allocation and every VMM physical chunk counts against it, and
  cudaMemGetInfo's free figure follows it - so the give-way's free-VRAM sampling (generate.cpp's giveway_step over
  vram_giveway.hpp) sees bytes appear when the cache gives segments back and disappear when it maps them again, and
  an admission that cannot fit refuses.  Default: a fake 24 GB P40 (sm 6.1, discrete).
- **NUMA nodes on the fake host**: host allocations land on a node (the current device's, device i -> node i mod
  nodes), per-node capacity is tracked, and a full node refuses - the asymmetric two-node host SPEC's rejection is
  written against (per-node sizes via Config::node_caps).
- **a TTM-style pinned limit on the fake host**: pinned bytes (host_alloc / host_register) over the cap refuse -
  the ROCm TTM shape (PLAN-migration's R27), so the pin budget's behaviour is testable off-card.
- **timed no-op kernels**: launch_noop() costs wall clock and computes nothing (the config's kernel_seconds, or a
  per-call figure) - the decode-step stand-in the step-overhead budget and the engine stand-in's reads are built on.
- **fault injection and the fake foreign process** (ARCH 15's L1 list): the next N allocations refuse; every
  allocation of at least a size refuses; grab_vram/release_vram simulate a foreign process taking the card and
  giving it back (the game-pressure case).
- **immediate streams, events and capture**: nothing is ever in flight, so the engine's wait discipline
  (capture_lock's begin/end_capture, device_sync) runs unchanged.
- **VMM** (the driver's cuMem* names, reached the way the engine reaches them - through the runtime's
  entry-point query): one address range (a real reserved mmap), physical chunks (host memory) created, mapped and
  unmapped, a chunk's bytes surviving the unmap/map cycle the segmented cache's shrink and grow run.  The fake's
  cuMem* are answered through cudaGetDriverEntryPoint / ...ByVersion (cuda_compat.cpp), with the driver's own
  names and shapes (the engines' function-pointer tables are typed decltype(&cuMemCreate)).

Device memory and VMM chunks are ordinary host memory underneath; cudaMemset/cudaMemcpy on a VMM range work a
mapping's worth at a time (resolve_piece), so a span crossing chunk boundaries - the engine memsets a whole
segmented arena - lands correctly.

New runtime code is a library with its own unit tests from its first commit (ARCH 0): tests/gpu_fake_test.cpp,
121 checks over every feature above plus the compat shim's names and the driver entry-point query end to end.
CMake: maya_gpu_fake + gpu_fake_test under MAYA_BUILD_TESTS (the target leaves the guard when the runtime's first
consumer lands, P2/P3 - noted as an open question).

### Item 2 - models/fake + the saguaro-fake stand-in (commit 68184f2ca4)

- **models/fake/__init__.py** - the fake model (ARCH 15's L1: "models/fake declares a ModelSpec, logits =
  hash(tokens)"): FakeSpec declares what a family's ModelSpec declares for the stand-in (family "fake", context
  262144, vocab 32000, kv_bytes_token 15360, the admission's prompt_bytes rule, answer_reserve 32768), and the
  logits are a hash: logits_token(tokens) is sha256 over the tokens as little-endian int32 - a TOKEN frame's own
  bytes - modulo the vocab.  Every answer is deterministic, the same on every start and on every machine.
- **models/fake/saguaro_fake.py** - the `saguaro-fake` engine stand-in (the plan's "engine binary or Python
  stand-in"; Python, as serve/'s reference fakes are - no build step for the server tests).  It speaks
  serve/qfn_engine.py's batch protocol with the compiled engine's line shapes: INFO/READY at start, BGEN <slot>
  <max_new> <ids> answered with INFO ctx_source/ctx_reused/ctx_prompt, RESUME, PP per chunk (new_read=/read_ms=),
  RDONE, T, DONE, BADM <slot> 1, BT, BDONE; GEN (solo) too; BYIELD/STOP/BSTOP/PAUSE/QUIT handled.  The
  admission/give-way behave as item 1 asks of the fake: the card's memory is accounted (SAGUARO_FAKE_VRAM_MIB,
  default a fake 24 GB P40; a prompt the card cannot hold is refused BADM <slot> 0 solo; SAGUARO_FAKE_ADMIT_FAIL
  refuses the first N on demand; the slot keeps one conversation - a different one's admission lets the old hold
  go, a resume pays only for what the reservation does not cover), and a BYIELD is taken at a chunk boundary
  (YIELDED <slot> <tokens>, DONE cancel, BADM 0; the resending BGEN resumes on the held prefix, nothing re-read).
- **serve/test_saguaro_fake.py** - the real StrataEngine against the stand-in (no mocks of the engine protocol,
  ARCH 15's L2), 5 tests: start + INFO/READY facts; a request answered with the model's own tokens; an admission
  the card cannot hold failing honestly (BADM 0 solo -> EngineOutOfVram, the batch-admit-fallback property:
  nothing runs to give its memory back); a 1 MiB card refusing a 128-token prompt's K/V by the capacity rule
  itself; the give-way (a 4000-token read yields to a waiting 200-token request, the short one answered during the
  long read, the resend continuing at the yielded count).
- **.gitignore**: /models/ (setup.py's downloaded-models folder) becomes /models/* with !/models/fake/ and
  !/models/__init__.py - the downloads stay out, the source package is tracked.  (A negation cannot re-include a
  file under an excluded directory, which is why the directory pattern itself had to change.)

### Item 3 - the two GPU-only tests, ported (commit feac2d4e64)

The two existing GPU-only tests are engines/qfn's expert-cache pair - the admission one and the give-way one:

- **engines/qfn/tests/core/expert_cache_per_layer_test.cpp** (#369): per-layer admission on a uniform and a sized
  cache - each layer admits into its own slot range, so no two layers write the same slot.  "Needs a CUDA device
  (exits 77 without one)."
- **engines/qfn/tests/core/expert_cache_segmented_test.cpp** (#533): the segmented expert cache (--vram-elastic) -
  a shrink gives the last segments' VRAM back to the driver and keeps every slot left exactly as it was (same
  address, same bytes); a grow maps them again at the same addresses; the residency table and admission follow the
  live bound.  This is the machinery the VRAM give-way runs on (vram_giveway.hpp's free_to_driver: the cache gives
  chunks to the driver in steps and maps them back when the card is free).  "Needs a CUDA device with virtual
  memory management (exits 77 without one)."

(They are the only two GPU-only tests whose subject is admission / give-way: the tree's other admission/give-way
tests - serve/test_batch_admit_fallback.py, serve/test_qwen4_yield.py, vram_giveway_test.cpp, take_back_test.cpp,
give_back_policy_test.cpp and the rest - are already CPU-only pure-policy or fake-engine tests.)

The port is in the build, not the sources: **neither test file is touched**.  The top-level CMake compiles the
original sources with engines/qfn's expert_cache.cpp and vmm.cpp against the fake's compat shim (src/gpu/fake/
compat first on the include path), as gpu_fake_expert_cache_per_layer_test and gpu_fake_expert_cache_segmented_test
under MAYA_BUILD_TESTS.  cudaGetDeviceCount answers 1, so the tests' own no-device skip never fires, and every
cudaMalloc / cudaMemGetInfo / cudaMemset / cudaMemcpy / cuMem* call lands on gpu::fake's capacity-accounted
memory - the segmented test's "VRAM not given back" check reads the fake's free figure falling and rising by
exactly the segments' bytes.

Two fake fixes the porting flushed out (in the step-3 commit, both in src/gpu/fake + the unit test):

1. **cuMemMap's semantics were backwards**: the driver's ptr argument is the placement in the reserved range and
   its offset argument the offset inside the physical chunk (the engine maps every segment at its own address with
   the chunk's offset 0).  The Mapping now carries placement + chunk_offset and resolution folds both; the compat
   shim's driver declarations carry the driver's own names (cuMemCreate and friends - the engines'
   function-pointer tables are typed decltype(&cuMemCreate), so the first cut's fake_cu* spellings did not compile
   vmm.cpp).
2. **cudaMemset/cudaMemcpy on a VMM range now work a mapping's worth at a time** (resolve_piece): the engine
   memsets a whole segmented arena, and a span crossing chunk boundaries used to write past one chunk - the
   segfault ASAN caught on the first segmented run.

## 2. Files

| File | Lines | What |
|---|---:|---|
| src/gpu/fake/gpu_fake.hpp | 161 | gpu::fake's interface (new, step 1) |
| src/gpu/fake/gpu_fake.cpp | 695 | the implementation (new, step 1; fixed in step 3) |
| src/gpu/fake/compat/cuda.h | 90 | the fake driver API: types, enums, the cu* names (new, step 1; renamed in step 3) |
| src/gpu/fake/compat/cuda_runtime.h | 140 | the fake CUDA runtime names, forwarding to the fake (new, step 1) |
| src/gpu/fake/compat/cuda_compat.cpp | 126 | the entry-point query + the fake cu* implementations (new, step 1; renamed in step 3) |
| tests/gpu_fake_test.cpp | 338 | gpu::fake's unit test, 121 checks (new, step 1; fixed in step 3) |
| models/__init__.py | 5 | the models package marker (new, step 2) |
| models/fake/__init__.py | 70 | the fake model: FakeSpec + logits = hash(tokens) (new, step 2) |
| models/fake/saguaro_fake.py | 268 | the saguaro-fake engine stand-in (new, step 2) |
| serve/test_saguaro_fake.py | 155 | the driver-against-stand-in test, 5 tests (new, step 2) |
| CMakeLists.txt | +35 | maya_gpu_fake, gpu_fake_test, the two ported-test targets (steps 1 + 3) |
| .gitignore | +4/-1 | /models/* with !/models/fake/ + !/models/__init__.py (step 2) |

Nothing else changed: engines/qfn is untouched (git status clean there - the port builds the original sources),
serve/qfn_engine.py and serve/server.py untouched (the no-hand-edit rule moot: engines/qfn/serve and
tools/saguaro/extract_qfn_engine.py are gone from this tree - P1 item 1 landed - qfn_engine.py is standalone and
unchanged), saguaro.py untouched.

## 3. Tests run and their results

All CPU-only, one module at a time, TMPDIR=scratch; final pass after the last code commit:

| Module | Run | Result |
|---|---|---|
| gpu_fake_test | ninja gpu_fake_test; ./scratch/build/gpu_fake_test; ctest -R gpu_fake | 121 checks OK |
| gpu_fake_expert_cache_per_layer_test | ninja; ./scratch/build/...; ctest | "expert cache per-layer admission: uniform and sized caches passed" (rc 0) |
| gpu_fake_expert_cache_segmented_test | ninja; ./scratch/build/...; ctest | "expert cache segments: shrink gives VRAM back and keeps the slots, grow maps them again" (rc 0) |
| serve.test_saguaro_fake | TMPDIR=scratch python3 -m unittest serve.test_saguaro_fake -v | 5 tests OK (2.2 s) |

ctest -R gpu_fake: 3/3 passed.  Both ported tests also built and run clean under -fsanitize=address,undefined
(the run that caught the memset-across-chunks segfault, then clean).  Build host: g++ 14.2.0 (Debian), CMake
3.31.6, Ninja 1.12.1, python3 - no CUDA toolkit on this box, and none was needed.

## 4. GPU owed to the manager

None of this ran a card, and the job owes no card run to merge - but the manager may want, when a card is free:

1. The two ported tests against a real CUDA device (the originals, unchanged, via engines/qfn's own build): the
   fake's semantics are the driver's as written here, but the segmented test's free-VRAM figures on a real card
   carry the driver's rounding (the test's own +8 MiB slack is for WDDM); a real-device run confirms the fake
   matches where it matters.
2. The give-way's card A/B (vram_giveway.hpp is off until the manager's card A/B says otherwise,
   docs/SETTINGS.md) is untouched by this job; gpu::fake gives the card-free half of it (the free-VRAM sampling,
   the give-back's visible bytes, the foreign-process grab), not the verdict.
3. The engines/qfn build itself is not exercised here (no CUDA toolkit): expert_cache.cpp and vmm.cpp compiled
   standalone against the shim in this job.  They are unchanged, so the engine build stands as it was - a CI
   build confirms.

## 5. Open questions

1. **Two memory models, deliberately.**  gpu::fake (C++) and the saguaro-fake stand-in (Python) each account
   memory in their own terms - the stand-in mirrors the fake's rules in miniature (VRAM capacity, admission
   refusal, give-way) because it must run with no build.  When P2's runtime/mem lands, both should read the
   planner's numbers; today they are independent by design (the plan's "engine binary or Python stand-in" allows
   the split).
2. **The library's home.**  maya_gpu_fake sits under MAYA_BUILD_TESTS until the runtime's first consumer (P2/P3)
   gives it a reason to leave; ARCH's gpu::fake is maya::gpu::fake in today's tree.
3. **The stand-in's protocol coverage.**  It speaks the BADM admission path and the BYIELD give-way; the
   SAGUARO_SLOT_ADMIT queued-admission lines (BQ/BRA/BRE) are not spoken - the driver falls back to the BADM path,
   which is what the ported tests and serve/test_saguaro_fake.py exercise.  A server suite that needs the queued
   path grows it in the stand-in.
4. **The fake's VMM is Linux's** (mmap for the reserved range and the chunks; the calloc fallback for non-Linux
   is written but unexercised).  The ported tests are registered in the top-level CMake for every platform; a
   Windows CI run of them would exercise the fallback for the first time.
5. **The other GPU-only expert-cache tests** (expert_cache_slot_guard_test, native_dense_ple_key_test,
   file_expert_source_test, vmm_test, conversation_snapshot_test) are out of this job's scope (the plan names
   two).  The shim now covers most of their CUDA names, so porting them is mechanical follow-up - each needs its
   own check that the fake's behaviour matches the driver's where the test reads it.
6. **Rule tags.**  PLAN-migration tags tests with rule ids and pins them in spec.lock (P0 item 1); this tree has
   no spec.lock / tools/spec yet, so the new tests carry no @rule tags.  They pick the tags up when P0's spec
   infrastructure lands here.

## 6. Rules checked

- **No GPU.**  No CUDA/HIP test binary was built or run, no engine was started, no nvidia-smi was run (not even
  stubbed - nothing in the job's paths probes hardware; the driver's start path was read to confirm: engine_nice
  reads the environment, strata_control/procs.py's leftover check uses targeted `ps -p <pid>`, never nvidia-smi).
  Every build and test ran on CPU: g++ 14.2, cmake/ninja, python3.
- **Worktree confinement.**  Every path typed was relative; nothing was read, listed or written outside the
  worktree (the sanctioned venv python was not needed - system python3 sufficed).  Temp files and command output
  live under scratch/ (scratch/build, the scratch/ec_* and scratch/vmm_repro* binaries, scratch/yield_in.txt);
  scratch/ stays out of git (.gitignore).
- **Commits.**  One per plan item (steps 1-3) plus this report; named-path git add, never -A; no Co-Authored-By,
  Claude-Session or Assisted-by lines; no git stash; no force-push.  This report is force-added past the shared
  info/exclude that names it, the house way.
- **No hand-edits of generated files.**  serve/qfn_engine.py and serve/server.py untouched; the extract-tool rule
  is moot (engines/qfn/serve and tools/saguaro/extract_qfn_engine.py are gone from this tree - P1 item 1 landed).
  engines/qfn untouched (the port builds the original test sources; git status clean there).
- **New code lands as libraries with unit tests from the first commit** (ARCH 0): maya_gpu_fake and
  tests/gpu_fake_test.cpp landed in the same commit as the library; the stand-in landed with its test module.
- **Tests run one at a time, as the plan names them.**  The plan names no module explicitly; the four this job
  delivers are the ones run (section 3), each one at a time, CPU-only.
- **Unattended.**  No question was asked or awaited; every step was decided and carried through.  No sub-agents
  were started; every step was done in the main session.
- **Card numbers.**  None taken (D-028's clean-build rule moot: no card was touched).