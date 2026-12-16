# REPORT-p1-hip-compat

PLAN-p1-hip-compat.md - 1.4 P1 item 4 ("One hip_compat", ref/PLAN-migration.md P1; the design doc that planned
it: docs/design/arch14/D-platform.md:59-61 "the two `hip_compat` shim sets ... become one set", its step 8 at
:364). No GPU was used: no CUDA/HIP test binary, no engine, no nvidia-smi. GPU work owed to the manager is
listed in section 6.

## 1. Inventory - every CUDA->HIP compatibility shim in the tree (item 1)

### A. The shared layer - `include/maya/hip_compat/` (the merge target)

Used by the root tree's HIP build (`MAYA_ENABLE_HIP`) and by engines/qfn's wave32 HIP build
(`SAGUARO_ENABLE_HIP`). Wiring:

- cmake/hip_backend.cmake:121-124 (`MAYA_HIP_COMPAT_INCLUDE_DIR` = this directory, `maya_hip_runtime` puts it
  BEFORE on the include path), :141-145 (force-includes `cuda_runtime.h` into every CXX and HIP source)
- engines/qfn/cmake/hip_backend.cmake:94-106 (`SAGUARO_HIP_COMPAT_DIR` defaults to the same directory,
  `strata_hip_runtime`), :143-155 (force-included between the engine's own `hip_qfn_pre.h` / `hip_qfn_post.h`)

Files (the name maps):

- include/maya/hip_compat/cuda_runtime.h:1-182 - the main CUDA runtime map (~140 `#define cuda* hip*`),
  wave64-coherent `cudaHostAlloc` inline (:65-81), `cudaMallocHost` -> `maya::hip_compat::malloc_host`
  (:107, :159-164), the `cudaFuncSetAttribute` template and `cudaGraphInstantiate` overloads (:166-176),
  the symbol-copy macros (:178-180), includes intrinsics.hpp (:182)
- include/maya/hip_compat/cuda_runtime_api.h:1-2 - forwards to cuda_runtime.h
- include/maya/hip_compat/cuda_fp16.h:1-2 - -> `<hip/hip_fp16.h>`
- include/maya/hip_compat/cuda_bf16.h:1-37 - self-contained `__nv_bfloat16` + the two conversions
- include/maya/hip_compat/cuda_profiler_api.h:1-4 - cudaProfilerStart/Stop
- include/maya/hip_compat/cublas_v2.h:1-94 - cuBLAS -> hipBLAS (the hipBLAS 0.x rocBLAS fallback :19-51;
  hipBLAS 2.x/3.x :52-94)
- include/maya/hip_compat/math_constants.h:1-4 - CUDART_INF_F
- include/maya/hip_compat/intrinsics.hpp:1-206 - device intrinsics: dp4a :18-60, byte_perm :66-69,
  vsub4/vsubss4/vcmpne4 :78-102, wave64 syncwarp :112-134, shfl/ballot :136-169, the `__*` macros :173-195,
  `__ldcs` :199-204

### B. The per-engine copy - `engines/qfn/include/strata/platform/hip_compat/` (deleted by this job)

engines/qfn's `SAGUARO_HIP_GFX906` path (the CUDA targets compiled for AMD gfx906/MI50 through HIP): the
directory goes FIRST on the include path instead of being force-included, so the engine's `#include
<cuda_runtime.h>` etc. resolve here. Wiring: engines/qfn/CMakeLists.txt:80-90 (the option), :305-324 (the
BEFORE include dirs at :315 and :318-319; `SAGUARO_HIP_GFX906=1 __HIP_PLATFORM_AMD__=1` at :314 and :320).

- engines/qfn/include/strata/platform/hip_compat/strata_hip.h:1-310 - the full map: host names :27-192 (the
  wave64 logical-32-lane warp contract :7-12, the `cudaDeviceGetAttribute` shared-mem opt-in fallback
  :89-97, always-coherent `cudaHostAlloc` :115-126, `cudaFuncGetName` :161, the `cudaFuncSetAttribute`
  template :162-168, the `cudaGraphInstantiate` overloads :172-180, `cudaInitDevice` :181-192); device side
  :194-310 (shfl/ballot/syncwarp/nanosleep :197-231, dp4a :233-248, packed byte ops :250-277,
  fmul/fadd/fsub_rn :280-297, byte_perm :300-308)
- engines/qfn/include/strata/platform/hip_compat/cuda_runtime.h:1-2 -> strata_hip.h
- engines/qfn/include/strata/platform/hip_compat/cuda_fp16.h:1-2 -> strata_hip.h
- engines/qfn/include/strata/platform/hip_compat/cublas_v2.h:1-27 - the minimal cuBLAS set for qfn
  (unconditional HIPBLAS_V2; SetMathMode/SetWorkspace accepted and ignored)
- engines/qfn/include/strata/platform/hip_compat/math_constants.h:1-4 - CUDART_INF_F / CUDART_NAN_F via
  `__builtin`

### C. Engine-specific glue around the shared layer (kept - not copies of a map)

- engines/qfn/include/strata/hip_qfn_pre.h:1-11 - WIN32_LEAN_AND_MEAN / NOMINMAX before the shared header
  (force-included first: engines/qfn/cmake/hip_backend.cmake:145,148-155)
- engines/qfn/include/strata/hip_qfn_post.h:1-12 - the Windows WDDM-budgeted `cudaMemGetInfo` remap
  (force-included last; works against either map - both map cudaMemGetInfo -> hipMemGetInfo)

### D. Found, but not a CUDA->HIP name shim (listed, not merged - with the reason)

- include/maya/sycl_compat/ (cuda_runtime.h:1-621, cuda_fp16.h:1-43, cuda_fp8.h, cublas_v2.h:1-760,
  intrinsics.hpp:1-128) - CUDA names on SYCL for the Intel lane (`MAYA_ENABLE_SYCL`), a different backend,
  not HIP; the SYCL target is due for deletion with P1 item 2 (D-016), so merging it would be wasted work.
- src/ds4/ds4_peer_cuda_compat.cuh:1-63 - the REVERSE direction: HIP names -> CUDA, for the DS4 peer
  all-reduce under `DS4_CUDA_PEER_AR` on CUDA (active only when `!MAYA_USE_HIP`, :3). Merging it into a
  CUDA->HIP header would invert its purpose.
- engines/qfn/include/strata/core/guarded_waits.hpp:12-19 - `#undef`/`#define` of four whole-device wait
  calls into checked wrappers, used on both the CUDA and the HIP builds; not a name map.
- src/prefill/ggml_cuda_host.cu:25,76 and src/prefill/moe_mmq.cu:249,321 - `GGML_USE_HIP` branches that
  compile upstream llama.cpp's ggml-cuda, which carries its own upstream vendor hip.h shim
  (third_party/llama.cpp, fetched by setup.py; not vendored in this tree). Not this tree's shim.
- The per-source `#if defined(MAYA_USE_HIP)` / `__HIPCC__` kernel guards (e.g. src/core/device.cu:29,
  src/prefill/gemm.cu:9, src/core/glm_window.cu:61) - conditional kernel code, not name maps.
- src/ds4/ds4_elastic_hip.hpp - the elastic pool's HIP port implementation; no cuda*->hip* maps in it.

## 2. The merge (item 2)

The two sets converge into ONE layer - `include/maya/hip_compat/`, the directory that was already "Saguaro's
one shared layer" for the root HIP build and engines/qfn's wave32 build (engines/qfn/cmake/hip_backend.cmake:94-97
says so) - and the per-engine copy `engines/qfn/include/strata/platform/hip_compat/` is deleted. The plan's
example path (src/gpu/hip_compat.h) is not usable literally: the interception mechanism needs the file NAMES
`cuda_runtime.h` / `cublas_v2.h` / `cuda_fp16.h` / `math_constants.h` on the include path (a build's
`#include <cuda_runtime.h>` must land on the layer), so "one header" is one layer in one directory with one
entry per include name, every engine's HIP build included.

What changed (the step-2 commit; the step -> sha map is at the end of this report):

- include/maya/hip_compat/cuda_runtime.h - the merged entry. The root/wave32 map is verbatim; the places where
  the deleted gfx906 set (strata_hip.h) mapped a name DIFFERENTLY are now `#if defined(SAGUARO_HIP_GFX906)`
  branches carrying the gfx906 text verbatim:
  - cudaDevAttrMaxSharedMemoryPerBlockOptin (hipDeviceAttributeSharedMemPerBlockOptin vs ...MaxSharedMemoryPerBlock)
  - cudaDeviceGetAttribute (the strata_device_get_attribute opt-in fallback wrapper vs the plain name)
  - cudaFreeHost (hipHostFree vs hipFreeHost)
  - cudaHostAlloc (strata_host_alloc, always coherent, vs the wave64 inline / plain hipHostMalloc)
  - cudaHostAllocDefault, cudaHostAllocMapped, cudaHostAllocWriteCombined (hipHostMalloc* vs hipHostAlloc*)
  - cudaMallocHost (the 2-arg hipHostMalloc macro vs ::maya::hip_compat::malloc_host)
  - the cudaGraphInstantiate overloads (the gfx906 set's parameter names, verbatim, so its token stream is
    unchanged)
  - the gfx906 set's own names (cudaGraphNode_t, the graph-node queries, cudaSetDeviceFlags, the device-
    scheduling flags, cudaDeviceMapHost, cudaSharedmemCarveoutMaxShared, cudaStreamCaptureStatusActive) and
    its own functions (cudaFuncGetName, cudaInitDevice) under the same guard
  - the prologue: HIP_DISABLE_WARP_SYNC_BUILTINS now also fires for SAGUARO_HIP_GFX906 (the gfx906 set set it
    unconditionally; gfx906 is wave64), and the gfx906 branch adds the set's own includes
    (<hip/hip_fp16.h>, <cstdint>, <cstdlib>) - strata_hip.h's cuda_fp16.h / cublas_v2.h entries all began at
    strata_hip.h, so a source that included any of them had the whole set; the merged cuda_fp16.h /
    cublas_v2.h keep that.
  - strata_hip.h's `#define SAGUARO_HIP_GFX906 1` is NOT carried over: CMake defines it for every source of
    that build (engines/qfn/CMakeLists.txt:320 `add_compile_definitions` + the CUDA::cudart INTERFACE at :314),
    and the merged header's guards need it predefined, so the header's own define could never fire first.
- include/maya/hip_compat/intrinsics.hpp - the device intrinsics: the SAGUARO_HIP_GFX906 branch is the deleted
  strata_hip.h device section (:194-310), verbatim (the logical-32-lane warp shuffles, ballot32, syncwarp,
  nanosleep, dp4a, the ext_vector_type packed byte ops, vcmpeq4/vcmpne4, fmul/fadd/fsub_rn with the
  contract-off pragma, byte_perm, __trap); the other branch is the existing wave32/wave64 set, verbatim. The
  two device sets stay distinct on purpose: they are different implementations (SWAR vs ext_vector_type byte
  ops, mask checks vs none) and unifying them would change the generated device code of one path.
- include/maya/hip_compat/cublas_v2.h - the SAGUARO_HIP_GFX906 branch is the deleted qfn cublas_v2.h verbatim
  (unconditional HIPBLAS_V2; CUBLAS_DEFAULT_MATH 0; SetMathMode/SetWorkspace accepted and ignored - the
  root set maps those to real hipBLAS calls, so the two cannot share), beginning with the merged
  cuda_runtime.h include where the copy began at strata_hip.h. The rest is verbatim.
- include/maya/hip_compat/cuda_fp16.h - SAGUARO_HIP_GFX906 -> the merged cuda_runtime.h (what the copy's
  cuda_fp16.h did via strata_hip.h); otherwise <hip/hip_fp16.h>, verbatim.
- include/maya/hip_compat/math_constants.h - the two sets differ (the gfx906 set: CUDART_INF_F/CUDART_NAN_F
  from __builtin; the root set: <hip/hip_math_constants.h> + CUDART_INF_F from HIP_INF_F), so both, verbatim,
  under the guard.
- DELETED: engines/qfn/include/strata/platform/hip_compat/ (strata_hip.h, cuda_runtime.h, cuda_fp16.h,
  cublas_v2.h, math_constants.h - the copy).
- engines/qfn/CMakeLists.txt - the SAGUARO_HIP_GFX906 block (:305 region) now puts the shared layer
  (`../../include/maya/hip_compat`, with an EXISTS check like the wave32 path's SAGUARO_HIP_COMPAT_DIR) first
  on the include path instead of the deleted directory (:315, :318-319 before); the option comment (:80-84)
  updated. The wave32 path (engines/qfn/cmake/hip_backend.cmake) needed no change - it already used the
  shared layer.
- Stale comments repointed: engines/qfn/src/core/ple_auto_test.cpp:394-396, engines/qfn/tests/core/device_error_test.cpp:5-6.
- Untouched on purpose: include/maya/sycl_compat/ (CUDA->SYCL, item 1 section D), src/ds4/ds4_peer_cuda_compat.cuh
  (reverse direction), engines/qfn/include/strata/hip_qfn_pre.h / hip_qfn_post.h (the engine's own glue
  force-included around the shared layer by engines/qfn/cmake/hip_backend.cmake - the post header's
  `#undef cudaMemGetInfo` works against either map), and the docs/design/arch14 analysis docs (design-time
  snapshots; D-platform.md:364's "the hip_compat sets converge (one)" is what this job lands).

Additive side effects (no source that compiles today sees a new call; each only widens what COULD compile):
the gfx906 build now also finds <cuda_runtime_api.h>, <cuda_profiler_api.h> and <cuda_bf16.h> (the shared
layer's files; the deleted copy lacked them, so no gfx906 source includes them today), and __ldcs stays
unavailable to the gfx906 device set exactly as before (the probe asserts this).

## 3. No behaviour change (item 3)

No ROCm on this host (`hipcc` is not on PATH; the cards serve other work and no CUDA/HIP binary was run), so
the plan's alternative applies: "explain why only names moved if no ROCm here - use the HIP syntax check the
repo has". Two things were done: the repo's own no-ROCm HIP check, and a preprocessing-equivalence probe that
shows the calls did not move at all.

### 3a. The repo's HIP syntax check (no ROCm needed)

- `python3 tools/check_hip_compat.py` - rc 0: "every CUDA name and header the HIP build compiles has a
  mapping, no inline PTX, no void* arithmetic, and no CUDA-only declaration the HIP build uses". (Its
  SyntaxWarning line is pre-existing, the file untouched by this job.)
- `python3 -m unittest tools.test_hip_compat` - Ran 10 tests, OK (the check's own test module, run once).
- `tools/hip_syntax_check.py` (the compiler pass) needs a ROCm install (`--rocm`); not available here - owed
  to the manager on mortar (section 6).

### 3b. The preprocessing-equivalence probe (scratch/hipcompat-eq/, gitignored)

Method: gcc's preprocessor (`gcc -E -P -x c++`) with stub `<hip/*>` / `<hipblas/hipblas.h>` headers - the
preprocessor needs no declarations, only the files to exist - over a probe TU (probe_core.cu) that includes
the layer's four intercepted/force-included entries (`cuda_runtime.h`, `cuda_fp16.h`, `math_constants.h`,
`cublas_v2.h`) and calls every name where the two pre-merge sets differed, plus representative shared ones
(the device intrinsics, the host-alloc family, the graph/symbol calls, the cuBLAS GEMM path, CUDART_*).
Three configs, each preprocessed before and after the merge:

- gfx906: `-DSAGUARO_HIP_GFX906=1 -D__HIP_PLATFORM_AMD__=1 -D__HIPCC__=1 -D__HIP_DEVICE_COMPILE__=1`
  (before: the deleted platform/hip_compat first on the include path; after: the merged layer)
- wave32: `-DMAYA_USE_HIP=1 -D__HIPCC__=1 -D__HIP_DEVICE_COMPILE__=1` (the root and qfn wave32 builds)
- wave64: the same plus `-DMAYA_HIP_WAVE64=1` (the root wave64 CDNA builds; qfn's wave32 build force-includes
  the same header with SAGUARO_USE_HIP instead of MAYA_USE_HIP - the layer branches on neither, so the two
  are one config here)

Results (before captured from the pre-merge tree, commit 06f64c6bc9; the raw outputs and the probe script
are in scratch/hipcompat-eq/, gitignored - regenerate by extracting the two pre-merge directories from that
commit):

| config | entry | result |
|---|---|---|
| gfx906 | probe_core | TOKENS IDENTICAL (raw diff: 3 whitespace-only line shifts - gcc's `<cstdint>`/`<cstdlib>` expansion emits blank-ish lines whose positions moved with the file layout; the preprocessor ignores whitespace between tokens) |
| gfx906 | probe_extra | additive: the three headers the copy lacked now resolve (section 2) |
| wave32 | probe_core + probe_extra | BYTE IDENTICAL |
| wave64 | probe_core + probe_extra | BYTE IDENTICAL |

A second, whole-header cross-check (not only the probe's names): every `#define` (name, value) pair of the
pre-merge cuda_runtime.h is present in the merged file, and the 23 pairs that are new are exactly the
gfx906 set's variants from strata_hip.h (listed in the step-2 commit message's scope; e.g.
`cudaFreeHost hipHostFree`, `cudaHostAllocMapped hipHostMallocMapped`, `cudaSetDeviceFlags hipSetDeviceFlags`).

Why the two device-intrinsic sets stay distinct (section 2): they are different implementations (SWAR vs
ext_vector_type packed byte ops, mask checks vs none, per-arch dot4 ladders); unifying them would change the
generated device code of one path - a behaviour change the plan forbids. What moved is names and files only:
each build path preprocesses to the same calls as before, shown above.

Note: include/maya/hip_compat/cuda_runtime.h was a CRLF file in HEAD (the layer's only one); the merge keeps
CRLF, so its diff is content-only. gcc's preprocessor normalizes line endings, so the probe is unaffected.

The plan's "2 representative .cu files" cannot be preprocessed here for the same reason as hipcc -E: a real
.cu pulls the engine's headers and the toolkit's; without ROCm/nvcc their includes cannot be satisfied. The
probe TU covers the same four entries and the same call surface the merge touched.

## 4. CUDA configure (item 4)

(to come)

## 5. Rules checked

(to come)

## 6. GPU tests owed to the manager

(to come)

## 7. Open questions

(to come)