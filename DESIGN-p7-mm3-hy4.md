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
---

## Hy4 - Hy4-Flash (family `hy4`, binary `maya-hy4`)

Tencent's Hy4-flash (a GGUF set) on NVIDIA (CUDA) and AMD (HIP, Linux). A hybrid: sliding-window and indexed
layers, an Engram n-gram table kept in the model's file, an MTP block and a DFly2 drafter. It runs **one
conversation at a time** (its `READY` carries no `multi=` - `serve/models.py:11-13` "no parallel"); its
"parallel" is `--tp` (tensor parallel) or the layer split, both model-parallel. Context to 1M
(`serve/models.py:71`), tested to 131K (`serve/models.py:83`). E1 (`SPEC-saguaro.md:151`). Its characteristic
P7 work is the CPU-lane copy merge (A9 2.3) and AVX1 parity.

### Hy4.1 Runtime-relevant pieces -> 1.4 owner, file:line

| Piece | Today (file:line) | 1.4 owner |
|---|---|---|
| Device + pinned + registered allocations (48 `cudaMalloc`, 45 `cudaHostAlloc`, 19 `cudaHostRegister`, 2 `hipMalloc`) across `hy4_model.cu` / `hy4_tp.cpp` / `hy4_lane.cpp` | raw calls, no owner tags | `mem::Ledger` (owner-tagged); raw-alloc allowlist entry removed at P7 (MEM-1) |
| Elastic K/V: the indexed layers' streamed host rows in a granule arena, `cudaHostRegister`ed a pin-step at a time (`src/hy4/hy4_elastic.hpp`; `hy4_model.cu:32-33,304-338`, `SAGUARO_HY4_KV_HOST_ELASTIC/_STEP`); the whole-context VRAM rows backed by CUDA VMM only where written (`hy4_model.cu:46,351-352`, `SAGUARO_HY4_KV_VRAM_ELASTIC`) | hand-rolled granule arena + driver VMM (`maya/core/granule_arena.hpp`, the GLM P125g pattern) | `mem::HostArena` (pinned host rows) + `mem::DeviceArena` (VMM VRAM rows) (5.5/5.6) - P3; registration off the step path (PERF-9) |
| KV spill: the indexed layers' cache rows past what RAM holds, on a drive (`src/hy4/hy4_spill.hpp`, `Options::kv_spill`, `SAGUARO_HY4_KV_SPILL_*`) | engine's own spill file | `experts::`/`conv::` tiering - the K/V host tier's file level (5.6); the spill sizing a tuning row |
| K/V rows: the indexed layers' latent cache (F16 or q8), the indexer's pooled keys (F32) and value/gate rings, the sliding-window layers' latent rows in a ring (`src/hy4/hy4_model.hpp:3-8`; `--kv auto|f16|q8`, `--kv-resident`) | per-layout caches + rings (`src/hy4/hy4_ring.hpp`) | conversation-owned `StatePart`s (kv, indexer, rings), `kv_resident` + host tier (5.5/5.6); `--kv` a quant-row field |
| Tensor parallel: `Crew` (a thread a member) and `Summer` (the host sums the members' partials in member order from pinned memory) (`src/hy4/hy4_tp.hpp:1-12`; `hy4_tp.cpp:39,116,230-319`) | hand-rolled host-sum / pinned-partial TP | `exec::Plan` (`tp` `StagePlan`) + `exec::Comm` (all_reduce / host bounce) (6) - P9 |
| Layer split: the trunk's 42 layers over the GPUs by memory (`hy4_model.cu`, `hy4_plan.hpp`) | hand-rolled | `exec::Plan` (`StagePlan` layer_split) - P9 |
| CPU lane: the routed experts not in VRAM, computed on the CPU from the model's file (`src/hy4/hy4_lane.hpp` `Lane` - a physical core each, NUMA-node pinned, `parallel_for`; `hy4_lane.cpp`, 1,067 lines) on the **DS4 CPU rows copy** `src/hy4/ds4/` (`ds4_iq_cpu.cpp`, `ds4_gguf_cpu.cpp`) with Hy4's clamped SwiGLU | engine's own lane on a diverged copy of DS4's rows | `exec::` CPU lane (`CpuLanePlan`, `cpu-lane` thread 2.1, two-priority queue 2.5); the rows merge into the shared `src/kernels/cpu` rows (A9 2.3) |
| The CPU-lane copy itself: `src/hy4/ds4/ds4_iq_cpu.cpp` has diverged from `src/ds4/ds4_iq_cpu.cpp` (924 diff lines) - it adds the IQ2s / IQ4_XS rows (`maya/kernels/cpu/iq2v_rows.hpp`, `iq3v_rows.hpp`) and Hy4's swigluoai; `src/ling` and `src/ik2` link the same copy (`src/ling/ds4_gguf_cpu.hpp:1-8`, `CMakeLists.txt:1540-1542`) | a per-engine fork of the shared rows | the shared `src/kernels/cpu` rows (`iq2v_rows.cpp`, `iq3v_rows.cpp`, `native_expert.cpp`, `iq_avx1.cpp`) - one row set, the activation a parameter (A9 2.3) |
| Saves: the conv2 file (`src/hy4/hy4_conv.hpp` - `Model::state_save/state_load`, the folder `SAGUARO_HY4_SLOT_DIR` `hy4_main.cpp:1258`), written off the serve thread by the shared `BgWriter` (`hy4_main.cpp:772-788`, `include/maya/program/bg_writer.hpp`); restore points (`src/hy4/hy4_snap.hpp`, `--snap-every`) | engine's own slot folder + the shared background writer | `conv::Store` (SessionDir writer/preload, park policy, cap rule; 10, PERS); `SAGUARO_HY4_SLOT_DIR` -> `session_dir`; the conv2 layout -> the declared `StatePart`s (A9 2.4) |
| Routed experts: in VRAM (a gate/up/down blob each) or on the CPU lane from the file; `--vram-experts` the share kept; `HY4_LEND` carves the idle prompt arena to hold more experts, `HY4_HOT` swaps a layer's experts, `HY4_FETCH` has the GPU fetch over the bus (`src/hy4/hy4_lend.hpp`, `hy4_main.cpp:10-14`) | hand-rolled VRAM cache + lend + hot-swap + fetch | `experts::Residency` (VRAM cache, RAM tier, file tier; `Evictable` rank 5/7); the lend becomes a `mem` loan (5.8/MEM-12) |
| Caps: the rings (`src/hy4/hy4_ring.hpp` - a position's row in slot `position % rows`), `--kv-resident`, `--vram-experts`, `k::kMaxWin` | engine's fixed ring/window sizes | the `StatePart` layout + `sched` rows (solo here); the ring a declared state part |
| Vision: the in-engine tower (`src/hy4/hy4_vision.cu`, `--vision`) | engine-internal | `vision::Tower`, planned peak in `must(d)` (9, MEM-13) - P3 |
| Drafting: the MTP block and the DFly2 drafter (`--drafting auto|mtp|dfly2|none`, `--mtp`, `--dfly2`; `hy4_main.cpp:41-55`) | engine-internal | `spec::Drafter` (model-provided), its rows declared `StatePart`s (DRAFT-3) - P4/P8 |
| Sampler: the serve loop's sampling (`hy4_main.cpp`) | engine's own | `sample::Sampler` + `Verify` (A9 2.6) - P8 |
| Pack: the GGUF set + `hy4.txt` + `engram.bin` (`src/hy4/hy4_pack.hpp`, `HYE1`) | engine's own reader | `artifact::Source` (`Hy4Source` adapter, 11) - P8 |
| Fit: `tools/hy4_fit.py` + the Hy4 defaults in `serve/models.py:11-13` | Python fit / defaults | the planner `--plan` (`ModelSpec.describe`, A9 2.9) - P11 (dependency) |

### Hy4.2 Units in dependency order (L + M, 11-19 h)

**Hy4-1 (L) - the CPU-lane copy merge (A9 2.3).** Converge the diverged `src/hy4/ds4/` copy back into the
shared CPU rows: `src/hy4/ds4/ds4_iq_cpu.cpp` (924 diff lines from `src/ds4/ds4_iq_cpu.cpp`) folds its IQ2s /
IQ4_XS rows and Hy4's clamped SwiGLU into the shared `src/kernels/cpu` row set (`iq2v_rows.cpp`,
`iq3v_rows.cpp`, `native_expert.cpp`), with the activation (DS4's clamped swiglu vs Hy4's swigluoai vs
MiniMax's) a parameter of the row call rather than a fork of the file. The three consumers - Hy4
(`hy4_lane.cpp`), Ling (`src/ling/ds4_gguf_cpu.hpp` redirects its include to this copy) and IK2
(`CMakeLists.txt:1540-1542` links `hy4::Lane` + `src/hy4/ds4`'s rows) - then link the one row set. The AVX1
(`iq_avx1.cpp` / `iq_avx1_kern.inc`), AVX2 and AVX512 paths all stay.
*Gate:* G2 (bit-parity KL vs the reference - the rows are "the same numbers bit for bit",
`src/hy4/ds4/ds4_iq_cpu.cpp:1`) + the CPU parity tests (`src/kernels/cpu/native_rows_exact_test.cpp`,
`expert_parity.cpp`) + G3 (the CPU-lane decode row, the lane is on the decode path).
*Deletes:* the diverged `src/hy4/ds4/ds4_iq_cpu.cpp` / `ds4_iq.cu` / `ds4_lt.cu` forks (their unique rows move
into the shared set); the per-engine include redirect in `src/ling/ds4_gguf_cpu.hpp` (one header, no folder
trick); the duplicated row arithmetic across `src/ds4` and `src/hy4/ds4` (A9 2.3).
*Depends on:* nothing new in the runtime (this is a models/ + kernels/ merge); it is the prerequisite for
Hy4-2's lane parity and for IK2-2 / Ling-1's lane.

**Hy4-2 (M) - AVX1 parity, and Hy4 onto the memory runtime.** Prove the merged lane runs **bit-identical on
an AVX1-only host** (mangonel's E5-2660 v2, Ivy Bridge - no AVX2; `ARCH-saguaro.md:216`) and at parity speed
(the AVX1 path `iq_avx1.cpp` must not silently fall to a slower or different-rouding scalar path); fix what
the parity check finds. Then wire Hy4 onto the runtime: route allocations through `mem::Ledger`; the elastic
K/V's granule arena + `cudaHostRegister`-on-grow (`hy4_model.cu:304-338`) become `mem::HostArena`, the
whole-context VRAM rows' VMM become `mem::DeviceArena`; the conv2 save (`hy4_conv.hpp`, `SAGUARO_HY4_SLOT_DIR`)
becomes `conv::Store` (the shared `BgWriter` is already the store's writer shape); the TP `Crew`/`Summer`
(`hy4_tp.cpp`) become `exec::Plan` + `exec::Comm`; the routed experts + lend/hot/fetch become
`experts::Residency` (the lend a `mem` loan).
*Gate:* G2 (KL - AVX1 vs AVX2 vs the GPU, the E1 floor) + G3 (the CPU-lane decode on an AVX1 host, clock-
locked) + GM (VER-4) + GS.
*Deletes:* `SAGUARO_HY4_SLOT_DIR` (-> `session_dir`); the hand-rolled granule-arena elastic K/V
(`hy4_elastic.hpp` as the mechanism; the arithmetic may stay pure under `HostArena`); the `Crew`/`Summer`
host-sum TP machinery (-> `exec::Comm`); `SAGUARO_HY4_KV_VRAM_ELASTIC`/`HIP_VMM` as env (-> `DeviceArena`);
the per-engine save (A9 2.4).
*Depends on:* Hy4-1 (the merged lane); `mem::HostArena`/`DeviceArena` (P3); `conv::Store` (P3/P4);
`exec::Plan`/`Comm` (P9 - see Hy4.4); `experts::Residency` (P3).

### Hy4.3 `SAGUARO_HY4_*` switches: tuning row / capability / deleted

Same rule as MM3.3. Hy4 carries the largest switch set of the four (~170 distinct `SAGUARO_HY4_*` names in
`src/hy4`); the groups below cover every family, the per-name rows are P6 item 5's `names.csv`.
`tuning/hy4.toml` carries the class tree and policy, no `[[row]]` values yet.

| Class | Switch families | Why |
|---|---|---|
| **Tuning row** | `ATTN_SPLIT`/`ATTN_WIDE`-shaped `ATTN_*` (`ATTN_PAD8`, `ATTN_SUB`, `ATTN_HB`, `ATTN_FORK`), `GEMV56`, `GEMV_AHEAD`, `GROUP_PAR2`, `HC_ROWS`, `HC_SPLIT`, `RMS_AHEAD`, `RMS_SPLIT`, `MV_HEADS`, `ROW_TOP_HOST`, `SOFTMAX_WARP`, `ROUTER_SORT`, `ROUTER_WARP`, `PF_ATTN_EARLY`, `PF_BLOCKS`, `PF_SMALL`, `PREFETCH`, `PUB_BLOCKS`, `PULL_BLOCKS`, `RING_SLACK`, `PP`, `PP_KEEP_MB`, `HOST_STAGE`, `STAGE_MB`, `FAT_ROWS`, `NARROW`, `LAT16`, `TOP1_ONE`, `WCACHE`, `WIN_SUBMIT`, `CREW_PIN`, `CREW_SPIN_MS`, `TP_NO_STAGGER`, `TP_ONE_BLOCK`, `TP_PART_NODES`, `TP_HEAD_UNITS`, `SPARSE_FRAC`, `DENSE_MAX`, `ENGRAM_EPS`, `ENGRAM_SCALES`, `KV_SPILL_MIN_MBS`, `KV_SPILL_RES`, `KV_SPILL_SLOTS`, `LANE_NT`, `LANE_WARM`, `Q4X_GB`, `MTP_Q4K` | kernel shape / pipeline / thread / budget values: exact choices per class (CFG-4/5). The TP-shape ones (`TP_*` that are sizes, not on/off) become `exec::Plan`/`Comm` tuning fields; the spill/stage/lane ones become `HostArena`/`exec` lane fields |
| **Capability** | `ATTN_WMMA`, `ATTN_WMMA_G`, `ATTN_TC`, `ATTN_FLASH`, `IX_WMMA`, `Q8_FUSE`, `Q4X` (the quant-row kernels), the `SOFTMAX_WARP`/`ROUTER_WARP` warp-level paths where they need a specific WMMA/MMA generation | kernel variants chosen by what the card has (WMMA gfx11/gfx12, MMA, tensor cores, FP8), declared per class, never inherited (CFG-5). `ATTN_OLD`/`GEMV_OLD`/`SPLIT_OLD` are the pre-existing variants a capability row selects, not switches |
| **Deleted - mechanism replaced by an owner** | `KV_HOST_ELASTIC`/`KV_HOST_STEP`/`KV_GROW`/`KV_MORE` (-> `HostArena`), `KV_VRAM_ELASTIC`/`HIP_VMM` (-> `DeviceArena`), `SAVE` (-> `conv::Store`), `SLOT_DIR`/`SLOT_DAYS`/`SLOT_GB`/`SLOT_MIN`/`SLOT_BG_GB` (-> `session_dir` + PERS-3), `LEND`/`LEND_ASYNC`/`LEND_MTP`/`LEND_NOSTAGE`/`LEND_THREADS`/`WLEND` (-> `mem` loan + `experts::Residency`), `HOT`/`HOT_LEARN`/`HOT_MARGIN`/`HOT_SWAPS`/`HOT_FILE`/`HOT_HORIZON` (-> `experts::Residency`), `FETCH`/`FETCH_LANE_FILE` (-> the expert tiers + ReadPipeline), `PEER`/`TP_*` on/off (-> `exec::Comm`), `VISION_LEND` (-> `mem` loan), `RAM_HEADROOM_GB` (-> planner), `PSTREAM*` (-> the expert stream) | the env named a hand-rolled mechanism the 1.4 owner now owns; behaviour stays, switch goes (CFG-2) |
| **Deleted - experiment / diagnostic / benchmark** | `BENCH_GAP_US`, `BENCH_Q4X`, `BENCH_THREADS`, `DUMP`, `DFLY_DUMP`, `DFLY_DUMP_ROUND`, `EG_DUMP`, `EG_RANDOM`, `LOGIT_HASH`, `IX_CHECK`, `TP_CHECK`, `TP_PROF`, `DRAFT_PROF`, `DRAFT_MEASURE`, `FETCH_MEASURE`, `FETCH_PROF`, `HOT_LOG`, `LEND_LOG`, `PFX_LOG`, `SPARSE_STAT`, `MEASURE`, `MEASURE_IDS`, `MEASURE_S`, `Q4X_MEASURE`, `Q4X_PROBE`, `ROUTE_MEASURE`, `INJECT`, `INJECT_FROM`, `EG_*` (the expert-gather experiments), `SAGUARO_HY4_APU_DEDICATED_GB` (a test) | profiling / dump / measure / inject switches become obs/log topics (OBS-2) or die as experiments (CFG-3, expire at 1.5) |

(Behaviour-changing deletions Ken reviews: `KV_HOST_ELASTIC`, `KV_VRAM_ELASTIC`, `LEND*`, `HOT*`, `FETCH`,
`VISION_LEND`, `SAVE` - CFG-3.)

### Hy4.4 Risks - runtime pieces not built yet

- **The CPU-lane merge touches three engines (Hy4-1).** `src/hy4/ds4/` is linked by Hy4, Ling
  (`src/ling/ds4_gguf_cpu.hpp`) and IK2 (`CMakeLists.txt:1540-1542`). Merging the rows changes the object
  code all three share; the G2 bit-parity and the CPU parity tests must hold for each consumer, and a slower
  merged row stays a risk to all three P7 ports (R5's shape, across engines). This is why Hy4 is "CPU-lane
  copy merge" first and the runtime wiring second.
- **AVX1 parity (Hy4-2).** mangonel's E5-2660 v2 is AVX1 (`ARCH-saguaro.md:216`); the merged row must run
  bit-identical there. If the shared rows only carry AVX2/AVX512 paths, the AVX1 fallback
  (`iq_avx1.cpp`/`iq_avx1_kern.inc`) must be completed and proven - a real risk the merge could expose.
- **`exec::Plan` / `exec::Comm` (P9).** Hy4's TP (`Crew`/`Summer`, host-sum from pinned memory) needs the
  one plan and the collectives; today it is hand-rolled and `exec::Comm` does not exist. As with MM3, the TP
  G3 is the gate and the host-bounce `Comm` must match the hand-rolled speed (ARCH 6).
- **`mem::HostArena` / `DeviceArena` (P3).** Hy4's elastic K/V (granule arena + `cudaHostRegister`-on-grow,
  VMM VRAM rows) needs these; `runtime/mem` has only the observe-only Ledger and the Planner today.
- **`conv::Store` (P3/P4).** Hy4's conv2 save needs the store; the shared `BgWriter`
  (`include/maya/program/bg_writer.hpp`) is the writer shape but the store is not built.
- **`experts::Residency` (P3).** Hy4's lend/hot/fetch expert machinery needs it; not built.
- **Width vs the row.** L + M (11-19 h) fits the merge (Hy4-1) and the parity + wiring (Hy4-2) only if the
  runtime libraries are built first; Hy4 is solo (no multi-conversation scheduler work), which keeps the
  wiring smaller than MM3's or IK2's. If `exec::Comm` (P9) is not ready, Hy4-2's TP half overruns - the lane
  merge and parity (Hy4-1, Hy4-2's first half) can still ship, the TP plan waits for P9.
