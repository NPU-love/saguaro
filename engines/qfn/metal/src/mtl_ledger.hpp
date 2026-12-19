// engines/qfn/metal/src/mtl_ledger.hpp - MU-1 (1.4 P3; ref/DESIGN-metal-unify.md section 6, ref/MU-1-row.md):
// the thin recording route every mtl::Context allocation passes through.
//
// The window's buffers - the dense weights, the arena chunks, the K/V, the prompt buffers, the wraps - are
// made by mtl::Context (src/mtl_rt.mm), the second Metal face beside strata::gpu, and the Ledger could not
// see any of them (DESIGN 1: "The Ledger cannot see the window's K/V, arena, dense weights or prompt
// buffers").  MEM-1 wants the opposite: the Ledger is the one component that knows every allocation, each
// with its owner.  So Context::alloc / alloc_lazy / wrap / rewrap / free / free_lazy record each result
// here - the observe-only half of the route, exactly as strata/core/mem_route.hpp does for the cudaX names
// (P2 records; nothing allocates THROUGH the Ledger yet).
//
// The bytes land in the process Ledger (the one strata::mem_route::ledger() returns) under Where::unified,
// device 0 - one pool, counted once (CTX-3) - with the owner the allocating call site names (the DESIGN 4
// table: weights, experts, kv, drafter, scratch).  The engine wires the two together once, at the window's
// init (window.cpp's `ledger_route::use(&mem_route::ledger())`); until then, and in the standalone kernel
// programs (which link mtl_rt alone), the route records into a fallback Ledger of its own, so nothing is
// lost and nothing changes.
//
// The frees are the one inverted shape, as in mem_route (review F2): a buffer's record is un-tracked BEFORE
// its MTLBuffer is released, and the record travels with the mtl::Buffer (its `owner`), so a rewrap (the
// streamed arena giving way to a K/V and growing back) moves the bytes to the new buffer under the same
// owner.  A note_free for a pointer the route never saw is a pure no-op; the Ledger's own clamps keep the
// table honest against an unpaired un-record.
//
// Pure C++ and header-only like the rest of the runtime's pieces: the host unit test
// (tests/mtl_ledger_test.cpp, a ctest seat beside mem_ledger_test) drives it with a fake context on Linux -
// no GPU, no Metal, no macOS.
#pragma once

#include "saguaro/mem/ledger.hpp"

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <unordered_map>

namespace mtl {
namespace ledger_route {

using saguaro::mem::Backend;
using saguaro::mem::BackendError;
using saguaro::mem::kNoConv;
using saguaro::mem::kNoDevice;
using saguaro::mem::kNoNode;
using saguaro::mem::Ledger;
using saguaro::mem::Owner;
using saguaro::mem::Tag;
using saguaro::mem::Where;

// The one device index the route records under: the process has one Metal device (mtl_rt makes it).
inline constexpr int kDev = 0;

// A backend that refuses everything.  The route never calls the Ledger's backend - note_alloc / note_free
// only count bytes (the ObserverBackend pattern in strata/core/mem_route.hpp, whose header needs the CUDA
// runtime names this file must not pull in) - so the fallback Ledger's backend is only ever a formality.
class NullBackend final : public Backend {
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
        (void) dev;
        *free_bytes = 0;
        *total_bytes = 0;
        return BackendError::unsupported;
    }
    const char* name() const override { return "mtl-null"; }
};

// ---- the Ledger the route records into -------------------------------------------------------------------

// The injected Ledger (the process one, once the engine has wired it), else the fallback's.
inline Ledger*& injected() {
    static Ledger* t = nullptr;
    return t;
}
inline Ledger& fallback() {
    static Ledger* l = new Ledger(*new NullBackend);   // leaked on purpose, as mem_route's Ledger is
    return *l;
}
inline Ledger& ledger() {
    Ledger* t = injected();
    return t != nullptr ? *t : fallback();
}
// The engine's one call: every later record goes into `l` (the process Ledger).  nullptr: back to the
// fallback (the tests').
inline void use(Ledger* l) { injected() = l; }

// ---- the tracked buffers (the frees' half of the pair) ------------------------------------------------------

struct Record {
    size_t bytes = 0;
    Owner owner = Owner::other;
};

inline std::mutex& tracked_mu() {
    static std::mutex m;
    return m;
}
inline std::unordered_map<void*, Record>& tracked() {
    static std::unordered_map<void*, Record> t;
    return t;
}

// The tag a record gets: the owner the call site named, no conversation (MU-1 records owners; the
// conversations' claims are MU-2's), the one device, no NUMA node.
inline Tag tag_of(Owner owner) {
    return Tag{owner, kNoConv, kDev, kNoNode};
}

// Record one allocation the caller already made (Context::alloc / alloc_lazy / wrap, after the MTLBuffer
// exists): the buffer's handle keys the record (its free finds it), the bytes go into the Ledger under the
// owner.  A null handle or zero bytes records nothing (an empty Buffer has nothing to count).
inline void note_alloc(void* handle, size_t bytes, Owner owner) {
    if (handle == nullptr || bytes == 0) return;
    {
        std::lock_guard lock(tracked_mu());
        tracked()[handle] = Record{bytes, owner};
    }
    (void) ledger().note_alloc(Where::unified, kDev, kNoNode, bytes, tag_of(owner));
}

// The un-record half: erase the handle's record and charge the Ledger's un-record with the removed record's
// own bytes and owner.  Returns false when the route never saw the handle (a buffer made before the route,
// or one made unrecorded): a pure pass-through, nothing to un-record.  Called BEFORE the raw release, as
// mem_route's routed frees are (F2): the handle cannot be re-taken under this record.
inline bool note_free(void* handle) {
    if (handle == nullptr) return false;
    Record r;
    bool found = false;
    {
        std::lock_guard lock(tracked_mu());
        auto it = tracked().find(handle);
        if (it != tracked().end()) {
            r = it->second;
            tracked().erase(it);
            found = true;
        }
    }
    if (found) (void) ledger().note_free(Where::unified, kDev, kNoNode, r.bytes, tag_of(r.owner));
    return found;
}

// The rewrap's pair (mtl::Context::rewrap): the old buffer's bytes out, the new buffer's in, under the
// same owner - one call so the two halves cannot drift apart.
inline void note_replace(void* handle, size_t bytes, Owner owner) {
    note_free(handle);
    note_alloc(handle, bytes, owner);
}

// Diagnostics for the tests (and the reconcile's curiosity): the live records' count, and one owner's
// current bytes on the unified pool.
inline size_t live_count() {
    std::lock_guard lock(tracked_mu());
    return tracked().size();
}
inline bool live(void* handle) {
    std::lock_guard lock(tracked_mu());
    return tracked().find(handle) != tracked().end();
}
inline uint64_t owner_bytes(Owner owner) { return ledger().bytes(owner, Where::unified, kDev); }

}  // namespace ledger_route
}  // namespace mtl