# REPORT-mu-7-host-no-carve.md - MU-7 (1.4 P4 item 4): the shared host stops allocating for a backend that owns its residency

Base `dc22ce06f7` (int-14d), branch `saguaro/q1-mu-7-host-no-carve`. Plan: `PLAN-mu-7-host-no-carve.md`
(ref/DESIGN-metal-unify.md MU-7, ref/PLAN-migration.md P4 item 4). Linux side only: the declaration, the
host branches that honour it, the gpu::fake unit tests. No GPU, no engine run, no `nvidia-smi`; every log
under `scratch/`.

## 1. The task

MU-7 gives the model a say in the shared host's allocations. `ModelSpec` gains **"weights mapped, own
residency"**: when a backend sets it, the shared QFN host code does no slot carve, no pinned host staging,
no device weight copies and no expert-cache sizing for that backend - the backend's own residency (its decode
window / arena) owns those bytes. CUDA and HIP never set it, so their behaviour is byte for byte what it was.
The Metal side sets it when MU-6's MetalStep declares own residency; where, and what the Mac build must still
check, is section 6.

The ref docs list four things the declaration suppresses (`ref/DESIGN-metal-unify.md` MU-7 row,
`ref/PLAN-migration.md` P4 item 4: "no slot carve, no host expert cache, no device weight copies, no prompt
loan"); the plan's binding sentence names three ("no slot carve, no pinned host staging and no expert-cache
sizing"). All four are addressed - the fourth (the prompt loan) is subsumed by the expert-cache gate, section 2.

## 2. The declaration and the four host branches

`strata::core::ModelSpec` (`engines/qfn/include/strata/core/model_spec.hpp`) is a pure struct (ARCH 3: no
allocation) whose first field is `bool weights_mapped_own_residency = false`. The host branches live in
`engines/qfn/include/strata/core/host_residency.hpp` - inline, so the gpu::fake test drives the SAME code the
host runs:

| ref-doc item | the branch | where |
|---|---|---|
| no slot carve | `carve_session_state(spec, bytes, &buf)` - under the declaration the carve is untouched address space (`untouched_carve_bytes`: an anonymous mapping, committed lazily, unmapped with the process - the mechanism the Metal decode window's carve already is); otherwise the routed `cudaMalloc`, byte for byte as before | generate.cpp solo + batch slot carves |
| no pinned host staging | `alloc_weight_upload_staging(spec, chunk, &in, &out)` - under the declaration the pair is left null and nothing is allocated; otherwise the two pinned buffers exactly as before | weights.cpp's upload staging |
| no device weight copies | `WeightTable::load` metadata-only mode: with the declaration `upload == false`, every row takes the existing skipped-row path (`data == nullptr`, `resident == false`), `arena_base` is never written and `report().arena_bytes == 0`; the device weight arena is not allocated at all | weights.cpp + generate.cpp's arena allocation |
| no expert-cache sizing | `o.expert_cache = 0` under the declaration - exactly the `--expert-cache 0` shape (`auto_cache` false, the cache never opened) | generate.cpp, before `auto_cache` is computed |
| no prompt loan | **subsumed** - the prompt path borrows the expert cache's device slots (`fits_one` requires `k + 128 > p.cache->slots()`); with a 0-slot cache no chunk can ever be loaned, the scan returns 0 and the prompt path runs on its own buffers. No separate branch (section 8, open question 2) | - |

`release_untouched_carve(buf, bytes)` gives an untouched carve back (the batch slot's failure path); the solo
carve rides with the process, as the Metal build has always left it.

## 3. The changes (per file)

- **`engines/qfn/include/strata/core/model_spec.hpp`** (new): `ModelSpec`, the declaration's seat. MU-6 grows
  this struct into the full declaration (shapes, state parts, `describe()`/`bind()`); until then this is its seat.
- **`engines/qfn/include/strata/core/host_residency.hpp`** (new): `untouched_carve_bytes`,
  `release_untouched_carve`, `carve_session_state`, `alloc_weight_upload_staging`. POSIX `mmap(MAP_ANON)` /
  Windows `VirtualAlloc(MEM_RESERVE|MEM_COMMIT, PAGE_READWRITE)` (the Windows arm compiles though no Windows
  backend declares own residency today).
- **`engines/qfn/include/strata/core/weights.hpp`**: includes `model_spec.hpp`; `WeightTable::load` gains a
  trailing `const ModelSpec& spec = ModelSpec()` (a default, so every existing caller is unchanged).
- **`engines/qfn/src/core/weights.cpp`**: includes `host_residency.hpp`; `const bool upload =
  !spec.weights_mapped_own_residency`; the arena-size check is `if (upload && arena_bytes < pool)`; the staging
  pair is allocated by `alloc_weight_upload_staging` (the helper cleans up on failure, so the caller's
  error path no longer frees); the row loop is `if (skipped[row_i] || !upload)` - under the declaration every
  row takes the metadata-only path, which ends `table_[r.name] = wr; ++report_.tensors; continue;` (the
  existing skipped-row mechanism, so `dst_base`/`arena_base`, null under the declaration, is never
  dereferenced); the final staging free is null-guarded; `report_.arena_bytes = upload ? pool : 0`.
- **`engines/qfn/src/program/generate.cpp`**: includes `host_residency.hpp`; `strata::core::ModelSpec spec;`
  declared once, before the load and the physical gate, so every site reads the one declaration; the weight
  arena allocation is wrapped in `if (!spec.weights_mapped_own_residency)` (`ce` defaults to `cudaSuccess`, so
  the skip is safe and `arena` stays null - which `load` never dereferences); `wt.load(..., spec)`; the solo
  and batch slot carves call `carve_session_state`; the batch slot's failure free is flag-aware
  (`release_untouched_carve` vs `cudaFree`, the Metal `munmap` arm unchanged); the expert-cache gate
  (`if (spec.weights_mapped_own_residency) o.expert_cache = 0;`) sits before `auto_cache`; the final
  `cudaFree(sbuf)` is wrapped in `if (!spec.weights_mapped_own_residency)` (the declaration's carve is an
  anonymous mapping too - it rides with the process).
- **`tests/mu7_host_residency_test.cpp`** (new): the gpu::fake unit test (section 5).
- **`CMakeLists.txt`**: the `mu7_host_residency_test` seat beside the other gpu::fake tests.

## 4. CUDA / HIP byte-identical (the plan's hard constraint)

The flag defaults to `false` and CUDA/HIP never set it, so every branch takes its former path: the carve is
the routed `cudaMalloc`, the staging is the two pinned buffers, the weight arena is allocated and uploaded,
the expert cache sizes as before, the prompt loan plans as before. The gpu::fake test asserts both halves -
unset (the default): the fake's device figure grows by the carve and its pinned figure by the staging pair;
set: the fake records no device allocation and no pinned allocation.

## 5. Tests run and their results (all CPU-only; no GPU, no engine run, no `nvidia-smi`)

Environment: `TMPDIR=$PWD/scratch` (absolute - the int-p3a trap), `CUDA_VISIBLE_DEVICES=` for every test run.

- **`mu7_host_residency_test`** (gpu::fake, the plan's "unit tests on gpu::fake showing no carve/staging when
  set and the unchanged plan when not"): **15 checks OK**. Set: `carve_session_state` returns `cudaSuccess`
  with a real pointer but `gf::allocated_bytes()` is unchanged (no device carve), and
  `alloc_weight_upload_staging` returns true with the pair left null and `gf::pinned_bytes()` unchanged (no
  staging). Unset: the carve grows `allocated_bytes()` by the carve and the staging grows `pinned_bytes()` by
  the chunk and its double, both buffers live.
- **CPU host build + ctest** (`-G Ninja -DCMAKE_BUILD_TYPE=Release -DMAYA_BUILD_TESTS=ON
  -DMAYA_NATIVE_EXPERTS=OFF`, `scratch/build`): configure rc 0 (`scratch/cpu_configure.log`), build rc 0
  228/228 (`scratch/cpu_build.log`), the 11 `EXCLUDE_FROM_ALL` targets by name rc 0
  (`scratch/cpu_build_exclude.log`, the int-14d process), **ctest 106/106** (`scratch/cpu_ctest2.log`; the
  105 baseline + this test at #92, `mu7_host_residency_test ... Passed`). The first ctest run
  (`scratch/cpu_ctest.log`) showed the 11 `EXCLUDE_FROM_ALL` targets "Not Run" until they were built by name -
  the same 11 the int-14d baseline built; my test passed there too (#92).
- **`weights.cpp` `-fsyntax-only`**: rc 0 against the fake compat shim and rc 0 against the real CUDA 13.1
  headers (`scratch/wt_cuda.log`, zero errors).
- **`generate.cpp` `-fsyntax-only`** (the tree's own compile gate for this TU on this host, the int-14d
  metal_compat stub gate): rc 0, zero output, non-Metal host path - the path the flag's branches drive - with
  `-DCUDART_VERSION=12060 -DSTRATA_VERSION='"0.1.49.2"'` (`scratch/gen_syntax.log`); and rc 0 against the real
  CUDA 13.1 headers (`scratch/gen_cuda.log`, zero errors). The Metal path (`-DSAGUARO_GPU_METAL=1`) needs
  `sys/sysctl.h` (generate.cpp:78, a macOS header) and so is not checkable on Linux - the Mac build check,
  section 6 (`scratch/gen_syntax_metal.log`).

`generate.cpp` and `weights.cpp` are host `.cpp` TUs (the `strata` project is `LANGUAGES CXX`; `generate.cpp`
has no raw `<<<>>>`), compiled with the C++ compiler and the CUDA headers - which is what the `-fsyntax-only`
against the real CUDA 13.1 headers reproduces. No `.cu` file was changed, so the engine's nvcc kernel
compilation is unaffected by this work.

## 6. Where the Metal side must set the declaration (Mac build check owed)

The flag is a decision of the model's step, not of the shared host. `generate.cpp`'s `spec` (the seat, before
the load) is default-constructed; MU-6's MetalStep (`models/qfn`'s Model with CudaStep + MetalStep) sets
`spec.weights_mapped_own_residency = true` for the Metal step, before the host branches read it. Nothing sets
it today, so no current build's behaviour changes. The Mac build must still check, under the declaration:

1. **The Metal path compiles on macOS** (`sys/sysctl.h` and the rest of the `SAGUARO_GPU_METAL` arms) - not
   checkable on this Linux host.
2. **The physical gate** (`p3-plan-at-load`, generate.cpp just below the `spec` declaration) still prices
   `pool_bytes` as device demand. With unified memory the weights are mapped, not copied into a device arena,
   so the gate's device-demand refusal may need to price the mapped weights differently under the declaration.
   Left unchanged here (CUDA/HIP never set the flag, so the gate is byte-identical for them).
3. **`WeightTable::find(...).data` consumers** see `data == nullptr` under the metadata-only load (the PLE
   wiring's `blk.1.ple_*`, the router's `blk.N.ffn_gate_inp.weight`; the head's `output.weight` reads only
   `ne1` metadata and is unaffected). The Metal step must map those tensors from its own arena.
4. **MU-7's deletion list** (ref/PLAN-migration.md P4 item 4): `purge_device_allocations` and the loan-retry
   re-pricing become unnecessary once the MetalStep owns the residency (the host never allocated them) -
   deleted with MU-6, not here.

## 7. GPU / real-tree work owed to the manager (none run here)

- **The full CUDA sm_75 engine build** (`-DCMAKE_CUDA_COMPILER=/usr/local/cuda-13.1/bin/nvcc`,
  `MAYA_ENABLE_CUDA=ON SAGUARO_QFN=ON`, the `saguaro-qfn`/`strata` target): blocked on this host by the
  missing `third_party/llama.cpp` ggml checkout - `engines/qfn`'s `SAGUARO_GGML_DIR` is empty by default and
  would fetch the pinned commit (network, outside the worktree); `engines/qfn/third_party/ggml` holds only the
  shared headers, not full ggml. The changed host TUs were verified against the real CUDA 13.1 headers instead
  (section 5); the int-14d precedent lists the merged tree's CUDA + HIP builds with the manager.
- **The HIP gfx906 build** (the same ggml blocker).
- **The Mac / Metal build** and the four checks of section 6.
- **Card runs** - none here (no GPU, no engine, no `nvidia-smi`); the plan's "No card runs."

## 8. Open questions for the manager

1. **The expert-cache gate is unconditional under the declaration.** It sets `o.expert_cache = 0` even when an
   explicit `--expert-cache N` was given (the window owns the experts, so any host cache is wasted). The plan's
   wording is "no expert-cache sizing" (sizing = the auto path); the ref doc says "no host expert cache." I
   took the unconditional reading. Confirm, or narrow it to the auto path only (`spec... && o.expert_cache < 0`).
2. **The prompt loan is subsumed, not separately branched.** With a 0-slot cache the loan scan's `fits_one`
   cannot meet its 128-slot floor, so no chunk is loaned and the prompt path runs on its own buffers. The
   ref doc lists "no prompt loan" as a fourth item and deletes the loan-retry re-pricing (its `G:12670-12677`)
   - those deletions are MU-6/Mac territory (the MetalStep owns the prompt buffers). Confirm the subsumption is
   acceptable for MU-7's Linux-side scope.
3. **`SAGUARO_HC_Q8`** (the host Q8_0 quantizer): `read_bf16_host` reads from the pack file, so it works under
   the metadata-only load (`data == nullptr` rows). Whether HC_Q8 still applies when the backend maps the
   weights is a Metal-side question; left unchanged.
4. **The physical gate's pricing under the declaration** (section 6.2) - left unchanged; the Mac build check.

## 9. Rules checked / constraints honoured

No GPU, no engine, no `nvidia-smi`; relative paths only (the documented venv python where a python was
needed - none was); `scratch/` for every log; named-path commits, never `git add -A`; no `cd`/`cd ..`, no
`git stash`, no `pkill -f`/`pgrep -f`; the plan's named builds and the tree's own compile gate for the engine
TU; no test weakened; no sub-agents; no questions asked; no `Co-Authored-By` / `Claude-Session` /
`Assisted-by` lines; no push.