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

(MM3 reads its switches through `mm3_env.hpp`'s `env()` helper, which prepends `SAGUARO_` - ~60 distinct
`mm3::env("MM3_*")` reads in `src/mm3`, the source comments spelling the full `SAGUARO_MM3_*` names; the
groups above cover every name. Behaviour-changing deletions - `ELASTIC`, `KV_HOST_ELASTIC`, `VISION_LEND` -
are the rows Ken reviews in `names.csv`, CFG-3.)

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

Same rule as MM3.3. Hy4 carries one of the two largest switch sets (~190 distinct `SAGUARO_HY4_*` names in
`src/hy4`, read with `getenv` directly); the groups below cover every family, the per-name rows are P6 item
5's `names.csv`.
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

---

## IK2 - Inkling-2 (family `ik2`, binary `saguaro-ik2`)

Inkling-2 (thinkingmachines/Inkling-2-Small, 594B / ~17B active) on one or two GPUs, from an `inkling2` GGUF
(llama.cpp PR #32187's layout). The dense weights (attention, router, head) are decoded once to FP16 in VRAM
(router F32) with cuBLAS FP16 GEMMs; the attention is a fused `mma.sync` kernel and a `wgmma` one on Hopper
(sm_90a); the KV cache is FP16 (or FP8 E4M3 / INT4 via `SAGUARO_IK2_KV`). The routed experts are the GGUF's
own, **all in pinned host memory** (~323 GiB for UD-Q4_K_XL) with a VRAM cache (`--cache-gb`) and a
scan-resistant eviction; a missing expert is computed on the CPU (AVX-512, `SAGUARO_IK2_CPU=1`) when that is
sooner than its copy. Two GPUs: `SAGUARO_IK2_EP=1` deals each layer's experts to both (expert parallel), else
the layers split; `--tp N` also exists. It runs several conversations at once (`--parallel`, capped at
`kParMax = 8`). Context to 262K (`serve/models.py:75`), tested to 131K (`serve/models.py:83`). E1
(`SPEC-saguaro.md:151`). Its characteristic P7 work is "`kParMax` gone"; the SYCL target is already deleted
(P1 item 2, D-016 - see IK2.4). Its Metal sources (`src/ik2/metal`) stay on 1.3.x code through 1.4 until P10
(`ARCH-saguaro.md:1103,1124-1126`, S-22).

### IK2.1 Runtime-relevant pieces -> 1.4 owner, file:line

| Piece | Today (file:line) | 1.4 owner |
|---|---|---|
| Device + pinned + registered allocations (27 `cudaMalloc`, 109 `cudaHostAlloc`, 16 `cudaHostRegister`, 5 `cuMemCreate`) across `ik2_main.cu` / `ik2_off.cu` / `ik2_lane.cpp`; the experts all in pinned host RAM (`ik2_main.cu:9-11`) | raw calls, no owner tags | `mem::Ledger` (owner-tagged); raw-alloc allowlist entry removed at P7 (MEM-1) |
| **`kParMax = 8`** (`ik2_main.cu:8639`) and the `--parallel` clamp to it (`ik2_main.cu:12210`); the fixed `[kParMax]` step buffers `emb_h`/`pos_h`/`cand_h`/`lp_msg` (`ik2_main.cu:8774-8788`); the `par_step` row bound (`ik2_main.cu:9013`); the row-fit arithmetic (`ik2_main.cu:15655`); the per-row arrays (`ik2_main.cu:16469`) | a compile-time 8-row cap | `sched::Scheduler` rows = `parallel` (SCHED-3); the cap and the fixed buffers go, the rows and their state are scheduler-managed - **the row's "kParMax gone"** |
| Elastic K/V: the global layers' K/V as an address range with physical VRAM behind a growing prefix, committed in position order between passes, each fresh span memset at commit (`src/ik2/ik2_vmm.hpp`; `ik2_main.cu:40`; HIP via `SAGUARO_IK2_HIP_VMM`) | hand-rolled driver VMM (the `mm3_vmm.hpp` pattern) | `mem::DeviceArena` (VMM rows, 5.5) - P3 |
| K/V cache: FP16 `[kv_cap][KV*D]` (or FP8 E4M3 `kc8`/`vc8`, or INT4 `kc4`/`vc4`), host-streamed when `kv_host` (`ik2_main.cu:345-349,362,388`; `SAGUARO_IK2_KV=f16|fp8|q4`, `--kv-streaming`, `--kv-resident`) | per-layout caches + host streaming | conversation-owned `StatePart`s, `kv_resident` + host tier (5.5/5.6); `--kv` a quant-row field |
| Expert cache + offload tier: `ExpertCache` (`ik2_main.cu:1460`), the VRAM tier's order (picks / layers / looped; `src/ik2/ik2_tier.hpp`), the scan-resistant eviction, the load-time warm (`SAGUARO_IK2_WARM`, the profile `SAGUARO_IK2_POP_OUT` writes) (`ik2_main.cu:9-11`) | engine's own cache + tier + eviction | `experts::Residency` (VRAM cache, RAM tier, file tier; `Evictable` rank 5/7; per-rank counters SCHED-7) - P3 |
| CPU lane: lane-parity mode - a visit's missing experts computed on the CPU in `ik2_exact.h`'s arithmetic on **Hy4's lane threads** (`src/ik2/ik2_lane.hpp:1-8`, `hy4::Lane`) and the `src/hy4/ds4` rows (`CMakeLists.txt:1540-1542`); `SAGUARO_IK2_CPU=1`'s AVX-512 path (`src/ik2/ik2_cpu.cpp`) | engine's lane on Hy4's threads + the shared copy | `exec::` CPU lane (`CpuLanePlan`, two-priority queue 2.5); the rows are Hy4-1's merged set |
| Tensor parallel / expert parallel: `--tp N` (`tp_n`/`tp_m` members, `ik2_main.cu:278-279,381-387`); `SAGUARO_IK2_EP=1` expert parallel over two GPUs (`ik2_main.cu:437-450`); the peer hand-off through host memory (`SAGUARO_IK2_PEER_DIRECT_SIGNAL`, `ik2_kernels.cuh:246`) | hand-rolled TP/EP + peer copies | `exec::Plan` (`tp`/`ep` `StagePlan`s) + `exec::Comm` (all_to_all for EP, peer/host-bounce) (6) - P9 |
| Saves: the parked conversations + folder (`src/ik2/ik2_convs.hpp` - `conv-<hash>.ik2c`, `SAGUARO_IK2_SLOT_DIR`, the background writer `SAGUARO_IK2_SLOT_BG` on the shared `BgWriter`, the keep budget `SAGUARO_IK2_KEEP`/`_GB`, `slot_cap` via the shared `session_cap::cap_setting`, `SAGUARO_IK2_SLOT_MIN`) | engine's own conv table + folder (already on shared `session_cap`/`bg_writer`/`exit_save`) | `conv::Store` (SessionDir, park policy, cap rule PERS-3; 10); `SAGUARO_IK2_SLOT_DIR` -> `session_dir` (A9 2.4) |
| Caps: `--parallel` (rows, the `kParMax` cap), `--cache-gb` (the VRAM expert cache), `--threads` (the CPU-lane workers), `--max-context` | engine's fixed sizes | `sched` rows (parallel); `experts::Residency` sizing (`--cache-gb` a planner/tuning input); `exec` lane workers (`--threads`) |
| Drafting: the drafter + its room (`ik2::draft::Drafter`, `src/ik2/ik2_draft.cu`/`.hpp`, `ik2_main.cu:666`; lookup; `--drafting auto|dspark|none`) | engine-internal | `spec::Drafter` (model-provided), its room declared `StatePart`s (DRAFT-3) - P4/P8 |
| Sampler: the serve loop's sampling + speculative residual (`ik2_main.cu`) | engine's own | `sample::Sampler` + `Verify` (A9 2.6) - P8 |
| Pack: the GGUF read directly (`ik2_iq_tables.h`, the IQ tables) | GGUF-native | `artifact::Source` (`GgufSource` + a sidecar index, 11) - P8 |
| Fit: `tools/ik2_fit.py` + the IK2 defaults in `serve/models.py:14-16` | Python fit / defaults | the planner `--plan` (`ModelSpec.describe`, A9 2.9) - P11 (dependency) |

### IK2.2 Units in dependency order (L + M, 11-19 h)

**IK2-1 (L) - `kParMax` gone: rows, admission and memory onto the runtime.** Delete `kParMax = 8`
(`ik2_main.cu:8639`) and the `--parallel` clamp (`ik2_main.cu:12210`); the row count comes from the
`sched::Scheduler`'s `parallel` (SCHED-3), rows never rotated. The fixed `[kParMax]` step buffers
(`ik2_main.cu:8774-8788`), the `par_step` bound (`ik2_main.cu:9013`) and the row-fit arithmetic
(`ik2_main.cu:15655`) become scheduler-managed per-row state. K/V growth becomes a claim grown by
`answer_reserve` (MEM-6) with the elastic VMM (`ik2_vmm.hpp`) behind `mem::DeviceArena`; the relief / refusal
paths go (a grow waits or pauses, never refuses - MEM-9). Load runs the planner's validity and `--plan`;
allocations route through `mem::Ledger` (the raw-alloc allowlist entry removed).
*Gate:* GM (VER-4) + G4 (several conversations at once, the multi-conversation behaviour the cap guarded) +
G2 (KL, E1).
*Deletes:* `kParMax` and every fixed `[kParMax]` buffer / bound / fit (`ik2_main.cu:8639,8774-8788,9013,12210,15655,16469`);
the `--parallel` clamp; the memory-refusal paths; `SAGUARO_IK2_KV_VRAM_MB`/`HEADROOM_MB`/`MARGIN`/`RESERVE_MB`/
`ROOM*_MB` as env (-> planner headroom, 5.2); `SAGUARO_IK2_ARCH` (-> runtime detection, PLAT-4).
*Depends on:* `mem::Ledger`/`Planner` (P2, built); `mem::DeviceArena` (P3); `mem::Broker`/claims (P3);
`sched::Scheduler` rows + claims (P3/P4).

**IK2-2 (M) - expert residency, TP/EP, K/V and saves onto the runtime.** The routed experts (`ExpertCache`,
`ik2_main.cu:1460`) and the offload tier (`ik2_tier.hpp`) become `experts::Residency` (VRAM cache `--cache-gb`,
the pinned-host RAM tier, the file tier; `Evictable` rank 5/7; the scan-resistant eviction and the warm a
residency policy; per-rank counters SCHED-7). `--tp`/`SAGUARO_IK2_EP` become `exec::Plan`s (`tp`/`ep`
`StagePlan`s) with `exec::Comm` (all_to_all for EP, the peer hand-off a peer/host-bounce `Comm`). The elastic
K/V (`ik2_vmm.hpp`) is fully `mem::DeviceArena`. The CPU lane (`ik2_lane.cpp`, lane parity) becomes the
`exec::` CPU lane on Hy4-1's merged rows. The conv table + folder (`ik2_convs.hpp`) become `conv::Store` (it
is already on the shared `session_cap`/`bg_writer`/`exit_save`, so this is the closest of the four to the
store). The drafter (`ik2_draft.cu`) becomes a `spec::Drafter` with declared `StatePart`s.
*Gate:* G3 (the expert-cache / lane-parity / TP-EP decode rows, clock-locked) + G4 (save -> restart ->
restore, drafting) + GM + G2.
*Deletes:* `ik2_vmm.hpp` as the mechanism (-> `DeviceArena`); the `ExpertCache` + tier + eviction as the
mechanism (-> `experts::Residency`); the hand-rolled TP/EP + peer copies (-> `exec::Plan`/`Comm`);
`SAGUARO_IK2_SLOT_DIR` (-> `session_dir`); `SAGUARO_IK2_CPU`/`LANE`/`OFF`/`EP`/`TP`/`BORROW`/`LEND*`/`HOT*`
as env (mechanism -> owner); the per-engine save (A9 2.4).
*Depends on:* Hy4-1 (the merged CPU-lane rows); `experts::Residency` (P3); `exec::Plan`/`Comm` (P9 - see
IK2.4); `mem::DeviceArena` (P3); `conv::Store` (P3/P4); `spec::Drafter` (P4/P8).

### IK2.3 `SAGUARO_IK2_*` switches: tuning row / capability / deleted

Same rule as MM3.3. IK2 carries the largest switch set of the four (~230 distinct `SAGUARO_IK2_*` names in
`src/ik2`); the groups below cover every family, the per-name rows are P6 item 5's `names.csv`.
`tuning/ik2.toml` carries the class tree and policy, no `[[row]]` values yet. The `SAGUARO_IK2_METAL_*`
switches belong to `src/ik2/metal`, which stays on 1.3.x code through 1.4 until P10 (`ARCH-saguaro.md:1103`,
S-22) - they are **not** in this P7 port's scope.

| Class | Switch families | Why |
|---|---|---|
| **Tuning row** | `ATTN_ROWS`, `ATTN_SHARE`, `ATTN_TOKS`, `BLOCK_*` (`BLOCK_FUSE`, `BLOCK_SPLIT`, `BLOCK_WARM`, `BLOCK_EXACT`), `COMPACT_WORK`, `GROUP`, `GRP`, `COLS`, `COLS_AHEAD`, `COLS_R`, `COLS_T`, `DEPTH`, `GATE_TOKS`, `GHOST_MULT`, `AHEAD`, `AHEAD_HOST`, `COLS_AHEAD`, `OVERLAP`, `PART`, `PART_BLOCKS`, `PART_WIN`, `PFX`, `PFX_SHORT`, `PFX_STAGE`, `PFX_WIN`, `SPLIT`, `SPLIT_FETCH`, `SPLIT_PIN`, `RELB`, `RELB_ROWS`, `TWO`, `UP_MS`, `WIN_PICKS`, `RECENT_PCT`, `TIER_CACHE_MIN`, `TIER_MIN`, `RG_SLOTS`, `TAIL_SLOTS`, `Q6_COLS`, `Q6_ONE`, `Q8COLS_R`, `KEEP_EST`, `SLOT_MIN`, `LANE_ROWS`, `LANE_THREADS`, `LANE_TUNE`, `DRAFT_WIDTH`, `DRAFT_TOKENS`, `DRAFT_ROUNDS`, `DRAFT_GATE`, `DRAFT_TIE`, `DRAFT_CTX`, `DRAFT_DECAY`, `DRAFT_POS_DECAY`, `DRAFT_COUPLE`, `DRAFT_COUPLE_T`, `DRAFT_CONF`, `DRAFT_ADAPT`, `DRAFT_BACKOFF`, `DRAFT_FOLD`, `DRAFT_SHORTLIST`, `DRAFT_PROBE`, `DRAFT_PROBE_W`, `DRAFT_BF16_COLS`, `DRAFT_Q8COLS`, `DRAFT_HEAD_TILES`, `DRAFT_TILES`, `DRAFT_KV`, `DRAFT_SOURCES`, `DRAFT_START`, `DRAFT_TRUST`, `DRAFT_SNAP`, `DRAFT_SNAP_RINGS`, `DRAFT_POLICY`, `DRAFT_REST`, `DRAFT_GPU`, `DRAFT_LEARN`, `DRAFT_ATTN`, `DRAFT_GRAPH`, `DRAFT_FORCE`, `DRAFT_FILE`, `DRAFT_IDS` | kernel shape / block / draft-policy / tier-size values: exact choices per class (CFG-4/5). The draft-policy fields are the `spec::Controller`'s tuning (DRAFT-2); the tier sizes become `experts::Residency` fields |
| **Capability** | `ATTN_MMA`, `WGMMA`, `MMA_LAUNCH`, `V70_LAUNCH`, `EXPERT_MMA`, `EXPERT_MMA_SPLIT`, `EXPERT_MMA_SPLIT_DOWN`, `FLASH`, `FLASH_TURING`, `FLASH_TV`, the `PASCAL*`/`PA70*` (sm_60/61/70) and `RDNA*`/`XE_*` (AMD/Intel) arch paths, `IQ_FAST`, `Q8_FUSE`, the `SAGUARO_IK2_PASCAL` build gate | kernel variants chosen by what the card has (MMA/WGMMA generations, FP8, the quant formats, the arch-specific `a` paths), declared per class, never inherited (CFG-5). The `PASCAL*`/`RDNA*`/`XE_*` are the class-specific kernel families CFG-5's `arch_specific` classes carry |
| **Deleted - mechanism replaced by an owner** | `KV`/`KV_START`/`KV_STREAM`/`KV_VRAM_MB` (-> `StatePart` + `DeviceArena`), `HIP_VMM` (-> `DeviceArena`), `EP`/`EP_SPLIT`/`TP`/`PEER`/`PEER_DIRECT_SIGNAL`/`TWO`/`TWO_GRAPH` (-> `exec::Plan`/`Comm`), `CPU`/`CPU_LAZY`/`LANE`/`LANE_NUMA`/`LANE_LOG`/`LANE_TUNE_LOG`/`OFF`/`OFF_DYNAMIC` (-> `exec` lane + `experts::Residency`), `BORROW`/`LEND`/`LEND_LOG`/`LEND_ROOM`/`LEND_WAIT`/`WLEND`/`WLEND_CHECK` (-> `mem` loan), `HOT`/`HOT_FILE`/`HOT_HORIZON`/`HOT_LOG`/`HOT_MIN_MS`/`HOT_POOL`/`HOT_PRIOR`/`HOT_SWAPS`/`HFETCH`/`FETCH` (-> `experts::Residency`), `SLOT_DIR`/`SLOT_BG`/`SLOT_DAYS`/`SLOT_GB`/`KEEP`/`KEEP_GB`/`KEEP_READ`/`SNAPS`/`SNAP_MSG` (-> `conv::Store` + PERS-3), `PIN_ALL`/`PIN_CAP_GB`/`PIN_CHUNK_MB`/`PIN_ROOM_MB`/`HOST`/`HOST_STAGE`/`STAGE`/`RELEASE_HOST`/`NUMA`/`LANE_NUMA`/`POOL_MODE`/`ALLOC`/`ALLOC_THREADS` (-> `HostArena`/`Ledger`), `RECENT` (-> `recent_s`, D-027), `FORCE` (-> `force_config`, CTX-7), `RAM_GB`/`VRAM_GB`/`VRAM_GB1`/`VRAM_GB2`/`HEADROOM_MB`/`MARGIN`/`RESERVE_MB`/`ROOM1_MB`/`ROOM_MB`/`SLOT_GB` (-> planner, 5.2), `NO_STRATA`/`STRATA` (-> `artifact::Source`), `SUP`, `WATCHDOG_S` (-> the runtime's LIFE-16 / config) | the env named a hand-rolled mechanism the 1.4 owner now owns; behaviour stays, switch goes (CFG-2) |
| **Deleted - experiment / diagnostic** | `PROF`, `STATS`, `TRACE`, `EVENTS`, `SPEC_PROF`, `VRAM_TRACE`, `WINDOW_CHECK`, `VERIFY_CHECK`, `BLOCK_CHECK`, `IX_CHECK`, `TP_CHECK`, `DRAFT_MEASURE`, `DRAFT_PROF`, `FETCH_PROF`, `POP_OUT`, `HOT_LOG`, `LEND_LOG`, `PFX_LOG`, `LANE_LOG`, `LANE_TUNE_LOG`, `SAGUARO_IK2_UNSUPPORTED`, `CALIB`, `MAX_FREQ`, `WARM` (the measure variants) | profiling / dump / check switches become obs/log topics (OBS-2) or die as experiments (CFG-3, expire at 1.5). `POP_OUT` (the warm-profile writer) becomes a `experts::Residency` calibration input |

(Behaviour-changing deletions Ken reviews: `EP`/`TP`/`PEER`, `CPU`/`LANE`/`OFF`, `BORROW`/`LEND*`, `HOT*`,
`KV_STREAM`, `FORCE`, `SLOT_*` - CFG-3.)

### IK2.4 Risks - runtime pieces not built yet

- **`kParMax` gone needs the scheduler (P3/P4).** Deleting the 8-row cap and its fixed buffers only works
  once `sched::Scheduler` owns rows and claims (SCHED-3, MEM-6); today the cap is the admission bound. Until
  P3/P4, IK2 either keeps `kParMax` (off the runtime) or the port is blocked. This is the row's headline, so
  it is the gating dependency.
- **`exec::Plan` / `exec::Comm` (P9).** IK2's TP/EP (`--tp`, `SAGUARO_IK2_EP`, the peer hand-off) needs the
  one plan and the collectives (all_to_all for EP); today hand-rolled, `exec::Comm` not built. The EP G3 is
  the gate (ARCH 6: a engine's peer code is replaced only when its P9 step's G3 is at least today's).
- **`experts::Residency` (P3).** IK2's expert cache + tier + scan-resistant eviction + warm is the closest
  of the four to a residency already (it has a tier, `ik2_tier.hpp`), but `experts::Residency` is not built;
  the ~323 GiB pinned-host RAM tier and the per-rank counters (SCHED-7) depend on it.
- **`mem::DeviceArena` (P3).** IK2's elastic VMM K/V (`ik2_vmm.hpp`) needs it; `runtime/mem` has only the
  observe-only Ledger and the Planner. The HIP VMM path (`SAGUARO_IK2_HIP_VMM`) must map onto the same arena.
- **`conv::Store` (P3/P4).** IK2's conv table is already on the shared `session_cap`/`bg_writer`/`exit_save`
  (`ik2_convs.hpp`), so it is the closest to the store - but the store itself is not built.
- **The CPU-lane merge is a prerequisite (Hy4-1).** IK2's lane-parity mode links `hy4::Lane` +
  `src/hy4/ds4`'s rows (`CMakeLists.txt:1540-1542`); the merged rows (Hy4-1) must hold bit-parity for IK2
  too, or IK2-2's lane half overruns.
- **SYCL is already gone (not a risk, a note).** The SYCL `maya-ik2` target and its private CPU-lane copy
  were deleted in P1 item 2 (D-016, `ARCH-saguaro.md:1101`); the `MAYA_USE_SYCL` hooks in the shared sources
  (19 occurrences in `src/ik2`) are kept as the port seam (D-016 "keep the door open"). `ARCH-saguaro.md:1101`
  lists "SYCL target deleted" under IK2, but that work is done - the P7 IK2 units above do not redo it. The
  dead `#ifdef MAYA_USE_SYCL` branches stay (the seam); removing them is not a P7 item.
- **Metal is out of scope (P10).** `src/ik2/metal` and the `SAGUARO_IK2_METAL_*` switches stay on 1.3.x code
  through 1.4 (S-22, `ARCH-saguaro.md:1124-1126`); P10 moves them onto `gpu::`/`mem::` Metal. The release
  notes say so.
- **Width vs the row.** L + M (11-19 h) fits `kParMax`-gone (IK2-1) and the residency/TP-EP/store wiring
  (IK2-2) only if the runtime libraries are built first; IK2's expert tier is already tier-shaped, which
  keeps IK2-2 smaller than it looks. If `exec::Comm` (P9) or `sched` (P3/P4) is not ready, the unit overruns
  - flag to the manager (R13).

---

## Ling - Ling-3.2-air (family `ling`, binary `saguaro-ling`)

Ling-3.2-air (bailingmoe3, llama.cpp) on 1..N GPUs. Layer split with verified peer copies; adaptive
per-expert VRAM / RAM / NVMe-SSD tiers; a GPU PCIe fetch (CUDA-graphable); an AVX2 / AVX1 CPU lane (the
hy4 ds4 lane: `iq_avx1_kern.inc` where AVX2 is absent) with a GPU-parity mode; double-buffered batched
prefill; an FP16 / INT8 MLA latent KV cache to 262K; persistent restore points; vision; and a blk.42 MTP +
lookup drafter (`src/ling/ling_model.hpp:1-8`). It runs several conversations at once (`--parallel`, L9, on
the elastic context cache, one GPU for now - `serve/models.py:17-19`). Context to 262K trained
(`serve/models.py:77`), extrapolated to 1M on the elastic YaRN (`serve/models.py:80-82`). E1
(`SPEC-saguaro.md:151`). The plan puts Ling **last** (`ref/PLAN-migration.md:282`, `ARCH-saguaro.md:1102`):
by then the shared CPU-lane rows (Hy4-1) and every runtime library the other three ports depend on are built,
so Ling is the smallest port (L, 8-12 h) and the cleanest.

### Ling.1 Runtime-relevant pieces -> 1.4 owner, file:line

| Piece | Today (file:line) | 1.4 owner |
|---|---|---|
| Device + pinned + registered allocations (18 `cudaMalloc`, 9 `cudaHostAlloc`, 4 `cudaHostRegister`, 2 `cuMemCreate`) across `ling_model.cu` / `ling_kernels.cu` | raw calls, no owner tags | `mem::Ledger` (owner-tagged); raw-alloc allowlist entry removed at P7 (MEM-1) |
| Elastic K/V: a context-wide address range per MLA layer (the latent + rotated-k_pe row regions and the drafter pair), backed with physical granules as the conversation grows; one whole span a conversation under `--parallel` (`src/ling/ling_elastic.hpp:1-12`; `Model::kv_reserve_gpu` / `elastic::reserve_span_multi` `ling_model.cu:335-345`, `n_conv = parallel` `ling_model.cu:337`; `SAGUARO_LING_ELASTIC`/`_ELASTIC_KV`) | hand-rolled VMM reservation + per-granule backing | `mem::DeviceArena` (VMM rows, 5.5) + `mem::HostArena` (the host tier) - P3; `reserve_span_multi` is the claim-span layout (MEM-6) |
| Give-way expert pool + elastic YaRN (`src/ling/ling_vmm.hpp:1-12`; `SAGUARO_LING_GIVE_BACK`, `SAGUARO_LING_YARN_ELASTIC`) | hand-rolled give-way + YaRN | `mem::Broker` give-way table (MEM-7) for the pool; the YaRN extension a `ModelSpec`/tuning field (CTX-4) |
| MLA latent KV cache: FP16 / INT8, the latent + rotated-k_pe rows, to 262K (`src/ling/ling_model.hpp:5-6`; `--kv f16|q8`) | per-layout caches + rings | conversation-owned `StatePart`s, `kv_resident` + host tier (5.5/5.6); `--kv` a quant-row field |
| KV reuse: a long prompt's expanded MLA keys/values kept between its chunks (`src/ling/ling_kv_reuse.hpp:1-12`) | engine's own per-prompt store | the ReadPipeline's chunk scratch / a planned owner (5.6, SCHED-12) |
| Expert tiers: adaptive per-expert VRAM / RAM / NVMe-SSD tiers, the GPU PCIe fetch (CUDA-graphable) (`src/ling/ling_model.hpp:2-3,49-50,89`; the NVMe O_DIRECT I/O `src/ling/ling_sys.hpp`) | engine's own tiers + fetch | `experts::Residency` (VRAM cache, RAM tier, file tier; `Evictable` rank 5/7) - P3; the NVMe O_DIRECT a `platform/` direct-I/O owner |
| CPU lane: the hy4 ds4 lane (`hy4::Lane`, `ling_model.cu:1324,2108`) with the AVX1 fallback (`iq_avx1_kern.inc` where AVX2 is absent) and a GPU-parity mode; `src/ling/ds4_gguf_cpu.hpp:1-8` redirects the include to `src/hy4/ds4`'s copy; `ling_ds4_compat.cu` adapts the one `mv_heads` symbol | engine's lane on the shared copy | `exec::` CPU lane (`CpuLanePlan`, two-priority queue 2.5); the rows are Hy4-1's merged set; the parity mode a residency/lane policy |
| Saves + restore points: the validated, model-keyed, size-capped `.lingrp` v2 points + the one deepest-prefix rule (`src/ling/ling_restore.hpp:1-8`), the `restore_dir` folder + the background writer (`ling_main.cu:1139-1218`, `SAGUARO_LING_RESTORE_BG`, the shared `session_cap`/`bg_writer`) | engine's own restore-point folder (already on shared `session_cap`/`bg_writer`/`exit_save`) | `conv::Store` (SessionDir, park policy, cap rule PERS-3; 10); `restore_dir` -> `session_dir`; the `.lingrp` layout -> the declared `StatePart`s (A9 2.4) |
| Conversation pick: which idle conversation a request binds, and whether its state continues the prompt (`src/ling/ling_conv_pick.hpp:1-12`, PLAN-l9 step 5) | engine's own reuse rule | `conv::PrefixIndex` continuation identity (LIFE-I5, SCHED-3); `pick` deleted (D-003) |
| Caps: `--parallel` (L9, conversations on the elastic context cache, one GPU for now), the prefill block (`ling_moe_plan.hpp`), `--prefill-chunk` | engine's fixed sizes | `sched::Scheduler` rows = `parallel` (SCHED-3); the MoE tile a `StepShape`/scratch field |
| Vision: the in-engine tower (`src/ling/ling_vision.cu`, `--vision`) | engine-internal | `vision::Tower`, planned peak in `must(d)` (9, MEM-13) - P3 |
| Drafting: the blk.42 MTP block + lookup (`src/ling/ling_drafting.hpp:1-8`, `--drafting auto|on|mtp|none`) | engine-internal | `spec::Drafter` (MTP model-provided; lookup runtime-provided), its rows declared `StatePart`s (DRAFT-3) - P4/P8 |
| Sampler: the serve loop's sampling (`ling_main.cu`) | engine's own | `sample::Sampler` + `Verify` (A9 2.6) - P8 |
| Pack: the GGUF read directly (`ds4_gguf_cpu.hpp`, the IQ tables) | GGUF-native | `artifact::Source` (`GgufSource` + a sidecar index, 11) - P8 |
| Fit: `tools/ling_fit.py` + the Ling defaults in `serve/models.py:17-19` | Python fit / defaults | the planner `--plan` (`ModelSpec.describe`, A9 2.9) - P11 (dependency) |

### Ling.2 Units in dependency order (L, 8-12 h)

**Ling-1 (L) - Ling onto the runtime (the last port).** Route allocations through `mem::Ledger`. The elastic
K/V reservation (`ling_elastic.hpp`, `ling_vmm.hpp`, `kv_reserve_gpu`/`reserve_span_multi`) becomes
`mem::DeviceArena` + `mem::HostArena`, with `reserve_span_multi`'s per-conversation span the claim layout
(MEM-6); the give-way expert pool becomes a `mem::Broker` give-way (MEM-7). The MLA latent KV (FP16/INT8)
becomes declared `StatePart`s with a `kv_resident` window and a host tier; the KV reuse store becomes the
ReadPipeline's chunk scratch. The `.lingrp` restore points + `restore_dir` + the background writer
(`ling_restore.hpp`, `ling_main.cu:1139-1218`) become `conv::Store` (already on the shared
`session_cap`/`bg_writer`/`exit_save`, so this is close); `restore_dir` -> `session_dir`. `--parallel` (L9)
becomes scheduler rows + claims, and `ling_conv_pick.hpp`'s pick becomes `conv::PrefixIndex` continuation
identity (LIFE-I5). The expert tiers (VRAM/RAM/NVMe) + the GPU PCIe fetch become `experts::Residency` (the
NVMe O_DIRECT a `platform/` direct-I/O owner). The CPU lane (the hy4 ds4 lane + `iq_avx1`) becomes the
`exec::` CPU lane on Hy4-1's merged rows, the GPU-parity mode a lane/residency policy. The MTP + lookup
drafter becomes a `spec::Drafter` with declared `StatePart`s; the vision tower's peak is planned in `must(d)`;
the sampler becomes `sample::Sampler`; the pack reads through `artifact::Source` (`GgufSource`). Load runs
the planner's validity and `--plan`.
*Gate:* GM (VER-4) + G2 (KL, E1 - the AVX1 lane parity included) + G3 (the layer-split / CPU-lane / PCIe-fetch
decode rows, clock-locked) + G4 (save -> restart -> restore, the 1M smoke on the elastic YaRN, drafting,
pictures) + GS.
*Deletes:* `ling_vmm.hpp`/`ling_elastic.hpp` as the mechanism (-> `DeviceArena`/`HostArena`/`Broker`); the
`.lingrp` save + `restore_dir` as the mechanism (-> `conv::Store`); `ling_conv_pick.hpp`'s pick (->
`PrefixIndex`, D-003); the per-engine save (A9 2.4); `SAGUARO_LING_ELASTIC`/`_ELASTIC_KV`/`_GIVE_BACK`/
`_HIP_VMM`/`_RESTORE_BG` as env (mechanism -> owner); the memory-refusal paths (MEM-9).
*Depends on:* Hy4-1 (the merged CPU-lane rows - Ling links the same copy); every runtime library the other
three ports depend on (`mem::DeviceArena`/`HostArena`/`Broker`, `conv::Store`, `sched`, `experts::Residency`,
`spec`, `sample`, `artifact`) - which is why Ling is last.

### Ling.3 `SAGUARO_LING_*` switches: tuning row / capability / deleted

Ling carries the fewest switches of the four - **7** distinct `SAGUARO_LING_*` names in `src/ling` (the
others are CLI flags or the shared `session_cap`/`bg_writer` settings). `tuning/ling.toml` carries the class
tree and policy, no `[[row]]` values yet.

| Class | Switches | Why |
|---|---|---|
| **Tuning row** | `READ_PIECE` (the read piece / chunk size), `YARN_ELASTIC` (the elastic YaRN extension) | a value per (arch/class, family): `READ_PIECE` a ReadPipeline chunk field (SCHED-12), `YARN_ELASTIC` a `ModelSpec`/tuning field for the context extension (CTX-4) |
| **Capability** | (none of the 7; Ling's kernel choice - the AVX2/AVX1 lane, the MLA quant - is compile-time / a quant-row field, `tuning/ling.toml`) | - |
| **Deleted - mechanism replaced by an owner** | `ELASTIC`, `ELASTIC_KV` (-> `mem::DeviceArena`/`HostArena`), `GIVE_BACK` (-> `mem::Broker` give-way, MEM-7), `HIP_VMM` (-> `mem::DeviceArena`, the HIP path), `RESTORE_BG` (-> `conv::Store`'s writer - already the shared `bg_writer`) | the env named a hand-rolled mechanism the 1.4 owner now owns; behaviour stays, switch goes (CFG-2). `HIP_VMM` is the configure-time HIP VMM check (`SAGUARO_LING_HIP_VMM`, `ling_vmm.hpp:6-8`) -> the arena's backend probe |

### Ling.4 Risks - runtime pieces not built yet

Ling is last, so most of its dependencies should be built by its turn; the risks are the ones that gate the
whole P7 tail:

- **Everything rides on the other ports landing first.** Ling-1 wires into `mem::DeviceArena`/`HostArena`/
  `Broker` (P3), `conv::Store` (P3/P4), `sched` (P3/P4), `experts::Residency` (P3), `spec`/`sample`/
  `artifact` (P4/P8). If any is late, Ling-1 (the single L unit) overruns or slips. Ling has no second unit
  to split the slip across.
- **The CPU-lane merge is a hard prerequisite (Hy4-1).** Ling links `src/hy4/ds4`'s rows through
  `src/ling/ds4_gguf_cpu.hpp` and runs the AVX1 fallback (`iq_avx1_kern.inc`); the merged rows must hold
  bit-parity for Ling's GPU-parity mode too. If Hy4-1 has not landed, Ling's lane is the diverged copy.
- **`exec::` CPU lane + the two-priority queue (P3/P4, 2.5).** Ling's lane-parity mode and the decode/read
  arbitration need the `exec::` CPU lane; not built as a library.
- **`mem::DeviceArena` with the per-conversation span (P3).** Ling's `reserve_span_multi` (one span a
  conversation, `ling_elastic.hpp:5-12`) is the claim-span layout MEM-6 wants; the arena must carry it.
- **The NVMe expert tier (P3 + `platform/`).** Ling's NVMe-SSD tier and O_DIRECT I/O need `experts::Residency`
  and a `platform/` direct-I/O owner; the O_DIRECT fallback is Linux-only (a Windows path is a PLAT-7 item).
- **Width vs the row.** One L unit (8-12 h) is the smallest of the four and credible only because Ling is
  last and solo-free of TP (one GPU for now, layer split with peer copies - no `exec::Comm` TP dependency
  like MM3/Hy4/IK2 carry). That is the real saving; if the runtime libraries are not all built, it overruns.

---

## Cross-engine notes

- **The CPU-lane merge (Hy4-1) is the shared prerequisite.** `src/hy4/ds4/` is linked by Hy4 (`hy4_lane.cpp`),
  Ling (`src/ling/ds4_gguf_cpu.hpp`) and IK2 (`CMakeLists.txt:1540-1542`). Hy4-1 must land before IK2-2 and
  Ling-1's lane halves, and its G2 bit-parity + CPU parity tests cover all three consumers. This is the one
  piece of work that is not per-engine.
- **One store for four save implementations (A9 2.4).** MM3 (`SlotStore` + park pool), Hy4 (conv2 +
  `BgWriter`), IK2 (conv table + `session_cap`/`bg_writer`) and Ling (`.lingrp` + `bg_writer`) each have an
  engine save; `ARCH-saguaro.md:841` counts "seven save implementations and four `SAGUARO_*_SLOT_DIR` env
  names". IK2 and Ling are already on the shared `session_cap`/`bg_writer`/`exit_save` and are closest to
  `conv::Store`; MM3 and Hy4 carry their own park/folder logic. The four `SAGUARO_*_SLOT_DIR` names
  (`MM3_SLOT_DIR`, `HY4_SLOT_DIR`, `IK2_SLOT_DIR`, and Ling's `restore_dir`) all become the `session_dir`
  setting.
- **Three hand-rolled TPs, one plan (P9).** MM3 (`TpEngine`), Hy4 (`Crew`/`Summer`) and IK2 (`--tp`/`EP`)
  each hand-roll a host-sum / pinned-partial TP; all three become `exec::Plan` + `exec::Comm` (P9). Ling has
  no TP (one GPU for now). The TP G3 is the gate for each (ARCH 6).
- **Scheduler rows: three multi, one solo.** MM3, IK2 and Ling run several conversations (`--parallel`);
  Hy4 is solo. All four's row/claim handling becomes `sched::Scheduler` rows (SCHED-3); IK2's `kParMax` is
  the only fixed cap that goes.
- **Order within this prep.** The plan lists MM3, Hy4, IK2, Ling (`ref/PLAN-migration.md:279-282`) and puts
  Ling last. The dependency-aware order is: MM3-1, MM3-2 (independent of the lane merge); **Hy4-1** (the lane
  merge - pull it early, IK2-2 and Ling-1 depend on it); Hy4-2; IK2-1, IK2-2; Ling-1. Each engine ships as
  its own release (1.4.4 .. 1.4.10, one engine each, `ref/PLAN-migration.md:92`).
- **The per-engine exit is identical** (`ref/PLAN-migration.md:284-290`): the parity matrix row (A2 R1-R19)
  no cell worse; G2, G3, G4, GM, GS; a Windows (clang-cl) build; the raw-allocation allowlist entry removed;
  the per-model kernel copies on `saguaro_kernel_variants` or templates; the Windows support level in docs
  (D-015). The four engines' `src/<engine>` kernel copies (e.g. `mm3_exl3.hpp`'s "maya-mm3's own copy of
  include/maya/kernels/exl3.hpp", `mm3_link.cuh`, the `ik2_rdna*.inc`) are the per-model kernel copies that
  move to `saguaro_kernel_variants` / templates at each port.

## GPU / card tests owed to the manager (none run here - design only)

This is a design-only task: no code changed, nothing built, no GPU, no engine, no `nvidia-smi`. The card work
below is **owed to the manager** when these ports are implemented, not done here:

- **G2 (KL)** for MM3, Hy4, IK2 and Ling - all E1 (`SPEC-saguaro.md:151`), KL <= 1.5x the base-vs-base floor,
  on the card hosts (mangonel T4, mortar 9070 XT, Paul P40).
- **G3 (speed)** the PERF-3 rows per engine: decode 1/2/4 conversations, 8K/32K reads, TTFT under load, the
  long-context step; the layer-split, TP/EP and CPU-lane arms, clock-locked, interleaved, 2 loads per arm
  (`PERF-6`/`PERF-8`, clean stamped builds).
- **G4 (feature)** save -> restart -> restore (including MM3's TP <-> layer-split cross-restore and Ling's
  `.lingrp`/YaRN 1M smoke), the exit budget, pictures, drafting, give-way, ranks, Turbo per chat.
- **GM (VER-4)** the memory step per engine on each host's production config (200K + max_context + restores +
  two long + the impossible config; the 1M from the per-release saved file).
- **GS** the stamp / clean-build gate on every card number.
- **AVX1 parity** for the Hy4 CPU lane on mangonel's E5-2660 v2 (AVX1, no AVX2) - a CPU-host test, but on the
  card host, bit-identical vs AVX2/GPU and at parity speed.
- **Windows (clang-cl) builds** for each engine (PLAT-7, D-015/D-021), and the Windows support level in docs.
