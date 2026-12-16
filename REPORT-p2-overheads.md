# REPORT-p2-overheads - PLAN-p2-overheads.md (1.4 P2 item 2: named overheads measured at load (D-007), on the p2-ledger-lib library)

ref/PLAN-migration.md P2 item 2, ref/DECISIONS.md D-007, ref/ARCH-saguaro.md 14 (and 5.1), ref/SPEC-saguaro.md MEM-1/2/3.
Two commits for the work (one per step below) plus this report's commit, all on branch `saguaro/q1-p2-overheads`.
No GPU was used: no CUDA/HIP test binaries, no engine, no nvidia-smi; the HIP syntax check the plan names stays with
the manager (mangonel) and is listed at the end.

## 1. What changed

**Step 1 (85fa9a968c) - the measurement library.**

- `runtime/mem/include/saguaro/mem/load_overheads.hpp` - the named overheads measured at load, header-only like
  the rest of the pure runtime pieces (the ledger.hpp pattern), built on the p2-ledger-lib Ledger:
  - `OverheadKind` - the six named overheads of D-007 / MEM-3, in the engine's load order: `driver_context`
    (the CUDA/HIP context creation delta), `blas_ws` (cuBLAS/hipBLASLt workspaces), `graph_pool` (CUDA/HIP graph
    memory pools), `comm` (NCCL/RCCL), `vision_tower` (MEM-12, D-012), `drafter`.
  - `overhead_name(kind)` - the name the Ledger keeps the overhead under (the reconcile report and the /metrics
    label read it); `overhead_owner(kind)` - the owner tag from the fixed Owner set (MEM-1): driver, blas_ws,
    graph_pool, comm, vision; the drafter has no owner of its own in the fixed set, so it is `Owner::other`
    told apart by its name, the way the table keeps it.
  - `OverheadMeter` - one window per device: `begin(dev)` snapshots the device's free bytes through
    `Backend::mem_get_info` (the MEM-3 source), `end(dev, kind)` reads them again and records the delta into
    `Ledger::note_overhead` under the kind's name. The delta is clamped at zero - free bytes that GROW inside a
    step are a foreign release, not our overhead (MEM-3 compares against this process's own use, never the
    card's free memory) - and the named row is still kept, measured, nothing observed. A failed mem_get_info
    records nothing rather than a wrong number: the window is spent, the step unmeasured (no measure across two
    steps). Windows on different devices are independent; a second begin replaces the snapshot; an invalid kind
    is refused and the window survives.
  - `load_table()` - the log table at load: one line per measured overhead (device, name, owner, MiB) and the
    total - the figures D-007 subtracts from capacity.
- Observe-only: nothing in the engines calls the meter yet. The Ledger's engine wiring is PLAN-migration P2
  item 4 (and, as the p2-ledger-lib report noted, no CUDA/HIP CMake target compiles the backend yet); the load
  line's print and `/metrics` are item 5. This step is the measurement mechanism + its CPU test.

**Step 2 (3a2b8423d1) - the CPU unit test.**

- `runtime/mem/tests/overheads_test.cpp` - the whole measurement path on CPU against a fake backend whose
  `mem_get_info` the test drives (the kv_ctx_guarantee_test / ledger_test pattern): 83 checks. The kind
  vocabulary (names, owner tags, invalid kinds); one window one step; the engine's whole load in order across
  two devices (seven steps, per-device sums, per-device named rows, the load table's lines and total); the
  failure paths (end without a window; a source that breaks at begin - nothing opens, the stale window is spent;
  a source that breaks at end - nothing recorded, the window spent either way); free bytes that grow clamp to
  zero with the row kept; a replaced snapshot; an invalid kind refused with the window kept; per-device
  independence; the ledger's view and the meter's samples agreeing to the byte (what the P2 item 3 reconcile
  reads).
- `CMakeLists.txt` - registered as `mem_overheads_test` in the `MAYA_BUILD_TESTS` block, beside `mem_ledger_test`.

## 2. Files

| File | State |
|---|---|
| `runtime/mem/include/saguaro/mem/load_overheads.hpp` | new (step 1) |
| `runtime/mem/tests/overheads_test.cpp` | new (step 2) |
| `CMakeLists.txt` | mem_overheads_test registered (step 2) |
| `REPORT-p2-overheads.md` | this report (step 3) |

Nothing else touched: no engine file, no serve/ file, no backend file (the meter goes through the `Backend`
interface; the raw calls stay in `runtime/mem/src/backend_cuda.cpp`, MEM-1).

## 3. Tests run and their results (all CPU-only)

| Test | Result |
|---|---|
| `mem_overheads_test` via g++ -std=c++20 -Wall -Wextra -O1 -pthread (fake backend) | 83 checks OK |
| same under -fsanitize=address,undefined | 83 checks OK |
| same under -fsanitize=thread | 83 checks OK |
| cmake configure (MAYA_BUILD_TESTS=ON) + `cmake --build --target mem_overheads_test` + `ctest -R ^mem_overheads_test$` | configured clean, built clean, 1/1 passed |
| `g++ -fsyntax-only -std=c++20 -Wall -Wextra -Werror` of the header standalone (scratch probe) | clean |

Only the test module the plan names ("CPU tests with the fake backend") was run, one at a time; `mem_ledger_test`
was not re-run (its inputs are unchanged). No GPU binary was built or run; no engine; no nvidia-smi.

## 4. Rules checked

- **MEM-3** (fixed overhead measured at load as named owners; the source is the free-memory delta around our own
  use, never the card's free memory): the meter measures each named step as a before/after `mem_get_info` delta;
  a delta that grew is clamped to zero (a foreign release is not ours); a failed source records nothing rather
  than a wrong number. The reconcile itself (ProcessUse per platform, the leak detector, the 64/256 MiB bounds)
  is P2 item 3, not this step.
- **MEM-2** (the ledger knows, per device, the named fixed overheads): every measured step lands in the Ledger's
  view as a named row (`note_overhead`), summed per view, per device - tested, and the view/samples agreement is
  pinned to the byte.
- **MEM-1** (raw allocation calls only in the backend files): the meter calls nothing raw; it reads through
  `Backend::mem_get_info` and records through `Ledger::note_overhead`.
- **D-007** (the named overheads at load; tolerance against this process's own use): the kind set is exactly the
  plan's list (CUDA/HIP context, cuBLAS/hipBLASLt workspaces, graph pools, NCCL/RCCL, vision tower, drafter);
  the clamp implements "compares against this process's own use, never the card's free memory".
- **D-012** (the vision tower's VRAM is a ledger owner sized by the planner): `vision_tower` is one of the named
  kinds, tagged `Owner::vision`.
- **ARCH 5.1** (`note_overhead(Where, dev, name, bytes)` - the named overheads at load): the meter's recording
  path is exactly that call.
- **ARCH 14** (CUDA and HIP from one source, one hip_compat): the meter is backend-agnostic - pure C++ over the
  `Backend` interface - so the SAME header is the CUDA, HIP and Metal measurement path; it adds no CUDA/HIP
  name, so hip_compat needs no entry (check_hip_compat.py's domain is unchanged).
- **ARCH 2.1** (the mutex only at a quiet point): the meter runs at load, around load steps, never on the decode
  path; `note_overhead`'s mutex is a load-time acquisition.
- **MEM-6 / MEM-11**: untouched by this step (no committed chunks move; overheads are not conversation bytes).

## 5. GPU work left for the manager (none run here)

1. **HIP syntax check on mangonel** (the plan names it): `python tools/hip_syntax_check.py --rocm <rocm-install>
   runtime/mem/include/saguaro/mem/load_overheads.hpp runtime/mem/tests/overheads_test.cpp` - the tool takes
   explicit files; this box has no ROCm. Expect clean: the new code names no CUDA/HIP symbol (pure C++ over the
   `Backend` interface), so there is nothing for the check to find beyond the plain build, which passes.
2. **CUDA compile**: nothing new to compile on a CUDA host from this step (header-only, exercised by the g++
   builds); the backend's `nvcc` compile listed by the p2-ledger-lib report still stands for when item 4 wires it.
3. **The Mac Metal build**: no Metal-specific change in this step; the p2-ledger-lib report's Metal build check
   stands unchanged.
4. Nothing calls the meter yet, so no behaviour change can reach a card from this step; the first
   card-observable change remains P2 item 4 (routing QFN's allocations through the Ledger) + item 5 (the load
   table on the load line and `/metrics` per owner).

## 6. Open questions

1. **Engine wiring**: the QFN engine's load steps (context creation, workspace init, graph capture, comm init,
   tower load, drafter load) get their begin/end pairs when the Ledger enters the engine build - P2 item 4. The
   meter's API is shaped for it (one window per device, the engine loads its cards step by step), but the
   wrapping itself needs the engine's CUDA/HIP build, which this branch does not have wired yet (the
   p2-ledger-lib report's open question 2).
2. **Host-side overheads**: the meter is device-only (the six kinds are all device-side). If item 3's reconcile
   wants host named overheads (e.g. the pinned staging ring), `Ledger::note_overhead` already takes the host
   kinds with the node in its `dev` argument (the p2-ledger-lib report's open question 5); a host meter would
   grow then, not now.
3. **The drafter's owner**: no `drafter` owner in the fixed Owner set (the set is fixed so the per-owner
   counters are fixed atomics, ARCH 2.1); the drafter is `Owner::other` + its name. If the planner (P2 item 8)
   needs a drafter owner for `must(d)`, that is a fixed-set change with its own cost - flag it then.
4. **One window per device at a time**: a load step that spans several devices needs one meter window per
   device (the engine's steps are per-device today). If a future step is genuinely cross-device, the meter grows
   a multi-dev window shape then.
5. **The load table's format**: MiB with one decimal, one line per overhead + a total. Item 5 owns the load
   line's final shape and the `/metrics` labels (`saguaro_overhead_bytes{dev,name}`, ARCH 13); the renderer is
   local to this header and changes there without touching the measurement.
6. **Overhead rows persist for the run** (like the per-conversation rows, the p2-ledger-lib report's open
   question 4): there is no reset API; item 3's leak detector decides whether rows are re-measured or kept.