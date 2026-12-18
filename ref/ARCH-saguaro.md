# ARCH-saguaro - the architecture (round 4, 2026-12-15)

This document is self-contained: nothing here points at an earlier round for content. It is designed against
SPEC-saguaro.md round 4 (rule ids in brackets) and DECISIONS.md D-001..D-038. Earlier rounds (ARCH-saguaro-r1.md ..
-r3.md) are history only. Code read: `saguaro/q1-int-1310d` aaf9e5805a.

Abbreviations: **G** = engines/qfn/src/program/generate.cpp (31,038 lines; `main()` 3282-EOF, 438 lambdas, 204
flags, 320 `getenv`), **QE** = serve/qfn_engine.py, **SRV** = serve/server.py (13,100 lines), **SG** = saguaro.py.

Changelog:
- Round 2: ranks, config validity, dedicated mode, loans, the DS4/GLM mappings, the remap benchmark, capability
  classes, the fast-mode seam, Windows/SYCL, the wire.
- Round 3: force, the capacity formula, the pin stop, profile guardrails, vision overrun, the build-correctness section.
- Round 4 (both r3 reviews + D-028..D-038):
  - the r3 build stamp corrected to a tree stamp plus a clean rebuild (14.1);
  - equal-rank deadlock break (5.4);
  - vision loan exception (5.8);
  - aging for admission only (7);
  - Turbo per chat (8.1);
  - update-time config check (5.2b);
  - capacity per NUMA node and memory kind, ROCm and Metal limits (5.2);
  - thread ownership and the hot-path budget (2);
  - per-device quiet points (2.3);
  - rows never rotated (5.5);
  - the stdout fd swap and binary token frames (1);
  - capabilities not inherited (4.1);
  - profile validity by tuning ABI (4.2);
  - new sections: logits contract (3.1), pack format (11), card harness (15.1), server split (16), Metal through 1.4
    (17.1), the interim line protocol for P3 (1.2).

---

## 0. The design in one page

```
 client ── HTTP ──> serve (Python, one process)                          setup (Python)
                    http/ auth/(Principal: rank ceiling, max wait) queue/  families/<x>.py (declarative)
                    families/ vision/ ui/ metrics/ admin/ conv_ui/          fit = engine --plan; calibrate -> machine profile
                    driver/EngineClient ──wire 3 (framed, schema-generated)──┐
                                                                             v
 engine process  saguaro-<family>   (one per loaded model; crash-isolated)
   app/      main.cpp (~100-200 lines)
   serve/    EngineServer: codec, handshake, command queue, event writer
   sched/    Scheduler: ranks, admission (rows + claims), StepPolicy (shares), ReadPipeline, displacement  <- "sched" thread
   conv/     ConversationStore: records + lifecycle FSM, PrefixIndex (continuation identity), tiers, writer/preload
   spec/     Drafters + Controller    sample/ Sampler + Verify (exact methods) + counter RNG    turbo/ registry
   model/    Model interface, ModelSpec, registry  ── models/<family>/ implement it
   exec/     ParallelPlan, Stage, Comm, CPU lane
   experts/  ExpertResidency (VRAM cache, RAM tier, file tier, peer; per-rank counters)   [Evictable]
   mem/      Ledger, Planner, Broker, Loans, DeviceArena (VMM or pointer table), HostArena (pinned/NUMA/locked)
   gpu/      Backend: Device/Stream/Event/Graph/kernel registry over CUDA|HIP (one source), Metal; SYCL designed-for
   platform/ host probe, NUMA, direct I/O, mmap, page locking, threads   config/ obs/ artifact/ (leaf utilities)
```

Dependency direction is strictly downward; `config`, `obs`, `artifact` are leaves. A lint (tools/arch/deps.py over
the `#include` graph) fails a reverse edge. No runtime module includes `models/`. New runtime code is a library with
its own unit tests from its first commit, called from today's `main()` until the split (PLAN P3/P4): it is never
written into `main()`'s lambdas.

Build: one CMake + Ninja. Per-model kernels are compile-definition (later template) variants of one source, never an
`#include` of a `.cu`. Every binary carries a tree stamp. Card numbers come only from clean builds until per-object
freshness lands (14.1).

---

## 1. Process model and the engine <-> server boundary

**One engine process per loaded model, driven by the server over a private pipe pair, framed messages (wire 3).**
Reasons:
- Sticky device faults need a process exit (`device_fatal_if_sticky`, G:25140, 26636).
- The OOM killer and Windows job objects (serve/winjob.py) act on processes.
- A model switch is a process start/stop.
- Per-family binaries keep kernel sets small.
- Pipes behave the same on Linux, macOS and Windows.

An in-process API was rejected: one CUDA context per Python process, plus GIL and fault isolation, would couple a
device fault to the HTTP server.

**Wire 3** (D-006):
```
frame   = u32 length | u8 kind | header | optional binary payload
          kind TOKEN (the hot message): fixed binary header {u32 req, u16 n, u16 flags} + n x int32; no JSON
          every other kind: JSON header (UTF-8 object), payload length in header "bin"
schema  = wire/schema.toml  -> generated runtime/serve/wire_gen.{hpp,cpp}, serve/driver/wire_gen.py, docs/WIRE.md
          (no hand-edited side; CI fails if generated files differ from the schema)
transport = the protocol fd pair; a socket later needs no protocol change; no gRPC
logs    = stderr only
```
**Protocol fd.** At startup the engine does three things:
- it `dup`s fd 1 to a private protocol fd and points fd 1 at stderr, so stray `printf` from linked code (ggml, mtmd)
  cannot corrupt frames;
- on Windows it sets `_setmode(fd, _O_BINARY)`;
- a lint bans `printf`/`std::cout` to stdout in runtime/ and models/.

Today protocol lines and errors share stdout via `std::printf` (e.g. G:18173-18179, 25128-25141). A bad length or kind
fails loudly: `protocol_error` and an engine restart. There is no resynchronisation.

**Handshake.** It builds on docs/design/arch14/D-handshake.md, which found no version check today (serve/server.py:27-40
spawns the engine and reads lines; QE accepts any first line).
1. `saguaro-<family> --handshake` prints `{proto, schema_hash, family, version, build_stamp, caps}` before spawn, with
   no GPU.
2. After spawn, the first frames are `hello` both ways.

A mismatch of `proto` or `schema_hash` stops the load with both values (ERR-12).

Commands (server -> engine): `submit`, `cancel`, `yield`, `save_file`, `restore_file`, `vram_target`, `stat`, `quit`.

Events (engine -> server): `ready{plan}`, `queued{pos, reason}`, `admitted{row, reused, tier, restore_ms}` (LIFE-I6),
`progress`, `token`, `paused{cause, bytes}`, `resumed{ms}`, `done{finish, counts}`, `error{code, msg}`, `stat{...}`.

`submit` carries:
- the request id;
- the principal id and the effective base rank (AUTH-2);
- a conversation hint;
- token ids (int32 payload) and image refs;
- sampling (one key table), max_new, think budget;
- `turbo` (bool);
- optional `max_wait_s`.

It carries no row and no prefix length: those are the engine's decisions (SCHED-3).

Tests (D-006): recorded-session replay on both sides; a decoder fuzz target (libFuzzer on Linux CI, Hypothesis on the
Python codec); a same-schema-version check at startup.

### 1.1 Ownership across the boundary

| Job | Today | Target owner |
|---|---|---|
| HTTP, APIs, streaming, heartbeats (with queue position + wait reason) | SRV `Service` (SRV:4131-8979) | serve/http |
| Auth, Principal (rank ceiling, max wait) | SRV + FairLock (SRV:445) | serve/auth |
| Cross-request queue | FairLock places = engine slots | serve/queue forwards in rank order; the **engine** admits |
| Templates, tool calls, tokenization | SRV + per-family branches | serve/families/<x>.py |
| **Row choice, prefix reuse, identity** | server `pick_slot` (QE:2965-3040), `_conv_open` (SRV:5991) 256-token key | **engine** conv/PrefixIndex (continuation identity, LIFE-I5) |
| Admission, memory, give-way, displacement | engine, per-feature budgets | engine sched + mem |
| Retry once before output | SRV `Service.run` (SRV:7858) | serve/driver |
| `/metrics` | SRV + STAT lines | serve/metrics from `stat` frames |

`pick_slot` and its tests are deleted (D-003); placement tests move to the CPU fakes (best prefix wins, id survives
restart, shared system-prompt prefix).

### 1.2 Interim line protocol for P3 (before wire 3)

P3 (memory) lands before P5 (wire 3) (D-017), so P3 adds three lines to today's text protocol, in the style of the
existing `RHB`/`BRA` read lines (QE:1474, 1482):
- `BPAUSE <slot> <cause> <bytes>`: the engine paused that slot's conversation. Its row and VRAM are released, and
  the slot id stays reserved for that conversation.
- `BRESUME <slot> <paused_ms>`: it resumed.
- `BWAIT <slot> <reason>`: an admission or growth is waiting (memory, game, vision encode, card in use).

QE treats all three as heartbeats with a reason (its ten-second HTTP heartbeat, QE:2031, carries the reason). The
server's slot record is not freed by a pause, so nothing else changes on the server. The slot is released only on
`done` as today. In P3 the engine stops refusing; it does not yet choose slots. Slot choice moves to the engine in P5,
when `pick_slot` goes. A test on the fakes replays BPAUSE/BRESUME into QE and asserts that the stream continues and no
token is duplicated.

---

## 2. Engine threading and concurrency

### 2.1 Threads and ownership

| Thread | Owns (mutable, only this thread writes) | Others reach it by |
|---|---|---|
| `io-in` | frame decoding | SPSC command queue -> sched |
| `io-out` | the protocol fd | MPSC event queue (any thread posts) |
| `sched` (one) | Scheduler, StepPolicy, conversation records' state field, rows, **Broker**, claims, the decode streams, the decode cuBLAS/hipBLASLt handle set | commands; reader/residency/mem requests via queues with a reply future |
| `reader[r]` | its ReadCtx: its streams, its BLAS handle + workspace (planned owner `blas_ws.read[r]`), its chunk buffers | posts progress/done; growth requests to sched's Broker queue, waits on the future |
| `residency` | experts::Residency tables (homes, slots, heat), expert copy streams | `note_routing` = lock-free per-thread counters (relaxed atomics, merged by residency each 100 ms); release requests from the Broker via queue |
| `mem` | backing work: VMM map/unmap, host-arena registration, pre-grow | jobs from the Broker; completion posts to sched |
| `conv-writer`, `conv-preload[p]` | files (QFN SessionDir `writer_loop`/`preload_loop`, session_dir.hpp:324-325, fetchers :404) | store jobs |
| `cpu-lane[w]` | CPU expert rows, pinned per NUMA node | two-priority task queue (2.5) |
| `pressure` | foreign-use samples (NVML/amdsmi/fdinfo per process, PSI/MemAvailable); shared mode only | posts to sched |

**The Ledger** is the one shared structure. Per-owner byte counters are atomics, read lock-free by `stat`. A mutex is
taken only for chunk alloc/free/retag. Those run on `mem` or at a quiet point, never on the steady decode path.

**Model concurrency contract** (section 3):
- `decode` runs only on sched; `prefill` runs on sched or on one reader at a time per ReadCtx.
- Both may read the weights, the Residency views and their own `SeqView`.
- Neither writes shared model state. Scratch comes from `Step`/`ReadCtx`, BLAS handles from the caller's handle set,
  and graph caches are keyed per stream set.
- A model that needs a shared mutable cache declares it in `ModelSpec` as a state part or a planned owner. Today's GLM
  bound sequence (section 19) is the example of what this forbids.

### 2.2 The step loop (sched)
```
loop:
  drain commands      -> submits to QUEUED (with rank), cancels, yields             (lock-free pop; empty = 1 check)
  quiet-point work    -> only if a queued release/reclaim/remap exists (2.3)        (flag check otherwise)
  admit               -> Scheduler.admit(): effective-rank order, row + claim        (only if queue non-empty)
  plan step           -> StepPolicy.decide(conditions, ranks) -> StepShape
  ensure growth       -> per row: pos + window <= backed_hi ?  else wait on the pre-grow (counted)
  model.decode(step)  -> Sampler/Verify -> TOKEN frames
  completions         -> IDLE, claims released, save jobs posted
  pre-grow            -> per row: backed_hi - pos < 4096 cells ? post a back job to `mem` (off the step)
```

### 2.3 Quiet points per device and stream set (not global)

A *quiet point* is per device and per stream set: the decode set, or one reader's set. Work that frees memory a
kernel may still touch waits only for the stream sets that can touch it:
- **Decode rows' memory** (unbinding a row, shrinking an idle conversation's window): the decode set's step-end event
  on that device. That is <= 1 step, ~10-25 ms.
- **Expert slots** (Residency release): every set that may route through them, i.e. decode at its step end and each
  reader at its next layer boundary. QFN already pauses reads at layer boundaries
  (include/strata/program/layer_pause.hpp). Worst case is one layer of one chunk: ~33 ms for QFN on T4 (a 4,096-token
  chunk at ~3,200 tok/s over 40 layers), ~0.6 s for DS4 (8,192-token chunk at ~300 tok/s over 43 layers). These are
  estimates from the PERF-3 read rates; P3 measures them (`saguaro_quiet_wait_seconds{set}`).
- **Loan reclaim**: the lender's quiet point. For the vision loan that is the encode's end (MEM-5 exception).
- **Mapping new memory** (pre-grow, VMM map into unused VA) needs no quiet point.

Boundary work runs only when something is queued. An idle boundary costs one flag check.

### 2.4 Hot-path budget (PERF-9)

The host time is the runtime's own work per decode step, measured on mangonel's E5-2660 v2 (AVX1) at 16 rows. The
budget is the same on every backend; Metal adds no host work of its own here.

| Phase | Steady state (nothing queued, growth inside backed range) | When work exists |
|---|---|---|
| drain commands | <= 1 us | per command <= 5 us |
| quiet-point check | <= 0.5 us | runs on its own device's sets only (2.3) |
| admit | <= 0.5 us | <= 50 us per admission + restore off-thread |
| StepPolicy.decide | <= 15 us | same (pure, no allocation) |
| growth check | <= 0.2 us per row | a stall waits on `mem` (counted `saguaro_grow_stall_total`; target 0) |
| token events | <= 0.5 us per row | - |
| pre-grow post | <= 0.2 us per row | the back job runs on `mem` |
| **total** | **<= 50 us and <= 0.5 % of the step** | - |

Step lengths, for scale:
- 4xT4 Qwen4 solo: 78.9 tok/s = 12.7 ms; 0.5 % = 63 us.
- mortar solo: ~104 tok/s = 9.6 ms; 0.5 % = 48 us.
- The 16-row step is several times longer.

The budget excludes the drafter and the model. They are measured by G3 as today.

The only per-row costs are the comparisons. There is no ledger lock and no device sync. Host K/V growth takes pages
from a pre-registered `HostArena` (5.6), so `cudaHostRegister` never runs on the step path.

CI test `tests/perf/step_overhead`: `saguaro-fake` with zero-cost kernels at 1/4/16 rows, 10,000 steps; it fails at 2x
the budget (median). The engine reports `saguaro_step_host_seconds` per step class.

### 2.5 CPU-lane arbitration

The CPU-lane pool has two queues, decode and read. A worker always takes a decode task first. Read tasks use workers
that are free; a read task is at most one layer's rows, so decode waits at most one read task. Today QFN sizes the
pool per socket (`--pool-workers 19`, AGENTS QFN entry) and has no priority. L1 test: a decode step's CPU-lane latency
with a concurrent read stays within 1.1x of no read on the fake (tasks with fixed costs); G3 "decode during a 65K read"
checks it on cards.

---

## 3. The model-family plug-in interface (C++)

A model DECLARES everything; the runtime plans, allocates, schedules and saves. The interface is grounded in QFN's
seams, today lambdas in `main()`:
- `stage_prefill` (G:20597);
- `pump` (G:19204) and `regroup` (G:19127): decode groups;
- `copy_to_slot` (G:18271) and `copy_from_slot` (G:18317): state copy;
- `persist_slot` (G:19596);
- `slot_admit_fit` (G:18108): memory.

```cpp
namespace saguaro::model {

struct Caps {
    bool read_beside = false, keep_read = true, layer_pause = true, images = false;
    bool kv_host_tier = false;          // state parts may live in host RAM and stream (QFN K/V streaming)
    std::vector<ParallelMode> parallel; // layer_split, tp, ep, cpu_lane (section 6)
    std::vector<DraftKind> drafts;      // mtp, dspark, dflash; lookup/suffix are runtime-provided
    std::vector<turbo::Feature> turbo;  // lossy features this family implements (8.1)
};

struct StatePart {                      // one piece of a conversation's state
    std::string name;                   // "kv", "gdn", "mtp_kv", "index_keys", "drafter", ...
    Tier tiers;                         // allowed tiers: vram | host | both
    uint64_t bytes_per_cell;            // per device it lives on (per the plan's layer range)
    uint64_t fixed_bytes;               // per conversation (recurrent state)
    LayerRange layers;
    NumaAffinity numa;                  // host share placed on the node of its device (CTX-3a)
};

struct ModelSpec {                      // pure: from the artifact + host facts, no allocation
    ModelInfo info;                     // family, arch, identity hash, trained context, vocab, layers
    Caps caps;
    std::vector<WeightGroup> must;      // dense/shared weights per layer (bytes, quant)
    std::vector<ExpertGroup> experts;   // per MoE layer: n, bytes/expert, quant, staging need
    std::vector<StatePart> state;       // the conversation's state layout (DRAFT-3: drafter parts included)
    ScratchFn scratch;                  // bytes for a StepShape (rows x window x ctx) per device
    std::optional<VisionSpec> vision;   // peak bytes at the tower's max input, tokens-per-picture rule
    DeterminismClass det;               // E0 / E1 (SPEC 6)
    int64_t answer_reserve = 32768;     // compiled per family (D-001)
};

class Model {
public:
    virtual ~Model() = default;
    static ModelSpec describe(const artifact::Pack&, const platform::HostInfo&);   // per family, static
    // weights uploaded into buffers the planner allocated; no allocation inside
    virtual Status bind(const mem::Plan&, mem::Bindings&, experts::Residency&, exec::Plan&) = 0;
    // one read chunk for one conversation; sched or one reader (caps.read_beside); contract in 2.1
    virtual Status prefill(const SeqView&, std::span<const int32_t> chunk, ReadCtx&) = 0;
    // THE shared step: any number of rows (1 + draft tokens each); sched only        [SCHED-1]
    virtual Status decode(const Step&, StepOut&) = 0;
    virtual spec::ModelDrafter* drafter() { return nullptr; }   // MTP / DSpark heads live with the model
    virtual vision::Tower* tower() { return nullptr; }
};

struct SeqView { ConvId conv; int64_t pos; KvView kv; ResidencyView res; bool turbo; };   // all explicit
struct Step    { std::span<const SeqView> rows; std::span<const int32_t> tokens; StepShape shape;
                 ScratchView scratch; HandleSet& handles; };
struct StepOut { LogitsWindow logits; };                        // section 3.1

using Factory = std::unique_ptr<Model> (*)(const config::ModelConfig&);
void register_family(std::string_view family, DescribeFn, Factory);   // models/<family>/register.cpp
}
```

Some things are deliberately NOT in the interface:
- files: the store saves state parts through `mem` copies; the model never writes sessions;
- sampling: there is one sampler;
- drafting policy, admission and threads.

ERNIE becomes a second family in models/ds4/ernie/, sharing DS4's layers instead of `is_ernie` branches (A9 2.15). No
model holds a "bound sequence". Today GLM's `seq_bind` swaps `kv_` to the bound sequence (glm_model.hpp:1005-1040;
section 19).

`describe()` is also the setup's fit:
- `saguaro-<family> --describe <pack>` prints ModelSpec as JSON;
- `saguaro-<family> --plan <config>` runs the planner without loading weights.

That deletes the six Python fit models (tools/{qfn,hy4,ik2,ling,qwen4}_fit.py, mem_vs_ctx.py) and the duplicated
defaults in serve/models.py (A9 2.9). One planner decides for setup, load and `--update` (CTX-3, CTX-8).

### 3.1 Logits and the decode window (DESIGN-1.4 section 7 item 4)

Today QFN allocates one device logits buffer per process (`d_logits`, `cudaMalloc(&d_logits, n_vocab * 4)`,
G:7572-7576). It writes the head there (G:9694-9696) and samples on the device (kernels/cuda/sampler.cu), with a host
copy only when logits are asked for (G:29815 `read_logits`). Verify is host-side over device results
(engines/qfn/src/core/verify.cpp).

Contract:
```cpp
struct LogitsWindow {          // owned by the RUNTIME, planned owner "logits" per device that holds the head
    float* rows;               // [rows_in_step x (1 + max_draft)] x vocab, device memory (or Metal shared buffer)
    int    n_rows, width, vocab;
    gpu::Event ready;          // recorded by the model after the head; sample:: waits on it
    Where  where;              // device d | host (CPU-lane head) | unified (Metal)
};
```
- **Owner.** The runtime plans and owns the window: its size is the maximum StepShape, a `must(d)` term. The model
  writes into it and never allocates logits. One window per head device; under layer split the head's stage owns it.
- **Lifetime.** The window is valid from `ready` until the next `decode` call on sched. The sampler and verify run in
  between, on the decode stream, so no copy is needed.
- **Device rows (CUDA/HIP).** `sample::Sampler` reads in place on the device. Only sampled ids (int32 per row) and,
  when asked, top-logprobs go to the host. That is QFN today, one buffer generalised to rows x width.
- **CPU-lane head** (a host-resident head, possible on a low-VRAM box): `where = host`, the window is a pinned host
  buffer, and the sampler runs its host path. Same API.
- **Metal (unified).** The window is a shared-storage MTLBuffer. The sampler runs its Metal kernel; the host reads ids
  without a blit.
- **Drafting.** A verify window of width `1 + d` per row sits in the same buffer. The drafter's own logits, where the
  method needs q (rejection sampling), are a second runtime-owned window planned from `drafter()`'s spec.

---

## 4. Configuration model

Today:
- ~2,330 distinct `"SAGUARO_*"` literals (2,424 with built names).
- Live configs carry 40-48 env switches each (/opt/llm/saguaro/configs).
- Arch defaults are injected as env by exact compute capability: `nv_default_env` matches `mj == 8 && mn == 6`
  (nv_defaults.cpp:18-21), so an sm_87 or sm_89 card gets nothing.
- AMD tables match exact gfx names (gfx_arch.hpp:23-36; arch_defaults.cpp:12-50).

Layers (D-005):
1. **User settings** in the model config, schema `config/settings.toml`: typed, validated at load; an unknown or
   invalid key stops the load (ERR-12). Keys:
   - model and memory: `model`, `max_context`, `parallel`, `full_context_conversations`, `gpus`, `vram_cap_mib[]`,
     `ram_cap_mib`, `memory_mode` (shared|dedicated) (`force_config` was seeded here and is withdrawn - Ken 12-17,
     D-041: over-allocation is reported, never forced);
   - tuning and features: `ignore_machine_profile`, `drafting` (auto|off), `vision`, `turbo` {available, level};
   - sessions: `session_dir`, `session_cap`, `idle_unload_s`;
   - sampling defaults, `reasoning_effort`;
   - server: host/port/allowed hosts/proxies, auth store, `log_topics`.

   Each schema entry names the rule it serves, and the schema marks which keys may come from env (`SAGUARO_LOG` only,
   CFG-2).
2. **Compiled tuning tables** `tuning/<backend>.toml` -> generated `struct Tuning`. Rows are keyed by (arch or class,
   family, quant, topology class). The tables also hold the policy constants: rank weights, `age_step_s`, `recent_s`,
   `answer_reserve`, the give-way order (D-018, D-027, D-001, D-002).
3. **Machine profile** `var/tuning/<device-key>.toml` (CFG-6).
4. **Overrides**: registered, expiring, printed; none in production configs.

**Early piece (PLAN P2a, before P3).** P3 needs typed settings (`memory_mode`, the caps - `force_config` was seeded
for this too and is withdrawn, D-041) and compiled constants
(`answer_reserve`, `recent_s`, ranks), so the settings schema, the validator and the tuning-table generator land first,
with only the keys P3-P5 need. The old env names keep working beside them until P6 classifies the ~2,424 names. A new
key may never be read from env (CTX-7), and the schema enforces that from the first commit.

### 4.1 Classes and kernel choice (CFG-4, CFG-5)

```cpp
namespace saguaro::config {
struct Capabilities { bool dp4a, mma_f16, mma_i8, bf16, cp_async, fp8, wgmma_sm90a, tcgen05_sm100a,
                      wmma_gfx11, wmma_gfx12, mfma, simdgroup_mm; int smem_kb, regs; };
struct ArchClass { std::string id; std::string tuning_parent; Capabilities caps;   // caps DECLARED, never inherited
                   std::vector<std::string> tuning_cut;                          // fields not taken from the parent
                   std::vector<AdjusterDef> adjusters; bool arch_specific; };    // arch_specific: `a` kernels only here
const ArchClass& classify(const gpu::DeviceInfo&);   // unknown newer -> nearest older class, generic PTX/IR, warning
Resolved resolve(const gpu::DeviceInfo&, Family, Quant, Topology, const Profile*, const Overrides&);
//   override > machine profile > exact arch row > class > tuning_parent... > backend generic > generic
}
```

Kernel choice:
- Each kernel variant is registered `{op, needs: Capabilities, exactness, quant, targets}`. `pick(op, quant, device)`
  takes the best registered variant whose `needs` the device's OWN class declares and whose `targets` include the
  device's fat-binary target. It never picks from a list of tested cards.
- Capabilities do not flow down the tree. sm_100 does not get `wgmma_sm90a`, and RDNA4 does not get `wmma_gfx11`;
  today's code already keeps gfx11 and gfx12 WMMA apart (gfx_arch.hpp:23-26, arch_defaults.cpp:14).
- Tuning values do flow down, except fields a class cuts. sm_61 cuts the FP16 fields it would otherwise take from
  sm_60, whose FP16 is fast.
- An unknown newer card runs the generic PTX (CUDA) / LLVM-IR (HIP) build of its nearest older class's kernels and
  says so once.

**Adjusters** are tuning fields registered on a class (e.g. `nv.c61.expert_grp`, `nv.c60.pattn_sm60`,
`amd.rdna4.q8_packed`). Resolving on another class ignores them. An override naming an adjuster on the wrong class is a
load error, because it would be inert.

### 4.2 Machine profile and calibration (CFG-6)

```toml
schema = 1
device  = { key = "nv:10de:1eb8:sm_75", name = "Tesla T4", driver_major = 580, host_cpu = "E5-2660 v2" }
made_by = { tool = "saguaro calibrate 1.4.0", date = "2026-12-20", build_stamp = "...", tuning_abi = "a3f9" }
[[row]]  family = "qfn"  quant = "UD-Q4_K_XL"
         values   = { prefill_pipe = 1536, pcie_frac = 0.20, cpu_workers = 19 }
         evidence = { solo = 78.9, c2 = 133.5, read8k = 3196 }
```
- **Who writes it.** Setup's calibration step: one driver, replacing tools/calibrate*.py and qfn_calibrate.py, runs
  short measured sweeps over the fields the family's schema marks `calibratable`.
- **Precedence.** The profile wins over the compiled exact-arch row (D-024).
- **Exact choices only.** Fields are tiles, rows, threads, pipeline depth, worker count, or a bit-identical kernel
  variant. A row naming any other field or any Turbo feature is rejected with one log line; the rest still applies.
- **Validity by tuning ABI.** `tuning_abi` is a hash of the kernel-variant ids and the exact-choice field definitions,
  generated with the tuning tables; it changes only when those change. A profile is used when `tuning_abi` and
  `driver_major` match, so ordinary updates keep it. On a mismatch it is ignored, with one line, until
  `saguaro calibrate` runs again. `build_stamp` is recorded for bug reports only.
- **Visible.** The load line lists each override:
  `tuning: prefill_pipe=1536 (compiled 1024; profile 2026-12-20, +2.1 %)`.
- **Off switch.** `ignore_machine_profile: true` turns profiles off. The release gate sets it, so a gate result is the
  compiled defaults'.
- **Promotion.** A manual, reviewed table edit with the evidence. Contributed profiles (`./saguaro.sh --report`
  attaches one) are inputs to that edit. There is no automated promotion pipeline.

### 4.3 Classification of today's names

One CSV, `config/migration/names.csv`, with these columns:
- name, and the reader's file:line;
- class: user / tuning field / adjuster / experiment / diagnostic -> log topic / delete-shipped-on / delete-lost;
- default preserved, and behaviour change (Ken reviews those rows);
- expiry.

Experiments expire at 1.5; PERF-LEDGER keeps their numbers.

---

## 5. Memory: ledger, planner, broker, claims, tiers, modes

### 5.1 Ledger
```cpp
namespace saguaro::mem {
enum class Where : uint8_t { device, host_pageable, host_pinned, unified };
struct Tag { Owner owner; ConvId conv = kNoConv; int dev = -1; int node = -1; };
class Ledger {
public:
    Block   alloc(Where, size_t, Tag);                 // mutex (mem thread / quiet point)
    VaRange reserve(Where, size_t, Tag);
    Status  back(VaRange&, size_t lo, size_t hi, Tag); // mem thread
    void    unback(VaRange&, size_t lo, size_t hi);
    void    retag(ChunkId, Tag);                       // dedicated mode: move a locked chunk between owners
    void    note_overhead(Where, int dev, std::string_view name, size_t);   // named overheads at load (D-007)
    size_t  bytes(Owner, int dev) const;               // lock-free atomics
    Table   table() const;
    Reconcile reconcile(const ProcessUse&);           // MEM-3 source per platform
};
}
```
Lint: raw `cudaMalloc|cuMemCreate|cuMemMap|hipMalloc|hipHostMalloc|cudaHostRegister|newBuffer` outside `mem/` and the
expiring allowlist (MEM-1).

Reconcile sources (MEM-3):

| Platform | Source | Gate |
|---|---|---|
| Linux NVIDIA | NVML `nvmlDeviceGetComputeRunningProcesses` used memory for our pid | hard |
| Linux AMD | DRM fdinfo `drm-memory-vram` of our fds | hard |
| Apple | `task_vm_info.phys_footprint`, once (unified) | hard |
| Windows NVIDIA (WDDM) / HIP on Windows | `cudaMemGetInfo`/`hipMemGetInfo` delta around our own allocations; foreign use unknown | warn only, labelled approximate |

Host: RSS + pinned (Linux `/proc/self/status` VmRSS, VmPin, VmLck; Windows working set). Never added to the Apple figure.

### 5.2 Planner and config validity (CTX-3, CTX-3a, MEM-4)

```
capacity(d)        = total(d) - named_overheads(d) - headroom(d) - vram_cap cut(d)
capacity(h, node)  = node's MemTotal share (min with cgroup) - its share of max(4 GiB, 10 %) - its share of ram_cap_mib
capacity(h)        = sum over nodes                                          (swap never counts)
capacity_pinned(h) = capacity(h), and on ROCm min(capacity(h), TTM pages_limit) (49 GB on mortar)
unified (Apple)    = min(pool - OS allowance, recommendedMaxWorkingSetSize, raised iogpu.wired_limit_mb), read at load
unified (APU/Spark)= pool - OS allowance, and on AMD APUs min with TTM pages_limit (uma_cache.hpp:4)
must(d)            = must weights + staging ring + graphs + scratch(max StepShape) + logits window (3.1) + drafter
                     + comm + vision loan peak (if the tower lends from this card; D-031)
must(h, node)      = pinned staging + host shadows on that node (DS4 NUMA staging) + pageable weights' resident part
guar(d), guar(h, node) = state parts of G conversations at guaranteed context: VRAM-only parts on d; host-capable
                     parts: resident window on d, rest on the node of d; pinned parts count against capacity_pinned
valid  <=>  every d: must(d) + guar(d) <= capacity(d);  every node: must(h,node) + guar(h,node) <= capacity(h,node);
            pinned total <= capacity_pinned(h)            (physically present; nothing pinned by the check; disk never counts)
invalid -> Infeasible{ per device/node/kind need/have, largest term, suggestions: max G at this context,
           max context at this G, and the pair closest to the request }
```
Setup runs `saguaro-<family> --plan` and offers the nearest valid suggestion. The engine runs the same function at load
and stops on invalid (ERR-12). Tests:
- 8 x 1M on a fake 8 GB GPU + 16 GB RAM host is rejected with its numbers;
- an asymmetric two-node fake host where only node 1 is full is rejected for node 1;
- a fake ROCm host with TTM 49 GB rejects 60 GB of pinned K/V.

### 5.2a Over-allocation reporting (CTX-7, as amended Ken 12-17, D-041)
(The "Force" design this section described - `force_config`, the FORCED line - is WITHDRAWN: over-allocation is
reported, never forced.  The report it became:)
```cpp
struct PlanResult { bool valid; Infeasible why; Guarantee guaranteed, configured; Shortfall short_by; bool pin_failed; };
PlanResult plan(const Settings&, const Capacity&);   // an over-allocated plan (!valid) carries the report; a failed pin continues shared
```
- NO setting: an invalid plan LOADS (the load warns and goes on).  The planner computes the largest G x context it
  CAN guarantee, and the shortfall per device, node and kind; `pin_failed` arrives with the pin check
  (p3-memory-modes) - nothing sets it before.
- Load line: `OVER-ALLOCATED: guaranteed 2 x 262144, configured 4 x 1048576, short 41.2 GiB host / 3.1 GiB CUDA1`
  and, on a failed pin, `PIN FAILED: ... running shared`.
  `/metrics`: `saguaro_overallocated 1`, `saguaro_overallocation_shortfall_bytes{where}`, `saguaro_pin_failed 1`.
  `/health`: `overallocated`, `pin_failed`. The UI shows nothing extra.
- Request time is unchanged: claims beyond the guarantee use free bytes and the table; when those run out, the
  conversation pauses (5.4). The equal-rank deadlock break keeps an over-allocated box from deadlocking.
- A failed dedicated pin always runs shared: dedicated promises locked bytes that the failed pin did not lock.
- The gate reads `/health` and fails on `overallocated` / `pin_failed` or Turbo.

### 5.2b Update-time check (CTX-8)
`--update` builds the new release into its clean build dir (14.1), then runs the NEW engine's `--plan` on every
installed config, all before switching:
- **valid**: switch as usual;
- **invalid + terminal**: show the shortfall and offer (1) write the suggestion, (2) keep the config as it is -
  it loads, the over-allocated part flagged (D-041), (3) cancel and stay;
- **invalid + unattended**: stop before switching, keep the old release running, and write `update_blocked{config,
  shortfall, choices}` to the log and `/health`.

Test: SG's update path against a fake host and a fake engine `--plan` for each branch.

### 5.3 Evictables and the broker
```cpp
class Evictable {
public:
    virtual Owner owner() const = 0;
    virtual GiveRank rank() const = 0;                       // MEM-7 table position
    virtual size_t releasable(Where, int dev) const = 0;
    virtual double cost_per_byte() const = 0;                // tie-break inside a rank only
    virtual size_t release(Where, int dev, size_t want, QuietPoint) = 0;
    virtual void   offer(Where, int dev, size_t room) {}
};
class Broker {                                       // owned by sched (2.1); readers ask through its queue
public:
    Status grow(ConvId, Where, int dev, size_t to_bytes);   // free -> table ranks 1..7 -> displacement -> break
    void   settle();                                        // quiet-point phase
    void   external_pressure(Where, int dev, size_t want);  // shared mode only (MEM-9)
    void   regrow();                                        // memory back: K/V first, then experts (D-008)
};
```
The table (MEM-7) is a compiled array of `GiveRank`; `tests/mem/giveway_order_test` pins it (D-002).

Ranks 3 and 6 are split by idle age. The store tags each IDLE conversation with its turn-end time and compares it with
`recent_s`: ONE compiled value for all families (D-027), set from the P0 measurement. DS4's 120 s
(ds4_main.cpp:2799-2809) folds into it.

`saguaro_return_after_give_total{family}` counts a conversation that returns within 2 x `recent_s` after its VRAM gave
way, with the bytes re-read.

Every give logs one line: `mem.give{from_owner, bytes, for_conv, rank}`.

### 5.4 Claims, pauses, displacement, the deadlock break
- **Claim.** `min(max_context, prompt + min(max_new, answer_reserve))` cells, grown in `answer_reserve` steps (D-001).
  The claim is bookkeeping. The backing is grown ahead by `mem` (2.2), so growth inside a claim does not wait.
- **Growth beyond the free bytes and table ranks 1-7.** The broker pauses a running conversation of strictly lower
  BASE rank (D-032): lowest first, then the most recently admitted. A conversation inside its 30 s post-resume grace is
  skipped.
- **Deadlock break** (SCHED-9a, D-030). When every grower is blocked, all are at one rank, and the table is exhausted,
  the most recently admitted grower of that rank pauses (state + heartbeats kept, front of its rank).
  `sched.deadlock_break{paused, paused_bytes, waiting, waiting_bytes}`.
  - Why this terminates: each break frees a whole conversation's VRAM and RAM share. A lone conversation always fits a
    valid plan. On an over-allocated box the break repeats until one grower fits, and the paused ones resume in order.
  - L1 tests: G=1, parallel=2, two equal-rank conversations growing past the pool, both finish; the same on an
    over-allocated fake config.
- **Pause and resume.** A pause uses the store's park path (LIFE-8: VRAM to RAM, RAM to disk if needed); resume uses
  the restore path (one mechanism, D-001). Logs: `sched.pause{conv, by, bytes, cause}`, `sched.resume{conv,
  paused_ms}`.

What this replaces:
- `slot_fit` (G:17487), `slot_admit_fit` and its refusals (G:18108, 18174-18178), `slot_grow_or_end`
  (G:18236-18268);
- the solo path's errors (G:25128-25141) and QE's refusal mapping (QE:350-391);
- DS4's "fails in its read" (ds4_main.cpp:3070-3072, fixed interim in 1.3.10 by paul-kv-giveway-164k-2 item E) and its
  wait-for-a-request-to-end loop (ds4_main.cpp:3140-3147).

### 5.5 Conversation-owned K/V; rows as views; binding chosen at load
A conversation owns its state chunks (`kv/conv` ledger tags). A row owns a fixed VA window per state part, because
captured graphs keep their pointers (`batch_graph_layouts`, G:3162). A conversation keeps its row from admission until
IDLE or PAUSED (SCHED-3): rows are never rotated per step, so binding happens at admission and resume only, never
inside a step.

Binding per device is chosen at load by a probe:
1. VMM supported (`CU_DEVICE_ATTRIBUTE_VIRTUAL_MEMORY_MANAGEMENT_SUPPORTED` / HIP equivalent);
2. the backend's measured verdict (section 20) says remap;
3. a 10-iteration self-test (map, graph replay checksum, unmap) passes.

Otherwise the device uses pointer tables (8 bytes per row per part, updated by a captured memcpy node). Windows (WDDM,
HIP-Windows) and Metal start on pointer tables (PERF-7). The load line names the choice per device.

### 5.6 K/V tiers and the host arena
- Per conversation: a VRAM resident window (`kv_resident`, today `--kv-resident 32768`), plus the host tier for the rest
  where `caps.kv_host_tier`.
- An IDLE conversation's VRAM window is evictable (ranks 3/6); an active one's is in its claim.
- **Host arena.** Host K/V comes from `HostArena` chunks of 1 GiB per NUMA node, registered for DMA by `mem` ahead of
  need. In shared mode registration is lazy, one chunk ahead of the pre-grow watermark. In dedicated mode it is all at
  load. Growth is a sub-allocation plus a ledger retag. Today QFN pins the whole host copy (`kv_pinned_gib`), and growth
  on demand would put `cudaHostRegister` (ms to 100s of ms, holds mmap_lock) on the decode path; the arena avoids that.
- On ROCm the arena is `hipHostMalloc` within the TTM limit (5.2), because hipHostRegister does not pin. Past the limit,
  host K/V is pageable and staged through a pinned bounce ring: a measured speed trade, logged once.

### 5.7 Memory modes (MEM-9, MEM-11)

| | shared (default) | dedicated |
|---|---|---|
| guarantee at load | bookkeeping only (CTX-5) | host share + expert RAM tier locked; device share backed into the pool |
| unused guarantee | free for evictables to grow into | backed, lent to evictables by `retag` (experts use it until K/V needs it) |
| foreign pressure | MEM-9 give-back via the table; game wins on mortar | off (`pressure` thread not started) |
| internal give-way | broker over the table | same, by retagging locked chunks; nothing unpinned |
| load check | validity only | validity + pin verified: Linux `VmLck` and `VmPin` >= plan (ROCm: `VmPin`, TTM), Windows locked working set, Apple wired; VRAM backed == plan; else stop with numbers and the fix |

**Pin failure** (D-020, as amended by D-041): the load does NOT stop - a failed dedicated pin continues on SHARED,
never dedicated, with the one `PIN FAILED: ... running shared` load line and the `pin_failed` flag in /metrics and
/health, naming the numbers and the fix, for example:
`VmLck 12.0 of 96.4 GiB: LimitMEMLOCK is 8 MiB in saguaro.service; run ./saguaro.sh --setup or set LimitMEMLOCK=infinity`.
(The force_config way past it is withdrawn with the setting - D-041.)

**OS preparation by setup** when dedicated is picked:
- Linux: `LimitMEMLOCK=infinity` in the unit;
- Windows: checks `SeLockMemoryPrivilege` and prints the grant;
- macOS: offers `sysctl iogpu.wired_limit_mb=<plan>` (and the persistent form); the load check confirms it.

**Host locking per OS** (platform/lock.hpp):
- Linux: `mlock` of 2 MiB-aligned arenas (THP; hugetlbfs when configured), then `cudaHostRegister` for DMA; ROCm
  `hipHostMalloc` within TTM.
- Windows: `SetProcessWorkingSetSizeEx` + `VirtualLock`.
- macOS: Metal heaps at load.

Partial versions of this today: QFN's `--resident-budget-gib`, and DS4's NUMA staging (18 GB pinned at load, AGENTS DS4
entry). Paul, mortar and mangonel run shared.

### 5.8 Loans (MEM-12) and vision (MEM-5 exception, MEM-13)
```cpp
struct Loan { Owner lender, borrower; Where where; int dev; size_t bytes; QuietPoint reclaim; std::string name; };
LoanId Broker::lend(Loan);          // lender's idle bytes become usable by the borrower
void   Broker::reclaim(LoanId);     // at the lender's quiet point; the borrower's Evictable::release is called first
```
Three of today's mechanisms become loans:
- **Vision.**
  - Planning: the planner counts the tower's peak at its maximum input (vision-memory.json) in `must(d)` (D-031).
  - Between encodes: no loan exists, and the expert VRAM cache (rank 7) uses the room.
  - At an encode: the broker takes the bytes back from rank 7 and lends them to the external process (VLEND today,
    G:15528-15545). During the encode the loan is not reclaimable; a K/V growth that needs it waits
    (`saguaro_wait_vision_total`, heartbeats).
  - Loan check: the `pressure` thread reads the vision process's own use. An overrun is logged and counted
    (`vision.loan_overrun{proc, loan, used, picture_wh}`), taken from the table in order, and raises the stored peak.
    Above ~2x the stored peak it is flagged `vision.suspect_bug{...}` and the peak is not raised.
  - Pictures are scaled server-side to the tower's maximum input before encoding.
- **Prompt-path room lent to experts** between reads (QFN's prompt loan above `top`, G:16850-16852; DS4 borrow,
  section 18): lender `scratch.read`, borrower `experts_vram`, reclaimed at a read's start.
- **DS4 lend-shadow**: the borrower's refill source (section 18).

---

## 6. Parallelism: one plan for layer split, TP, EP and the CPU lane

Today each mode has its own device logic:
- QFN layer split + split ring (`decide_split_ring`, G:10898, split_ring.hpp);
- DS4 expert-parallel pairs (`SAGUARO_DS4_EP`, pairs 0<->1 / 2<->3);
- MM3 tensor parallel (src/mm3/mm3_tp.cu, 3,523 lines);
- IK2 `--tp`;
- Qwen4 EP across all four T4s (qwen4-ep-build, 12-15).

```cpp
namespace saguaro::exec {
struct Topology { std::vector<DeviceInfo> devs; LinkMatrix links; /* bw, p2p, nvlink, numa of each */ };
struct StagePlan { std::vector<int> devs; LayerRange layers; int tp = 1; };
struct ExpertHome { int layer, expert; Home home; };                           // dev | peer(dev) | host | file
struct Plan { std::vector<StagePlan> stages; std::vector<ExpertHome> experts; CpuLanePlan lane; };
Plan choose(const model::ModelSpec&, const Topology&, const config::Resolved&);   // pure, property-tested

class Comm {                                   // one interface; implementations chosen per link
public:
    virtual void all_reduce(gpu::Stream&, Buffer, size_t, DType) = 0;   // TP groups
    virtual void all_to_all(gpu::Stream&, Buffers, Sizes) = 0;          // EP token exchange
    virtual void send(gpu::Stream&, int peer, Buffer, size_t) = 0;      // stage hand-off
    virtual void recv(gpu::Stream&, int peer, Buffer, size_t) = 0;
};
// NcclComm / RcclComm (TP, EP where present), PeerComm (cudaMemcpyPeerAsync / hipMemcpyPeer within a socket pair),
// HostBounceComm (pinned host ring across sockets or without P2P). Metal: single device, no Comm.
}
```
`choose` encodes what we measured:
- TP and EP stay within a socket pair, so the all-reduce stays on the local bridge (two-plus-two-concurrency);
- stages go across sockets;
- CPU-lane workers are placed per NUMA node.

The design is N-way by construction (PLAT-3); an NVLink V100 box is a different `LinkMatrix`. A claim spans every
device of the plan that holds a share of the conversation's state. That covers DS4 under `--tp 2`, where today its
elastic K/V is off (ds4_model.cu:1992-2080).

P9 unifies the plan object, the chooser and `Comm`; the per-model TP kernels stay in models/. Each engine's own
NCCL/peer code is replaced only when its P9 step's G3 is at least today's speed.

---

## 7. Scheduling: ranks and the shared step

`sched::Scheduler` keeps one queue per rank (0-9). The **effective** rank, for admission order only, is
`min(9, base + 3, base + floor(wait / age_step_s))`; rank 0 never ages.

After admission everything uses the **base** rank: displacement, shares, the expert-cache counters (D-032). There is no
"lifted" protection. A conversation that was displaced and resumed gets a ~30 s decoding grace before it can be
displaced again (anti-thrash).

```cpp
namespace saguaro::sched {
struct RankPolicy {                      // compiled tuning table (D-018); tested; not a user setting
    double weight[10];                   // w(r) = 2^((r-5)/2); rank 0 unused (idle only)
    double age_step_s = 60; int age_cap = 3; double idle_grace_s; double resume_grace_s = 30;
};
struct Conditions { std::span<const RowState> rows; int free_rows; DeviceLoad load; CostModel cost; };
StepShape decide(const Conditions&, const RankPolicy&);   // ONE decision per step (SCHED-1)
}
```
- **Admission:** highest effective rank first, FIFO inside a rank; rank 0 only under SCHED-8. A request needs a free
  row and a claim (SCHED-3).
- **Shares** (SCHED-6), only under contention; a lone row gets full speed (SCHED-2).
  - The draft-token budget per step is what the cost model allows, split over rows by `w(base)` times their
    controller-proposed width.
  - Read slices go to higher ranks first; a lower-rank read yields at its chunk or layer boundary (LIFE-5).
- **Displacement** (SCHED-9) and the deadlock break (SCHED-9a): section 5.4.
- **Expert residency per rank** (SCHED-7).
  - P5: counters only: `saguaro_expert_vram_hits_total{rank}`, `saguaro_expert_misses_total{rank}`,
    `saguaro_expert_copies_total`.
  - The weighting seam `experts::Residency::note_routing(layer, experts, weight)` is built only if the counters show
    the high rank >= 5 points below the low ranks on the real mix. Then the A/B and the default off follow D-022.
    This is pending Ken's signature (S-7).
- **The rank's source.**
  - The ceiling is `Principal.rank`, 5 without auth or behind llama-swap.
  - The request may lower it with `X-Saguaro-Rank` or `rank`: opencode agents 2, Hermes 4, browser 5. A higher ask is
    clamped and logged (D-035).
  - Old FairLock classes map low -> 2, normal -> 5, high -> 8.
  - llama-swap's peer "priority low" is llama-swap's routing choice and is not read as a rank.
- The server queue forwards in the same order and never holds a request the engine could admit. Heartbeats carry the
  engine's `queued{pos, reason}` (SCHED-11). A non-streaming request gets the whitespace keep-alive of SCHED-11a.

---

## 8. Drafting and sampling

```cpp
namespace saguaro::spec {
class Drafter { public: virtual void propose(std::span<const DraftReq>, DraftOut&) = 0; virtual ~Drafter() = default; };
// model-provided (MTP layer, DSpark, DFlash) via Model::drafter(); runtime-provided: lookup, suffix (QFN suffix_drafter.cpp)
class Controller { public: int width(ConvId, const Conditions&) const; void observe(ConvId, int offered, int accepted, double ms); };
}   // QFN spec/controller.hpp:25-65 (CostModel, Choice, observe) as-is
namespace saguaro::sample {
class Sampler { public: void sample(const LogitsWindow&, std::span<const Params>, std::span<int32_t> out);
                        int  verify(const LogitsWindow& target, const LogitsWindow* draft_q,
                                    std::span<const int32_t> drafts, const Params&, Rng&); };
}   // QFN kernels/cuda/sampler.cu + core/verify.cpp; host reference for tests; counter RNG keyed (seed, request, position)
```
- One sampler replaces >= 8 samplers (A9 2.6).
- `Verify` implements both exact methods (D-010):
  - **exact match**: accept a draft iff it equals the token the target's own chain samples at that position;
  - **rejection**: accept with min(1, p/q), else resample from norm(max(0, p - q)); single-token drafts have q = 1 on
    the drafted token.
- The method is a tuning-table row keyed by temperature band and arch. There is no user switch.
- Statistical test on the fake model: chi-square of output frequencies vs the target chain, both methods, temperatures
  {0, 0.6, 1.0, 1.5}.
- Drafter state is a declared `StatePart` (DRAFT-3), parked and saved with the conversation.

### 8.1 Turbo (DET-6, D-034)
```cpp
namespace saguaro::turbo {
enum class Feature : uint16_t { drop, skip /* future: relaxed_accept, ... */ };
struct Entry { Feature f; std::string_view name, bends, measured_cost; std::vector<Family> families; };
struct Level { int drop = 0; SkipKind skip = SkipKind::off; };        // from the model config
bool enabled(Feature, const SeqView&);   // config.turbo.available && the request's chat opted in && registered
}
```
- **Config.** `turbo: {available: true, level: {drop: 3}}`. mortar's GLM Maya-L config migrates to exactly this: same
  level, now per chat.
- **Opt-in.** Each chat turns Turbo on with the page's per-chat button (serve/web/turbo-core.js, kept as the button).
  API requests send `turbo: true`. Chats start off.
- **Engine.** It applies the level to that row only: today's per-request path (G:1516-1528; serve/turbo_live.py),
  renamed. With `available: false` the page hides the button and the server rejects `turbo: true` (ERR-2).
- **Labels.** Per request: `X-Saguaro-Lossy: drop=3`, `system_fingerprint` suffix `+turbo`. There is no model-name
  suffix; the button's on state is the UI flag.
- **Caches.** `SeqView.turbo`, the conversation's `mode` attribute and the save header's mode tag keep Turbo and exact
  state apart. PrefixIndex matches within a mode only.
- **Lint.** Any key or switch listed in `turbo/registry.toml` is read only through `turbo::enabled`.
- **Our runs.** The gate and the KL harness fail if any request in them carries `turbo`.

---

## 9. Vision

- **External towers** (vision-glm, vision-qfn; llama.cpp mtmd) stay through 1.4, behind one picture interface and the
  loan of 5.8 (D-012, D-031).
- **In-engine towers** (ds4/mm3/hy4/ling) are `vision::Tower`. Their peak at the maximum input is a planned owner in
  `must(d)`.
- **One picture blob.** IMG1: count, then per picture its position, w, h and RGB.
- **One Python preprocessor base.** Pillow decode + re-encode (auth-first-class), scaling to the tower's maximum input,
  with per-family `grid()`/`placeholder_span()`.
- **1.5 decision.** Whether Qwen4's tower moves in-engine is decided by measuring first-picture latency, memory and
  code removed (PLAN-vision-fast-start feeds it). GLM follows only if the same measurement favours it.

## 10. Persistence

`conv::Store` combines three existing pieces of QFN:
- **SessionDir** (session_dir.hpp:121-405): the writer thread (`writer_loop`, :324), the preload thread
  (`preload_loop`, :325) and fetchers (:404); turn records; best-prefix; the exit flush.
- **The park policy** (park_policy.hpp, a pure `plan()`, already the right shape; `Limits::keep_unsaved`, :65).
- **The cap rule** (PERS-3).

File layout: a header (PERS-2, including the mode tag), then the state parts as declared by `ModelSpec.state`
(drafter parts included), then append-delta turn logs (QFN session_log).

Cross-model LRU: one `sessions/` root under `var/`, with a lock file and an index. Each engine evicts across model
folders under the lock and keeps each model's latest (Ken 12-05).

This replaces seven save implementations and four `SAGUARO_*_SLOT_DIR` env names (A9 2.4; ds4_main.cpp:1647). The
header's history hash serves continuation identity (LIFE-I5). The format is versioned, and a mismatch drops the file
(PERS-5, D-013).

## 11. Artifacts: one pack container and one reader (DESIGN-1.4 section 7 item 6)

Today there are five readers:
- src/strata_fmt/strata_pack.{hpp,cpp} (242 lines): Strata .strata v1.x container (4 KiB header, six sections: S0 zstd
  JSON manifest, S1 trunk, S2 seed cache, S3 expert directory with v1.1 VRAM load order, S4 expert bodies, S5
  self-check), used by Inkling and the Hy4 SQ packs;
- src/hy4/hy4_pack.hpp (`HYE1` expert files, :195-197);
- src/ds4/ds4_packinfo.cpp (618 lines, `DSE1` expert bodies, :460);
- src/mm3/mm3_pack.hpp;
- engines/qfn/src/core/expert_source.cpp (7,491 lines: QFN's pack + direct-I/O expert reads).

Writers: tools/strata_pack.py, iq_pack.py, mtp_pack.py, pack_layer.py, exl3_pack.py. IK2 and Ling read GGUF directly.

Design:
```cpp
namespace saguaro::artifact {
class Source {                         // one interface, several containers
public:
    virtual const Manifest& manifest() const = 0;                 // identity hash, arch, tensors, experts, extras
    virtual TensorRef tensor(std::string_view name) const = 0;    // mmap view (trunk/dense)
    virtual ExpertRef expert(int layer, int expert, Part) const = 0;   // file, offset, length, alignment (direct I/O)
    virtual std::optional<SectionRef> extra(std::string_view) const = 0;   // drafter, vision tower, load order
};
std::unique_ptr<Source> open(const std::filesystem::path&);       // sniffs: SGPK, .strata, GGUF, DSE1/HYE1 + index
}
```
- **Container for NEW packs: `SGPK` v1.** It is Strata's v1.x layout generalised: the same header and section table,
  plus a model-identity section, a 4 KiB alignment of every expert body for O_DIRECT, and optional drafter and vision
  sections. Strata's .strata reader is already model-independent; SGPK is that layout with a new magic and the
  identity section.
- **No forced repack in 1.4.** Every existing pack keeps loading through its adapter (`StrataSource`, `Ds4Source`,
  `Hy4Source`, `Mm3Source`, `QfnSource`, `GgufSource`). Repacking costs the user hours of disk I/O on 100+ GB models,
  and PERS-5's "a cache may be dropped" does not apply to weights. New packs from setup are SGPK. 1.5 decides retiring
  an adapter per family by measured load time and code removed.
- **GGUF-native families** (IK2, Ling, and any family whose experts are contiguous per expert in the GGUF) use
  `GgufSource` with a sidecar index (expert -> offset, built once by setup in seconds); they need no repack.
- The model identity hash used by saves (PERS-2) comes from `Manifest`, so every container agrees.
- Tests: each adapter has a golden manifest test on a small fixture pack (tools/test_*_pack*.py become C++ + Python
  parity tests); `open` sniffing is a property test over truncated and corrupt headers.

## 12. Error handling

**C++.**
- `Status` / `Expected<T>` with a closed `ErrorCode`: `ContextTooLong`, `Invalid`, `Cancelled`, `NonFinite`,
  `DeviceFault`, `Storage`, `Protocol`, `ConfigInvalid`, `Internal`. No exceptions cross module boundaries.
- A device fault is not handled locally. `DeviceFault` ends the process via one path that flushes clean saves and
  prints `fatal` (LIFE-15/16).
- Memory exhaustion inside a claim:
  - caused by a foreign process: a pause (MEM-9);
  - with no foreign cause: `Internal` (the planner or ledger is wrong), logged with the ledger table and the reconcile
    result. The conversation is paused, never failed.

**Restart policy (LIFE-16).** The server restarts a fatal engine after 2 s, then 10 s, then 30 s. After 3 faults in 10
minutes it stops, and `/health` and ERR-7 say `device_reset_needed` with the PCI reset from docs/OPERATIONS.md. The
cause is mangonel's PCIe-storm resets, which leave a card in "requires reset" (pcie-storm-reset).

**Python.** One `serve/errors.py` hierarchy; one table maps it to the ERR set (SPEC 7) and one envelope. It replaces
the two `EngineDied` classes (SRV:914, QE:329) and the per-site JSON shapes. `GpuBusy` (QE:413) becomes a wait reason.

## 13. Observability

**Events.** `obs::event("conv.transition", {{"conv", id}, {"from", s}, ...})` gives one human line plus the structured
record (JSON when `log_format=json`). Event names and fields live in `obs/events.toml` (OBS-2). A request id is on
every event of a request (OBS-5).

**Metrics.** The registry lives in the engine. It is shipped in `stat` frames each second and exposed by the server's
`/metrics`:
- memory: `saguaro_mem_bytes{dev,node,owner}`, `saguaro_conv_kv_bytes{conv}`, `saguaro_claim_bytes`,
  `saguaro_giveway_bytes_total{from,to}`, `saguaro_reconcile_gap_bytes{dev,source}`,
  `saguaro_overhead_bytes{dev,name}`, `saguaro_leak_suspect{owner}`, `saguaro_foreign_bytes{dev,proc}`;
- pauses and waits: `saguaro_pause_seconds_total{cause}`, `saguaro_paused_bytes{cause}`,
  `saguaro_admit_wait_seconds{rank}`, `saguaro_deadlock_break_total`, `saguaro_wait_vision_total`,
  `saguaro_return_after_give_total`;
- the step: `saguaro_step_seconds`, `saguaro_step_host_seconds`, `saguaro_grow_stall_total`,
  `saguaro_quiet_wait_seconds{set}`, `saguaro_draft_accept_ratio`;
- vision: `saguaro_vision_loan_bytes{proc}`, `saguaro_vision_overrun_total`;
- residency: `saguaro_expert_vram_hits_total{rank}`;
- state: `saguaro_overallocated`, `saguaro_overallocation_shortfall_bytes{where}`, `saguaro_pin_failed`.

Nothing new appears on the web UI (OBS-1).

## 14. Build, backends, Windows, SYCL

- **One CMake project.** `saguaro_rt_<backend>` libraries + `add_saguaro_engine(<family> SOURCES ...)`. QFN joins the
  top project (today ExternalProject twice, CMakeLists.txt:2811, 2845), and Qwen4 is a variant (A9 2.14).
- **Backend interface `gpu::Backend`.**
  - Device enumeration + `DeviceInfo` (for `classify`), streams/queues, events, graphs (optional capability).
  - Memory primitives for `mem::`: VMM where available, else pointer-table rows.
  - The kernel registry (4.1), and the collectives hook for `exec::Comm`.
  - Implementations: CUDA and HIP from one source (one hip_compat, `SAGUARO_USE_HIP`), and Metal.
  - QFN on Metal already compiles the SAME host sources, generate.cpp included, through `metal_compat`
    (engines/qfn/metal/CMakeLists.txt:7-9, 131; `cudaMalloc` -> `strata::gpu::malloc_device`,
    metal_compat/cuda_runtime.h:110). So `mem::` gets a Metal backend under that shim (17.1).
- **SYCL: designed for, not built (PLAT-8).**
  - Mapping: USM device allocations; Level Zero virtual memory (`sycl_ext_oneapi_virtual_mem`) for `mem::` VMM, else
    pointer-table rows; in-order queues as streams; the SYCL graph extension optional; oneMKL GEMM.
  - A family is offered on Intel only once its kernels are registered for SYCL. No family code changes are needed to
    add the backend.
  - `maya-ik2`'s SYCL target and its CPU-lane copy are deleted in P1. Setup keeps refusing `--backend intel` with a
    pointer to docs/INTEL_ARC.md.
- **Toolchains (PLAT-6).**
  - Setup's build step classifies the detected cards and picks CUDA 12.x when any card is sm_70 or older. It checks
    the installed toolkit first and names the one to install.
  - CI builds both: 12.x with `-arch` sm_60,61,70,75,80,86,89,90a,120 + compute_75 PTX; 13.x with sm_75..current +
    PTX; HIP gfx906, 90a, 1030, 1100, 1151, 1201; Metal apple7+.
- **Windows (PLAT-7, D-021).**
  - Today GitHub Actions compiles qfn, vision-qfn, glm, ds4 and mm3 with VS 2022 + CUDA 12.8 for sm_75 only
    (docs/WINDOWS.md:9-11), and generate.cpp needs clang-cl (WINDOWS.md:28-31).
  - Target: clang-cl compiles ALL engine C++; MSVC's cl is only nvcc's host compiler (`-ccbin cl.exe`) for `.cu` units;
    hipcc's clang compiles HIP. `.cu` host code therefore stays MSVC-clean, which it already is because CI builds it.
  - CI builds exactly what ships. Setup checks the "C++ Clang tools for Windows" VS component.
  - `platform/` gives each Linux-only call (O_DIRECT, NUMA, mlock, `/proc`) a Windows equivalent (unbuffered I/O,
    `GetNumaNode*`, `VirtualLock`, `GlobalMemoryStatusEx`) or an explicit not-on-Windows path, logged once.
  - Windows starts on pointer-table binding and approximate reconcile (5.1, 5.5).

### 14.1 Build correctness (BLD-1..5)

**The 12-15 failure.**
- There are 11 `*_qwen4.cu` wrappers, each `#define SAGUARO_KGEO_QWEN4 1` + `#include "<name>.cu"`
  (engines/qfn/src/prefill/kernels_qwen4.cu:1-3). They are listed at engines/qfn/CMakeLists.txt:690-731, 878, 1103,
  1113, 2429, 2706-2729 and 3085.
- The incremental build's depfile did not record the included `.cu`, so an edit to `<name>.cu` rebuilt the generic
  object and linked a stale Qwen4 object. 7aeacdff52 added OBJECT_DEPENDS for them.
- Even after that commit, incremental builds measured half speed and clean builds full speed (bench/clean-1215c; root
  cause still being pinned down).
- Today's build id is the git commit only (cmake/build_id.cmake via CMakeLists.txt:1073-1082).

**Why the round-3 stamp was wrong** (review B1). A hash of the current inputs, taken from the depfiles, gives a binary
with a stale object the SAME stamp as a clean one, and the depfile was the broken part. So the design separates two
questions:
1. **Which tree built this binary?** Answered by the tree stamp (BLD-2, 1.3.10, plans/q1/build-stamp-1310): a hash of
   every git-tracked file under the engine's source trees, plus the CMake files, compile options/defines and toolkit
   version. It is computed by `tools/stamp.py tree` without the build system, compiled in, printed on the load line,
   `/health` and `--handshake`, and written to `build/<engine>.stamp`.
2. **Is every object in it fresh?** Until BLD-5 lands, nothing proves it. So:
   - `--update` rebuilds the engine from a CLEAN build dir whenever the tree stamp differs from the installed
     engine's (BLD-3, D-029, D-037). The old dir is moved aside and deleted after success. Same stamp: no build.
   - The card harness takes numbers only from clean build dirs, and refuses a binary whose tree stamp differs from its
     tree (PERF-8, D-028). The harness's clean-build marker is a file the clean build writes (`build/<engine>.clean`
     with the stamp); any incremental build deletes it.

**Per-object freshness (BLD-5, P1 follow-up).**
- `CMAKE_<LANG>_COMPILER_LAUNCHER=tools/stamp_cc.py` wraps nvcc/hipcc/clang/cl. For each translation unit it runs the
  preprocessor (`-E`; for nvcc `-E` per target is too slow, so the host-side `-E` plus the `.cu`'s include closure from
  `-M`), hashes the output plus the flags, and writes the hash into the object as a `.saguaro_stamp` section (ELF/COFF)
  or a weak symbol `saguaro_tu_<n>`.
- At link time a small step gathers every object's hash into the binary's manifest section.
- `stamp.py verify <binary> <tree> <build-dir>` re-preprocesses each TU, compares object by object, and names the stale
  object.
- Test: build, then replace one object with an older build's object; verify must refuse and name it.
- Once BLD-5 passes, card numbers may come from incremental builds again (D-028's "until the full stamp" clause).

**Per-model instantiation without `#include` of a source (BLD-4).** One CMake function:
```cmake
saguaro_kernel_variants(TARGET saguaro_qfn_kernels
    SOURCES src/prefill/kernels.cu src/prefill/gdn_chunk.cu ...      # each compiled once per variant
    VARIANTS generic "" qwen4 "SAGUARO_KGEO_QWEN4=1")
```
- Per (source, variant) it adds an OBJECT library compiling the SAME source path with the variant's
  `COMPILE_DEFINITIONS` and a per-variant object name. No wrapper file exists, so the compiler's depfile is complete by
  construction.
- Later the geometry moves to template parameters with explicit instantiations, one `.cu` per family, done family by
  family where P4/P7 touch the kernels anyway.
- The same function serves the CPU-lane rows (src/kernels/cpu/iq2v_rows_z.cpp:5, iq3v_rows_z.cpp:5).
- `mmq_nvfp4_w4a4.cu:18`'s `#include "quantize.cu"` becomes a shared header + one object.
- Lint `tools/lint/no_include_source.py` fails an `#include` of `*.cu|*.cpp|*.cc|*.mm`. It has an expiring allowlist:
  the four test files of SPEC BLD-4, which expire at the P1 exit.

**Dependency tracking (BLD-1).**
- Ninja everywhere (setup already prefers it, SG:3398-3399, 3817-3818).
- Every generated file (wire codecs, settings, tuning tables, kernel registry) comes from
  `add_custom_command(OUTPUT ... DEPENDS <generator> <inputs>)`, never a configure-time `file(WRITE)`.
- `tests/build/touch_each_input`, nightly: touch each input class, rebuild, and assert that exactly the dependent
  objects rebuilt.

## 15. Testing architecture

| Layer | What | Runs |
|---|---|---|
| L0 pure policies | Planner (incl. NUMA/kind/TTM/Metal limits), admission/claims, deadlock break, StepPolicy, RankPolicy (aging, base-rank displacement, grace), park plan, cap rule, exec::choose, config resolve (no capability inheritance), Turbo gating, update check: property tests (C++: a small in-tree generator; Python: Hypothesis) | CI, every commit |
| L1 fake engine | `gpu::fake` (memory with capacity, NUMA nodes, TTM limit, fault injection, immediate streams) + `models/fake` (declares a ModelSpec, logits = hash(tokens)) -> the real sched/conv/mem/spec/serve code runs on CPU; binary `saguaro-fake` | CI |
| L2 wire + server | golden transcripts; server suites against `saguaro-fake` (no mocks of the engine protocol); P3's BPAUSE/BRESUME replay | CI |
| L3 numerics | kernel parity vs host reference per variant; model goldens: teacher-forced NLL/top-1 vs BF16 dumps (DET-2), KL vs base-vs-base floor (E1) | card hosts, batched |
| L4 card gates | G0-G4, GM, GS (15.1) | release gate, every host |
| perf micro | `tests/perf/step_overhead` (PERF-9) | CI |

L1 scenarios:
- the RCA case: a 164K conversation on a 24 GB fake P40 with an 8 GiB resident budget, restored from disk, then admitted
  beside a second one; it must be answered;
- two growing to exhaustion; the equal-rank break, forced and unforced;
- a paused resume with no duplicate token;
- the rank-8-vs-agents case;
- a dedicated host whose lock fails;
- game pressure (a fake foreign process grabbing VRAM) with continuous heartbeats;
- a model unloaded while a foreign process holds the card: the request waits;
- vision overrun and a >2x flag;
- update with an invalid config (all three branches).

Spec traceability:
- Tests are tagged `@rule("MEM-5")` (a Python decorator, or C++ `SAGUARO_RULE("MEM-5")`).
- `tools/spec/trace.py` builds rule -> tests. It fails CI on a DECIDED rule with neither tests nor a `pending: Pn` line
  (VER-1).
- `spec.lock` pins (rule, test, expected outcome); changing an outcome needs a DECISIONS.md entry (VER-3).

The ~45 source-text tests (files asserting on `read_text()` of sources, A9 2.8) are converted to behaviour tests before
any code moves (PLAN P1).

### 15.1 The card-test harness per gate (DESIGN-1.4 section 7 item 10)

One entry point, `tools/gate/run.py --gate <G> --host <h> --config <cfg> [--arms a,b]`, built from what exists:

| Gate | Built from (today) | What it adds |
|---|---|---|
| (all) | tools/card_tests/cardrun.py (575 lines: test copy with its own log, sessions, state, no api_key, port; refuses writes into the install) | the GS checks below run first; GPU claim line (/tmp/gpu-status); clock-lock check (PERF-6); result JSON with stamp, clean marker, host, config hash |
| GS | new (tools/stamp.py) | tree stamp == binary stamp; clean-build marker present; no unguaranteed engine (no /health `overallocated`/`pin_failed`), no Turbo, `ignore_machine_profile` |
| G0 | bench/maya-qfn eq-compare method | `.text/.rodata/.nv_fatbin` + kernel list equality as a script |
| G1 | tools/card_tests/p40_repeatability.py + report | a fixed greedy prompt set (short, 32K, 120K, picture), tokens identical |
| G2 | tools/card_tests/ds4_w4a8_kl.py, p100_kl.py, the bf16-kl-harness job | one KL runner over any family, base-vs-base floor computed in the same session |
| G3 | tools/maya_bench.py (1,537 lines; interleaved arms) + needle_bench.py | the PERF-3 row as the arm list (1/2/4, 8K/32K reads, TTFT under load, read beside, lone chat after a neighbour, resume, edits); 2 loads per arm; rotation |
| G4 | tools/card_tests/pause.py, save_restore.py, end_marker.py, elastic_start.py, layer_pause.sh, park_beside*.py, mortar_pressure.sh | one runner, each script a step with a rule tag |
| GM | tools/release_gate.py `MODEL_STEPS` (:183; `long-answer` :740, `load` :753, `restart-saves` :731) + lowmem_*.py | the VER-4 step per engine; the 1M restore from a per-release saved file |

tools/release_gate.py keeps the release flow (update, build log, soak, Windows steps :1082-1218) and calls
`tools/gate/run.py` for its card steps. P0 builds GS and GM; P1 folds G0-G4 under the one entry point (PLAN).

## 16. Server split (DESIGN-1.4 section 7 item 9)

`Service` (SRV:4131-8979, ~4,850 lines) and `make_handler` (SRV:9338-11193) split along these lines. The method names
are today's:

| Target module | Today's methods (SRV line) |
|---|---|
| serve/families/<x>.py (templates, tokens, tool parsing) | `_qwen4_ids` 4425, `render_ids` 4439, `chat_prompt` 7111, `tokenize` 7124, `detokenize` 7142, `count_tokens` 7150, `prepare` 6843, `_collapse` 7458, `_opens_thinking` 7453, `_closed_as_rendered` 7351 |
| serve/generate.py (one request's turn: loop guard, tool repair, think budget, retry) | `_answer` 7890, `run` 7858, `_sliced` 7509, `lowered_think_budget` 7869, `_resumed_sampling` 7319, loop-guard group 7382-7499, `_say_malformed`/`_say_repaired` 7173-7181 |
| serve/driver/ (EngineClient over wire 3; engine lifecycle) | `ensure_engine` 4541, `_engine_ready` 4580, `close_for_restart` 4531, `unload` 4741, idle unload 4773-4781, `_restart_*` 4847-4980, 5322-5329 |
| serve/queue.py (rank order, heartbeats) | `_turn` 7257, `_queue_wait` 7291, `_progress` 7226, `start_queue_watch` 5409, `set_conv_priority` 6350 (becomes the lowering-only rank) |
| serve/metrics.py | `metrics` 6530, `prometheus` 6689, `v1_status` 6771, `_gpu_map` 6649, read/write rate group 5451-5907, `_note_hb` 5693 |
| serve/conv_ui.py (UI conversation list only; identity moves to the engine) | `_conv_open` 5991, `_conv_session_*` 6026-6156, `_conv_idle` 6187, `_convs_list` 6260, `_engine_context` 6428, `clear_conversation_cache` 6401 |
| serve/admin.py (settings, models, ports, network) | `set_context` 4831, `set_port` 4945, `network_info`/`set_allow` 5005-5021, `models_info` 5101, `model_settings` 5131, `switch_model` 5186, `delete_model` 5208, pulls 5281-5316, `set_turbo`/`turbo_info` 5153-5165, `set_think_budget` 4917, `set_priority_idle` 5038, `report` 5349, telemetry 5387-5403 |
| serve/vision/ (tower process, picture prep) | `_vision_up` 4590 .. `start_vision_idle` 4723, `_vision_lends` 4584 |
| serve/http.py (routes, envelope, streaming, keep-alive) | `make_handler` 9338, `StreamJob` 8979, `Server` 11193, `BadBody` 9240 |
| serve/auth.py | FairLock 445 (replaced), `_note_priority_cap` 4401, the key checks inside `make_handler` |

`main()` (SRV:12611) and `LoadState` (SRV:11416) stay as the composition root. Each move is a move-only commit with the
serve suite green. `check_request` (4333) becomes the schema validator in http.py.

## 17. Engines covered

| Engine | Family | Port notes |
|---|---|---|
| QFN + Qwen4 (CUDA, HIP) | qfn | the reference; first onto ledger/claims/planner (P2-P4) |
| QFN + Qwen4 on Metal (the Mac) | qfn via metal_compat | follows QFN's P2-P4 automatically through the shared sources (17.1) |
| DeepSeek-V4.1-Flash + ERNIE-5.5 | ds4, ernie | section 18 mapping; ERNIE as its own family |
| GLM-5.3-Flash (CUDA/HIP) | glm | kernels merge first (A9 2.1, speed risk); section 19 for read beside |
| MiniMax-M3.1 | mm3 | TP into exec::Plan; saves under TP come from the store |
| Hy4-Flash | hy4 | CPU-lane copy (src/hy4/ds4) merged (A9 2.3) |
| Inkling-2 | ik2 | `kParMax = 8` (ik2_main.cu:8653) gone; SYCL target deleted |
| Ling-3.2 | ling | last |
| GLM on Metal (src/metal, `maya-metal`, SG:1444) and IK2 Metal (src/ik2/metal) | metal backend | 1.5 (P10) |

### 17.1 The Mac through 1.4 (exception list)

The Mac serves Qwen4 UD-Q4_K_XL on QFN's Metal build. That build compiles QFN's host sources UNCHANGED, generate.cpp
included, with `metal_compat` first on the include path (engines/qfn/metal/CMakeLists.txt:7-9, 131). So every P2-P4
change to QFN reaches the Mac in the same commit. The Mac is not frozen: it is gated with QFN at every phase.

Which 1.4 rules it gets:

| Rule | On the Mac in 1.4 | Why / gap |
|---|---|---|
| MEM-1/2 ledger, owners | yes (mem:: Metal backend under metal_compat's `malloc_device`) | - |
| MEM-3 reconcile | yes, `phys_footprint`, hard | - |
| CTX-1/3 claims, planner, never refuse | yes | capacity = Metal limit (5.2) |
| MEM-7 give-way, MEM-9 foreign pressure | yes | foreign = other processes' wired memory from `host_statistics64`; approximate, logged |
| MEM-11 dedicated | Metal heaps + wired-limit check only | no `mlock` path |
| 5.5 binding | pointer tables | no VMM on Metal |
| SCHED, LIFE, DRAFT, DET, PERS, wire 3 | yes | shared code |
| CUDA-graph-dependent tuning | n/a | Metal command buffers |

GLM and IK2 on Metal (separate sources: src/metal 24,419 lines with glm_metal*.cpp; src/ik2/metal) stay on their
1.3.x code through 1.4. They get only bug fixes, and none of the 1.4 memory rules until P10. Their release notes say
so (S-22).

## 18. DS4's elastic machinery on the broker and claims

DS4 grew its own version of every piece. Each maps to one runtime piece, and the speed effect each was shipped for is
kept by keeping its mechanism as an implementation behind the runtime contract.

| Today (DS4) | Code | What it does | Target |
|---|---|---|---|
| `DS4_ELASTIC_CONV` elastic pool | ds4_elastic.hpp:81-228 (`Pool::grow/release/lack/can`), ds4_model.cu:1992-2080 (on only where `el_layers_ok`; off under TP/mixed layers, silently) | each conversation's ckv/index keys a VA reservation backed as it grows | `mem::Ledger` VA + `Broker::grow` inside the claim; on for every split, TP group and quant (the claim spans the group's devices) |
| idle hold 120 s, then take, then LRU idle | ds4_main.cpp:2799-2809 (`el_hold_ms`, `SAGUARO_DS4_ELASTIC_HOLD_S`) | idle conversations give back first, then cards give expert slots, then any idle | MEM-7 table ranks 3/6 (split at `recent_s`) and 7; one order for all engines |
| `DS4_ELASTIC_TAKE` take-from-experts | ds4_elastic.hpp:306-320 (`tail_give`/`tail_take_back` unmap/remap the expert tail's granules), ds4_main.cpp:2383, 3936; `el_ram_reserve` ds4_model.cu:5896 | expert slots' tail granules move to the conversation pool; taken experts compute from RAM copies | `experts::Residency` as an Evictable (rank 7); `release` at the quiet point unmaps tail granules exactly as today; the residency marks those experts' home = host; `el_ram_reserve` becomes the planner's RAM-tier sizing |
| admission wait / refusal | ds4_main.cpp:3070-3072, 3140-3147 | wait or fail | claims (5.4); the "fails in its read" path is deleted (interim fix in 1.3.10, item E) |
| `DS4_BORROW` prompt buffers in the expert tails | ds4_model.cu:1561-1562, 6554-6558, 758 (`help_bytes`) | read-help buffers laid in the tails during a read | a loan (5.8): lender `scratch.read`, borrower `experts_vram`; reclaimed at read start |
| `DS4_LEND_SHADOW` pinned shadow | ds4_model.cu:756, 1565-1594, 5892 | the lent tail's experts restored from a pinned host copy after the read | the borrower's refill path from the RAM tier; when the tier lacks them, a planned host owner `experts_ram.shadow` (pinned at load as today, in `must(h, node)` only when borrow is on) |
| `DS4_FAT_LENT` | ds4_model.cu:7923-7927 | a lent expert's compute path during the read | model-side kernel choice keyed on `ResidencyView` home = host |
| `DS4_READER` background reader | ds4_main.cpp:2644-2654, 2748-2778, 3139, 3255 ("the pool's free granules only") | reads beside decode on its own thread | `ReadPipeline` reader; its growth goes through the Broker's queue (2.1); releases wait for the quiet points of 2.3 (decode: <= 1 step; experts: the reader's next layer boundary, ~0.6 s worst case estimated) |
| `DS4_NUMA_STAGE` pinned staging | AGENTS DS4 entry (18 GB live) | per-card pinned staging on its NUMA node | `HostArena` NUMA placement, owner `staging`, in `must(h, node)` |

Gate for the DS4 port:
- per-chat decode 1/2/4 and reads at the PERF-3 row (DS4 1214 + xs2);
- KL vs the base-vs-base floor;
- GM;
- decode during a 32K read.

## 19. GLM: prompt read beside decode under K/V streaming

**Already in code.** bl1/bl2 made a read beside decode possible with `--kv-streaming`:
- The read captures the bound sequence's host copy and residency maps into its `PrefillState::View` in
  `prefill_begin` (glm_prefill.cu:612, 1672-1679, 4613-4667).
- `seq_release` refuses a sequence a read holds.
- The gate is `prefill_beside_ok()` (glm_model.hpp:1343-1349) over the pure rule `beside_part_ok`
  (glm_beside_stream.hpp, default on, `kBesideStreamDefault = true`), used at src/program/generate.cpp:4320.

**What remains** is the design weakness behind it: the model keeps a bound sequence (`seq_bind` swaps `kv_` and the
maps, glm_model.hpp:1005-1040).

Target:
- `SeqView` carries `KvView` explicitly into every `prefill` and `decode` call. The model keeps no bound sequence.
- `prefill_begin`/`prefill_run`/`prefill_finish` become the runtime's ReadPipeline around one `Model::prefill`.
- "seq_release refuses a sequence a read holds" becomes the lifecycle rule: READING holds a claim and cannot be parked
  (LIFE-I1).
- `seq_grow`/`seq_can_grow`/`seq_reserve_all` (glm_model.hpp:1008-1040) become `Broker::grow` within the claim.
- `SAGUARO_GLM_BESIDE_STREAM` is deleted (only "on" remains). `SAGUARO_GLM_PREFILL_GAPS/_INTERLEAVE` (generate.cpp:4319)
  are classified in the names CSV.

Gate: a GLM read-beside A/B at 65K with streaming on, plus a 2-chat decode during the read; KL vs floor.

## 20. Remap-binding micro-benchmark (risk R3)

**Question.** Is remapping a conversation's physical chunks into a row's fixed VA window (5.5) cheap and safe enough
on each backend and OS? Rows are bound only at admission and resume (SCHED-3), so the bar is per admission, not per
step.

**Tool.** `tools/bench/vmm_remap_bench.cu`: standalone, CUDA and HIP from one source via hip_compat. It checks VMM
support and records the granularity. The same code is the engine's 10-iteration load-time self-test (5.5).

**Cards**, each in its own window (GPU claim file; production unloaded; mortar under its test protocol; Paul idle-only,
GPU 1):
- mangonel T4 CUDA0 and CUDA2 (both sockets), clocks locked 1590;
- Paul P40 (sm_61, CUDA 12.x);
- mortar RX 9070 XT (gfx1201) on Linux;
- **Windows**: one CUDA run (the 12-09 tester's machine or the CI Windows runner with a GPU) when available. Until then
  Windows uses pointer tables (PERF-7).

**What to time** (median and p99 of 200 repetitions after 20 warm-ups):
1. map + set access of N granules into a reserved window, N in {16, 64, 280, 1024, 4096}; then unmap of the same N.
2. The same while a 50 ms busy kernel runs on another stream over a different allocation: does map/unmap block until it
   ends, and how much does the busy kernel slow?
3. Graph correctness: a captured attention-like kernel reads the row window and writes a checksum. Remap the window to
   a second chunk set and replay: the checksum must match bitwise, 1,000 alternations, no graph update.
4. First touch: replay 1 vs replay 10 after a remap of 280 granules.
5. The pointer-table cost: the same kernel reading its base from a device table updated by a captured memcpy node;
   rows {1, 4, 8, 32}.
   5a. Items 1 and 3 again, while a decode-like loop runs continuously on two other streams (D-025). If those kernels'
   time exceeds 1.02x their solo median, or their timeline shows a gap > 1 ms, the backend FAILS.
6. On the T4: the QFN decode step with the pointer-table variant, or the per-kernel numbers from 5 times the attention
   kernels per step.

**Pass bar for remap**, all on a backend:
- (a) bind 280 granules <= 5 ms p99, unbind <= 5 ms p99 (per admission; an admission already spends >= 100 ms on any
  read of 1K+ tokens);
- (b) no blocking in item 2, and 5a passes;
- (c) 1,000/1,000 bitwise;
- (d) first replay <= 1.05x steady.

**Fallback bar:** the pointer table adds <= 0.5 % of a T4 decode step at 1 and 4 rows (~63 us). Wherever the pointer
table is chosen, P3 runs its own full-step A/B (toggled in one load, clock-locked, interleaved). Over 0.5 % on any card
goes back to Ken; the figure goes into the release notes.

**Output.** `REPORT-vmm-remap.md`: one table per card for items 1-5a, the verdict per backend and OS, raw CSVs. About
40 min of card time per host.

## 21. What is still open

- **Measured inputs pending:**
  - the agent-gap p90 (P0), which sets `recent_s`;
  - the remap verdict per backend (P2.5);
  - the stale-build root cause and the clean EP-branch measurement (bench/clean-1215c);
  - the quiet-point waits (P3).
- **Proposals awaiting Ken's signature:** the sign-off list in QUESTIONS-for-ken-r4.md. The ones that shape this
  document:
  - S-6: rows never rotate;
  - S-7: residency weighting built only on a measured gap;
  - S-14: the hot-path budget;
  - S-15: no capability inheritance;
  - S-16: profile validity by tuning ABI;
  - S-19: per-object freshness;
  - S-21: no forced repack;
  - S-22: GLM/IK2 Metal on 1.3.x code through 1.4.
- **Designed but not decided by measurement:** whether `exec::Comm` replaces each engine's NCCL/peer code (P9 G3 per
  engine).
