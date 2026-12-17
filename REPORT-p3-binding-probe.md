# REPORT-p3-binding-probe - 1.4 P3 item 6 (part 1): pick the K/V binding per device at load

Job: `p3-binding-probe` (coder, unattended). Base: `int-14b` (`edc1808e66`). Branch `saguaro/q1-p3-binding-probe`.
Plan: `PLAN-p3-binding-probe.md`. CPU only - no GPU, no CUDA/HIP test binary run, no engine started, no nvidia-smi.

## Summary

The load-time probe that picks each device's K/V binding (ARCH 5.5, PERF-7) now exists: a pure selection library
(`saguaro/mem/binding.hpp`), the 10-iteration remap self-test on a shared core the P2.5 bench will adopt
(`binding_selftest_core.hpp` + `binding_selftest.cpp`), and the engine's one load line per device
(`binding CUDA<n>: remap|pointer_table|copy (<why>)`). Both CPU tests pass and `tools/check_hip_compat.py` passes.
**Nothing consumes the chosen binding yet** (p3-conv-owned-kv binds the rows to it), and **no device remaps yet**:
the compiled verdict table is the single home for P2.5's measurements, and P2.5 has not run on this base, so every
row is `unmeasured` and `choose()` conservatively never returns `remap`. The engine's CUDA/HIP build and the on-card
smoke are the manager's (CB1), listed below.

## What changed, per step (commits)

| step | commit | what |
|---|---|---|
| 1 | `2eba1e8b7a` | `runtime/mem/include/saguaro/mem/binding.hpp` - the pure selection: `enum class Binding { remap, pointer_table, copy }` + `binding_name()`; `DeviceFacts`; `binding_os()`/`binding_backend()` (off `_WIN32`/`__APPLE__`/`SAGUARO_GPU_METAL`/`SAGUARO_USE_HIP`); the compiled per-backend/OS verdict table `kRemapVerdictTable` + `remap_verdict_for()`; `has_pointer_table_path()`; `choose(facts, verdict, selftest_ok, why)`. Plus the CPU test `runtime/mem/tests/binding_test.cpp` + the `mem_binding_test` CMake target. |
| 2 | `f8407d94f3` | `runtime/mem/include/saguaro/mem/binding_selftest_core.hpp` (the shared 10-iteration map/checksum/unmap core), `binding_selftest.hpp` (`binding_selftest_run` + `binding_probe` declarations), `runtime/mem/src/binding_selftest.cpp` (the implementations), `runtime/mem/tests/binding_selftest_fake_test.cpp` (the self-test on gpu::fake) + the `gpu_fake_binding_selftest_test` CMake target. |
| 3 | `dd423717c1` | `engines/qfn/src/program/generate.cpp` - the load calls `binding_probe(d)` once per visible device and prints the one line (stderr); `engines/qfn/CMakeLists.txt` - `binding_selftest.cpp` joins `strata_engine`'s sources so the `strata` target resolves it. |

### Files (9, +641/-1)

```
runtime/mem/include/saguaro/mem/binding.hpp              (new, 167)  the pure selection + verdict table
runtime/mem/include/saguaro/mem/binding_selftest.hpp     (new,  45)  the probe's entry declarations
runtime/mem/include/saguaro/mem/binding_selftest_core.hpp(new, 130)  the shared remap-probe core
runtime/mem/src/binding_selftest.cpp                     (new,  49)  binding_selftest_run + binding_probe
runtime/mem/tests/binding_test.cpp                       (new, 127)  choose() truth table (CPU)
runtime/mem/tests/binding_selftest_fake_test.cpp         (new,  81)  the self-test on gpu::fake
CMakeLists.txt                                           (+21)       mem_binding_test, gpu_fake_binding_selftest_test
engines/qfn/CMakeLists.txt                               (+2/-1)     binding_selftest.cpp into strata_engine
engines/qfn/src/program/generate.cpp                     (+19)       the per-device load line
```

`serve/qfn_engine.py` and `serve/server.py`: **0-line diff** (this job touches the engine's `generate.cpp` and the
`runtime/mem` libraries only; no engine-extraction step applies).

## The selection (ARCH 5.5 / PERF-7 / D-025 / Q11)

`choose(facts, verdict, selftest_ok)` returns `remap` only when all three of ARCH 5.5's conditions hold -
(a) VMM supported (`vmm_available` / `CU_DEVICE_ATTRIBUTE_VIRTUAL_MEMORY_MANAGEMENT_SUPPORTED` / the HIP
equivalent), (b) the compiled verdict says `remap`, (c) the 10-iteration self-test passed - otherwise
`pointer_table` where the backend has that path, else `copy`:

- `has_pointer_table_path`: CUDA/HIP on Linux yes; **Metal** (no pointer-table kernels - Q11) and **Windows**
  (keeps today's copy-into-slot - Q11) no. Q11 (Ken 12-16, `ref/DECISIONS-ken-p3.md`) extends PERF-7 - which named
  only remap + pointer tables - to a declared third binding `copy` for those platforms.
- The verdict table is keyed by (backend, os) with a date column. **`REPORT-vmm-remap.md` does not exist on this
  base** (P2.5 has not started - `ref/P3-BREAKDOWN.md` Q1; confirmed: no `tools/bench/vmm_remap_bench.cu`, no report
  in the tree or in git history), so every row ships `RemapVerdict::unmeasured` and an unlisted pair reads
  `unmeasured` too. `unmeasured` never remaps - the conservative state that keeps nothing remapping until P2.5
  measures. Filling P2.5's verdicts + dates in is a one-row-per-backend edit when it lands.

The load runs the self-test **only where remap is possible** (VMM + verdict `ok`); while the table is unmeasured the
self-test is dormant and the load line reads `pointer_table` (CUDA/HIP Linux) or `copy` (Metal/Windows) per device.

## The self-test (ARCH 5.5 condition 3 / ARCH 20)

ARCH 20: the bench `tools/bench/vmm_remap_bench.cu` and the engine's 10-iteration self-test are "the same code".
That bench is P2.5's and is absent, so this job **creates the shared core the bench will adopt** rather than moving
it out of the bench (the plan's "move the shared code into a header both use rather than copy it" - the header did
not exist yet). `binding_selftest_core.hpp::binding_selftest_map_checksum_unmap()`: reserve a VA window once (the
stable addresses a captured graph keeps pointers into), then per cycle map fresh physical chunks under it, write a
deterministic splitmix pattern, read it back (the replay step), checksum it, unmap - failing on the first checksum
mismatch. The VA window is reserved once and the chunks cycle under it, which is the remap a row binding runs, so the
loop proves the map/unmap cycle keeps the window's bytes intact at stable addresses.

On gpu::fake the replay step is a direct read-back (the fake resolves a range's addresses through its mapped chunks;
graph capture records nothing and no graph launch exists off-card). The real card's bench adds ARCH 20's items 2/3/5a
- a captured attention-like graph replayed across a remap with a bitwise checksum, and the D-025 concurrent-kernel
stall check - which is GPU work left to the manager. `binding_selftest.cpp` is the one `runtime/mem` source that
reaches the engine's VMM (`strata/core/vmm.hpp` via the shared core) - deliberate and confined to that translation
unit, since the probe's job is to exercise the real map/unmap path; the engine links it beside `vmm.cpp` and the fake
test compiles it against the fake's compat shim, so one source runs on the card and on CPU.

## Tests run and results (CPU only; the plan's "Run ONLY" list)

Build/test environment: 40 cores, `/opt/llm/saguaro/.venv/bin/python` (3.13), `TMPDIR=$PWD/scratch`,
`scratch/build` configured `-G Ninja -DCMAKE_BUILD_TYPE=Release -DMAYA_BUILD_TESTS=ON -DMAYA_NATIVE_EXPERTS=OFF`
(no CUDA toolkit - the engine's `engines/qfn/` is not added by this configure, so the engine build is the manager's).

| test | result |
|---|---|
| `mem_binding_test` (ctest #8) - `choose()` truth table | **Passed** - 67 checks OK (direct run and via ctest) |
| `gpu_fake_binding_selftest_test` (ctest #83) - the self-test on gpu::fake | **Passed** - self-test 10/10 cycles, probe -> `pointer_table` (verdict unmeasured); direct run and via ctest (1.27 s) |
| `tools/check_hip_compat.py` | **Passed** - "every CUDA name and header the HIP build compiles has a mapping, no inline PTX, no void* arithmetic, and no CUDA-only declaration". (It scans `src`/`include`/`tests`; the new `runtime/mem` + `engines/qfn` CUDA names - `cudaMemcpy`/`cudaMemset`/`cudaDeviceSynchronize`/`cudaSuccess`/`cudaMemcpyHostToDevice`/`cudaMemcpyDeviceToHost` - were checked against `include/maya/hip_compat/cuda_runtime.h` by hand: all mapped. The `<string>:1 SyntaxWarning` it prints is pre-existing/environmental - this job adds no Python and the tool's own scan does not cover the files this job touched.) |

Compile checks (the plan's convention, not test modules):
- `g++ -std=c++20 -fsyntax-only` over the **exact shape** of the new `generate.cpp` block (the two includes,
  `cudaGetDeviceCount`/`cudaGetLastError`, the per-device loop, `binding_probe`/`binding_name`/`bp.why`, the
  fprintf) against the CUDA-shaped gpu::fake compat headers: **rc 0** (`scratch/check_binding_load.cpp`).
- The `gpu_fake_binding_selftest_test` build compiles `binding_selftest.cpp` + `vmm.cpp` against the CUDA-shaped fake
  API - a strong proxy for the card build of the self-test's VMM code.

No test was weakened; no expectation changed from "answered" to "refused" (this job adds a probe, it refuses nothing).

## Rules checked

- **PERF-7** (SPEC; "a runtime probe at load picks the binding per device: remap where VMM is supported and the
  load-time self-test passes, device pointer tables otherwise; Windows uses pointer tables until a measured run
  passes; the pointer-table path <= 0.5 % of a decode step, measured by its own A/B in P3"): the load now runs the
  probe per device and names the choice (ARCH 5.5's "the load line names the choice per device"). `remap` requires
  VMM + verdict + self-test; the fallback is `pointer_table` where the backend has the path, else `copy` (Q11's
  extension of PERF-7 for Metal/Windows). The <= 0.5 % pointer-table A/B is P2.5/`p3-pointer-table`'s measurement,
  not this job's - this job builds the selection the A/B will gate.
- **D-025** (DECISIONS; "pointer-table binding allowed where remap fails, at <= 0.5 % of a decode step, decided per
  backend; the pointer-table path gets its own A/B in P3; > 0.5 % on any card goes back to Ken; the micro-benchmark
  adds remapping while other kernels run, and a remap that stalls the device fails"): `choose()` encodes the
  per-backend verdict (`RemapVerdict::fail` -> `pointer_table`); the self-test core is the correctness skeleton the
  micro-benchmark (ARCH 20's items 2/3/5a, the stall check) extends on-card. The measurement itself is P2.5's / the
  manager's.
- **ARCH 5.5** (the three probe conditions + "the load line names the choice per device"): implemented - the three
  conditions are `choose()`'s `remap` gate and the load prints one line per device.
- **Q11 / DECISIONS-ken-p3** (Ken 12-16: Metal + Windows keep the copy-into-slot as a declared third binding
  `copy`): `Binding::copy` + `has_pointer_table_path` (Metal/Windows -> false) + the truth-table test pin it.
- No rule that forbids this: the probe refuses nothing (CTX-1 intact - it picks a binding, it does not turn a request
  away), adds no Monitor/web text (OBS-1 - the line goes to stderr/logs only), reads no new `SAGUARO_*` env (the
  settings come from the compiled table), and `main()` only calls the library (ARCH 0 / PLAN P3 item 14 - the probe
  logic is in `runtime/mem`, `generate.cpp` calls `binding_probe` and prints).

## GPU work left to the manager (CB1)

1. **The engine's CUDA + HIP builds**: `binding_selftest.cpp` now compiles into `strata_engine` and `generate.cpp`
   carries the load line. Neither is compiled on this CPU-only box (no CUDA/HIP toolkit; `engines/qfn/` is not added
   by this configure). Build the full engine (CUDA + HIP gfx906) and confirm the new translation unit + the load line
   compile and link. The fake-compat syntax check (above) is a proxy, not a substitute.
2. **The on-card load line**: start the engine on a card and confirm `binding CUDA<n>: ...` prints once per device
   with the expected binding (today: `pointer_table` on CUDA/HIP Linux, `copy` on Metal/Windows, every reason naming
   the unmeasured verdict) and that the self-test does **not** run while the verdict table is unmeasured.
3. **P2.5's remap measurement** (the real `tools/bench/vmm_remap_bench.cu`, ARCH 20 items 1-5a, ~40 min card time per
   host): measure the remap verdict per backend/OS, fill `kRemapVerdictTable`'s `verdict` + `date` rows from
   `REPORT-vmm-remap.md`, and have the bench adopt `binding_selftest_core.hpp` as its shared core. Until then no
   device remaps (the conservative default). The D-025 pointer-table <= 0.5 % A/B (`p3-pointer-table`) and the
   on-card graph-replay + stall check ride with it.

## Open questions

1. **P2.5 dependency (the plan's own Q1).** `PLAN-p3-binding-probe` lists `REPORT-vmm-remap.md` +
   `tools/bench/vmm_remap_bench.cu` as refs, and `ref/P3-BREAKDOWN.md` Q1 says "p3-binding-probe ... wait for
   REPORT-vmm-remap.md". Those inputs do not exist on this base. This job built everything that does not need the
   measurements (the selection, the verdict-table structure, the self-test, the load line, the CPU tests) and left
   the measurements + the bench to P2.5/the manager. **If the intent was for the verdicts to be populated here, the
   manager needs to supply `REPORT-vmm-remap.md` (or run P2.5 first).** As shipped, the table is all `unmeasured`, so
   the probe is inert for `remap` by design.
2. **The pointer_table/copy matrix.** `has_pointer_table_path` gives `pointer_table` to CUDA/HIP on Linux and `copy`
   to Metal and Windows (Q11). PERF-7's original wording ("Windows uses pointer tables until a measured run passes")
   and Q11's ("Windows keeps the copy-into-slot") differ; the plan's brief follows Q11 (Windows -> `copy`), which is
   what is implemented and tested. Worth a confirmation that Windows never gets a pointer-table path in 1.4.0 (and
   that CUDA-on-Windows, if P2.5 ever measures it `ok` + VMM + self-test, may `remap` - the truth-table test pins
   that corner too).
3. **The self-test's "graph replay" off-card.** ARCH 5.5 names it "map, graph replay checksum, unmap"; on gpu::fake
   there is no graph launch, so the replay step is a read-back (the data-integrity core). The true captured-graph
   replay + the D-025 stall check are on-card (the bench). Flagging so the manager does not read the fake test as
   having exercised graph replay itself.
4. **Should the load self-test VMM health even when the verdict is unmeasured?** As built, the self-test runs only
   where `remap` is possible (verdict `ok`), so while the table is unmeasured the load does no VMM probing. That is
   the efficient reading of ARCH 5.5 (the self-test gates `remap`). If a load-time VMM health line is wanted
   regardless, it is a small addition to `binding_probe`.

## Conventions / rules checked for this run

- No GPU: no CUDA/HIP test binary run, no engine started, no nvidia-smi. GPU code was built (compiled against the
  fake) and the GPU tests are listed above for the manager.
- Worktree containment: every path read/written is inside the worktree; no `/tmp`, `/opt/llm` (except the allowed
  `.venv/bin/python`), or other `/data/llm` folder. Relative paths only; no `cd`/`cd ..`.
- Temp files + command output under `scratch/` (gitignored): `scratch/build`, the configure/build/test logs,
  `scratch/check_binding_load.cpp`.
- One commit per numbered step, named paths only (never `git add -A`), no `git stash`, no attribution lines
  (no Co-Authored-By / Claude-Session / Assisted-by).
- Only the plan's test modules run, one at a time (`mem_binding_test`, `gpu_fake_binding_selftest_test`) plus
  `tools/check_hip_compat.py`. No full ctest / serve / tools suite.
- No test weakened; `serve/qfn_engine.py` 0-line diff (not touched; no extraction step applies).
- Worked alone: no sub-agents (no Task/Explore/General); every step done directly. No questions asked (unattended).