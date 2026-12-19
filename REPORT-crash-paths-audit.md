# REPORT-crash-paths-audit.md - D-054: every place the engine/server aborts where a slower path or a request error would do

Base: int-14g (18591cb07). Plan: PLAN-crash-paths-audit.md; decisions D-053 and D-054 (ref/DECISIONS.md, Ken 12-18).
CPU only; nothing here ran a GPU. Issue #28's failed-save abort (conversation snapshot copy) belongs to
snapshot-copy-p2p and was NOT touched, per the plan.

## What the audit found

The tree is largely D-054-compliant already. The dominant patterns, in order of frequency:

- **Watchdog / stuck-state exits** (every engine): a request whose heartbeat stops ends the engine with a log line
  naming the stage and a stall report, and the server starts it again (issue #29's machinery). Class (c), logged,
  clean restart - DS4 (END line then exit 3) and IK2 (ERR line then exit 4/5) are the exemplary shapes.
- **Request-level errors are already contained**: QFN answers `ERR <message>` and keeps running unless the GPU is
  proven stuck or poisoned (`_Exit(1)` only after the ERR line); DS4/M3/HY4's `broken` path ends one request, says
  END, then exits so the server restarts; IK2's `cu_fail` ends the request with the numbers (OOM = exit 4) and the
  server restarts it. The serve side maps engine deaths to per-request errors (EngineDied/EngineFault, the stall
  watchdog SAGUARO_ENGINE_STALL_S) and never ends the server for one.
- **Device-side traps** (`__builtin_trap`) are stubs on passes the runtime gate never launches - class (c).
- **Caller-bug dispatch checks** (argument ranges, ISA, arch class, quant type) abort with a logged reason - class
  (c); they are not request-reachable.

Two small local (a)/(b) items were fixed (below). The rest are class (c) as they stand, or too big for one commit -
each big one has a proposed brief at the end.

## What changed

| commit | files | change |
|---|---|---|
| e770f5b84 | src/core/glm_fast_path.cu | GLM's expert-shard read (`read_slice`, Linux branch): a failed `pread` is retried twice with a short backoff before the abort, each retry said in the log; the abort's line now names the error (errno, or "the file ended under the read"). The `SAGUARO_GLM_KEEP_MAP=1` mapping fallback is unchanged. Class (a): a transient drive error ends the engine today; a retry is the slower path D-054 rule 1 wants. |
| 4397b2f0e | serve/server.py, serve/test_shutdown_inflight.py | The stop's closes go through `close_quietly()` (serve/server.py:11758): the engine, the vision encoder and the MCP servers each close under one line per failure - previously a vision/MCP close that raised ended the server with a traceback mid-stop and skipped the closes after it (the atexit sweep ends the programs either way). Two new tests drive it with fakes. Class (b): a closing hiccup is contained, the stop goes on. |

Not fixed, noted: the Windows branch of `read_slice` (src/core/glm_fast_path.cu:1346) keeps its abort - a retry
there needs the overlapped event reset between attempts, which cannot be tested on this host (proposed brief 6).

## The table

Class: (a) a slower path exists -> take it + log; (b) only the request can fail -> end that request with an error
and the numbers, keep the engine; (c) truly unrecoverable for the process -> keep the exit, log why, server restarts.
"fixed" = changed in this run; "proposed" = brief below; "ok" = already D-054-shaped.

### engines/qfn (the QFN engine)

| site | condition | class | state |
|---|---|---|---|
| src/program/generate.cpp:17008 | serve watchdog: no heartbeat for SAGUARO_WATCHDOG_S during a request | (c) stuck flag nobody will raise; stage + stall report logged, engine ends, server restarts (issue #29) | ok |
| src/program/generate.cpp:32234 | SAGUARO_SPEC_WATCH diagnostic watchdog (off by default) | (c) diagnostic | ok |
| src/program/generate.cpp:20959, 30051, 30486 | verify/decode failed AND the GPU is left stuck (a spin kernel not drained) or the context is poisoned (cudaPeekAtLastError) | (c) unwinding would hang; the server's pump must never SIGKILL | ok: ERR line first, then `_Exit(1)` |
| src/program/generate.cpp:31344 | QUIT / end of input | clean exit `_Exit(0)` | - |
| src/program/generate.cpp:27089 | session RESTORE transfer failed after the device state was changed | (c) corrupted state | ok: FATAL line + exit; the failures that leave the engine in step answer SERR (request-level) instead |
| src/program/generate.cpp:30035, 30064 | a prompt read refused; a conversation checkpoint save failed mid-read | (b) | ok: the request fails (ERR / read_vram), the engine goes on (issue #28's save abort itself is snapshot-copy-p2p's - untouched) |
| src/core/verify.cpp:4202 | SAGUARO_DMA_BATCH > 0 and the expert upload cannot be submitted (the per-copy loop fails too) | (c) device error; flag B must not release consumers to weights never copied | ok: error logged, abort, server restarts |
| src/core/verify.cpp:4197 | batch mode 0: cudaMemcpyAsync errors unchecked | documented intentional ("it never stops the engine"); a stuck kernel is caught by the watchdog | ok |
| src/core/expert_source.cpp:4903, 5112 | exchange-rotation ownership commit failed (the residency map is already inconsistent) | (c) "refusing corrupt residency" | proposed 3 (check whether a raced commit can return false; if so, (a) skip the swap + log) |
| src/prefill/prefill.cpp:726 | prompt stager: the expert source could not copy experts (file-tier read failure) | (b) in principle - the request's experts are unreadable | proposed 1 (the stager thread has no per-request error channel; a design step) |
| src/prefill/ggml_cuda_host.cu:15 | ggml_cuda_error: the MMQ code's CUDA_CHECK | (c) device error | ok: stmt/func/file/line logged, abort |
| src/kernels/cpu/pool.cpp:1140 | begin_batch: batch size out of range | (c) caller bug | ok: logged, abort |
| src/kernels/cpu/pool.cpp:1179, 1206 | CPU expert pool stalled past kStall (workers parked / jobs not done) | (c) | ok: counters logged, GPU waits released, abort; server restarts (issue #29) |
| src/kernels/cpu/expert_layout.cpp:381-385 | unsupported native-format stubs | (c) unreachable - the layout refuses such a layer at load | - |
| src/kernels/cpu/tq_cpu.cpp:204, 212 | caller asked for a TQ ISA this CPU does not have | (c) caller bug | ok: logged, abort |
| src/kernels/cuda/yarn_step.cu:23, s_gemv_pair.cu:131 | kernel launch failed (QFN kernel host code) | (c) device error | ok: logged, exit 1; proposed 2 unifies these with IK2's cu_fail (request ERR first) |
| src/prefill/*.cu, src/kernels/cuda/qsa_prompt_attn.cu:2206, 2480 (`__builtin_trap`) | device-side stubs on passes the runtime gate never launches | (c) device | - |
| src/core/expert_source.cpp:147 | `assert(slice == 0 \|\| slice == 1)` | debug only - release builds carry -DNDEBUG (CMake's default Release flags; both trees default to Release) | - |
| standalone tools: src/plan/plan_main.cpp:23, src/core/concurrent_main.cpp:37,64, src/core/overlap_main.cpp:31,49, src/core/load_main.cpp:27, src/kernels/*_parity.cpp, *_bench.cpp | argument errors / parity failures | tools, not the served engine | - |

### src/ (maya: GLM, DS4, MM3, IK2, HY4)

| site | condition | class | state |
|---|---|---|---|
| src/program/generate.cpp:633 | GLM serve watchdog: no progress for SAGUARO_WATCHDOG_S | (c) | ok: stage + stall report logged, `_Exit(3)` (no core dump of the pinned tiers), server restarts |
| src/core/glm_fast_path.cu:1275-1295 | expert-shard `pread` failed and the load's mappings were released (pack_release_views) | (a) a transient drive error is one a retry answers | **fixed** (e770f5b84): two retries with backoff, each logged; the abort names the error |
| src/core/glm_fast_path.cu:1346 | same on Windows: the overlapped direct read failed, the view is released | (a) | proposed 6 (retry needs the overlapped event reset; not testable here). The abort already names GetLastError |
| src/kernels/cpu/pool.cpp:286, 312, 334 | (maya's pool) batch out of range / pool stalled | (c) | ok: as QFN's pool.cpp |
| src/kernels/cpu/expert_layout.cpp:133, 155-158; src/kernels/cpu/portable.cpp:25 | a CPU without AVX2/AVX-512 was asked for a CPU-lane kernel | config: the slower path (GPU-only experts, SAGUARO_GLM_CPU_LANE=0) exists but is not taken | proposed 5 (check at load, run the lane off with a loud line + counter) |
| src/ds4/ds4_main.cpp:912, 996 | DS4 watchdog; unknown GPU state after a request (END said, then exit) | (c) | ok: exemplary - END line + stderr + `_Exit(3)`, server restarts for the next request |
| src/ds4/ds4_model.cu:13853, 14026 | CPU-lane expert format invalid at run time (expert_layout_mx refuses it at load) | (c) defensive | ok: logged, abort ("stop rather than answer zeros") |
| src/ds4/ds4_model.cu:14526 | direct packed swap: cudaMemcpy failed | (c) device error | ok: layer + error logged, abort; proposed 7 (fall back to the non-packed swap if ownership allows) |
| src/ds4/ds4_model.cu:14978 | stream sync failed before overwriting the router table's host input | (c) device error; the tables are unknown | ok: logged, abort |
| src/ds4/ds4_iq.cu:2289 (mmq_check) | MMQ CUDA error | (c); an allocation shortage already falls back (mmq_resource_ok) | ok: logged, abort |
| src/ds4/ds4_iq.cu:2636, 2693 | internal tile-format invariants (FP16/int8 H) | (c) caller bug | ok |
| src/ds4/ds4_gguf.cu:1126, 1351; src/ds4/ds4_kernels.cu:1603; src/ds4/ds4_iq.cu:1239; src/kernels/cuda/glmd_dec.cu:257, 441; glm_batch.cu:1963, 2083, 2330; glmd_batch.cu:1206, 1236, 1398 | device passes for cards that do not have them (the runtime gate never launches them) | (c) device | - |
| src/ds4/ds4_main.cpp:5345, 5358 | argument errors | not a runtime crash | exit 2 |
| src/ik2/ik2_main.cu:146 (fatal_exit) | a CUDA call failed at load | (c) | ok: `_Exit(1)` after the flush |
| src/ik2/ik2_main.cu:8672-8683 (cu_fail) | a CUDA call failed during a request | (b)+(c): the request ends with ERR and the numbers (OOM = exit 4, other = 5); the GPU state is not known after it, so the engine ends and the server restarts it | ok: exemplary |
| src/ik2/ik2_main.cu:8703 | watchdog | (c) | ok: `_Exit(3)` |
| src/ik2/ik2_kernels.cu:60 (check) | kernel launch failed | (b) in principle - it bypasses cu_fail's ERR machinery and aborts (a core dump of the pinned runs) | proposed 2 |
| src/ik2/ik2_kernels.cu:9338-9344 | mv_q6k_cols: bad device index, or the 4 MiB window-buffer cudaMalloc failed at run time | (b): a request-time OOM should end the request (cu_fail's exit 4), not abort | proposed 2 |
| src/ik2/ik2_kernels.cu:7944 and ~30 dispatch checks (7960, 8008, 8153, 8184, 8275, 8528, 8570, 8656, 8681, 8809, 9143, 9191, 9385, 9410, 9455, 9484, 9597, 9652, 9790, 9833, 9884, 9912, 10019, 10023, 10970) | arch-class gate; argument ranges (n, K, D, rank, alignment) | (c) caller bugs / device mismatch | ok: each logs its numbers, aborts |
| src/ik2/ik2_rdna.inc:668; src/ik2/ik2_rdna_pf.inc:245 | unknown expert block type in the pack | (c) corrupt model file | ok: type logged, abort |
| src/ik2/ik2_pascal.cu:38 | Pascal launch failed | (c) device error | ok: logged, abort |
| src/mm3/mm3_kernels.cu:2532 | device pass trap | (c) | - |
| src/mm3/mm3_main.cpp:2613, 2625, 2720, 2729, 2739 | argument errors | not a runtime crash | exit 2 |
| src/hy4/ds4/ds4_iq.cu:1157, 2520, 2851, 2898 | (the DS4 IQ copies) | (c) | as DS4 above |
| src/hy4/hy4_main.cpp:2042, 2292 | QUIT exit / argument errors | - | - |
| src/prefill/moe_fused_rdna4.cu:758, 760, 777, 791, 805 | host dispatch validation (expert count, alignment, geometry, quant type) | (c) - but NO reason is said before the abort | proposed 4 (add the reason line; HIP-only file, not compilable here) |
| src/prefill/moe_mmq.cu:155, 208 | quant type not covered by the MMQ dispatch / no fused gate-up build | (c) caller bug | ok: logged, exit 1 |
| src/metal/main.cpp:71; src/metal/serve.cpp:609 | argument error / QUIT | - | - |
| src/ling/ling_main.cu:2820 | (argument parsing: exit 2 with the reason - it used to abort) | - | already fixed historically |

### serve/ (the Python server)

| site | condition | class | state |
|---|---|---|---|
| serve/server.py:12709 | any exception during the load | (b) | ok: load_state.fail - /health says failed with the reason, the page keeps answering, the port stays up |
| serve/server.py request handlers | any exception in a request's handling | (b) | ok: socketserver isolates it (serve/httpserver.py:92 handle_error): one connection ends, the server lives |
| serve/server.py:2126 (_pump) | an exception in the engine-line reader thread | the engine would look stuck; the stall watchdog (SAGUARO_ENGINE_STALL_S) ends it; gpu_map.parse and _route are exception-safe by inspection | ok |
| serve/server.py:12987-12993 | the stop's closes: engine, vision encoder, MCP servers | (b) a closing hiccup must not end the server | **fixed** (4397b2f0e): close_quietly - one line per failure, the stop goes on; the atexit sweep (end_spawned) ends whatever still runs |
| serve/server.py:12975 (engine.wrap) | WRAP to a dying engine | wrap() catches OSError/ValueError itself | ok |
| serve/admin.py:154 | os._exit(RESTART_EXIT) | intentional restart, not a crash | - |
| serve/qfn_engine.py:739, 3533 (FATAL_PREFIXES) | the engine's own fatal ERR lines (a not-drained GPU) | the pump publishes EOF, waits ENGINE_FATAL_EXIT_S (10 s), then kills - a clean end, never a SIGKILL-first | ok |

Asserts: the engine code's `assert()`s are debug-only - every shipped build is Release with CMake's default
`-O3 -DNDEBUG` (the top level and engines/qfn both default CMAKE_BUILD_TYPE to Release when none is given; the HIP
backend sets -DNDEBUG explicitly). No assert-in-release path was found.

## Proposed briefs (the big items, left as a list per the plan)

1. **QFN prompt stager's copy failure (src/prefill/prefill.cpp:726).** Give the stager a per-request failure
   channel: when `copy_blobs` fails, the affected request ends with `ERR` naming layer, experts, the shard path and
   the errno, and the engine goes on (the failed experts are simply not adopted - the next read re-adapts, as the
   exchange path already does). Keep an exit only where the failure is proven process-wide (a device error).
2. **IK2's kernel aborts bypass cu_fail (src/ik2/ik2_kernels.cu:60, 9338-9344).** A hook (function pointer set at
   engine start, or a weak symbol) from the kernels library to the engine's cu_fail, so a launch failure or the
   window-buffer OOM during a request ends that request with ERR + exit 4/5 instead of abort() - which core-dumps
   the pinned runs. The ~30 dispatch-range checks stay aborts (caller bugs, not request-reachable).
3. **QFN exchange rotation (src/core/expert_source.cpp:4903, 5112).** Determine whether
   `ExchangeStorage::commit` can return false under a race (an `out` already occupied by a concurrent commit); if
   yes, skip the swap + log + count instead of aborting; if no, the abort stands as the corrupt-state guard and the
   comment should say so.
4. **moe_fused_rdna4.cu's five silent aborts (758, 760, 777, 791, 805).** Add the reason line before each (the
   arguments that failed validation). HIP-only: compile + a dispatch test on a card (manager).
5. **A CPU without AVX2/AVX-512 (src/kernels/cpu/expert_layout.cpp:133, portable.cpp:25).** Check the CPU's ISA at
   load: when the CPU expert lane is on and the CPU lacks AVX2/AVX-512, run it off with a loud load line and a
   /metrics counter instead of aborting at first use - the slower path D-054 rule 1 wants, taken automatically.
6. **glm_fast_path.cu's Windows branch (1346).** Retry the overlapped direct read (ResetEvent between attempts,
   twice) before the abort; test on Windows (manager).
7. **DS4's packed swap (src/ds4/ds4_model.cu:14526).** When the packed cudaMemcpy fails, fall back to the
   non-packed swap (or skip the swap and keep the old layout) if the ownership state allows; keep the abort only
   where the state is already inconsistent.

## Tests run and their results (CPU only)

| suite | command | result |
|---|---|---|
| the fixed retry block (harness) | g++ -std=c++20 scratch/read_slice_retry_test.cpp; ./scratch/read_slice_retry_test | 4/4: a good read takes no retry and copies the bytes; a failing read (EISDIR) retries twice then ends the engine saying the error; with the mapping kept the fallback copies, no abort; the file's end (r == 0) is not retried. The harness copies the block verbatim; the file itself needs ggml.h, which this tree's third_party/ggml does not carry |
| top-level ctest (CPU) | cmake -DMAYA_BUILD_TESTS=ON, build, ctest -j 20 (scratch/build) | 122/122 passed (the 11 EXCLUDE_FROM_ALL targets built explicitly first) |
| engines/qfn ctest (CPU) | cmake -DSAGUARO_BUILD_TESTS=ON (scratch/build-qfn), ctest -j 20 | 174/176: pool_tasks_test (timeout) and pool_cores_test (failed) are the host-state failures REPORT-int-14g already records for this box (NUMA topology; "host state"); this run's diff touches no engines/qfn file |
| serve suite | /opt/llm/saguaro/.venv/bin/python -m unittest discover -s serve -p "test_*.py" -t . | Ran 2444 tests - OK (24 skipped), including the 2 new close_quietly tests in serve/test_shutdown_inflight.py |

## GPU work left to the manager

- **Compile check of src/core/glm_fast_path.cu** (the edit here) with the real toolchain: this tree's
  third_party/ggml carries no ggml.h, so no GPU build is possible in this worktree. CUDA 13.1 and HIP builds of
  engines/qfn and the maya tree likewise.
- No card test is owed by these two changes beyond that compile check: the GLM retry only changes behaviour on a
  failed shard read (nothing on a card can drive it without a failing disk), and the serve change is Python.
- The pool_tasks_test/pool_cores_test failures above are host-state, pre-existing (REPORT-int-14g), not card tests.

## Open questions

1. Should the ~30 IK2 dispatch-range aborts and QFN's caller-bug aborts (tq_cpu.cpp, pool.cpp begin_batch) be
   unified behind one "caller bug" exit that also skips the core dump (the pinned tiers make abort()'s dump take
   minutes - DS4/IK2 already avoid it with _Exit)? The plan's scope was request-reachable paths; these are not, so
   they were left as they stand.
2. serve/server.py's `_pump` thread: an exception there (none found by inspection - parse and route guard their
   conversions) would leave the engine looking stuck until the stall watchdog ends it. A try/except around the
   pump body that logs and keeps reading was considered and left out as unnecessary; say the word if it is wanted.
3. The Windows branch of read_slice (proposed 6) is the only fixed-site sibling left unfixed - it needs a Windows
   host to verify an overlapped-I/O retry.