// engines/qfn/include/strata/core/mem_route.hpp - every QFN allocation routes through the Ledger here
// (p2-route-allocs; ref/PLAN-migration.md P2 item 4, ref/ARCH-saguaro.md 5.1 + 14 + 17.1,
// ref/SPEC-saguaro.md MEM-1 + MEM-2).
//
// MEM-1: the Ledger is the one component that knows every device, pinned-host and VMM allocation, each
// with an owner tag. The routed_* wrappers below are the ONLY place engines/qfn calls the raw runtime
// allocation names (the lint tools/lint/raw_alloc.py fails on a raw allocation anywhere else): each
// wrapper performs the exact raw call - flags, device and error codes untouched, P2 is observe-only, the
// admission does not change - and then records the result in the process Ledger under the ambient owner
// Scope (Owner::other when none is set). The raw calls live here and in runtime/mem/src/backend_cuda.cpp
// (the Ledger's backend, not yet in the engine build: P2 records, P3's DeviceArena will make the Ledger
// allocate through it - then these bodies lose their raw calls and keep the tags).
//
// One source for the three builds, like the backend (ARCH 14 / 17.1): <cuda_runtime.h> resolves to the
// real CUDA header, to the HIP shim (include/strata/platform/hip_compat, every name mapped) or to
// metal_compat (engines/qfn/metal), so the raw calls below ARE cudaMalloc on CUDA, hipMalloc on HIP and
// strata::gpu::malloc_device on Metal. On Metal every buffer is one unified pool (CTX-3), so device and
// host kinds are recorded as Where::unified there (SAGUARO_GPU_METAL, defined by the metal build).
//
// Include this BEFORE strata/core/guarded_waits.hpp: that header redefines cudaFree and friends as
// guard macros, and the wrappers' bodies capture the raw calls while this header is preprocessed.
// guarded_waits.hpp routes its own checked calls through here, so the guards stay and the Ledger still
// sees every free.
#pragma once

#include <cuda_runtime.h>

#include "saguaro/mem/backend.hpp"
#include "saguaro/mem/ledger.hpp"

#include <cstddef>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace strata::mem_route {

using saguaro::mem::Backend;
using saguaro::mem::BackendError;
using saguaro::mem::ConvId;
using saguaro::mem::kNoConv;
using saguaro::mem::kNoDevice;
using saguaro::mem::kNoNode;
using saguaro::mem::Ledger;
using saguaro::mem::Owner;
using saguaro::mem::Table;
using saguaro::mem::Tag;
using saguaro::mem::Where;

// Metal: one unified pool, counted once (CTX-3). CUDA and HIP: device bytes are Where::device, host
// bytes Where::host_pinned.
inline constexpr bool kRouteUnified =
#if defined(SAGUARO_GPU_METAL)
    true;
#else
    false;
#endif

// ---- the process Ledger --------------------------------------------------------------------------------

// The Ledger never calls its backend in P2 (the wrappers make the raw calls themselves and only record),
// so the backend is a placeholder that refuses everything; when P3's DeviceArena routes the allocations
// THROUGH the Ledger, this is where make_cuda_backend() takes over.
class ObserverBackend final : public Backend {
public:
    BackendError alloc_device(int dev, size_t bytes, void** ptr) override {
        (void) dev; (void) bytes; (void) ptr;
        return BackendError::unsupported;
    }
    BackendError free_device(void* ptr) override { (void) ptr; return BackendError::unsupported; }
    BackendError alloc_host(size_t bytes, bool pinned, void** ptr) override {
        (void) bytes; (void) pinned; (void) ptr;
        return BackendError::unsupported;
    }
    BackendError free_host(void* ptr) override { (void) ptr; return BackendError::unsupported; }
    BackendError register_host(void* ptr, size_t bytes) override {
        (void) ptr; (void) bytes;
        return BackendError::unsupported;
    }
    BackendError unregister_host(void* ptr) override { (void) ptr; return BackendError::unsupported; }
    BackendError mem_get_info(int dev, size_t* free_bytes, size_t* total_bytes) override {
        (void) dev; (void) free_bytes; (void) total_bytes;
        return BackendError::unsupported;
    }
    const char* name() const override { return "observer"; }
};

inline Backend& observer_backend() {
    static Backend* b = new ObserverBackend;   // leaked on purpose: the process ends with it
    return *b;
}

// The one Ledger of the process (ARCH 5.1: the one shared structure). Leaked, never destroyed: a routed
// free can run at process exit (vmm.cpp's exit watch exists for the same reason), and a destroyed Ledger
// would make that undefined.
inline Ledger& ledger() {
    static Ledger* l = new Ledger(observer_backend());
    return *l;
}

// The whole ledger at one instant (MEM-2; P2 item 5's /metrics and the load table read it from here).
inline Table table() { return ledger().table(); }

// ---- the ambient owner scope --------------------------------------------------------------------------

// Who holds the bytes right now, on this thread. The load path opens a Scope around the allocations it
// makes for one owner (weights, kv, experts, pinned staging, ...); a routed allocation outside any Scope
// is recorded as Owner::other. The stack is thread-local: a conversation's own thread tags its own bytes.
class Scope {
public:
    Scope(Owner owner, int dev = kNoDevice, ConvId conv = kNoConv) : tag_{owner, conv, dev} {   // braces: Tag is an aggregate, and C++17 (a few qfn test targets) has no parenthesized aggregate init
        stack().push_back(this);
    }
    ~Scope() { stack().pop_back(); }
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;

    Owner owner() const { return tag_.owner; }
    ConvId conv() const { return tag_.conv; }
    int dev() const { return tag_.dev; }

    // The innermost open Scope, or nullptr.
    static const Scope* current() {
        const std::vector<const Scope*>& s = stack();
        return s.empty() ? nullptr : s.back();
    }

private:
    Tag tag_;
    static std::vector<const Scope*>& stack() {
        static thread_local std::vector<const Scope*> s;
        return s;
    }
};

inline int current_device() {
    int d = -1;
    return ::cudaGetDevice(&d) == cudaSuccess ? d : -1;
}

// The tag a routed allocation gets: the innermost Scope's owner / conversation / device, else Owner::other
// on the current device.
inline Tag ambient_tag() {
    Tag tag;
    const Scope* s = Scope::current();
    if (s != nullptr) {
        tag.owner = s->owner();
        tag.conv = s->conv();
        tag.dev = s->dev();
    }
    if (tag.dev == kNoDevice) tag.dev = current_device();
    return tag;
}

// ---- the tracked pointers (the frees' half of the pair) ------------------------------------------------

struct Record {
    Where where = Where::device;
    int dev = kNoDevice;
    int node = kNoNode;
    size_t bytes = 0;
    Tag tag;
};

inline std::mutex& tracked_mu() {
    static std::mutex m;
    return m;
}

inline std::unordered_map<void*, Record>& tracked() {
    static std::unordered_map<void*, Record> t;
    return t;
}

// Record an allocation the caller already made: the pointer goes into the route's map (so its free finds
// it) and the bytes into the Ledger (so the owner row, the conversation row and the view grow).
inline void track_alloc(void* p, Where where, int dev, int node, size_t bytes, const Tag& tag) {
    if (p == nullptr || bytes == 0) return;
    {
        std::lock_guard lock(tracked_mu());
        tracked()[p] = Record{where, dev, node, bytes, tag};
    }
    (void) ledger().note_alloc(where, dev, node, bytes, tag);
}

// The matching un-record, after the raw free succeeded. A pointer the route never saw (another library's
// allocation, or one made before the route) is simply not in the map: nothing to un-record.
inline void track_free(void* p) {
    if (p == nullptr) return;
    Record r;
    bool found = false;
    {
        std::lock_guard lock(tracked_mu());
        auto it = tracked().find(p);
        if (it != tracked().end()) {
            r = it->second;
            tracked().erase(it);
            found = true;
        }
    }
    if (found) (void) ledger().note_free(r.where, r.dev, r.node, r.bytes, r.tag);
}

// The manual half of the route, for the driver-API allocations the text scan cannot see (vmm.cpp calls
// cuMemCreate / cuMemRelease through resolved function pointers): record the bytes under the caller's
// tag - mem_route::ambient_tag() when the ambient Scope should own them.
inline void note_alloc(Where where, int dev, size_t bytes, const Tag& tag) {
    (void) ledger().note_alloc(where, dev, kNoNode, bytes, tag);
}

inline void note_free(Where where, int dev, size_t bytes, const Tag& tag) {
    (void) ledger().note_free(where, dev, kNoNode, bytes, tag);
}

// ---- the routed wrappers: the exact raw call, then the record -------------------------------------------

template <class T>
inline cudaError_t routed_cudaMalloc(T** p, size_t bytes) {
    cudaError_t e = ::cudaMalloc(p, bytes);
    if (e == cudaSuccess) {
        const Tag tag = ambient_tag();
        track_alloc(*p, kRouteUnified ? Where::unified : Where::device, tag.dev, kNoNode, bytes, tag);
    }
    return e;
}

inline cudaError_t routed_cudaFree(void* p) {
    cudaError_t e = ::cudaFree(p);
    if (e == cudaSuccess) track_free(p);
    return e;
}

template <class T>
inline cudaError_t routed_cudaHostAlloc(T** p, size_t bytes, unsigned flags) {
    cudaError_t e = ::cudaHostAlloc(p, bytes, flags);
    if (e == cudaSuccess) {
        const Tag tag = ambient_tag();
        if (kRouteUnified) {
            track_alloc(*p, Where::unified, tag.dev, kNoNode, bytes, tag);
        } else {
            track_alloc(*p, Where::host_pinned, kNoDevice, kNoNode, bytes, tag);
        }
    }
    return e;
}

inline cudaError_t routed_cudaFreeHost(void* p) {
    cudaError_t e = ::cudaFreeHost(p);
    if (e == cudaSuccess) track_free(p);
    return e;
}

template <class T>
inline cudaError_t routed_cudaMallocHost(T** p, size_t bytes) {
    cudaError_t e = ::cudaMallocHost(p, bytes);
    if (e == cudaSuccess) {
        const Tag tag = ambient_tag();
        if (kRouteUnified) {
            track_alloc(*p, Where::unified, tag.dev, kNoNode, bytes, tag);
        } else {
            track_alloc(*p, Where::host_pinned, kNoDevice, kNoNode, bytes, tag);
        }
    }
    return e;
}

inline cudaError_t routed_cudaHostRegister(void* p, size_t bytes, unsigned flags) {
    cudaError_t e = ::cudaHostRegister(p, bytes, flags);
    if (e == cudaSuccess) {
        const Tag tag = ambient_tag();
        if (kRouteUnified) {
            track_alloc(p, Where::unified, tag.dev, kNoNode, bytes, tag);
        } else {
            track_alloc(p, Where::host_pinned, kNoDevice, kNoNode, bytes, tag);
        }
    }
    return e;
}

inline cudaError_t routed_cudaHostUnregister(void* p) {
    cudaError_t e = ::cudaHostUnregister(p);
    if (e == cudaSuccess) track_free(p);
    return e;
}

// The HIP spellings (the files that call hipMalloc directly are inside their HIP guards; the wrappers
// exist wherever those guards can be true - SAGUARO_USE_HIP, the gfx906 shim build, or hipcc itself).
#if defined(SAGUARO_USE_HIP) || defined(SAGUARO_HIP_GFX906) || defined(__HIPCC__)

template <class T>
inline cudaError_t routed_hipMalloc(T** p, size_t bytes) {
    cudaError_t e = ::hipMalloc(p, bytes);
    if (e == cudaSuccess) {
        const Tag tag = ambient_tag();
        track_alloc(*p, kRouteUnified ? Where::unified : Where::device, tag.dev, kNoNode, bytes, tag);
    }
    return e;
}

inline cudaError_t routed_hipFree(void* p) {
    cudaError_t e = ::hipFree(p);
    if (e == cudaSuccess) track_free(p);
    return e;
}

template <class T>
inline cudaError_t routed_hipHostMalloc(T** p, size_t bytes, unsigned flags) {
    cudaError_t e = ::hipHostMalloc(p, bytes, flags);
    if (e == cudaSuccess) {
        const Tag tag = ambient_tag();
        if (kRouteUnified) {
            track_alloc(*p, Where::unified, tag.dev, kNoNode, bytes, tag);
        } else {
            track_alloc(*p, Where::host_pinned, kNoDevice, kNoNode, bytes, tag);
        }
    }
    return e;
}

inline cudaError_t routed_hipHostFree(void* p) {
    cudaError_t e = ::hipHostFree(p);
    if (e == cudaSuccess) track_free(p);
    return e;
}

#endif  // HIP spellings

}  // namespace strata::mem_route