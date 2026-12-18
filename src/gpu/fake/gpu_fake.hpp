#pragma once
// src/gpu/fake/gpu_fake.hpp - gpu::fake: the fake device backend (PLAN-migration P1 item 8; ARCH-saguaro 15's L1
// line: "memory with capacity, NUMA nodes, TTM limit, fault injection, immediate streams").
//
// It sits behind the same interface the engines' memory code calls: the CUDA runtime's device-memory names. The
// Metal build already proves that shape - metal/include/metal_compat/cuda_runtime.h forwards every cudaX the host
// files call to one runtime (strata::gpu), and the shared host sources compile unchanged. Here
// src/gpu/fake/compat/cuda_runtime.h and cuda.h forward the same names to THIS backend, so the engine's memory
// code (engines/qfn's expert_cache.cpp and vmm.cpp first - the admission and the give-way's segment machinery)
// compiles and runs unchanged on a CPU-only box.
//
// What the fake provides, and what of it the QFN admission/give-way path needs first:
//   * a configurable VRAM size: every device allocation and every VMM physical chunk counts against it, and
//     cudaMemGetInfo's free figure follows it - so the give-way's free-VRAM sampling (generate.cpp's giveway_step
//     over vram_giveway.hpp) sees bytes appear when the cache gives segments back and disappear when it maps them
//     again, and an admission that cannot fit refuses;
//   * NUMA nodes on the fake host: host allocations land on a node, per-node capacity is tracked, and a full node
//     refuses (the asymmetric two-node host the planner's rejection is written against);
//   * a TTM-style pinned limit on the fake host: pinned (host_alloc / host_register) bytes over the cap refuse -
//     the ROCm TTM shape (PLAN-migration's R27), so the pin budget's behaviour is testable off-card;
//   * timed no-op kernels: launch_noop() costs wall-clock time and computes nothing - the decode-step stand-in the
//     step-overhead budget and the engine stand-in's reads are built on;
//   * fault injection (the next N allocations refuse; every allocation of at least a size refuses) and a fake
//     foreign process that grabs and releases VRAM (the game-pressure case: the card is taken, then freed again);
//   * immediate streams and events: nothing is ever in flight, so the engine's wait discipline runs unchanged.
//
// Device memory and VMM chunks are ordinary host memory underneath (the fake never touches a card); a VMM address
// range is a real reserved address range, and a map records which physical chunk backs which part of it, so
// cudaMemcpy / cudaMemset on a range's addresses resolve through the chunk - and a chunk's bytes survive the
// unmap / map cycle the segmented cache's shrink and grow run.
//
// New runtime code is a library with its own unit tests from its first commit (ARCH 0): tests/gpu_fake_test.cpp.
// ARCH's `gpu::fake` is `maya::gpu::fake` in today's tree (the top-level project's namespace); it moves with the
// runtime when the unified build lands (P2/P3).

#include <cstddef>
#include <cstdint>
#include <vector>

namespace maya::gpu::fake {

/// CUDA's error values (the compat shim hands these to the engine's code as cudaError_t and, for the driver's
/// entry points, as CUresult - the two share CUDA's numbering).
using Error = int;
inline constexpr Error kSuccess = 0;
inline constexpr Error kErrorInvalidValue = 1;
inline constexpr Error kErrorMemoryAllocation = 2;   // cudaErrorMemoryAllocation / CUDA_ERROR_OUT_OF_MEMORY
inline constexpr Error kErrorNotReady = 600;         // cudaErrorNotReady

/// The fake device's shape. configure() resets ALL state (allocations, host memory, VMM, faults) to it.
struct Config {
    size_t vram_bytes = 24ull << 30;        // the fake card's total VRAM (a fake 24 GB P40 by default)
    int device_count = 1;
    bool integrated = false;                // cudaDevAttrIntegrated: unified memory changes mem_get_info's rule
    int major = 6, minor = 1;               // the fake card's compute capability (a P40: 6.1)
    int numa_nodes = 1;                     // NUMA nodes on the fake host
    size_t node_bytes = 16ull << 30;        // host RAM per node while node_caps is empty
    std::vector<size_t> node_caps;          // per-node host RAM (the asymmetric host: one node smaller, or full)
    size_t pinned_cap_bytes = 0;            // the TTM-style pinned limit on the fake host (0: no limit)
    uint64_t vmm_granularity = 2ull << 20;  // the VMM chunk granularity (the cards' is 2 MiB)
    double kernel_seconds = 0.0;            // what one timed no-op kernel costs by default (0: instant)
};

/// (Re)shape the fake device and reset every counter. The first use configures the default shape.
void configure(const Config& cfg);
const Config& config();

// ---- devices
Error get_device_count(int* n);
Error get_device(int* dev);
Error set_device(int dev);
Error device_synchronize();                          // immediate streams: nothing is ever in flight
Error device_integrated(int* v, int dev);            // cudaDevAttrIntegrated
Error device_get_attribute(int attr, int* v, int dev);   // the attributes the engines' memory code reads
Error mem_get_info(size_t* free_b, size_t* total_b, int dev = -1);
/// The device attributes' numbers (cudaDeviceGetAttribute's ids the fake answers).
inline constexpr int kAttrIntegrated = 18;           // cudaDevAttrIntegrated (the Metal compat's number)

/// The NUMA node a device's host memory is placed on (CTX-3a: the host share on the node of its device).
int device_node(int dev);

// ---- device memory (capacity-checked against the fake VRAM, fault-injectable)
Error malloc_device(void** p, size_t bytes, int dev = -1);
Error free_device(void* p);
Error memset_device(void* p, int value, size_t bytes);
/// kind: 0 host->host, 1 host->device, 2 device->host, 3 device->device, 4 default (the cudaMemcpyKind values).
Error memcpy_sync(void* dst, const void* src, size_t bytes, int kind);
Error memcpy_async(void* dst, const void* src, size_t bytes, int kind);
/// What the device has allocated for this process (the give-way's "used" figure) and what was purged back to the
/// driver (always 0 here: nothing is purged while held).
uint64_t allocated_bytes();
uint64_t purged_bytes();

// ---- host memory: NUMA nodes + the TTM-style pinned limit
/// `node` -1 places on the current device's node. Refuses when the node is full or, over the pinned cap, when the
/// pinned total would pass it (kErrorMemoryAllocation - the refusal the pin budget reads).
Error host_alloc(void** p, size_t bytes, int node = -1);
Error free_host(void* p);
Error host_register(void* p, size_t bytes, int node = -1);   // an ordinary buffer pinned (the RAM tier's arena)
Error host_unregister(void* p);
Error host_get_device_pointer(void** dev, void* host);
int host_node_of(const void* p);                        // the node a host allocation landed on (-1: not the fake's)
size_t node_free_bytes(int node);                       // free host RAM on a node (an asymmetric host: one can be full)
int numa_node_count();
size_t pinned_bytes();                                  // pinned now (against the cap)
/// How many host_register calls this process has made (p3-host-arena: the arena's growth must not register on
/// the decode path, so a test counts these across an alloc() and proves the count did not move). configure()
/// resets it with the rest of the state.
uint64_t register_count();

// ---- streams and events (immediate: every wait is already done)
struct StreamImpl;
struct EventImpl;
using Stream = StreamImpl*;
using Event = EventImpl*;
Error stream_create(Stream* s, unsigned flags = 0);
Error stream_destroy(Stream s);
Error stream_synchronize(Stream s);
Error stream_query(Stream s);
Error stream_wait_event(Stream s, Event e, unsigned flags = 0);
Error event_create(Event* e, unsigned flags = 0);
Error event_destroy(Event e);
Error event_record(Event e, Stream s = nullptr);
Error event_query(Event e);
Error event_synchronize(Event e);
/// Graph capture the fake tolerates: begin records nothing, end hands back an opaque handle (the capture_lock's
/// discipline runs unchanged; nothing is ever replayed).
using Graph = void*;
/// An instantiated graph's handle: the fake replays nothing, so the exec is the captured graph's handle
/// re-typed (p3-mem-thread-pregrow's compile check of the engine's host files reads the name).
using GraphExec = void*;
Error stream_begin_capture(Stream s, int mode);
Error stream_end_capture(Stream s, Graph* g);

// ---- kernels (the fake's compute: timed no-ops)
/// One kernel that computes nothing and costs `seconds` of wall clock (negative: the config's kernel_seconds).
/// The decode-step stand-in: the step-overhead budget and the engine stand-in's reads are built on it.
Error launch_noop(double seconds = -1.0);
Error launch_noop_on(Stream s, double seconds = -1.0);

// ---- fault injection and the fake foreign process (ARCH 15's L1 list)
/// The next `n` allocation attempts (device, VMM chunk, host, pinned) refuse.
void fail_next_allocations(int n);
/// Every allocation of at least `bytes` refuses while the rule stands (0: the rule is off).
void fail_allocations_at_least(size_t bytes);
/// A fake foreign process holds `bytes` of VRAM (the game-pressure case: the card is taken); free falls by it.
void grab_vram(size_t bytes);
/// ... and gives it back.
void release_vram(size_t bytes);

// ---- virtual memory management (the driver's cuMem* names: one address range, physical chunks mapped and
// unmapped - what the segmented expert cache's shrink/grow and the elastic K/V run)
bool vmm_supported(int dev = -1);
uint64_t vmm_granularity();
Error vmm_address_reserve(uint64_t* va, size_t bytes);
Error vmm_address_free(uint64_t va, size_t bytes);
Error vmm_create(uint64_t* handle, size_t bytes, int dev = -1);
Error vmm_release(uint64_t handle);
Error vmm_map(uint64_t va, size_t bytes, size_t offset, uint64_t handle);
Error vmm_unmap(uint64_t va, size_t bytes);
Error vmm_set_access(uint64_t va, size_t bytes);
/// The chunk backing a device address inside a reserved range (nullptr when the address is not in one).
const void* vmm_resolve(const void* p);

/// The last error this thread's calls set (cudaGetLastError's shape; the shim reads it).
Error last_error();
const char* error_string(Error e);

}  // namespace maya::gpu::fake