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

(to come - commit sha, what moved where)

## 3. No behaviour change (item 3)

(to come)

## 4. CUDA configure (item 4)

(to come)

## 5. Rules checked

(to come)

## 6. GPU tests owed to the manager

(to come)

## 7. Open questions

(to come)