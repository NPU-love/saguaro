# REPORT-p9-exec-comm.md - P9 item 2: exec::Comm implementations (NCCL/RCCL, peer copy, host bounce)

PLAN-p9-exec-comm.md, base `ad62410272` (the p9-exec-choose review tip; built on p9-exec-choose's
interfaces unchanged - see "Deviations and notes"). CPU-only throughout - no GPU, no engine, no
`nvidia-smi`; the only paths outside the worktree touched are the system CUDA toolkit's
(`/usr/local/cuda-13.1`, listed once to locate nvcc, its headers read by nvcc for the plan's "compile
checks for CUDA 13.1 sm_75" - compile only, nothing run). The plan's two items are
done as three commits: the library (step 1), the tests + the build/spec wiring (step 2), this report
(step 3). No engine switches to a Comm - item 3 does, one engine at a time, each only where its G3 is at
least today's speed (ARCH 6); `maya_exec_comm` is linked by its own test and nothing else (verified by
grep of engines/, src/, serve/, tests/: rc 1).

## What changed

`runtime/exec/` joins Comm beside choose: ARCH 6's `class Comm` - one interface, the implementations chosen
per link - lands as three header-only files behind `maya_exec_comm`, plus `pick_comm()`, the per-pair pick
the plan's "exec::choose picks one per card pair" names. The design stays N-way by construction (PLAT-3):
the five topologies are five fake inputs to one factory, not five factories.

| Step | Commit | Files |
|---|---|---|
| 1 - the library | `914eaf2258` | `runtime/exec/include/saguaro/exec/comm.hpp` (141), `device_api.hpp` (160), `comm_impl.hpp` (312); `CMakeLists.txt` +12 (`maya_exec_comm`, out of the `MAYA_BUILD_TESTS` guard like `maya_exec_choose`) |
| 2 - the tests | `d6a5b7078f` | `runtime/exec/tests/comm_test.cpp` (428, `@rule PLAT-3`); `CMakeLists.txt` +8 (`exec_comm_test`); `spec.lock` (PLAT-3's pin gains `comm_test.cpp` beside `choose_test.cpp` - a strengthening, the pending list untouched) |
| 3 - this report | (this commit) | `REPORT-p9-exec-comm.md` |

**The interface** (`comm.hpp`): ARCH 6's verbs narrowed to the plan's - `all_reduce(stream, buf, bytes,
DType)` (the TP collective), `all_gather(stream, send, recv, send_bytes, DType)` (the EP exchange),
`send` / `recv` of a buffer between two cards on a stream (the stage hand-off, the peer tier's expert
move). Every verb returns true when THIS link carried the op and false when the op is not this link's -
the defaults are the "not mine" answers, so PeerComm/HostBounceComm carry send/recv only and the collectives
belong to NCCL/RCCL (ARCH 6), the caller escalating a false to the plan's next option. `DType` carries
NCCL's own numbering (ncclInt8 = 0 .. ncclBfloat16 = 9) so a backend passes it straight through and the
RCCL build needs no translation. `Stream`/`Buffer` are `void*` aliases: ARCH 6's `gpu::Stream`/`Buffer`
arrives with the gpu:: runtime (P3/P4); when it does, the aliases become its types and nothing else
changes. `NullComm` is the one-card case (ARCH 6: "Metal: single device, no Comm"; mortar's 9070 XT) -
every verb a no-op that succeeds.

**The per-pair pick** (`comm.hpp`'s `pick_comm(topology, a, b)`): NVLink where the facts' NVLink matrix
shows the pair, P2P where its P2P matrix does, the host bounce otherwise - the chooser's handoff order
(choose.hpp's `handoff_comm`), one step up: the pair's own link, whatever the stage. `a == b` is None.
`choose.hpp` is untouched: its `StagePlan::within`/`::handoff` already carry the per-stage kind, and the
test pins `pick_comm`'s agreement with every kind `choose()` answers on all five topologies.

**The device layer** (`device_api.hpp`): the five operations the Comms need as a vtable -
`can_access_peer` (cudaDeviceCanAccessPeer / hipDeviceCanAccessPeer), `copy` (DeviceToDevice =
cudaMemcpyPeerAsync / hipMemcpyPeerAsync, the plan's "where cudaDeviceCanAccessPeer says yes"),
`host_pin`/`host_unpin` (cudaHostAlloc / hipHostMalloc - the pinned staging, peer_experts.cpp's shape),
`stream_sync`. The real layers are behind their build flags: `SAGUARO_EXEC_CUDA` -> `<cuda_runtime.h>`,
`SAGUARO_EXEC_HIP` (or the tree's own `MAYA_USE_HIP`) -> `<hip/hip_runtime.h>`, the toolkit headers at
global scope (a namespace-scoped include drags every cuda name into `saguaro::exec` and breaks the
toolkit's own `::cudaLaunchKernel` forwarders - found by the first nvcc run). `device_api()` picks between
them and answers nullptr in a CPU-only build, where the interface, the pick and the chunking compile and
test with no toolkit at all - which is exactly what the tests do. Peer access is the probe's to enable (the
figures filling LinkFacts come from a probe that enables and times - peer_probe.cu's ladder is the measured
shape), so a Comm built from those facts finds the pair ready.

**The implementations** (`comm_impl.hpp`):

- `NcclComm` over an `NcclBackend` vtable - ONE backend serves NCCL (CUDA) and RCCL (HIP): RCCL exposes the
  identical nccl* API under `SAGUARO_EXEC_NCCL`, so `nccl_backend()` (ncclAllReduce / ncclAllGather /
  ncclSend / ncclRecv, ncclSum, bytes turned into element counts by `dtype_bytes`) compiles unchanged for
  both. The group's communicator handle (ncclCommInitRank and friends) is the engine's load-time job, as
  enabling peer access is - the Comm is handed it; send/recv (the interface's verbs without a dtype) use
  the group's activation dtype from `CommConfig`.
- `PeerComm`: send/recv over the peer copy, gated on `can_access_peer` at construction; the collectives
  answer false (not this link's verbs).
- `HostBounceComm`: the pinned host ring, chunked. `bounce_plan(bytes, chunk)` is the pure chunking
  arithmetic (the tests pin it: exact multiples, the tail, sub-chunk, 0 bytes, the invalid 0 chunk size);
  each chunk goes device -> its ring slot -> the peer card (send) or the other way (recv), the slots
  rotating (`bounce_ring_slots` deep, 2 by default) so no chunk's staging is rewritten before it has
  landed; the host side of a copy carries device id -1. A ring that will not pin leaves the Comm invalid -
  every verb answers false. Defaults: 8 MiB slots, 2 deep - MM3's staging shape (mm3_model.cu's
  `MM3_HOST_STAGE` defaults to 8 MiB).
- `make_comm(kind, local, remote, CommConfig)` - the factory the pick feeds, and the plan's one sentence
  made literal: the Peer kind falls back to HostBounceComm where the device layer says the pair has no
  P2P. A kind whose layer the build lacks (no NCCL backend, no device layer) answers nullptr - refusing is
  the caller's (PLAT-5 lives in the caller, as in choose).

Addressing note: the two cards' buffers are one unified address space - peer access enabled gives the same
pointer on both cards, the way peer_experts.cpp's copies and ik2's cudaMemcpyPeerAsync calls use it.

## Tests run and their results (CPU-only, the plan's modules, one at a time)

Environment: cmake 3.31.6, g++ 14.2.0, nvcc 13.1.115; `TMPDIR=scratch`; `scratch/build` configured
`-G Ninja -DCMAKE_BUILD_TYPE=Release -DMAYA_BUILD_TESTS=ON -DMAYA_NATIVE_EXPERTS=OFF` (the choose report's
flags).

| What | Result |
|---|---|
| cmake configure | rc 0 |
| `ninja exec_comm_test` | rc 0, clean under maya_warnings |
| `runtime/exec/tests/comm_test.cpp` via ctest (the plan's CPU test: the fake device layer - choice per topology, the bounce path's chunking) | **157 checks OK**, ctest 1/1, rc 0 |
| standalone `g++ -std=c++17 -Wall -Wextra -Werror` on the test | rc 0 |
| CUDA 13.1 sm_75 compile check: nvcc 13.1.115 `-arch=sm_75 -DSAGUARO_EXEC_CUDA -Xcompiler -Wall,-Wextra` on a TU including all three headers | rc 0 (compile only, nothing run) |
| `tools/check_hip_compat.py .` | rc 0 - "every CUDA name and header the HIP build compiles has a mapping, no inline PTX, no void* arithmetic" |
| `tools/spec/trace.py --check` (spec.lock's pin changed) | rc 0 - "ok (129 DECIDED rules covered or pending)" |

The test's pins, in brief: `dtype_bytes` for every dtype; `pick_comm` on all five topologies (Peer within
mangonel's pairs and the 8-card box's, HostBounce across them and for Paul, None for mortar and `a == b`,
Nvlink for every pair of the V100 box) and its agreement with `choose()`'s within/handoff kinds and Paul's
peer-tier expert moves; `bounce_plan`'s five shapes; PeerComm's recorded DeviceToDevice copy (devices,
offset, stream), the wrong peer and the collectives false, 0 bytes a no-op; the Peer kind falling back to
the bounce where `can_access_peer` says no; the bounce end to end (8+8+4 over 2 slots: the D2H-then-H2D
sequence, the slot rotation 0/1/0, device id -1 on the host side, the tail's length, recv the other way,
the mid-bounce refusal stopping at the failed copy, the unpinnable ring false on every verb, the destructor
unpinning each slot once); NcclComm over the fake (the in-place all-reduce's send == recv, the group handle
and dtype through, send/recv on the group dtype, the error code false); the factory's refusals and
NullComm's no-op-true verbs.

Not run, by the task's constraint and disclosed: the full-tree build and the full ctest (only the plan's
named module ran); no GPU binary of any kind.

## GPU work owed to the manager

- **The NCCL/RCCL backend's compile check**: `SAGUARO_EXEC_NCCL` needs `<nccl.h>`, which this box's CUDA
  13.1 toolkit does not carry (checked: no nccl.h in the toolkit's include). The backend is 60 lines of
  straight ncclAllReduce/ncclAllGather/ncclSend/ncclRecv calls behind one flag; a mangonel build with NCCL
  (or mortar's with RCCL) is the check.
- **The HIP build of the device layer**: no hipcc on this box; `check_hip_compat.py` passes, but note it
  scans src/, include/ and tests/ only - `runtime/` is outside its scan, so the HIP-side guarantee here is
  by construction (hip* names under the `SAGUARO_EXEC_HIP`/`MAYA_USE_HIP` guards; the cuda spellings live
  under `SAGUARO_EXEC_CUDA && !MAYA_USE_HIP`, which the checker classifies as CUDA-only anyway). A mortar
  gfx build that defines the flag is the real check.
- **On-card runs** (item 3's gates, listed for the record): mangonel's NCCL/peer/bounce timings per pair,
  the bounce's measured bandwidth into `LinkFacts::host_gbs` (until then `kHostBounceDefaultGbs` = 15.75
  stands in), Paul's host bounce - none of it this item's; item 3 switches engines only where its G3 is at
  least today's.

## Deviations and notes

1. **The interface's verbs are ARCH 6's minus `all_to_all`.** The plan names "all-reduce, all-gather,
   send/recv of a buffer between two cards, on a stream"; ARCH 6's sketch also lists `all_to_all` (the EP
   token exchange). The plan's four verbs are what landed; an EP exchange composes from send/recv pairs
   over the same links today, and `all_to_all` can join the interface when an engine needs it (a default
   false verb, as every "not mine" verb here).
2. **The verbs return bool instead of ARCH 6's pure virtuals.** One interface, but each link carries a
   subset of the verbs (ARCH 6's own comment splits them by link); a pure-virtual interface would force
   PeerComm to stub the collectives. The false answer is the escalation signal, documented on the class.
3. **"exec::choose picks one per card pair" landed as `pick_comm()` in comm.hpp**, sharing choose's link
   order and pinned to agree with `choose()`'s answers by the test; `choose.hpp` itself is unchanged (its
   `StagePlan` already carries the per-stage kind - no interface change was needed, so no choose-side note).
4. **The report's tracking status**: the plan's last line says "REPORT-p9-exec-comm.md untracked"; the run
   instruction says write it and commit it. Committed, force-added past the shared info/exclude that names
   `REPORT-*.md` (line 28) - the house way (the choose report's O1 disclosed the same). `tools/test_repo_tidy.py`
   will name it until the merge drops it, per the house pattern.
5. **The toolkit outside the worktree**: the CUDA 13.1 sm_75 compile check lists `/usr/local` once to
   locate nvcc and reads `/usr/local/cuda-13.1`'s own headers through it - the plan names the check, and
   nothing else outside the worktree was read, listed or written.

## Open questions

1. **The bounce's pipelining.** The ring rotates slots and chunking keeps any transfer out of one huge
   pinned buffer, but both copies of a chunk run on the caller's one stream, so D2H and H2D do not overlap
   yet - real pipelining wants a second stream (and events) the device layer does not yet carry. The
   chunking is the plan's ask and is pinned; the 2-stream variant is a G3 follow-up if a card measurement
   wants it (the ring's slot rotation is already shaped for it).
2. **NcclComm's send/recv dtype.** The Comm interface's point-to-point verbs carry no dtype, so NcclComm
   uses the group's activation dtype (`CommConfig::act_dtype`). A stage hand-off of a non-activation dtype
   would need either a dtype on the verbs or a per-Comm dtype - the engine's call site decides (item 3).
3. **The group's communicator lifecycle.** `make_comm` builds a Comm from a handle the engine created
   (ncclCommInitRank at load); who owns the handle - the plan, the engine, a future `exec::Group` - is
   item 3's wiring question, as is the probe that fills `TopologyFacts` and enables peer access (the
   choose report's O7).
4. **`LinkFacts::host_gbs` is still a default.** The bounce's cost figure in a plan stays
   `kHostBounceDefaultGbs` = 15.75 until a box measures its ring; the manager's on-card run fills it.

## Rules checked

PLAT-3 (multi-GPU designs are N-way and topology-aware - the new test carries the rule, spec.lock's pin
extended, trace.py --check rc 0); PLAT-5 (the factory answers nullptr where a layer is missing - refusing
lives in the caller; the chooser and the Comms never refuse a pair); PLAT-1 (nothing reads a compute
capability; sm_70 and older kept); VER-1/VER-3 (the pin strengthened, the pending list untouched); ARCH 6 /
PLAN-migration P9 item 2 (the Comm implementations; item 3's engine switches and the load-time probe are
explicitly not this item). No test weakened (the only test changes are the new module and the pin's added
file). serve/qfn_engine.py: untouched (0-line diff; engines/qfn/serve/server.py and
tools/saguaro/extract_qfn_engine.py not needed - no engine changed).

No GPU, no engine, no `nvidia-smi`; no path outside the worktree but the CUDA toolkit's headers via nvcc
(the plan's compile check); relative paths only; scratch under `scratch/` (gitignored); named-path commits,
no `git add -A`; no `cd ..`, no `git stash`, no `pkill -f`/`pgrep -f`; only the plan's test module, run one
at a time; no sub-agents; no questions asked; no attribution lines.