# DESIGN-p7-mm3-hy4 - 1.4 P7 prep: MM3, Hy4, IK2 and Ling onto the runtime, as concrete unit plans

Design only - no code changes. Base: `saguaro/q1-int-p5b` (HEAD `0befbe9e0d`). This document turns the four
P7 engine rows of `ref/PLAN-migration.md` into concrete, dependency-ordered unit plans, one section per engine
(MiniMax-M3.1-Flash `mm3`, Hy4-Flash `hy4`, Inkling-2 `ik2`, Ling-3.2-air `ling`), each with the four items the
brief names:

1. its runtime-relevant pieces (allocations, K/V, TP/parallel, saves, CPU lane, caps) -> the 1.4 owner that
   takes them, with today's `file:line`;
2. its units in dependency order (the P7 row's L/M count), each with its gate (G2/G3/GM/G4/GS) and what it
   deletes;
3. its `SAGUARO_<ENGINE>_*` switches classified tuning row / capability / deleted;
4. the risks where a unit needs a runtime piece that is not built yet (the P-phase item named).

Sources read: `ref/ARCH-saguaro.md` section 17 (engines covered) and sections 0-16 (the 1.4 owners), 
`ref/PLAN-migration.md` the P7 rows and the per-engine exit list, `ref/SPEC-saguaro.md`; and each engine's
sources today - `src/mm3`, `src/hy4` (incl. `src/hy4/ds4`), `src/ik2`, `src/ling`, plus the shared CPU-lane
rows in `src/kernels/cpu` and `src/ds4`, the runtime libraries under `runtime/`, and the family tables in
`serve/models.py`. Line numbers are from this tree.

## The P7 rows being planned (`ref/PLAN-migration.md:273-290`)

| Engine | Family | Binary | Units | h | Row note |
|---|---|---|---|---|---|
| MiniMax-M3.1-Flash | mm3 | `maya-mm3` | L x2 | 16-24 | TP plan; saves under TP |
| Hy4-Flash | hy4 | `maya-hy4` | L + M | 11-19 | CPU-lane copy merge; AVX1 parity |
| Inkling-2 | ik2 | `saguaro-ik2` | L + M | 11-19 | `kParMax` gone |
| Ling-3.2-air | ling | `saguaro-ling` | L | 8-12 | last |

Per-engine exit (all four, `ref/PLAN-migration.md:284-290`): the parity matrix row (A2 R1-R19) with no cell
worse; G2, G3, G4, GM, GS; a Windows (clang-cl) build; the engine's raw-allocation allowlist entry removed;
its per-model kernel copies on `saguaro_kernel_variants` or templates; the Windows support level in docs
(D-015). `ARCH-saguaro.md:1099-1102` adds the per-engine port notes: MM3 "TP into exec::Plan; saves under TP
come from the store"; Hy4 "CPU-lane copy (src/hy4/ds4) merged (A9 2.3)"; IK2 "`kParMax = 8` gone; SYCL target
deleted"; Ling "last".

## The 1.4 owners, and what exists today

The target owners are `ARCH-saguaro.md` section 0's modules. As of this base the built runtime libraries are
only `runtime/mem` (the observe-only `Ledger`, `ledger.hpp:58`, and the pure `Planner`, `planner.hpp`) and
`runtime/wire` (the wire-3 codecs), plus `src/gpu/fake` (the L1 fake). Everything a P7 port wires into below
is a target, not yet a library:

| Owner | What it takes | Built today? | Phase |
|---|---|---|---|
| `mem::Ledger` | every device/pinned/VMM/host allocation, owner-tagged (MEM-1) | yes, observe-only (`runtime/mem`) | P2 (done, observe) |
| `mem::Planner` | load-time validity, `--plan` (CTX-3/3a, MEM-4) | yes, pure (`runtime/mem`) | P2 (done) |
| `mem::DeviceArena` | VMM rows / pointer-table binding (5.5) | no | P3 |
| `mem::HostArena` | pinned host K/V + staging, per NUMA node (5.6) | no | P3 |
| `mem::Broker` + claims + `Evictable` | grow, give-way table, pauses (5.3/5.4, MEM-6/7) | no | P3 |
| `sched::Scheduler` | ranks, admission, rows + claims, StepPolicy (7, SCHED) | no | P3/P4 |
| `conv::Store` | records + FSM, PrefixIndex, tiers, writer/preload (10, PERS) | no | P3/P4 |
| `exec::Plan` / `exec::Comm` / `exec::choose` | one plan for layer split / TP / EP / CPU lane (6) | no | P9 |
| `experts::Residency` | expert VRAM cache, RAM tier, file tier, per-rank counters | no | P3 |
| `model::Model` / `ModelSpec` / `register_family` | the plug-in interface (3) | no | P4 |
| `spec::Drafter` + `Controller` | drafters; QFN's `spec/controller.hpp` is the seed | partial (QFN) | P4/P8 |
| `sample::Sampler` + `Verify` | one sampler (A9 2.6, DRAFT-1) | no | P8 |
| `vision::Tower` | in-engine towers, planned peak (9, MEM-13) | no | P3 |
| `artifact::Source` | one pack reader, per-container adapters (11) | no (`src/strata_fmt` only) | P8 |
| `config::resolve` + kernel registry | tuning tables, capability classes (4.1, CFG-4/5) | tables exist (`tuning/*.toml`, rows empty) | P6 |
| `gpu::Backend` | Device/Stream/Event/Graph over CUDA/HIP from one source (14) | `src/gpu/fake` only | P2+ |

Gates (ref/PLAN-migration.md:63-72): **G2** KL <= 1.5x base-vs-base floor (E1 engines - MM3, Hy4, IK2, Ling
are all E1, `SPEC-saguaro.md:151`); **G3** speed, clock-locked interleaved, the PERF-3 row; **G4** feature
(save -> restart -> restore, exit budget, 1M smoke, pictures, drafting, give-way, ranks, Turbo); **GM** the
VER-4 memory step per engine; **GS** the stamp/clean-build gate. Every P7 engine is E1, so G2 (KL vs the
base-vs-base floor) is a standing gate, not an exception.

A note on the unit counts: the P7 row's L/M count is the manager's calibrated estimate of the engine's
characteristic port work (the row's Notes). The shared "onto the runtime" wiring - ledger routing, planner
validity, admission, the store - rides with those units and depends on the runtime libraries above being
built first; where a unit's real width exceeds its row's count, section 4 of that engine says so.

---

## MM3 - MiniMax-M3.1-Flash (family `mm3`, binary `maya-mm3`)

MiniMax-M3.1-Flash (EXL3 quant) on NVIDIA GPUs. Two execution paths share one model body: the **layer
split** (`src/mm3/mm3_model.cu`, 5,896 lines - layers over GPUs by free memory, each GPU holding its
layers' dense matrices, K/V and index-key caches, and as many routed experts as fit) and the **tensor
parallel** path (`src/mm3/mm3_tp.cu`, 3,523 lines, `TpEngine` - `Options::tp > 0`). It runs several
conversations at once (`--parallel`, the slot store). Context to 1M (`serve/models.py:62`), tested to 262K
(`serve/models.py:83`). It is an E1 engine (placement-variant: `SPEC-saguaro.md:151`).

### MM3.1 Runtime-relevant pieces -> 1.4 owner, file:line

| Piece | Today (file:line) | 1.4 owner |
|---|---|---|
| Device + pinned + registered allocations (54 `cudaMalloc`, 51 `cudaHostAlloc`, 13 `cudaHostRegister`; e.g. the weight/expert blobs `mm3_model.cu:236,259-260,288,351`, the NUMA staging pool `mm3_model.cu:388-425`, the registered pinned pool `mm3_model.cu:443-468`) | raw calls in `mm3_model.cu` / `mm3_tp.cu`, no owner tags | `mem::Ledger` (owner-tagged); raw-alloc allowlist entry removed at P7 (MEM-1, `SPEC-saguaro.md:49`) |
| VMM address ranges: the expert resident region `resv` and the index-key range `icv`, grown/shrunk at the end (`src/mm3/mm3_vmm.hpp`; `mm3_model.cu:117,129`, elastic floor `mm3_model.cu:149,685-691`) | hand-rolled driver VMM (`SAGUARO_MM3_ELASTIC`) | `mem::DeviceArena` (VMM rows, 5.5) - P3 |
| Elastic host K/V: per-conversation pinned rows registered as the conversation grows (`mm3_model.cu:590-624` `kvh_*`, arithmetic `src/mm3/mm3_kv_host_growth.hpp`, `SAGUARO_MM3_KV_HOST_ELASTIC/_STEP`) | `cudaHostRegister` per grow step on the serve path | `mem::HostArena` (pinned, per NUMA node, pre-registered; 5.6) - P3; the registration leaves the step path (PERF-9) |
| K/V + index caches: BF16 `[ctx][4][128]` K and V and BF16 `[ctx][128]` index keys (`mm3_model.hpp:3`; host tier + VRAM rows `mm3_model.cu:678-685`) | per-layout VRAM caches or a streamed host copy (`SAGUARO_MM3_KV_GATHER`, `SAGUARO_MM3_IC_STREAM`) | conversation-owned state: `ModelSpec.state` `StatePart`s (kv, index keys), `kv_resident` + host tier (5.5/5.6), `caps.kv_host_tier` |
| Relief hook: a host K/V grow that cannot pin asks the evictables first (`src/mm3/mm3_kv_relief.hpp`, registered in `mm3_main.cpp`) | hand-rolled LRU walk over parked conversations | `mem::Broker` give-way table (MEM-7, 5.3) - P3; "context wins over caches" becomes the table, not a walk |
| Tensor parallel: `TpEngine` - GPU groups cut each layer over their members, the residual stays on the host, members' partials come back through pinned memory with a counter each (no P2P on these GPUs), the host sums in member order and routes (`src/mm3/mm3_tp.hpp:1-9`; `TpEngine::load/forward` `mm3_tp.cu:3439-3440`) | hand-rolled host-sum / pinned-partial TP | `exec::Plan` (a `tp` `StagePlan`) + `exec::Comm` (all_reduce / host bounce) (6, ARCH 17 "TP into exec::Plan") - P9 |
| Layer split: layers over GPUs by free memory (`mm3_model.cu`, `Options::layer_split`) | hand-rolled per-device logic | `exec::Plan` (`StagePlan` layer_split) - P9 |
| Saves: `SlotStore` (`mm3_main.cpp:455`, opened from `SAGUARO_MM3_SLOT_DIR` `mm3_main.cpp:939`), `conv-<hash>.bin` + `.meta` (`Model::state_save/state_load`), the off-thread park (`src/mm3/mm3_park.hpp` `ParkPool`/`ParkQueue`), the file rows + sizes (`src/mm3/mm3_state_gate.hpp`, `src/mm3/mm3_meta.hpp`) | engine's own slot store + park pool + folder env | `conv::Store` (SessionDir writer/preload, park policy, cap rule; 10, PERS-1..5); `SAGUARO_MM3_SLOT_DIR` -> the `session_dir` setting; the park -> the store's writer (A9 2.4) |
| Saves under TP: `TpEngine::state_save/state_load` gather the members' head shards into the same `.bin` rows, so a TP file restores on a layer split and the reverse (`mm3_tp.cu:3510-3511`, `mm3_state_gate.hpp:14-20`) | the TP body writes the store's rows itself | `conv::Store` - "saves under TP come from the store" (ARCH 17); the state layout is the declared `StatePart`s |
| Slot pick: which idle conversation a request takes (`src/mm3/mm3_slots.hpp` `pick_slot`, `kSlotKeepReuse`) | engine's own reuse rule | `conv::PrefixIndex` continuation identity (LIFE-I5, SCHED-3); `pick_slot` deleted (D-003) |
| Routed experts: resident in VRAM (one blob each) or read from the file into a GPU's staging slots; the elastic tail of `resv` given to the index keys (`mm3_model.cu:126-149`) | hand-rolled VRAM cache + staging + elastic | `experts::Residency` (VRAM cache, RAM tier, file tier; `Evictable` rank 5/7) - P3 |
| CPU lane: a token's routed experts not in VRAM, computed on the CPU from host memory (`src/mm3/mm3_cpu.hpp` `CpuLane`, `mm3_cpu.cpp`, the shared EXL3 rows `include/maya/kernels/cpu/exl3_cpu.hpp`, MiniMax's swigluoai; worker count `src/mm3/mm3_lane_plan.hpp`) | engine's own lane + worker arithmetic | `exec::` CPU lane (`CpuLanePlan`), the `cpu-lane` thread (2.1), the two-priority queue (2.5) |
| NUMA staging: a card's layers staged in RAM on that card's node (`mbind MPOL_PREFERRED`, then registered; `mm3_model.cu:388-425`) | hand-rolled per-node staging | `HostArena` NUMA placement, owner `staging` (5.6, CTX-3a) - P3 |
| Caps: `--parallel` (conversations at once = slots), `kSlotKeepReuse` (`mm3_slots.hpp:21`) | engine's fixed slot count | `sched::Scheduler` rows = `parallel` (SCHED-3); rows never rotated |
| Vision: the in-engine tower (`src/mm3/mm3_vision.cu`, `encode_image`) | engine-internal | `vision::Tower`, planned peak in `must(d)` (9, MEM-13/D-031) - P3 |
| Drafting: the DSpark draft (`src/mm3/mm3_dspark.hpp`; off under `--parallel` with a NOTE) | engine-internal | `spec::Drafter` (model-provided), its ring a declared `StatePart` (DRAFT-3) - P4/P8 |
| Sampler: the request's sampling + residual of speculative sampling (`src/mm3/mm3_sample.hpp`) | engine's own | `sample::Sampler` + `Verify` (one sampler, A9 2.6; DRAFT-1) - P8 |
| Pack: the EXL3 container (`src/mm3/mm3_pack.hpp`) | engine's own reader | `artifact::Source` (`Mm3Source` adapter, 11) - P8 |
| Fit / duplicated defaults: the MiniMax sizing in `serve/models.py:9-10` and the config defaults | Python fit / defaults | the planner `--plan` (`model::ModelSpec.describe`, A9 2.9) - P11 (dependency, not a P7 unit) |

### MM3.2 Units in dependency order (L x2, 16-24 h)

**MM3-1 (L) - memory, K/V and admission onto the runtime, and the TP plan.**
Route every MM3 allocation through `mem::Ledger` with owner tags (the raw calls of MM3.1; the
`tools/lint/raw_alloc_allow.txt` entry for `src/mm3` is removed - MEM-1). Replace the hand-rolled VMM
(`mm3_vmm.hpp`, `SAGUARO_MM3_ELASTIC`) with `mem::DeviceArena`; replace the per-conversation elastic host
K/V (`kvh_*` `cudaHostRegister` on the grow) with `mem::HostArena` so no registration runs on the step path
(PERF-9). K/V + index keys become declared `StatePart`s with a `kv_resident` window and a host tier
(`caps.kv_host_tier`). The relief walk (`mm3_kv_relief.hpp`) becomes a `mem::Broker` grow over the give-way
table (MEM-7). Load runs the planner's validity check and stops on invalid (CTX-3, ERR-12); `--plan` works
before weights load. `--parallel` becomes scheduler rows + claims (SCHED-3, MEM-6). The layer split and the
TP path both become `exec::Plan`s (a `StagePlan` each), with the TP group's all-reduce / host-bounce through
`exec::Comm` (6) - this is the row's "TP plan".
*Gate:* GM (VER-4: 200K + max_context + restores + two long + the impossible config) + G2 (KL vs the
base-vs-base floor - MM3 is E1) + G3 (the layer-split and TP decode rows, clock-locked) + G4 (save ->
restart -> restore).
*Deletes:* `mm3_vmm.hpp` (hand-rolled VMM); the `kvh_*` `cudaHostRegister`-on-grow path (`mm3_model.cu:590-624`)
and `mm3_kv_host_growth.hpp` as the growth mechanism (the arithmetic may stay as a pure helper under
`HostArena`); `mm3_kv_relief.hpp`'s hand-rolled walk; the `SAGUARO_MM3_ELASTIC*`, `SAGUARO_MM3_KV_HOST_*`,
`SAGUARO_MM3_NUMA_POOL`, `SAGUARO_MM3_POOL_REGISTER` env reads (mechanism -> owner); the memory-refusal
paths (a grow waits or pauses, never refuses - MEM-9, `SPEC-saguaro.md:186`).
*Depends on:* `mem::Ledger`/`Planner` (P2, built); `mem::DeviceArena`/`HostArena`/`Broker`/claims (P3);
`sched::Scheduler` rows + claims (P3/P4); `exec::Plan` (P9 - see MM3.4).

**MM3-2 (L) - saves under TP from the store, and the state owners.**
`SlotStore` + the park pool + `.meta` (`mm3_main.cpp:455`, `mm3_park.hpp`, `mm3_meta.hpp`) become
`conv::Store`: the state parts the store saves through `mem` copies, the writer/preload threads (PERS-1), the
park policy and the cap rule (PERS-3). `SAGUARO_MM3_SLOT_DIR` becomes the `session_dir` setting;
`SAGUARO_MM3_SLOT_DAYS/_GB/_MIN` fold into the PERS-3 folder cap. The TP path's `state_save/state_load`
(`mm3_tp.cu:3510-3511`) write and read the store's declared `StatePart` rows - "saves under TP come from the
store" (ARCH 17) - keeping the bl5 property that a TP file restores on a layer split and the reverse
(`mm3_state_gate.hpp:14-20`). `pick_slot` (`mm3_slots.hpp`) is deleted in favour of `conv::PrefixIndex`
continuation identity (LIFE-I5). The routed experts become `experts::Residency` (VRAM cache, RAM tier, file
tier; `Evictable` rank 5/7). The CPU lane (`mm3_cpu.cpp`) becomes the `exec::` CPU lane with the two-priority
queue (2.5). DSpark becomes a `spec::Drafter` whose ring is a declared `StatePart` (DRAFT-3). The sampler
(`mm3_sample.hpp`) becomes `sample::Sampler` + `Verify` (A9 2.6). The vision tower's peak is planned in
`must(d)` (MEM-13). The pack reads through `artifact::Source` (`Mm3Source`).
*Gate:* G4 (save -> restart -> restore, including the TP <-> layer-split cross-restore and the 1M smoke) +
GM + G3 (decode with the CPU lane and the expert tiers) + GS.
*Deletes:* `SlotStore` and the park pool (`mm3_park.hpp`) as the save mechanism (-> `conv::Store`);
`SAGUARO_MM3_SLOT_DIR` (-> `session_dir`); `mm3_slots.hpp` `pick_slot` (-> `PrefixIndex`, D-003);
`mm3_sample.hpp` (-> `sample::Sampler`); the per-engine save implementation (A9 2.4 - one of the seven).
*Depends on:* `conv::Store` (P3/P4); `experts::Residency` (P3); `spec::Drafter` (P4/P8); `sample::Sampler`
(P8); `artifact::Source` (P8); `vision::Tower` planning (P3). MM3-2 rides on MM3-1.

### MM3.3 `SAGUARO_MM3_*` switches: tuning row / capability / deleted

Classification rule (CFG-2/3/4/5, ARCH 4): a **tuning row** is a value that varies per
(backend, arch/class, family, quant, topology) and becomes a `tuning/mm3.toml` `[[row]]` value (or a policy
constant), resolved by `config::resolve`, never read from env; a **capability** selects a kernel variant by
what the device must have and becomes a kernel-registry `needs:` entry (never inherited); **deleted** is an
experiment (expires at 1.5, CFG-3), a diagnostic (becomes an obs/log topic), or a legacy mechanism the owner
replaces. The per-name rows are P6 item 5's `names.csv`; this is the MM3 seeding of it. `tuning/mm3.toml`
today carries the class tree and policy but no `[[row]]` values (`tuning/mm3.toml`, "No [[row]] entries").

| Class | Switches | Why |
|---|---|---|
| **Tuning row** (family/arch rows in `tuning/mm3.toml`) | `ATTN_SPLIT`, `ATTN_WIDE`, `MSA_TOK`, `MSA_WIDE`, `MXC`, `PIPE`, `STAGE_OVERLAP`, `PAR_STREAM`, `WIN_SUBMIT`, `TP_EXTRA`, `TP_WINDOWS`, `DECODE_HELP`, `READ_HELP`, `LATE_MB`, `ELASTIC_MIN_FREE_MB`, `RAM_GB`, `RAM_HEADROOM_GB`, `HOST_FREE`, `LANE_FREE`, `SLOT_GB`, `SLOT_MIN`, `PARK_MB`, `KV_HOST_STEP`, `DSPARK_FC16`, `LOOKUP_TRUST`, `LT_STORE`, `GV`, `IQ_Q8K` (as a quant-row field) | kernel shape / pipeline / buffer / budget values: exact choices per class, resolved from the table (CFG-4/5). `RAM_GB`/`RAM_HEADROOM_GB`/`ELASTIC_MIN_FREE_MB` become planner headroom inputs (5.2), `SLOT_GB`/`SLOT_MIN`/`PARK_MB` the store's sizing (PERS-3), `KV_HOST_STEP` the `HostArena` pin step (5.6) |
| **Capability** (kernel-registry `needs:`) | `ATTN_TC` (and `ATTN_TC_CHECK`'s tensor-core path), `MSA_*` tensor-core variants, `IQ_Q8K` / `EXL3` quant-format kernels, the WMMA/MMA attention generations (pre-sm_80 `nvcuda::wmma`, `mm3_exl3.hpp:6-8`) | these pick a kernel by what the card has (tensor cores, quant format), declared per class, never inherited (CFG-5). `ATTN_TC_CHECK` itself is a diagnostic (below) |
| **Deleted - mechanism replaced by an owner** | `ELASTIC` (-> `mem::DeviceArena`/`Broker`), `KV_HOST_ELASTIC`/`KV_HOST_` (-> `HostArena`), `NUMA_POOL`/`POOL_REGISTER` (-> `HostArena` NUMA), `KV_GATHER`/`IC_STREAM` (-> the K/V host tier + ReadPipeline), `VISION_LEND` (-> a `mem` loan, 5.8/MEM-12), `SLOTS_FIT` (-> planner/claims), `SLOT_DIR`/`SLOT_DAYS` (-> `session_dir` + PERS-3), `FILE_EVICT`/`FILE_READERS`/`LATE_FILE` (-> `experts::Residency` file tier + ReadPipeline) | the env named a hand-rolled mechanism the 1.4 owner now owns; the behaviour stays, the switch goes (CFG-2: no `getenv` outside the config module) |
| **Deleted - experiment / diagnostic** | `PROF`, `TIMER_MS`, `DUMP_ROUTER`, `HOP_EVENTS`, `IC_CHECK`, `ATTN_TC_CHECK`, `DIRECT`, `SPLIT_OLD`, `MM3_KV_HOST_` (the probe variants), `WARM`-style one-offs | profiling / dump / check switches become obs/log topics (OBS-2) or die as experiments (CFG-3, expire at 1.5) |

(The full ~55-name list is in `src/mm3` via `mm3_env.hpp`'s `SAGUARO_` prefix; the groups above cover every
name. Behaviour-changing deletions - `ELASTIC`, `KV_HOST_ELASTIC`, `VISION_LEND` - are the rows Ken reviews
in `names.csv`, CFG-3.)

### MM3.4 Risks - runtime pieces not built yet

- **`exec::Plan` / `exec::Comm` (P9).** MM3-1's "TP plan" and MM3-2's TP saves need the one parallel plan
  and the collectives. Today `TpEngine` hand-rolls the host-sum / pinned-partial TP (`mm3_tp.hpp:1-9`) and
  there is no `exec::Comm`. If P9 has not landed, MM3's TP either stays hand-rolled (off the runtime) or the
  port is blocked. ARCH 6 is explicit: a engine's own NCCL/peer code is replaced "only when its P9 step's G3
  is at least today's speed" - so MM3's TP G3 is the gate, and the host-bounce `Comm` (no P2P on these GPUs)
  must match the hand-rolled speed. **This is the largest risk in the MM3 port.**
- **`mem::DeviceArena` / `HostArena` / `Broker` / claims (P3).** MM3-1 replaces hand-rolled VMM and
  `cudaHostRegister`-on-grow with these. `runtime/mem` has the Ledger (observe-only) and the Planner, but no
  DeviceArena/HostArena/Broker yet (`ledger.hpp:126,180` note "P3's DeviceArena fills it"). Without P3 the
  elastic K/V keeps its `cudaHostRegister` on the step path (a PERF-9 violation) and the relief stays a walk.
- **`conv::Store` (P3/P4).** MM3-2's saves-under-TP-from-the-store need the store. Today `SlotStore` + the
  park pool are the engine's own; `conv::Store` is not built. The bl5 cross-restore property (TP file <->
  layer split) must survive the move to the store's declared `StatePart`s.
- **`experts::Residency` (P3).** MM3-2's routed-expert VRAM/RAM/file tiers and the elastic tail become an
  `Evictable`; not built yet.
- **`sample::Sampler` (P8) and `artifact::Source` (P8).** MM3-2 folds the engine sampler into the one
  sampler and the EXL3 pack into an `artifact::Source` adapter; both are P8. Until then MM3 keeps its own
  sampler and pack reader (a documented exception, not a silent one).
- **`sched::Scheduler` rows + claims (P3/P4).** `--parallel` becomes scheduler rows; the scheduler is not
  built. MM3's slot store today is the interim.
- **Width vs the row.** Two L units (16-24 h) is tight for the full MM3 port (25,684 lines across
  `src/mm3`). The estimate is credible only if the runtime libraries (ledger, planner, store, scheduler,
  experts, exec) are all built and tested first and MM3-1/MM3-2 are wiring, not building. If a library is
  missing, the unit overruns - flag to the manager rather than absorb it (R13).