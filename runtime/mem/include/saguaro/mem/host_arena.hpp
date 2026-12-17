// runtime/mem/host_arena.hpp - the HostArena (p3-host-arena, 1.4 P3 item 7;
// ref/ARCH-saguaro.md 5.6 "K/V tiers and the host arena" + 2.4 "Hot-path budget";
// ref/SPEC-saguaro.md CTX-3a, MEM-1, PERF-9).
//
// The problem this solves (ARCH 5.6): QFN's streamed host K/V used to grow by registering
// pieces as it went - `cudaHostRegister` at layer.cpp's grow (ms to 100s of ms, holds
// mmap_lock, ARCH 5.6) reached from a slot's grow, i.e. from the DECODE path.  PERF-9 puts
// the runtime's own host work per step at <= 50 us with "growth backed ahead of need, off the
// step", and ARCH 2.4 states the rule plainly: "Host K/V growth takes pages from a
// pre-registered HostArena, so cudaHostRegister never runs on the step path."
//
// The HostArena is that pre-registration.  Per NUMA node it keeps chunks of 1 GiB
// (kChunkBytes), each allocated on that node (numa_place.cpp's binding) and registered for
// DMA through the Ledger backend AHEAD of need:
//   * shared mode (default): registration is lazy - `ensure_ahead()` keeps ONE chunk past the
//     pre-grow watermark registered, so a growing conversation sub-allocates from room that is
//     already pinned;
//   * dedicated mode (MEM-11; p3-memory-modes sets the flag): `ensure_all()` registers every
//     chunk at load, and nothing is ever registered afterwards.
// Growth is then a sub-allocation plus a ledger retag to `kv` + the conversation id - no raw
// allocation, no registration, no device sync on the step path.
//
// ROCm (ARCH 5.6, CTX-3a): DMA-pinned host memory is at most the TTM `pages_limit` (hipHostRegister
// does not pin, so the pinned chunks come from `hipHostMalloc` within the limit - the backend's
// `alloc_host(pinned)`).  PAST the limit the arena stops pinning: the chunk stays pageable and is
// staged through a small pinned bounce ring, a measured speed trade, logged ONCE (kLogOnce).
//
// MEM-1: this file makes no raw allocation call.  Every allocation, registration and free goes
// through the injected `HostArenaOps` (which the engine wires to the Ledger's backend / numa_place
// and the CPU unit test wires to gpu::fake), and every byte is recorded in the `Ledger` under
// Owner::kv on its NUMA node.  The arena is header-only like the rest of runtime/mem (the
// kv_ctx_guarantee.hpp / ledger.hpp pattern): one translation unit per consumer, no build-graph
// change until the engine links it.
//
// Threading: `ensure_ahead` / `ensure_all` run off the decode step (the `mem` thread once
// p3-mem-thread-pregrow lands; until then the caller runs them where a slot is backed a step
// ahead - generate.cpp's slot_admit_fit tail).  `alloc` / `release` run on whatever thread owns
// the conversation; the arena's own mutex guards its chunk table, and the Ledger guards its own.
#pragma once

#include "saguaro/mem/ledger.hpp"
#include "saguaro/mem/types.hpp"

#include <cstdint>
#include <cstdio>
#include <functional>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace saguaro::mem {

// When the arena registers its chunks (ARCH 5.6).  `shared` registers lazily, one chunk past the
// pre-grow watermark; `dedicated` (MEM-11) registers everything at load and never again.
enum class HostArenaMode : uint8_t {
    shared = 0,
    dedicated = 1,
};

inline constexpr size_t kHostArenaChunkBytes = 1ull << 30;   // ARCH 5.6: 1 GiB chunks per NUMA node

struct HostArenaConfig {
    size_t chunk_bytes = kHostArenaChunkBytes;   // one chunk's size (ARCH 5.6)
    HostArenaMode mode = HostArenaMode::shared;  // shared: lazy ahead-of-need; dedicated: all at load
    size_t ttm_limit_bytes = 0;                  // ROCm TTM pages_limit (CTX-3a); 0 = no limit.  Past it the
                                                 // arena stops pinning and falls back to the bounce ring.
    size_t pregrow_watermark_bytes = 0;          // the pre-grow watermark: ensure_ahead keeps one chunk past
                                                 // the bytes the node's conversations have backed so far
    size_t bounce_ring_bytes = 4ull << 20;       // the pinned bounce ring staged past the TTM limit (ARCH 5.6)
    size_t alignment = 4096;                     // a sub-allocation's alignment (a page)
};

// The host-memory operations the arena needs, injected so the SAME arena runs against gpu::fake
// (NUMA nodes + the TTM pinned cap) in the CPU unit test and against the real CUDA / HIP /
// numa_place in the engine.  `reg` is the DMA pin (cudaHostRegister / hipHostRegister through the
// Ledger backend): the arena calls it ONLY from ensure_ahead() / ensure_all() - never from alloc()
// - which is exactly what keeps cudaHostRegister off the decode path (PERF-9, ARCH 2.4).
struct HostArenaOps {
    // Allocate `bytes` of host memory intended for NUMA `node` (node < 0: the allocator's choice).
    // Pageable for now - `reg` pins it.  nullptr on refusal (the node is full, the OS said no).
    std::function<void* (size_t bytes, int node)> alloc;
    // Free a chunk's memory (the matching `free` of `alloc`).
    std::function<void (void* p, size_t bytes)> free;
    // Register [p, p + bytes) for DMA on NUMA `node` (the Ledger backend's register_host).  True on
    // success; false on refusal - on ROCm that is the TTM pinned cap (CTX-3a), and the arena then
    // leaves the chunk pageable and stages it through the bounce ring (ARCH 5.6).
    std::function<bool (void* p, size_t bytes, int node)> reg;
    // Unregister [p, p + bytes).  True on success.
    std::function<bool (void* p)> unreg;
    // The one-shot log (the bounce-ring notice, ARCH 5.6 "logged once").  Defaults to a single
    // stderr line the first time it is asked.
    std::function<void (const std::string& msg)> log_once;
};

// The HostArena: pre-registered host K/V chunks per NUMA node, sub-allocated on the growth path.
class HostArena {
public:
    HostArena(Ledger* ledger, HostArenaOps ops, HostArenaConfig cfg = HostArenaConfig{})
        : ledger_(ledger), ops_(std::move(ops)), cfg_(cfg) {
        if (cfg_.chunk_bytes == 0) cfg_.chunk_bytes = kHostArenaChunkBytes;
        if (cfg_.alignment == 0) cfg_.alignment = 4096;
    }
    ~HostArena() {
        std::lock_guard<std::mutex> g(mu_);
        for (Chunk& c : chunks_) {
            if (c.registered && ops_.unreg) (void) ops_.unreg(c.ptr);
            if (ops_.free) ops_.free(c.ptr, c.bytes);
        }
        if (bounce_ring_ != nullptr) {
            if (bounce_ring_registered_ && ops_.unreg) (void) ops_.unreg(bounce_ring_);
            if (ops_.free) ops_.free(bounce_ring_, bounce_ring_bytes_);
            bounce_ring_ = nullptr;
        }
        chunks_.clear();
    }

    HostArena(const HostArena&) = delete;
    HostArena& operator=(const HostArena&) = delete;

    // ---- registration ahead of need (OFF the decode step; PERF-9, ARCH 5.6) -----------------

    // Keep `node` registered one chunk past its pre-grow watermark: while the node's chunks cover
    // fewer than `backed_bytes + chunk_bytes` bytes, allocate and register the next chunk.  This is
    // the ONLY path (besides ensure_all) that registers, and the caller runs it off the step - the
    // `mem` thread once p3-mem-thread-pregrow lands, until then generate.cpp's slot_admit_fit tail
    // where the decoding slots are backed a step ahead.  Returns the chunks added (0: already ahead).
    int ensure_ahead(int node, size_t backed_bytes) {
        std::lock_guard<std::mutex> g(mu_);
        const size_t target = backed_bytes + cfg_.chunk_bytes;   // one chunk PAST the watermark
        return ensure_locked(node, target);
    }

    // Dedicated mode's load-time call (MEM-11, ARCH 5.7): register every chunk `node` will need, up
    // to `total_bytes`.  After this nothing is ever registered again - growth only sub-allocates.
    // Returns the chunks added.
    int ensure_all(int node, size_t total_bytes) {
        std::lock_guard<std::mutex> g(mu_);
        return ensure_locked(node, total_bytes);
    }

    // ---- growth (the decode path's sub-allocation; NO registration, NO ledger lock on a pass) -

    // Sub-allocate `bytes` of host K/V on `node`, charged to conversation `conv` under Owner::kv.
    // Hands out a window of an ALREADY-registered (or, past the TTM limit, pageable-bounce) chunk -
    // a bump over the node's chunks - and records the bytes in the Ledger under Owner::kv + conv on
    // that node.  This never registers and never takes the Ledger's mutex on the fast path beyond
    // the note itself (PERF-9: the growth check only compares; the backing was put ahead of need).
    // Returns nullptr when no registered chunk has the room: ensure_ahead() must have stayed ahead
    // (the mem thread's job), exactly as ARCH 2.4's "growth is backed ahead of need" requires.
    void* alloc(size_t bytes, int node, ConvId conv) {
        if (bytes == 0) return nullptr;
        const size_t want = align_up(bytes, cfg_.alignment);
        std::lock_guard<std::mutex> g(mu_);
        for (Chunk& c : chunks_) {
            if (c.node != node) continue;
            if (c.used + want > c.bytes) continue;
            void* p = (void*) ((uint8_t*) c.ptr + c.used);
            c.used += want;
            subs_[p] = Sub{p, want, node, conv};
            conv_bytes_[conv] += want;
            note(kv_tag(node, conv), want, /*back=*/true);
            return p;
        }
        return nullptr;   // ensure_ahead() did not stay ahead: the caller waits (BWAIT), never registers here
    }

    // Give a sub-allocation back (a conversation trims or ends).  Un-records the bytes from the
    // Ledger.  The chunk's bump does not shrink (a trim's give-back is the broker's / retag's, not
    // the arena's - p3-broker-lib, ARCH 5.3); the address stays reserved so a captured graph that
    // still holds it reads zeros, never another conversation's bytes.
    void release(void* p) {
        if (p == nullptr) return;
        std::lock_guard<std::mutex> g(mu_);
        auto it = subs_.find(p);
        if (it == subs_.end()) return;
        const Sub s = it->second;
        note(kv_tag(s.node, s.conv), s.bytes, /*back=*/false);
        auto& cb = conv_bytes_[s.conv];
        cb = cb >= s.bytes ? cb - s.bytes : 0;
        subs_.erase(it);
    }

    // Re-charge a live sub-allocation to another conversation (the dedicated give-way's move within
    // the locked set, MEM-11 / ARCH 5.7: retag, never unpin).  Accounting-level: the Ledger's bytes
    // move from the old conversation's row to the new one under Owner::kv.  (The give-way retag over
    // the Ledger's own committed chunks - Ledger::retag - arrives with p3-memory-modes, which wires
    // the Ledger's backend to allocate the chunks; the arena's chunks are allocated through
    // HostArenaOps, so the retag here is the note_alloc/note_free pair that keeps the table honest.)
    bool retag(void* p, ConvId conv) {
        if (p == nullptr) return false;
        std::lock_guard<std::mutex> g(mu_);
        auto it = subs_.find(p);
        if (it == subs_.end()) return false;
        Sub& s = it->second;
        if (s.conv == conv) return true;
        note(kv_tag(s.node, s.conv), s.bytes, /*back=*/false);
        uint64_t& old = conv_bytes_[s.conv];
        old = old >= s.bytes ? old - s.bytes : 0;
        s.conv = conv;
        conv_bytes_[conv] += s.bytes;
        note(kv_tag(s.node, conv), s.bytes, /*back=*/true);
        return true;
    }

    // ---- views (lock-free reads where possible; the mutex only for the chunk table) ----------

    // DMA-registered (pinned) bytes on `node` - what counts against the TTM limit (CTX-3a).
    size_t registered_bytes(int node) const {
        std::lock_guard<std::mutex> g(mu_);
        size_t n = 0;
        for (const Chunk& c : chunks_)
            if (c.node == node && c.registered) n += c.bytes;
        return n;
    }
    // Every chunk byte on `node` (registered or pageable-bounce): the room the node holds.
    size_t chunk_bytes_total(int node) const {
        std::lock_guard<std::mutex> g(mu_);
        size_t n = 0;
        for (const Chunk& c : chunks_)
            if (c.node == node) n += c.bytes;
        return n;
    }
    size_t chunk_count(int node) const {
        std::lock_guard<std::mutex> g(mu_);
        size_t n = 0;
        for (const Chunk& c : chunks_)
            if (c.node == node) ++n;
        return n;
    }
    // Sub-allocated (live) bytes across every conversation.
    size_t live_bytes() const {
        std::lock_guard<std::mutex> g(mu_);
        size_t n = 0;
        for (const auto& [p, s] : subs_) n += s.bytes;
        return n;
    }
    uint64_t conv_bytes(ConvId conv) const {
        std::lock_guard<std::mutex> g(mu_);
        auto it = conv_bytes_.find(conv);
        return it == conv_bytes_.end() ? 0 : it->second;
    }
    // True once the TTM limit was reached and a chunk fell back to pageable + the bounce ring.
    bool bouncing() const {
        std::lock_guard<std::mutex> g(mu_);
        return bouncing_;
    }
    size_t bounce_ring_bytes() const {
        std::lock_guard<std::mutex> g(mu_);
        return bounce_ring_ == nullptr ? 0 : bounce_ring_bytes_;
    }
    // How many registrations this arena made (always from ensure_ahead / ensure_all, never alloc).
    uint64_t reg_calls() const {
        std::lock_guard<std::mutex> g(mu_);
        return reg_calls_;
    }
    const HostArenaConfig& config() const { return cfg_; }

private:
    struct Chunk {
        void* ptr = nullptr;
        size_t bytes = 0;
        int node = -1;
        bool registered = false;   // DMA-registered (pinned); false = pageable, staged via the bounce ring
        size_t used = 0;           // sub-allocated bytes (the bump)
    };
    struct Sub {
        void* ptr = nullptr;
        size_t bytes = 0;
        int node = -1;
        ConvId conv = kNoConv;
    };

    static size_t align_up(size_t n, size_t a) { return a == 0 ? n : (n + a - 1) / a * a; }

    static Tag kv_tag(int node, ConvId conv) {
        Tag t;
        t.owner = Owner::kv;
        t.conv = conv;
        t.dev = kNoDevice;
        t.node = node;
        return t;
    }

    // Record (or un-record) bytes in the Ledger under the given tag.  The arena's only Ledger path.
    void note(const Tag& tag, size_t bytes, bool back) {
        if (ledger_ == nullptr || bytes == 0) return;
        if (back)
            (void) ledger_->note_alloc(Where::host_pinned, kNoDevice, tag.node, bytes, tag);
        else
            ledger_->note_free(Where::host_pinned, kNoDevice, tag.node, bytes, tag);
    }

    // Allocate + register one chunk on `node` (the caller holds mu_).  On a registration refusal
    // (the TTM cap) the chunk stays pageable and the bounce ring is put in place, logged once.
    // Returns the chunk's pointer, or nullptr when the memory itself could not be had.
    void* make_chunk_locked(int node) {
        if (!ops_.alloc) return nullptr;
        void* p = ops_.alloc(cfg_.chunk_bytes, node);
        if (p == nullptr) return nullptr;
        Chunk c;
        c.ptr = p;
        c.bytes = cfg_.chunk_bytes;
        c.node = node;
        c.registered = false;
        if (ops_.reg) {
            ++reg_calls_;
            if (ops_.reg(p, cfg_.chunk_bytes, node)) {
                c.registered = true;
            } else {
                // past the TTM limit (CTX-3a): pageable, staged through the bounce ring (ARCH 5.6)
                bouncing_ = true;
                ensure_bounce_ring_locked(node);
                log_bounce_once_locked();
            }
        }
        chunks_.push_back(c);
        return p;
    }

    // The caller holds mu_.  Register chunks on `node` until they cover `target` bytes.
    int ensure_locked(int node, size_t target) {
        int added = 0;
        while (chunk_bytes_total_locked(node) < target) {
            if (make_chunk_locked(node) == nullptr) break;   // the node (or the OS) is full
            ++added;
        }
        return added;
    }

    size_t chunk_bytes_total_locked(int node) const {
        size_t n = 0;
        for (const Chunk& c : chunks_)
            if (c.node == node) n += c.bytes;
        return n;
    }

    // The pinned bounce ring staged past the TTM limit (ARCH 5.6).  Put in place on the first
    // bounce; small, so it fits in the room the refused chunk left.  A ring that cannot be pinned
    // stays pageable (degraded, but the K/V still runs).
    void ensure_bounce_ring_locked(int node) {
        if (bounce_ring_ != nullptr || !ops_.alloc || cfg_.bounce_ring_bytes == 0) return;
        void* r = ops_.alloc(cfg_.bounce_ring_bytes, node);
        if (r == nullptr) return;
        bounce_ring_ = r;
        bounce_ring_bytes_ = cfg_.bounce_ring_bytes;
        bounce_ring_registered_ = ops_.reg && ops_.reg(r, cfg_.bounce_ring_bytes, node);
    }

    void log_bounce_once_locked() {
        if (bounce_logged_) return;
        bounce_logged_ = true;
        const std::string msg =
            "saguaro: HostArena: the host K/V passed the TTM pinned limit; it is now pageable and "
            "staged through the pinned bounce ring (a measured speed trade, logged once)";
        if (ops_.log_once)
            ops_.log_once(msg);
        else
            std::fprintf(stderr, "%s\n", msg.c_str());
    }

    Ledger* ledger_;
    HostArenaOps ops_;
    HostArenaConfig cfg_;
    mutable std::mutex mu_;
    std::vector<Chunk> chunks_;
    std::unordered_map<void*, Sub> subs_;
    std::unordered_map<ConvId, uint64_t> conv_bytes_;
    uint64_t reg_calls_ = 0;
    bool bouncing_ = false;
    void* bounce_ring_ = nullptr;
    size_t bounce_ring_bytes_ = 0;
    bool bounce_ring_registered_ = false;
    bool bounce_logged_ = false;
};

}  // namespace saguaro::mem