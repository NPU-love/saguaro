#pragma once
// src/gpu/fake/compat/cuda_runtime.h - the CUDA RUNTIME names the engines' host files use, on the fake device.
//
// The Metal build's approach (engines/qfn/metal/include/metal_compat/cuda_runtime.h - "the CUDA runtime names the
// host files use, on Metal"), applied to the fake: this directory goes first on the include path, so the shared
// host sources - engines/qfn's expert_cache.cpp and vmm.cpp first, the admission and the give-way's segment
// machinery - compile UNCHANGED, and every name forwards to maya::gpu::fake (src/gpu/fake/gpu_fake.hpp), whose
// semantics are the CUDA ones.  The CUDA / HIP / Metal builds never see this file.
//
// Only the names the fake's consumers use are provided; a host file that uses another one fails to compile
// against the fake, which is the point (the metal_compat header's rule).

#include <cstddef>
#include <cstdint>

#include "cuda.h"   // the driver's types the entry-point query's result enum lives with here
#include "gpu_fake.hpp"

// The runtime version the engine's #if CUDART_VERSION reads: 12.5+ took the versioned entry-point query, and
// cuda_compat.cpp answers both spellings.
#define CUDART_VERSION 12060

namespace maya_gpu_fake_compat {
inline constexpr ::maya::gpu::fake::Error bad() { return ::maya::gpu::fake::kErrorInvalidValue; }
}  // namespace maya_gpu_fake_compat

// ---- types and constants
using cudaError_t = ::maya::gpu::fake::Error;
using cudaStream_t = ::maya::gpu::fake::Stream;
using cudaEvent_t = ::maya::gpu::fake::Event;
using cudaGraph_t = ::maya::gpu::fake::Graph;
inline constexpr cudaError_t cudaSuccess = ::maya::gpu::fake::kSuccess;
inline constexpr cudaError_t cudaErrorInvalidValue = ::maya::gpu::fake::kErrorInvalidValue;
inline constexpr cudaError_t cudaErrorMemoryAllocation = ::maya::gpu::fake::kErrorMemoryAllocation;
inline constexpr cudaError_t cudaErrorNotReady = ::maya::gpu::fake::kErrorNotReady;
inline constexpr cudaError_t cudaErrorUnknown = 999;

enum cudaMemcpyKind {
    cudaMemcpyHostToHost = 0,
    cudaMemcpyHostToDevice = 1,
    cudaMemcpyDeviceToHost = 2,
    cudaMemcpyDeviceToDevice = 3,
    cudaMemcpyDefault = 4,
};

enum cudaStreamCaptureMode {
    cudaStreamCaptureModeGlobal = 0,
    cudaStreamCaptureModeThreadLocal = 1,
    cudaStreamCaptureModeRelaxed = 2,
};

// The device attributes the engines' memory code reads (the Metal compat's numbering: cudaDevAttrIntegrated is 18).
enum cudaDeviceAttr { cudaDevAttrIntegrated = 18 };

inline constexpr unsigned cudaHostAllocDefault = 0;
inline constexpr unsigned cudaHostAllocPortable = 1;
inline constexpr unsigned cudaHostAllocMapped = 2;
inline constexpr unsigned cudaHostAllocWriteCombined = 4;
inline constexpr unsigned cudaHostRegisterPortable = 1;
inline constexpr unsigned cudaHostRegisterMapped = 2;
inline constexpr unsigned cudaHostRegisterReadOnly = 8;
inline constexpr unsigned cudaEventDefault = 0;
inline constexpr unsigned cudaEventBlockingSync = 1;
inline constexpr unsigned cudaEventDisableTiming = 2;
inline constexpr unsigned cudaStreamDefault = 0;
inline constexpr unsigned cudaStreamNonBlocking = 1;

// ---- errors, devices
inline cudaError_t cudaGetLastError() { return ::maya::gpu::fake::last_error(); }
inline const char* cudaGetErrorString(cudaError_t e) { return ::maya::gpu::fake::error_string(e); }
inline cudaError_t cudaGetDevice(int* d) { return ::maya::gpu::fake::get_device(d); }
inline cudaError_t cudaSetDevice(int d) { return ::maya::gpu::fake::set_device(d); }
inline cudaError_t cudaGetDeviceCount(int* n) { return ::maya::gpu::fake::get_device_count(n); }
inline cudaError_t cudaDeviceSynchronize() { return ::maya::gpu::fake::device_synchronize(); }
inline cudaError_t cudaMemGetInfo(size_t* f, size_t* t) { return ::maya::gpu::fake::mem_get_info(f, t); }
inline cudaError_t cudaDeviceGetAttribute(int* v, cudaDeviceAttr a, int d) {
    return ::maya::gpu::fake::device_get_attribute(a, v, d);
}

// ---- memory and copies
template <class T> inline cudaError_t cudaMalloc(T** p, size_t n) {
    return ::maya::gpu::fake::malloc_device((void**) (void*) p, n);
}
inline cudaError_t cudaFree(void* p) { return ::maya::gpu::fake::free_device(p); }
inline cudaError_t cudaMemset(void* p, int v, size_t n) { return ::maya::gpu::fake::memset_device(p, v, n); }
inline cudaError_t cudaMemsetAsync(void* p, int v, size_t n, cudaStream_t s = nullptr) {
    (void) s;   // immediate streams
    return ::maya::gpu::fake::memset_device(p, v, n);
}
inline cudaError_t cudaMemcpy(void* d, const void* s, size_t n, cudaMemcpyKind k) {
    return ::maya::gpu::fake::memcpy_sync(d, s, n, k);
}
inline cudaError_t cudaMemcpyAsync(void* d, const void* s, size_t n, cudaMemcpyKind k, cudaStream_t st = nullptr) {
    (void) st;   // immediate streams
    return ::maya::gpu::fake::memcpy_sync(d, s, n, k);
}
template <class T> inline cudaError_t cudaHostAlloc(T** p, size_t n, unsigned) {
    return ::maya::gpu::fake::host_alloc((void**) (void*) p, n);
}
template <class T> inline cudaError_t cudaMallocHost(T** p, size_t n) {
    return ::maya::gpu::fake::host_alloc((void**) (void*) p, n);
}
inline cudaError_t cudaFreeHost(void* p) { return ::maya::gpu::fake::free_host(p); }
inline cudaError_t cudaHostRegister(void* p, size_t n, unsigned) { return ::maya::gpu::fake::host_register(p, n); }
inline cudaError_t cudaHostUnregister(void* p) { return ::maya::gpu::fake::host_unregister(p); }
inline cudaError_t cudaHostGetDevicePointer(void** d, void* h, unsigned) {
    return ::maya::gpu::fake::host_get_device_pointer(d, h);
}

// ---- streams, events (immediate: every wait is already done)
inline cudaError_t cudaStreamCreate(cudaStream_t* s) { return ::maya::gpu::fake::stream_create(s); }
inline cudaError_t cudaStreamCreateWithFlags(cudaStream_t* s, unsigned f) {
    return ::maya::gpu::fake::stream_create(s, f);
}
inline cudaError_t cudaStreamDestroy(cudaStream_t s) { return ::maya::gpu::fake::stream_destroy(s); }
inline cudaError_t cudaStreamSynchronize(cudaStream_t s) { return ::maya::gpu::fake::stream_synchronize(s); }
inline cudaError_t cudaStreamQuery(cudaStream_t s) { return ::maya::gpu::fake::stream_query(s); }
inline cudaError_t cudaEventCreate(cudaEvent_t* e) { return ::maya::gpu::fake::event_create(e); }
inline cudaError_t cudaEventCreateWithFlags(cudaEvent_t* e, unsigned f) {
    return ::maya::gpu::fake::event_create(e, f);
}
inline cudaError_t cudaEventDestroy(cudaEvent_t e) { return ::maya::gpu::fake::event_destroy(e); }
inline cudaError_t cudaEventRecord(cudaEvent_t e, cudaStream_t s = nullptr) {
    return ::maya::gpu::fake::event_record(e, s);
}
inline cudaError_t cudaEventQuery(cudaEvent_t e) { return ::maya::gpu::fake::event_query(e); }
inline cudaError_t cudaEventSynchronize(cudaEvent_t e) { return ::maya::gpu::fake::event_synchronize(e); }

// ---- graph capture (the fake records nothing; the capture_lock's discipline runs unchanged)
inline cudaError_t cudaStreamBeginCapture(cudaStream_t s, cudaStreamCaptureMode m) {
    return ::maya::gpu::fake::stream_begin_capture(s, m);
}
inline cudaError_t cudaStreamEndCapture(cudaStream_t s, cudaGraph_t* g) {
    return ::maya::gpu::fake::stream_end_capture(s, g);
}

// ---- the driver's entry-point query (cuda_compat.cpp): the engine's VMM code resolves cuMem* through these
cudaError_t cudaGetDriverEntryPoint(const char* symbol, void** func, unsigned long long flags,
                                    cudaDriverEntryPointQueryResult* status);
cudaError_t cudaGetDriverEntryPointByVersion(const char* symbol, void** func, int cudaVersion,
                                             unsigned long long flags, cudaDriverEntryPointQueryResult* status);