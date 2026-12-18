# DESIGN-p7-ds4 - the DS4 + ERNIE port onto the 1.4 runtime: the concrete unit plan (design only, no code)

Base: `saguaro/q1-p7-prep-ds4` at 0befbe9e0d (int-p5b). Read for this design: ref/ARCH-saguaro.md sections 17, 18
(and 1-3, 5-8, 10-11 for the target owners), ref/PLAN-migration.md P7 (the DS4 + ERNIE row and the per-engine exit
list), ref/SPEC-saguaro.md (the rules each unit must meet), src/ds4 as it is today (ds4_main.cpp 6,015 lines,
ds4_model.cu 29,816, ds4_elastic.hpp, ds4_slots.hpp, ds4_store.hpp, ds4_ep.hpp, ds4_borrow.hpp, ds4_reader_pin.hpp,
ds4_ernie_rx.{h,cu}, the ERNIE branches of ds4_model.cu/ds4_kernels.cu), docs/ERNIE55.md, docs/SETTINGS.md,
tuning/ds4.toml, config/settings.toml, runtime/mem + runtime/wire (what the runtime has today), serve/ (the P5
landings), tools/release_gate.py (the GM step), and the full SAGUARO_DS4_* inventory (416 names the runtime reads -
410 from the engine's own sources, every read shape, 3 through the kernel libraries it links, 3 through the serve
stack - plus HIP_VMM, a configure-time definition; scratch/ds4_switches_all.txt, 417 names).

State of the runtime in this tree (matters for every unit below):
- landed: `runtime/mem` (ledger, planner library, binding + self-test, reconcile, load overheads - P2/P2a),
  `runtime/wire` (schema-generated codec, handshake - P5), serve/engine_client.py + serve/legacy_driver.py (P5),
  ranks in serve (P5), tuning/*.toml with the DS4 class tree and policy rows (P6 item 2's deliverable, landed by the
  P6a wave's p6-tuning-tomls; nothing reads it yet - tuning/ds4.toml:10-12), config/settings.toml (P2a).
- NOT landed: claims + Broker + give-way table (P3), conversation-owned K/V + binding (P3 item 6), pre-grow +
  HostArena (P3 item 7), modes/loans (P3 items 8-10), QFN `main()` split into sched//conv//spec//sample/ units
  (P4), the kernel registry resolving the family tables (P6 item 3) + names.csv (item 5 - deliberately not merged,
  "its deletions wait for Ken") + the arch tables' rows (item 6), Turbo registry (P6 item 8), one sampler (P8),
  artifact::Source (P8), exec::choose/Comm (P9). spec.lock still carries `pending: P3/P5/P6` for the rules those
  items implement; CTX-4 (1M per engine) and DET-1 (exact math) are `pending: P7` (spec.lock:16,74) - this port
  owes them.

The P7 row this design executes (ref/PLAN-migration.md:277): "DS4 + ERNIE | L x3 | 24-35 | ARCH 18 mapping;
G2 + G3 at the DS4 1214 + xs2 row + GM + decode during a 32K read". The per-engine exit list (PLAN-migration.md:284-290)
applies to every unit: parity matrix row (A2 R1-R19) no cell worse; G2, G3, G4, GM, GS; Windows (clang-cl) build;
the engine's raw-allocation allowlist entry removed; per-model kernel copies on `saguaro_kernel_variants` or
templates; the Windows support level in docs. Deleted at the end of P7 (after the last engine): LegacyDriver,
SRV StrataEngine, GEN/STOP/WRAP/PAUSE, `include/maya`, every `SAGUARO_*_SLOT_DIR`.

The PERF-3 gate row the P7 row names (ref/SPEC-saguaro.md:231): mangonel 4xT4, DeepSeek-V4.1-Flash-1214 UD-IQ2_XXS +
xs2 drafter (DRAFT_VRAM 32): decode 20.8 / 13.0 / 8.2 per chat at 1/2/4 conversations; 8K read 299 tok/s (drafting
off); 32K read 470 at 35.2K (drafting off). Marked "re-measure on a clean stamped build" (PERF-8) - the manager owes
the clean-build baseline before the port's first A/B. A second DS4 row exists at SPEC:233 (mortar RX 9070 XT,
drafting off: 17.3 solo / 444 8K / 746 at 35.2K, also "re-measure clean"). ERNIE has no PERF-3 row of its own - it
rides the ds4 engine (an arch inside src/ds4), so the P7 row's gate set covers it; its parity reference is
docs/ERNIE55.md section 5 (tools/ds4/ref_ernie55.py: layer 0 to 1e-4 relative, median logits KL 0.008-0.012, every
path answers the code-word prompt at 16K and 128K) and its field numbers section 6 (RTX 5070 + RX 6700 helper:
decode 17.3-21.5, prompts 31.6-347 by context; the user-reported 2xP40 box: decode 11.5, prompts 76/63, a 94K read
at 56.7).

Units are "release-sized" in the calibration sense (ref/PLAN-migration.md:50-54: M = 3-5.5 h, L = 8-9 h, from
finished-job actuals); each ends at a mergeable, gated state. The prep plan (PLAN-p7-prep-ds4.md:8) allows 3-4
units for DS4 and 1-2 for ERNIE; this design splits 4 + 2, which sums above the migration row's 24-35 h - flagged
as open question Q1 in the report, a PLAN-UPDATE candidate.

---

## 1. Every DS4 runtime-relevant piece today -> its 1.4 runtime owner

Owners named per the plan: ledger (`mem::Ledger`), claims, planner (`mem::Planner`), conv-owned K/V (ARCH 5.5),
exec plan (`exec::Plan`, ARCH 6), plus the runtime pieces ARCH 18 names for each row (Broker, Residency,
ReadPipeline, Store, loans). Line numbers are this tree's.

| # | Piece today | Code (file:line) | What it does | 1.4 owner |
|---|---|---|---|---|
| 1 | All device/host allocations: weights, expert slots, copy tier, staging, window buffers, graph pools | raw sites in ds4_model.cu (48 `cudaMalloc`/`cudaHostAlloc` call lines - 31 + 17 - and 184 `dalloc`/`halloc` wrapper call lines - 150 + 34; whole-KV fallback dalloc ds4_model.cu:5439-5443), ds4_kernels.cu (1); VMM through driver entry points ds4_elastic.hpp:29-79 (CUDA) and hipMem* ds4_elastic.hpp:343-519 (HIP, `SAGUARO_DS4_HIP_VMM` probed at configure CMakeLists.txt:1059-1099) | every allocation the engine makes, untagged | **ledger** (MEM-1/2, ARCH 5.1): owner-tagged blocks + VA reservations; the `mem` backend owns the VMM calls; src/ds4 leaves the raw-alloc allowlist at this engine's exit (MEM-1; P7 exit list). The HIP/CUDA VMM shapes (hy4's G12/G15/G16 rules, ds4_elastic.hpp:343-365) feed mem/'s backend, not a second implementation |
| 2 | Elastic conversation pool: each conversation's compressed-KV + index-key rows are a VA reservation of the whole context, backed granule at a time from a load-made pool, grown with the cards' expert-tail gives | Pool: ds4_elastic.hpp:81-342 (add:121, fill:133, grow:160, release:193, audit:237, Tail:260-323); HIP port ds4_elastic.hpp:521-786; on/off + layer eligibility ds4_model.cu:2001-2085 (el_env:2001, el_layers_ok:2031, el_open:2053); per-conversation buffers ds4_model.cu:5431-5437 (conv 0), 11259-11263 (multi); pool sizing el_fill ds4_model.cu:12100-12145 (budget `SAGUARO_DS4_ELASTIC_BUDGET_MB`, 256 MB/card default, :11340-11342); OFF under TP/mixed layers, silently (el_layers_ok:2031-2050; ARCH 6:715-717) | conversation K/V that costs what it writes, not what `--max-context` says (docs/ERNIE55.md section 4; CTX-4's 1M) | **ledger** VA reserve + **Broker**::grow inside the **claim**; conv-owned K/V with `kv/conv` ledger tags (ARCH 18 row 1; 5.4/5.5). On for every split, TP group and quant - the **claim** spans the group's devices (ARCH 6:715-717); binding (remap vs pointer table) chosen per device at load by the probe (5.5; P2.5 verdict) |
| 3 | K/V growth guard: back a conversation before its read (+128 verify window; 8,192-position slack when the pool has it) | el_cover/seq_reserve/seq_can_back ds4_model.cu:12216-12262 (kElStep:12222); el_room solo ds4_main.cpp:2377-2392, multi ds4_main.cpp:2811-2850; per-round backing in round_turn ds4_main.cpp:3222-3300 | growth never waits mid-step today only because the take runs at quiet points between requests | **claims** (MEM-6: `min(max_context, prompt + min(max_new, answer_reserve))`, grown in `answer_reserve` steps - compiled 32,768 cells, tuning/ds4.toml:27-28) + **mem** pre-grow off the step (ARCH 2.2; P3 item 7). Growth inside a claim always succeeds; backing is grown ahead by `mem` |
| 4 | Admission wait / refusal / give-way that ends an answer | wait-and-requeue ds4_main.cpp:3055-3061 ("the elastic pool holds too little until a running request ends"); solo refusal ds4_main.cpp:2415-2420 (ERR + DONE cancel - the one refusal left after the 1.3.10 interim fix, D-036); newest-answer-ends ("length") ds4_main.cpp:3260-3300; admit_waiting ds4_main.cpp:3120-3131 | a request waits or fails when the pool is short | **claims** (5.4): never refuse, never truncated (CTX-1/2); the wait becomes a counted heartbeat (SCHED-11); the end-an-answer give-way becomes a pause via the park path (LIFE-8; SCHED-9). "Fails in its read" is deleted (ARCH 18 row 4; the 1.3.10 item E interim holds GM until then) |
| 5 | Idle hold 120 s, then take, then LRU idle; surplus granules given back with 128 MB hysteresis | el_hold_ms ds4_main.cpp:2790-2793 (`SAGUARO_DS4_ELASTIC_HOLD_S`), el_release:2794-2800, el_idle_victim:2802-2809; el_give_back_surplus ds4_model.cu:12071-12094 (`DS4_ELASTIC_HYST_MB` 128); callers ds4_main.cpp:2588, 2861, 3920-3934 | idle conversations give back first, then expert slots, then any idle | **Broker** over the compiled **MEM-7** table: ranks 3/6 split at `recent_s` (one compiled value, D-027; tuning/ds4.toml:29-30 already carries recent_s = 120.0, DS4's hold folded in), rank 7 expert VRAM cache; give-back = `Broker::settle`/`regrow` at quiet points (5.3; ARCH 18 row 2). One order for all engines |
| 6 | Expert-tail take (`DS4_ELASTIC_TAKE`): the pool's grow shortfall moves the expert tail's tail granules to the conversation pool; taken experts compute from RAM copies or the file, never refused | el_take_solo ds4_model.cu:11645-11766, el_take_group:11787-11808, el_take:11810-11814, el_take_for:12058-12068, el_take_refusal:11385-11400, el_ram_reserve:11548-11564, el_ram_ready:11566-11614, el_to_ram:11616-11644, el_deep_take (RCA item E); granule unmap/remap ds4_elastic.hpp:306-323 (tail_give/tail_take_back); TP groups give one granule index at once (bl20, el_group_even ds4_model.cu:2011-2029, ds4_elastic_group.hpp) | expert slots fund K/V growth; the mechanism is the elastic feature's speed backbone | **experts::Residency** as an **Evictable** (rank 7): `release` at the quiet point unmaps tail granules exactly as today (ARCH 2.3: decode <= 1 step; readers at their next layer boundary, ~0.6 s worst case for DS4); residency marks taken experts' home = host; **planner** sizes the RAM tier (el_ram_reserve becomes planner RAM-tier sizing under `guar(h,node)`, 5.2; ARCH 18 row 3) |
| 7 | Borrow (`DS4_BORROW`): the prompt path's buffers laid in the expert tails during a read | Dev::tail/tail_bytes/tail_step/help_bytes ds4_model.cu:750-758; borrow_on decision alloc_chunks ds4_model.cu:6552-6558 (one-GPU default); Chunk::borrow/tp_lend/x3_lend ds4_model.cu:795-800; read-help tail ds4_model.cu:1560-1563; EXL3_LEND/TP_BORROW variants | a read gets VRAM the experts hold between prompts | a **loan** (MEM-12, 5.8): lender `scratch.read`, borrower `experts_vram`, reclaimed at the read's start (ARCH 18 row 5). The TP-group and EXL3-lender shapes become the loan's lender set under the **exec plan**'s groups |
| 8 | Lend shadow (`DS4_LEND_SHADOW`): each lending device's whole tail pinned at load; the lent experts restored from it after the read | Dev::shadow ds4_model.cu:756; lend_shadow_pin ds4_model.cu:1566-1592 (pins in parallel, NUMA-aware via ns_alloc:1574); shadow_cut:757; hand-back path lend_src ds4_model.cu:1048, 4159 | a read that borrows hands the bytes back without re-reading files | the borrower's **refill path from the RAM tier**; when the tier lacks them, a planned host owner `experts_ram.shadow` (pinned at load as today, in `must(h, node)` only when borrow is on) (ARCH 18 row 6; 5.2 must(h,node) already names "host shadows on that node (DS4 NUMA staging)") |
| 9 | Fat lent (`DS4_FAT_LENT`): a lent expert's compute path during the read takes the VRAM path | ds4_model.cu:7922-7935 | lending does not change the read's sums' kind | model-side kernel choice keyed on `ResidencyView` home = host (ARCH 18 row 7) - a **capability**-driven kernel pick (CFG-5), no switch |
| 10 | Background reader (`DS4_READER`): a prompt >= READER_MIN read on its own thread in pieces beside decode, through a gate; decode's growth restricted to the pool's free granules while it runs | reader thread ds4_main.cpp:3710-3810 (bg_th), Gate ds4_main.cpp:2645-2690, bg_min/bg_piece:2738-2740, free-granules-only guard ds4_main.cpp:3238-3290 (el_wait), admit between pieces:3120-3122; model side: rd_live/rst/rattn_scr/rtap ds4_model.cu:767-771, rd_setup:6161, reader_env:2792-2796, READER_PIN ds4_reader_pin.hpp (readers pinned on the GPU's node, on by default, ds4_model.cu:5954-5955) | reads beside decode on their own streams (SCHED-12) | the **ReadPipeline** reader (`reader[r]`, ARCH 2.1:167): its own ReadCtx/streams/BLAS handle; growth requests through the **Broker** queue (2.1); releases wait for the quiet points of 2.3; piece/round/share policy becomes StepPolicy/ReadPipeline **tuning rows** (SCHED-6 read slices); LIFE-5 yield at chunk/layer boundary replaces the hand-rolled gate |
| 11 | Read/step interleave knobs | read_piece/read_rounds/read_share ds4_main.cpp:2705-2733 (READ_PIECE, READ_ROUNDS, READ_SHARE, READ_PIECE_TOKENS, READ_ORDER); two-group pipelined rounds PIPE/PIPE_MIN ds4_main.cpp:3134-3210 | how a read interleaves with running answers; two groups in flight | **StepPolicy**::decide -> StepShape (SCHED-1: one decision per step; SCHED-6 shares): tuning rows; the pipe becomes the runtime's step structure, not an engine thread's |
| 12 | Expert residency, prefetch, copy tier, RAM store, Engram cache | place_experts + xp_alloc rings ds4_model.cu:5880-5882 (DS4_PREFETCH), pf_recent:5883-5889 (DS4_PREFETCH_RECENT), copy tier + cs_loop:5897-5905 (DS4_COPY_* 18 names), RAM expert store ds4_store.hpp:1-25 (--ssd-cache; slot store, lru/lfu, O_DIRECT), ENGRAM_* (5), LAYER_CACHE_MB, heat profile prof/prof_load ds4_model.cu:2092-2095 + save_profile ds4_main.cpp:3933 | which experts sit in VRAM/RAM, what is fetched ahead, what gives way | **experts::Residency** (homes, slots, heat; `residency` thread ARCH 2.1:168) with **Evictables** ranks 5 (expert RAM tier) / 7 (expert VRAM cache) (P3 item 3); per-rank counters (SCHED-7, P5 - serve/expert_counters.py landed); the store becomes the planner-sized RAM tier; heat/prefetch knobs are Residency **tuning rows**; the saved profile becomes the machine-profile/tuning row (P6 item 4), not an engine file |
| 13 | Expert-parallel pairs, TP, peer all-reduce | ds4_ep.hpp; ep_reserve/ep_select ds4_model.cu:5890-5892 (DS4_EP, pairs 0<->1 / 2<->3); TP: tp_group_even_split (ds4_elastic_group.hpp), TP_SHARES/TP_UNEVEN_HEADS/TP_GGUF_UNEVEN; peer calibrate ds4_peer_calibrate.cu; AR_* (13) + HIP_PEER_AR/PEER_VMM | the box's parallel shapes, each with its own device logic today | **exec plan** (`exec::Plan` + `exec::Comm`, ARCH 6; P9): `choose` encodes the measured placements (TP/EP within a socket pair, stages across); DS4's pairs are a LinkMatrix fact, not env; the **claim** spans the group's devices. Until P9's per-engine G3, the shapes stay ModelSpec/Topology facts - the engine's NCCL/peer code is replaced only where its G3 is at least today's (ARCH 6:719-720) |
| 14 | Helper GPU: a second card (often another maker) computes routed experts; ERNIE_RX loads a HIP-built dlopen library for it | helper_select ds4_model.cu:5894, DS4_HELPER_* (6; helper_shared:2113, draft placement 8704-8760); ernie_rx_setup ds4_model.cu:27396-27510 + ds4_ernie_rx.h:16-48 (ernx_api table; built with the helper's own runtime, tools/ds4/build_ernie_rx.sh:1-20) | experts computed on a device the main runtime does not drive | NO ARCH 18 row covers it - nearest owner is `exec::Plan`'s `ExpertHome` (dev | peer(dev) | host | file, ARCH 6:695) as a declared helper lane, with its allocations under the **ledger** through the helper's backend. Open question Q2: P7 unit E2 below, or deferred to P9. The dlopen ABI boundary must not become a second allocation path (MEM-1) |
| 15 | Drafter: DSpark mtp blocks (xs2 = 2-bit routed experts, 4.3 GB, docs/SETTINGS.md:1142), prompt-lookup (suffix), markov bias | dspark config ds4_model.cu:614-617; draft_vram:1503 (DS4_DRAFT_VRAM; the 1214 gate row runs it at 32); DRAFT_DEV/DRAFT_GPU placement:8704-8760; drafter layers skipped by the take (el_layers_ok:2035, `l.mtp`); markov ds4_markov_q8.hpp + mk_share:740-745; verify windows:1682; SPEC_Q/SPEC_WASTE window policy | drafts + verify beside decode (DRAFT-1/2) | `spec::Drafter` via `Model::drafter()` (ARCH 3:305; DRAFT-2: one controller, width from StepPolicy + rank share SCHED-6); drafter state is a declared **StatePart** (DRAFT-3: claimed, parked, saved, restored with the conversation); its VRAM experts ride **Residency**; placement knobs are tuning rows / **exec plan** facts |
| 16 | Saves / slot dir: conversation state set aside as slot-*.bin + .meta, RAM copies, LRU, folder cap, shared-start prefix cache | SAGUARO_DS4_SLOT_DIR ds4_main.cpp:1646-1648 (default `<pack>/slots`); slot table + ram/writing/disk states ds4_slots.hpp:1-30 (BgWriter, include/maya/program/bg_writer.hpp); slot_save/slot_load + meta; prefix cache ds4_main.cpp:1600-1645; cap Folder (session_cap), slot_days/keep/gb | conversations survive restart; the first turn of a returning chat re-reads less | **conv::Store** (ARCH 10: SessionDir + park policy + cap rule; "replaces seven save implementations and four `SAGUARO_*_SLOT_DIR` env names - ds4_main.cpp:1647" ARCH 10:841): PERS-1/2/3, versioned header (PERS-2), cross-model LRU under `var/<model>/sessions`, exit flush (LIFE-15/PERS-4). The prefix cache becomes PrefixIndex/continuation identity (LIFE-I5, P5 landed) + the store's tiers; saves run off the scheduler thread (PERS-1) |
| 17 | NUMA staging (`DS4_NUMA_STAGE`): each card's pinned hand-off/staging buffers on its own NUMA node (mbind + first touch + register; ~18 GB live on the production config per ARCH 5.7:656-657); reader pin; lane pin | numa_stage() ds4_model.cu:3315-3321, ns_alloc/ns_node:3326-3345, per-device node map:6198-6200; READER_PIN:5954-5955; NUMA_BALANCE (set_mempolicy policy, container-gated) | DMA does not cross QPI | **HostArena** NUMA placement, owner `staging`, in `must(h, node)` (ARCH 18 row 10; 5.6; CTX-3a per-node capacity - the planner checks it); placement is the runtime's, not an engine env (5.7:656-657 names DS4's staging as the partial version) |
| 18 | Vision tower room: the prompt path's buffers double as the tower's room between encodes; tower lending | Chunk::room ds4_model.cu:795-800 (take_vis_room), DS4_VISION_LEND/ROOM/RESIDENT, ds4_vision.cu | pictures encoded without their own VRAM reservation | the **vision loan** (5.8; MEM-5 exception; D-031): the **planner** counts the tower's peak at max input in `must(d)`; broker takes rank-7 bytes at an encode; not reclaimable during it (ARCH 18's sibling row; P3 item 10) |
| 19 | Serve loop / wire: GEN/GENI/STOP/PAUSE/QUIT line protocol, solo (`while (!multi)`) and multi loops, watchdog, beats | solo ds4_main.cpp:2391-2589, multi on_line ds4_main.cpp:3950-3980, evt engine ds4_evt.hpp; driven by serve/qfn_engine.py (legacy) | the engine's whole request handling | **wire 3** + EngineClient (P5 landed: runtime/wire, serve/engine_client.py; the LegacyDriver seam carries DS4 until this unit); the solo loop goes with SCHED-1 (no solo-mode path - one shared step, ARCH 7); ranks/displacement/heartbeats are the runtime's (P5 landed server-side; engine side with the port) |
| 20 | Turbo per request (turbo_drop/turbo_skip GEN keys) | sq_turbo ds4_model.cu:2085-2090, set_turbo at admission (ds4_main.cpp:3070-3073 area) | per-request lossy bars | the **Turbo registry** (DET-6, D-034; P6 item 8): `turbo::enabled(feature, request)`, config `turbo: {available, level}`, mode-tagged caches; the request keys move under it - no engine env |
| 21 | Watchdog, profile save, timing/trace knobs | WATCHDOG_S, save_profile, beat()/Monitor counters ds4_main.cpp:2766-2772, BatchStallPhase stall_watch ds4_main.cpp:2813-2816, TIMER_MS/ROUND_LOG/RUN_TRACE | engine self-monitoring | **OBS-2/3**: structured events (obs/events.toml), `/metrics` (step host seconds, quiet waits, give-way bytes); the profile family joins the machine-profile/tuning path (P6 item 4); the watchdog's job (a hung engine is restarted) is LIFE-16's |

---

## 2. The units (dependency order; each release-sized; each with its gate and what it deletes)

Gates per unit use the P7 row's set: **G2** (KL <= 1.5x base-vs-base floor - DS4 is E1 placement-variant, SPEC:151),
**G3** (PERF-3 row: DS4 1214 + xs2 - decode 1/2/4 per chat, 8K/32K reads, TTFT under load; clock-locked,
interleaved, 2 loads per arm; ERNIE rides the same row - it has no PERF-3 row of its own, its references being
ERNIE55.md section 6's field numbers), **GM** (VER-4: 200K + max_context + restores + two
long + impossible config + the per-release 1M saved file; DS4 included from P0), **decode during a 32K read**
(ARCH 18:1145-1149), plus **GS** (stamp/clean) everywhere and **G4** where behaviour moves. Entry condition for
the whole row: P3 (claims/Broker/conv-KV/loans/Evictables), P4 (the runtime units), P6 (kernel registry + arch rows
+ names.csv, Turbo) landed -
the critical path (PLAN-migration.md:342) puts P7 after them; unit U2 cannot start before P3's libraries exist.

### DS4-U1 (L, 8-9 h) - ledger, planner, NUMA staging: every allocation owned, the plan decides the sizes

What: route every DS4 allocation through `mem::Ledger` with owner tags (weights, expert slots, copy tier, staging,
reader buffers, vision room, graph pools); named overheads at load (MEM-3: driver delta, cuBLAS/hipBLASLt workspace,
graph pools, NCCL for EP/TP); `--describe`/`--plan` for the DS4 ModelSpec (must(d) incl. vision peak D-031,
must(h,node) incl. NUMA staging + lend shadow, guar at the production configs); the planner sizes the elastic pool
and the expert RAM tier (replaces ELASTIC_BUDGET_MB/RAM_TIER sizing); DS4_NUMA_STAGE's staging becomes the HostArena
`staging` owner in `must(h, node)` (piece 17); the VMM call shapes (ds4_elastic.hpp's driver-entry and hipMem forms)
move into mem/'s backend. Pure moves where possible (P4's rule: moves separate from changes).
Gate: GS + GM (DS4 row, incl. the 1M step - CTX-4 pending P7) + G2 short KL + G3 (decode 1/2/4 + 8K/32K reads at
the 1214+xs2 row; nothing slower beyond noise) on mangonel 4xT4; mortar 9070 build + GM.
Deletes: the src/ds4 raw-alloc allowlist entry (MEM-1, at this unit's exit); `SAGUARO_DS4_NUMA_STAGE`,
`SAGUARO_DS4_NUMA_BALANCE`, `SAGUARO_DS4_ELASTIC_BUDGET_MB`, `SAGUARO_DS4_RAM_TIER`, `SAGUARO_DS4_APU_DEDICATED_GB`,
`SAGUARO_DS4_COMMIT_CAP_GB`, `SAGUARO_DS4_HOST_FREE`, `SAGUARO_DS4_REQUIRE_ALL_RAM` (the plan/planner replaces
them); the load-time free-RAM probes.

### DS4-U2 (L, 8-9 h) - conv-owned K/V: claims, Broker growth, the give-way order; the refusal paths gone

What: the elastic pool's granule machinery becomes ledger VA reservations + `Broker::grow` inside the claim
(piece 2); conversation state chunks carry `kv/conv` tags; rows bound at admission/resume per the P2.5 verdict
(remap or pointer table; the load-time probe + self-test, 5.5); admission gives claims (answer_reserve 32,768 from
tuning/ds4.toml:27) and never refuses (piece 4): the wait path becomes heartbeats (SCHED-11), the solo refusal and
the end-an-answer give-way become pauses via the park path (LIFE-8); the 120 s hold + LRU victim order become MEM-7
ranks 3/6 at `recent_s` (piece 5); surplus give-back becomes `Broker::settle`/`regrow`; the reader's growth goes
through the Broker queue (piece 10's guard at ds4_main.cpp:3238-3290 is the shape the Broker replaces).
Gate: GS + G2 + G3 incl. **decode during a 32K read** + GM (the 1M step is the elastic feature's own claim -
CTX-4). L1 tests on the fakes: two growing conversations to exhaustion (equal-rank break), parked resume with no
duplicate token, no refusal path (the P3 set, re-run on DS4's shapes).
Deletes: `ds4_elastic.hpp` (both backends - mem/ owns VMM), `SAGUARO_DS4_ELASTIC_CONV/_CONV_MB/_CONV_TOKENS/
_HOLD_S/_TAKE` (the take moves to U3's Residency work; its env goes with it), `SAGUARO_DS4_ELASTIC_KEEP`,
`SAGUARO_DS4_CHECK_ELASTIC` (the audit becomes the ledger's reconcile), the refusal texts (ds4_main.cpp:2415-2420,
3055-3061), `el_room`/`el_idle_victim`/`el_release`/`el_give_back_surplus`, `SAGUARO_DS4_DBG_TAKE_*`/`DBG_GIVEWAY_AT`
(debug knobs die with the code), `SAGUARO_DS4_SLOT_ID_ENGINE` (identity is the store's, LIFE-I5).

### DS4-U3 (L, 8-9 h) - expert tails onto Residency + loans: take, borrow, lend-shadow, fat-lent

What: el_take_solo/group/for + el_ram_* (piece 6) become `experts::Residency` as an Evictable (rank 7): release at
the quiet points (2.3 - the reader's ~0.6 s worst-case wait is measured there, `saguaro_quiet_wait_seconds`),
taken experts' home = host, compute from the RAM tier or the file exactly as today (never refused - RULE);
el_ram_reserve becomes planner RAM-tier sizing; borrow/lend-shadow/fat-lent (pieces 7-9) become the MEM-12 loan
(lender `scratch.read`, borrower `experts_vram`, reclaimed at read start) + the `experts_ram.shadow` host owner in
`must(h, node)` + the ResidencyView-keyed kernel choice; the read-help buffers' sizing joins the planner's
`must(d)` scratch.read; EXL3/TP lender shapes follow the loan's lender set under the plan's groups.
Gate: GS + G2 + G3 (the take/borrow interplay during a 32K read beside decode is the risk case; lone chat after a
neighbour) + GM + G4 (a give-way mid-read hands back correctly).
Deletes: `ds4_borrow.hpp`, the tail/borrow/lend-shadow machinery in model+main, `SAGUARO_DS4_BORROW`,
`SAGUARO_DS4_LEND_SHADOW`, `SAGUARO_DS4_FAT_LENT`, `SAGUARO_DS4_EXL3_LEND`, `SAGUARO_DS4_TP_BORROW`,
`SAGUARO_DS4_PROMPT_KEEP_LEND`, `SAGUARO_DS4_CHECK_LEND`, `SAGUARO_DS4_CHECK_SWAPS`, `SAGUARO_DS4_FAT_PIECE/
FAT_RING/FAT_ROWS` (the fat path's knobs become ResidencyView kernel picks), the copy-swap knobs
(`SAGUARO_DS4_COPY_SWAP*` - the copy tier's policy is Residency's).

### DS4-U4 (M-L, 5.5-9 h) - reader, drafter, store, wire: the engine becomes a runtime citizen

What: the bg reader thread + gate (piece 10) become the ReadPipeline `reader[r]` (its ReadCtx, streams, BLAS
handle; LIFE-5 yields; the interleave knobs - pieces 10/11 - become tuning rows); the DSpark/suffix/markov drafter
(piece 15) registers through `Model::drafter()` with its state a declared StatePart (DRAFT-3) and its VRAM experts
under Residency; the slot machinery (piece 16) becomes `conv::Store` (SessionDir shape: writer/preload threads,
park policy, cap, versioned header, cross-model LRU; the prefix cache folds into PrefixIndex/LIFE-I5); the engine
speaks wire 3 (the schema landed in P5) with the LegacyDriver seam retired for this engine; the solo loop
(`while (!multi)`, ds4_main.cpp:2391-2589) is deleted with SCHED-1 (one shared step; the lone-chat speed is
SCHED-2's, gated); watchdog/trace knobs go to OBS-2/3 events (piece 21); Turbo moves under the registry (piece 20,
if P6's registry is in - it is, by the critical path).
Gate: GS + G2 + G3 (incl. lone chat at solo speed from every origin - the solo-loop removal; TTFT under load) +
GM + G4 (save -> restart -> restore, ranks, 1M smoke, exit within budget) + wire replay/retransmission tests on the
fakes.
Deletes: the solo loop, the slot table + BgWriter wiring + `SAGUARO_DS4_SLOT_DIR/_KEEP/_DAYS/_GB/_BG/_CAP/_MIN/
_SLOT_RAM_GB` (ARCH 10:841 names this file:line), `SAGUARO_DS4_DISK_SKIP_*` (6 - the store's restore policy),
`SAGUARO_DS4_PREFIX_GB/_KEEP/_MIN` (PrefixIndex), `SAGUARO_DS4_RESTORE_TAIL/_AUTO/_KEEP_EARLY`,
`SAGUARO_DS4_READERS` (the store's preload pool), `SAGUARO_DS4_READER/_READER_MIN/_READER_PIECE_TOKENS/
_READ_HELP*` (ReadPipeline + tuning rows), `SAGUARO_DS4_WATCHDOG_S`, `SAGUARO_DS4_TIMER_MS`, `SAGUARO_DS4_SELF_ANSWER`,
`SAGUARO_DS4_SERVE_DUMP`, the GEN/STOP/PAUSE handling for this engine (the shared deletion of the line protocol
lands at P7's end with the last engine).

### ERNIE-E1 (M, 3.5-5.5 h) - ERNIE as its own family (A9 2.15)

What: `models/ds4/ernie/` sharing DS4's layers instead of the `ernie` branches (ARCH 3:324-326): the Geo::ernie
model branches (ds4_model.cu:507, 575-665 incl. kErnieSel:665, the e_* window rows:775-785), the ERNIE kernel
section (ds4_kernels.cu:6313-6844), the arch detection (`ernie55`, ds4_model.cu:507/621), pack_ernie55.py + the
serve side (serve/ernie55_encoding.py, docs/ERNIE55.md); the family registers via `register_family` with its
ModelSpec (state parts declared; `--tp` > 1 stays refused - today's preflight fact becomes a plan/validity check,
ARCH 3's describe/plan); ERNIE_CHUNKS/ERNIE_HEAD_Q8 become family tuning rows (the Q8 head is a DET-1-class
documented trade, kept as a row); one request at a time today becomes the runtime's admission (it is simply G=1's
shared step). No memory-mechanism change - E1 is a code move + registration; it can start after U1 and overlap
U2/U3.
Gate: GS + G2 (ERNIE is E1 class; its parity reference is ref_ernie55.py's check - layer 0 to 1e-4 relative, median
logits KL 0.008-0.012, docs/ERNIE55.md section 5) + G3 at the row's gate set (the P7 row names the DS4 1214 + xs2
row; ERNIE rides the same engine - no separate PERF-3 row exists), with ERNIE55.md section 6's field numbers as
references (RTX 5070 + RX 6700 helper decode 17.3-21.5; the 2xP40 box decode 11.5, the 94K read at 56.7),
clock-locked and clean-stamped like every G3 + GM (the 128K-on-12GB case is ERNIE's own: ERNIE_HEAD_Q8) + G4.
Deletes: the `ernie` branches from the shared DS4 layers (the family files carry them), `SAGUARO_DS4_ERNIE_CHUNKS`,
`SAGUARO_DS4_ERNIE_HEAD_Q8`, `SAGUARO_DS4_ERNIE_SYNC` (family rows / debug deletion).

### ERNIE-E2 (M, 3.5-5.5 h) - the ERNIE_RX helper GPU onto the plan (or deferred to P9 - open question Q2)

What: the helper GPU (ds4_ernie_rx.{h,cu}, build_ernie_rx.sh, ernie_rx_setup ds4_model.cu:27396-27510,
DS4_HELPER_* family) becomes a declared helper lane in the model spec with its experts as `ExpertHome` entries
(ARCH 6:695: dev | peer(dev) | host | file) and its allocations under the ledger through the helper's backend - the
dlopen ABI (ernx_api) stays as the lane's driver interface, but no allocation bypasses MEM-1; the budget
(ERNIE_RX_MIB, 9216 default) becomes planner sizing. If `exec::choose` (P9) has not landed by E2's turn, the lane
stays a ModelSpec fact and E2 ships the ledger routing only - the dlopen mechanism is kept behind the Residency
interface (ARCH 6:719-720's rule: switched only where G3 is at least today's).
Gate: GS + G3 (the helper path's decode: the RX 6700 helper case - 20.4-21.5 vs 17.3-20.4 alone - and the 2xP40
split's 11.5 decode / 56.7 94K-read references, both clock-locked and clean-stamped) + GM; the helper library builds
in CI (HIP, as today).
Deletes: `SAGUARO_DS4_ERNIE_RX/_RX_DEVICE/_RX_MIB` (config/topology facts), `SAGUARO_DS4_HELPER_CHECK/_FAIL`
(debug), `SAGUARO_DS4_FLOW_HELPER*` (flow's helper shape - with U3's loan work if the flow survives to P9).

Dependency order: U1 -> U2 -> U3 -> U4; E1 after U1 (overlaps U2/U3); E2 after U3 (and after P9's choose, or with
the fallback above). Each unit's gate passes before the next starts (the row's releases are 1.4.4..1.4.10, one
engine each - DS4 + ERNIE share the row; the units are the row's commits, each mergeable and gated).

---

## 3. The SAGUARO_DS4_* switches: tuning row / capability / deleted

The runtime reads 416 distinct SAGUARO_DS4_* names (scratch/ds4_switches_all.txt): 410 from the engine's own
sources - every read shape: the full-prefix and direct `saguaro_env("DS4_...")` literals, the wrappers that take
a full or a short literal (the `env` alias, `cs_env` - the one that prepends the prefix itself,
ds4_model.cu:2649-2651 - `store_env`, `q8_env`, the `envi`/`el_env_mb` lambdas, the
`env_f`/`env_tri`/`env_num`/`env_count`/`env_on`/`one_gpu_or` family), and the
three dynamic shapes (SLOT_RAM_GB read through a variable, ds4_main.cpp:1069; NO_HUGEPAGES read in an array loop,
ds4_os.hpp:570-571; HELPER_RECENT_NEED/_WIN/_FILLS read in the helper Knob loop, ds4_model.cu:17554-17559, guarded
at :17497-17499 - the trio this design's first pass misfiled as docs-only); 3 through the kernel libraries the
engine links (EXL3_MV1/EXL3_NT - src/kernels/cuda/exl3.cu:2784-2798, in maya_kernels, EXL3_NT per-device and
EXL3_MV1 default-on under HIP with the =0 rollback; IQ1M_PDEP - src/kernels/cpu/iq_avx2.cpp:428, in
maya_kernels_cpu; maya-ds4 links both, CMakeLists.txt:1042), and 3 through the serve stack (KEEP_THINKING -
serve/frontend.py:359-362 + server.py:11418; RESTORE_TURNS - server.py:1605-1608; RESTORE_TAIL -
server.py:1593-1601 reads RESTORE_POINTS + RESTORE_TAIL, the engine mentioning the name only in comments -
ds4_main.cpp:709, ds4_marks.hpp:73). Plus SAGUARO_DS4_HIP_VMM: a configure-time compile definition, never read at
runtime - set at CMakeLists.txt:1094, consumed only through `#elif defined` (ds4_elastic.hpp:343); it carries a
verdict in the comm family below but is not one of the 416. The tree carries 432 distinct full-prefix strings
(`git grep -ohE 'SAGUARO_DS4_[A-Z0-9_]+'` over tracked files, this document included): 414 of the inventory's 417
(three - ELASTIC_HYST_MB, ELASTIC_TAKE_STEP_MB, PREFETCH_LOG - carry no full-prefix literal, only the short form
through a wrapper) and 18 outside: 11 setup/docs/test names (DRAFTER in tools/ds4/download_gguf.json +
docs/SETTINGS.md:1142; BENCH_EXPERTS/BENCH_TOKENS/ATTN_TEST_EXTREME in tests/; PARK_GB in
tools/card_tests/park_beside.sh; IQ2V/IQ3V/IQ4V/IQ_Q4X/Q4XV/IQ_TC_RM in the src/hy4/ds4 CPU-lane copies - a
library the ds4 engine does not link), EXL3_NT2 (docs-only, docs/SETTINGS.md), and 6 parse artifacts
(server.py:3732's SAGUARO_DS4_X placeholder, serve/test_turbo.py:25's RESIDENT_* glob, and the
DBG_TAKE_/DISK_SKIP_/ELASTIC_/STORE_ family-prefix globs in CHANGELOG.md:612, docs/SETTINGS.md:1259 and this
document's deletion lists). The 11 + EXL3_NT2 move with their tools: setup's become config keys (CFG-1), the docs
lines are rewritten with the units, the test names die with the tests, the hy4-lane names belong to the Hy4/Ling/IK2
port rows (the A9 2.3 lane merge). The serve stack also touches four names the engine reads itself - RESTORE_POINTS
and RESTORE_TAIL (server.py:1593-1601 + the SERVER_ENV list :11424), STREAM_WIN and LAND for the #1120 warning
(server.py:11446-11457) - and qfn_engine.py sets SLOT_KEEP/SLOT_GB/SLOT_DIR when it spawns the engine
(serve/qfn_engine.py:4635-4639; that file is generated, so a port change there goes through its source + the
generator per the house rule - neither the generator nor engines/qfn/serve is in this tree). Every name the
inventory holds (417) lands in exactly one verdict below. The rule set: **tuning row** = a value the runtime reads
from the compiled per-family table (CFG-2/4; the
row's home is tuning/ds4.toml, resolved by P6's resolver); **capability** = a kernel/hardware feature selection
declared per CFG-5 class (never inherited; the per-class rows live in tuning/ds4.toml's class tree); **deleted** =
the env name goes, its mechanism becoming a runtime-owned constant, a config key, a ModelSpec/plan fact, or dying
with the code that instrumented it. Per-name rows are recorded in names.csv at P6 item 5 (Ken reviews
behaviour-changing deletions, CFG-3); this design fixes the rules and classifies every name now.

### 3a. The runtime-behaviour switches - one verdict each (127 names)

| Switch | Verdict | Where it goes |
|---|---|---|
| ELASTIC_CONV | deleted | the mechanism is on for every split/TP group/quant (ARCH 18 row 1); the probe decides (5.5) |
| ELASTIC_CONV_MB | deleted | a test knob; the pool size is the planner's (MEM-8) |
| ELASTIC_CONV_TOKENS | deleted | budget tokens -> planner sizing; the default was max_context anyway |
| ELASTIC_BUDGET_MB | deleted | planner sizing input (MEM-8: budgets come from the plan) |
| ELASTIC_HOLD_S | tuning row | folds into `recent_s` (MEM-7; D-027; tuning/ds4.toml:29-30 carries 120.0) |
| ELASTIC_TAKE | deleted | the mechanism becomes Residency Evictable rank 7 (U3); on where the plan says |
| ELASTIC_KEEP | deleted | debug hold (DBG_TAKE_HOLD family) |
| ELASTIC_HYST_MB | deleted | the surplus give-back hysteresis (128 MB, ds4_model.cu:12073) becomes a compiled constant of the Broker::settle quiet-point give-back (piece 5; U2) |
| ELASTIC_TAKE_STEP_MB | deleted | the take step (64 MB, ds4_model.cu:12062) dies with el_take's env as the take becomes Residency's quiet-point release (piece 6; U3) |
| CHECK_ELASTIC | deleted | the pool audit becomes the ledger's reconcile/audit (MEM-3) |
| CHECK_LEND | deleted | becomes a runtime loan self-test |
| CHECK_READER | deleted | the KV-hash check becomes a test; the stall log -> OBS events |
| CHECK_SWAPS | deleted | becomes a test/metric |
| BORROW | deleted | the loan (MEM-12, 5.8): lender scratch.read, borrower experts_vram (U3) |
| LEND_SHADOW | deleted | the borrower's refill from the RAM tier + `experts_ram.shadow` in must(h,node) (U3) |
| FAT_LENT | deleted | the ResidencyView home=host kernel pick (U3) |
| FAT_PIECE / FAT_RING / FAT_ROWS | deleted | the fat path's knobs become kernel picks behind that choice |
| EXL3_LEND | deleted | a loan lender shape under the plan's groups (U3) |
| PROMPT_KEEP_LEND | deleted | the same loan's lender set (U3) |
| TP_BORROW | deleted | the TP-group loan under the exec plan's groups (U3/P9) |
| NUMA_STAGE | deleted | HostArena `staging` owner in must(h,node) (U1); on where >= 2 nodes |
| NUMA_BALANCE | deleted | the lane/node policy is the runtime's (ARCH 2.5; CTX-3a) |
| SLOT_DIR | deleted | conv::Store: `var/<model>/sessions` (PERS-1; ARCH 10:841 names ds4_main.cpp:1647). The serve stack sets it (and SLOT_KEEP/SLOT_GB) when it spawns the engine - serve/qfn_engine.py:4635-4639; that file is generated, so the deletion migrates the setter through its source + the generator (the house rule) |
| SLOT_KEEP / SLOT_DAYS / SLOT_GB / SLOT_CAP / SLOT_MIN / SLOT_RAM_GB | deleted | the park policy + cap rule + planner sizing (PERS-3; U4) |
| SLOT_BG | deleted | the store's writer thread (PERS-1) |
| SLOT_ID_ENGINE | deleted | continuation identity is the engine's record (LIFE-I5; U2) |
| DISK_SKIP_AUTO / DISK_SKIP_BUDGET / DISK_SKIP_FROM / DISK_SKIP_SETTLE / DISK_SKIP_W / DISK_SKIP_WINDOW | deleted | the store's restore/preload policy (PERS-1; U4) |
| PREFIX_GB / PREFIX_KEEP / PREFIX_MIN | deleted | PrefixIndex + the store's tiers (LIFE-I4/I5; U4) |
| RAM_TIER | deleted | planner RAM-tier sizing under guar(h,node) (U1) |
| RAM_MARGIN_GB / RAM_SKIP_W / RESIDENT_SKIP_W / RESIDENT_TOPK | tuning row | Residency policy rows (U3) |
| REQUIRE_ALL_RAM | deleted | load strictness -> the planner's validity (CTX-3) |
| HOST_FREE | deleted | the `pressure` thread + reconcile (MEM-9, MEM-3) |
| APU_DEDICATED_GB / COMMIT_CAP_GB / UMA_FREE / UMA_HEADROOM_GIB | deleted | unified/Windows/integrated-GPU capacity -> the planner's capacity model (5.2; CTX-3a; UMA: ds4_model.cu:148-154, docs/SETTINGS.md:1959-1960) |
| READER / READER_MIN / READER_PIECE_TOKENS / READ_HELP / READ_HELP_MIB / READ_HELP_RING / READ_HELP_SHARE | deleted | the ReadPipeline (ARCH 2.1; SCHED-12); the piece/help policy becomes ReadPipeline tuning rows; help sizing joins must(d) scratch.read (U4) |
| READ_HELP_CHECK | deleted | becomes a test |
| READER_PIN | deleted | the reader thread's NUMA placement is the runtime's (2.1) |
| READERS | deleted | the store's preload pool (PERS-1) |
| READ_ORDER | tuning row | the read-queue order; SCHED-6 gives read slices to higher ranks first |
| READ_PIECE / READ_PIECE_TOKENS / READ_ROUNDS / READ_SHARE | tuning row | the read/decode interleave policy (StepPolicy; SCHED-6/12) |
| READ_GROUP | tuning row | the layer-major read-group order (ds4_read_group.hpp) becomes a ReadPipeline row |
| KEEP_READ / KEEP_READ_STEP | tuning row | the keep-read policy is a ReadPipeline row (its word dies with the env) |
| LAYER_YIELD / LAYER_YIELD_MS | deleted | LIFE-5's yield at the layer boundary is the runtime's rule; the timing is a tuning row |
| PIPE / PIPE_MIN | deleted | the two-group pipeline becomes the runtime's step structure (SCHED-1; U4) |
| EP / EP_PAIRS / EP_SHARE | deleted | placement is `exec::Plan`/Topology (ARCH 6; P9); until then a ModelSpec fact |
| EP_DEBUG / TP_CHECK | deleted | debug; the TP shape checks become tests |
| TP_GGUF_UNEVEN / TP_SHARES / TP_UNEVEN_HEADS | deleted | the TP split shape is a ModelSpec/planner fact (P9) |
| YOCO / YOCO_FLOW / YOCO_KEEP / YOCO_TP | deleted | the Yoco experimental path (a PROMPT_SKIP test alias): dies with the code, or returns as a tuning row if retried (CFG-3 expiry) |
| SPLIT | deleted | the layer split is `exec::Plan`'s StagePlan (ARCH 6) |
| DRAFT_DEV / DRAFT_GPU | deleted | drafter placement is an exec plan fact (P9); until then ModelSpec |
| DRAFT_VRAM | tuning row | the drafter's VRAM expert budget (the 1214 gate row runs 32); a family/drafter row |
| DRAFT_COST | tuning row | the drafter's cost model input (DRAFT-2 controller) |
| DSPARK_CONF / DSPARK_CUM / DSPARK_GROUP / DSPARK_LAZY / DSPARK_MAX / DSPARK_QTEMP / DSPARK_SAMPLE | tuning row | the DSpark drafter's policy rows (DRAFT-1/2) |
| DSPARK_DUMP | deleted | debug |
| MARKOV_Q8 | tuning row | the markov-bias quant kernel pick (capability-classed) |
| SPEC_Q / SPEC_WASTE | tuning row | the spec-window policy rows |
| VISION_LEND / VISION_ROOM / VISION_RESIDENT | deleted | the vision loan + planner peak (5.8; D-031; U1 sizes it) |
| VISION_F16 | tuning row | the tower's compute-precision row (capability-classed) |
| RESTORE_POINTS | tuning row | the marks cap; restore points are conversation state (LIFE); the serve stack reads it too (server.py:1593-1601, 11424) |
| KEEP_THINKING | deleted | the serve stack reads it (serve/frontend.py:359-362, server.py:11418): an earlier turn's reasoning stays in later turns' prompts - the prompt-build policy becomes a config key (CFG-1); the serve side migrates under P5/P6 |
| RESTORE_TURNS | deleted | the serve stack reads it (server.py:1605-1608): how many earlier turn starts a restore keeps - the restore policy becomes conversation state / a config key (LIFE; PERS) |
| RESTORE_TAIL / RESTORE_TAIL_AUTO / RESTORE_KEEP_EARLY | deleted | the store's restore policy (PERS-1). RESTORE_TAIL's reader is the serve stack (server.py:1593-1601; the engine mentions it only in comments - ds4_main.cpp:709, ds4_marks.hpp:73), so the deletion migrates that reader, not engine code |
| REWIND / REWIND_AT | deleted | the rewind re-read is a model-path debug; dies with the code |
| ERNIE_RX / ERNIE_RX_DEVICE / ERNIE_RX_MIB | deleted | the helper lane is a plan/topology fact + planner sizing (E2; open question Q2) |
| ERNIE_CHUNKS / ERNIE_HEAD_Q8 | tuning row | ERNIE family rows (the Q8 head is a DET-1-class documented trade) |
| ERNIE_SYNC | deleted | debug |
| WATCHDOG_S | deleted | LIFE-16's restart policy + heartbeats (OBS) |
| TIMER_MS / SETTLE_MS / SERVICE_DEEP_MS / SERVICE_DEEP_S / SERVICE_IDLE_MS | deleted | the step loop's timing is the runtime's (ARCH 2.2); the idle policy is `idle_grace_s`/SCHED-8's row |

### 3b. The remaining families - grouped verdicts (290 names; every name in exactly one row)

| Family (names) | Verdict | Rule |
|---|---|---|
| Copy tier (18): COPY_ALL COPY_DIRECT COPY_DROP_CACHE COPY_FAIR COPY_GB COPY_HUGETLB COPY_IDLE COPY_INTERLEAVE COPY_LOCAL COPY_NUMA COPY_PART COPY_PART_MIN COPY_PIN COPY_PIN_RO COPY_SWAP COPY_SWAP_EVERY COPY_SWAP_MARGIN COPY_THP | tuning row | the copy tier is Residency's Evictable (rank 5/7); its sizing/eviction/pinning policy becomes Residency tuning rows (U3); the PIN/THP/hugepage host shapes join the lock path (5.7) |
| Expert prefetch + heat (32): AHEAD AHEAD_EXTRA AHEAD_ORDER CACHE_BONUS CACHE_DECAY CACHE_INFLIGHT CACHE_MARGIN CACHE_THREADS ENGRAM_CACHE_MB ENGRAM_PREFETCH ENGRAM_PREFETCH_CHUNKS ENGRAM_RAM ENGRAM_THREADS HELPER_RECENT HELPER_RECENT_FILLS HELPER_RECENT_NEED HELPER_RECENT_WIN IQ_PF_ALL LAYER_CACHE_MB MX_PF PF_ALL PREFETCH PREFETCH_LOG PREFETCH_MAX PREFETCH_RANK PREFETCH_RECENT PREFETCH_SLOTS READAHEAD_MB RECENT RECENT_FILLS RECENT_NEED RECENT_WIN | tuning row | Residency heat/prefetch policy rows (ARCH 2.1 residency thread); the recent-pick lead (PREFETCH_RECENT) is a Residency rule, its window a row; the prefetch ring's sizing/logging (PREFETCH_SLOTS/MAX/RANK/LOG, ds4_model.cu:15572-15575) joins the same rows; HELPER_RECENT_* sizes the helper's recent slots (ds4_model.cu:17554-17559); ENGRAM_* sizes the Engram cache (planner + row) |
| Engram module (9): EG_CHECK EG_DEDUP EG_DIRECT EG_LATE EG_PROFILE EG_RANDOM EG_SHARE EG_SORT_MODE EG_ZONE_KB | tuning row (EG_CHECK/EG_PROFILE/EG_RANDOM: deleted) | the Engram retrieval cache's policy rows; the check/profile/random knobs are debug |
| All-reduce / peer comm (20): AR2 AR2_DECODE AR_BACK_DMA AR_DMA AR_F16 AR_HOST AR_HOST_PIECES AR_HOST_PIN AR_HOST_STATS AR_HOST_THREADS AR_OVERLAP AR_P2P AR_P2P_LOG AR_ZC AR_ZC_BLOCKS HIP_PEER_AR HIP_VMM PEER_AR_PROBE_MS PEER_AR_TIMEOUT_S PEER_VMM | deleted (at P9's per-engine step) | `exec::Comm` implementations (ARCH 6:699-708: NcclComm/RcclComm/PeerComm/HostBounceComm) chosen per link; the shapes become Topology facts; HIP_VMM/PEER_VMM feed mem/'s backend probe (HIP_VMM is the configure-time definition - CMakeLists.txt:1094, ds4_elastic.hpp:343 - not a runtime read, the verdict covers it either way); AR_HOST_STATS is debug (deleted now) |
| Streams / graphs / pipelining internals (24): ASYNC_T FIN_FOLD GRAPHS GRAPHS_DEBUG GRAPHS_FUSE GRAPHS_MAX_WIN PDL PUB_FOLD STREAM STREAM_DIRECT STREAM_FORCE STREAM_PRIO STREAM_SHARED STREAM_SLOTS STREAM_THREADS STREAM_TOKEN_AB STREAM_WIN STREAM_ZC STREAM_ZC_ALL STREAM_ZC_NOWAIT SYNC WIN_SUBMIT XFER_WAIT1 X_EARLY | tuning row (GRAPHS_DEBUG deleted; PDL: capability) | the expert-stream pipeline's policy rows until P9 replaces the flow; graph caching becomes the runtime's per-stream-set cache (ARCH 2.1:181); PDL is a capability (programmatic dependent launch); the zero-copy/stream shapes are mem/ backend facts |
| CPU lane (13): CPU_FLOW CPU_FLOW_CHECK CPU_LANE CPU_LANE_CPUS CPU_PREPARE_ROWS CPU_STATS LANE_CAL LANE_CHECK LANE_FREE LANE_JOBS LANE_LPT LANE_PARITY_SCALAR LANE_SPIN_US | tuning row (CPU_FLOW_CHECK/LANE_CHECK/LANE_CAL/LANE_PARITY_SCALAR/CPU_STATS: deleted) | the lane pool becomes `cpu-lane[w]` (ARCH 2.1:171) with two-priority queues (2.5); its placement/work-steal policy is a tuning row; the check/calibration knobs are debug/tests |
| Expert flow (12): FLOW FLOW_AR_DMA FLOW_BUFFERED FLOW_DIRECT FLOW_DOWN_PART FLOW_DOWN_SHARE FLOW_HELPER FLOW_HELPER_CHECK FLOW_HELPER_FAIL FLOW_PUMP_WAIT FLOW_STATS FLOW_TP | tuning row (FLOW_HELPER_CHECK/FLOW_HELPER_FAIL/FLOW_STATS: deleted) | the flow is the expert-streaming policy until P9's exec plan; its shapes become plan facts then; the helper-flow shape moves with E2 |
| Helper GPU (6; ERNIE_RX/ERNIE_RX_DEVICE/ERNIE_RX_MIB are in 3a): HELPER HELPER_EXL3 HELPER_GB HELPER_SHARED (capability/topology facts) + HELPER_CHECK HELPER_FAIL (deleted, debug) | deleted | the helper lane is a plan/topology fact (E2; open question Q2) |
| Load-time policy (15): INPLACE_TRIM_GB INPLACE_TRIM_MS LAND LATE_FILE LATE_MB LOAD_DROP_CACHE LOAD_INTERLEAVE LOAD_THREADS MODULE_WARM MODULE_WARM_MB MODULE_WARM_SKIP NO_HUGEPAGES WARM_CAP_GB WARM_GB WARM_MIN | deleted | load becomes the planner's (named overheads MEM-3, D-007): the warm/trim/late/in-place knobs are load heuristics the plan replaces; NO_HUGEPAGES joins the lock path (5.7) |
| RAM store, --ssd-cache (13): STORE_GB STORE_POLICY STORE_AHEAD STORE_FLOOR_GB STORE_FLOW STORE_GROW_GB STORE_PRELOAD STORE_PUT STORE_ROOM_GB STORE_SPARE STORE_SPLIT STORE_THREADS STORE_UNBUFFERED | deleted | the planner's RAM-tier sizing (U1); the policy is Residency's row (the sizing/policy knobs read through store_env, ds4_model.cu:9822-9903) |
| Misc policy (13): LAYER_MAJOR MX_TIER PIN_BY_NEED PIN_GB PIN_LAST PIN_OVERLAP PIN_ROOM_GB PIN_THREADS PLACE_DEBUG PLACE_UNIFORM PREFILL_FUSED PREFILL_STATS RING_MB | tuning row (PLACE_DEBUG deleted; PREFILL_STATS -> OBS event) | the pin/prefill/ring policy rows (Residency + ReadPipeline); PLACE_DEBUG is debug |
| Arch-defaults + tensor-core picks (16): ATTN_GH ATTN_MMA ATTN_SLAB_MB ATTN_V7 ATTN_V7_T4 ATTN_WMMA CHUNK_GFX11 GFX12_DEFAULTS HIP_ATTN_SWIZZLE INDEX_TC INDEX_TC_GFX12 INDEX_TC_SM75 MXFP4_WMMA_FP8 NO_TC SM61_DEFAULTS SM75_DEFAULTS | capability (+ tuning row) | kernel selection by declared capability (CFG-5: mma_f16, wmma_gfx11/12, tcgen05...); the SM61/SM75/GFX12 default families become class rows (P6 item 6: arch_defaults/nv_defaults become rows; exact-cc matching goes) |
| Kernel / quant / path picks (62): ACT_COPY CHUNK CHUNK_MIN COMBINE_ROWS DECODE_TRIM DENSE_REQ DENSE_REQ_MATCH EXL3_DIRECT_SWAPS EXL3_MV1 EXL3_NT EXL3_PACKED_HOST EXPERT_MMQ EXPERT_MMQ_MIN HC_FUSE HC_MIX_SPLIT HC_MSN HC_STREAM HEAD_COLS IQ1M_PDEP IQ1S_ROWS IQ1_PDEP IQ512 IQ_AHEAD IQ_AVX2 IQ_GATHER IQ_OWN IQ_PERSIST IQ_Q8K IQ_RP KV_ONE LAST_WINDOW LT LT_STORE MK_SPLIT MMQ_IDS_PAD MOE_TOKEN MULTI_ATTN MV_PACK MV_ROWS NO_LIGHT PATH_PICK PICK_MAX PROMPT_EG_AHEAD PROMPT_F16 PROMPT_PICK PROMPT_SKIP PROMPT_WARM Q6K_MMV Q8_BATCH Q8_ROWS Q8_SHARE ROUTER_BF16 ROUTER_ROWS ROUTER_RW ROUTER_T ROUTE_FUSE ROUTE_WARP SFX_SKIP SKIP_UNPICKED SKIP_UNPICKED_ROWS W16_MB ZERO_COPY_COMBINE | capability or tuning row (per name in names.csv) | the CFG-2/5 rule: a kernel pick is a capability-classed row; a path/window policy is a tuning row; the per-model kernel copies move onto `saguaro_kernel_variants`/templates (P7 exit; BLD-4). Q8_SHARE (the Q8 rounding-sharing pick, read via q8_env, ds4_gguf.cu:1477) joins Q8_BATCH/Q8_ROWS. EXL3_MV1/EXL3_NT/IQ1M_PDEP are read through the kernel libraries the engine links (exl3.cu:2784-2798 - EXL3_NT per-device, EXL3_MV1 default-on under HIP with the =0 rollback; iq_avx2.cpp:428 - the IQ1M CPU PDEP pick): capability rows, and they move with the A9 lane/kernel merge, not the engine's env sweep |
| Debug / diagnostics / bench (37): BENCH_REPEAT DBG_BIND_FILE DBG_GIVEWAY_AT DBG_READ_PAUSE DBG_TAKE_AT DBG_TAKE_HOLD DBG_TAKE_MB DBG_TAKE_NO_READ DEBUG_DROP_BEFORE_REQ DUMP_H DUMP_L DUMP_LAST DUMP_R DUMP_Y FAULT_RC_FILL INDEX_CHECK IQ_VERBOSE LOGPROBS_CHECK LT_VERBOSE MARKS_DUMP MARKS_INSIDE MC_COUNTS PICK_LOG PROF PROFILE PROFILE_PROMPT PROF_T PROMPT_F16_CHECK Q8_CHECK ROUND_LOG ROUTER_CHECK ROUTE_TRACE RUN_TRACE SELF_ANSWER SERVE_DUMP TEST_PIN_FAIL TOPK_CHECK | deleted | the instrumentation dies with the code it instruments; the check semantics become runtime self-tests and /metrics (OBS-3); a near-miss worth keeping is a registered override with an expiry until 1.5 (CFG-3), then deleted unless retried |

Counts: 3a = 127 names, 3b = 290 names (copy 18 + prefetch 32 + engram 9 + comm 20 + stream 24 + lane 13 + flow 12
+ helper 6 + load 15 + store 13 + misc 13 + arch 16 + kernel 62 + debug 37 = 290; 127 + 290 = 417 = the 416
runtime-read names + HIP_VMM, the configure-time definition whose verdict lives in the comm row), pinned by
scratch/coverage.py: every name the engine reads (every read shape - the extractor's
scratch/engine_reads_all.txt) is in the inventory, every inventory name appears in this design, and the 3a + 3b
tables give every inventory name exactly one verdict - DBG_TAKE_HOLD and PROMPT_SKIP are named in 3a rows as
cross-references but their verdicts live in their 3b families). The 18 tree-wide full-prefix strings outside the
inventory (the 11 setup/docs/test names, EXL3_NT2 and the 6 parse artifacts, listed in this section's intro) move
with their tools: setup's become config keys (CFG-1), the docs lines are rewritten with the units, the test names
die with the tests, the hy4-lane names belong to the Hy4/Ling/IK2 port rows.

---

## 4. Risks: where DS4's speed depends on something the runtime does not have yet

| # | DS4 speed depends on | Runtime status today | Covered by |
|---|---|---|---|
| R1 | Claims + Broker growth that never refuses and grows ahead of need (pieces 2-5): the elastic pool's quiet-point takes become Broker::grow; the refusal/wait paths delete only when claims exist | absent (spec.lock `pending: P3`; no runtime/sched, no claims in runtime/) | P3 items 1, 2, 4, 7 (U2's entry condition) |
| R2 | Quiet-point waits for expert releases during a read (the take's `rd_live` guard, ds4_model.cu:11647): DS4's worst case is one layer of one chunk, ~0.6 s (ARCH 2.3 estimate) - the decode-during-32K-read gate lives on it | unmeasured (ARCH 21: "the quiet-point waits (P3)") | P3 measures `saguaro_quiet_wait_seconds{set}`; U3's gate re-checks it on cards |
| R3 | `recent_s` for the give-way split (piece 5): compiled 120.0 today (tuning/ds4.toml:29), but D-027 says ONE value for all families from the P0 measurement | pending measurement (ARCH 21: agent-gap p90) | P0 item 6 (REPORT-agent-gaps.md); if the p90 moves, the compiled row moves for every family - DS4's G3 re-runs with it |
| R4 | Binding: DS4's elastic K/V is VMM-based and its decode captures graphs (GRAPHS); rows bound only at admission/resume (SCHED-3) fit remap or pointer tables - but the verdict per backend is unmeasured here | the binding library + self-test exist (runtime/mem/include/saguaro/mem/binding*.hpp: binding.hpp, binding_selftest.hpp, binding_selftest_core.hpp); the P2.5 verdict is pending | P2.5 (REPORT-vmm-remap.md) + P3 item 6; the pointer-table A/B (PERF-7, D-025: > 0.5 % goes to Ken) is part of U2's G3 on T4 |
| R5 | conv::Store for saves (piece 16): U4 deletes the slot machinery only when the Store exists | absent (P4's conv/ unit; QFN's SessionDir is the shape source) | P4 item 1 (ARCH 10); if P4 slips, U4 keeps the slot machinery behind a Store interface (open question Q3) |
| R6 | ReadPipeline for the reader (piece 10): U4's gate deletion needs the runtime's reader thread + quiet points | absent (ARCH 2.1's reader[r]; P3/P4) | P3/P4 (the ReadPipeline lands with the QFN port's units); U4's entry condition |
| R7 | exec::Plan/Comm for EP pairs, TP, peer AR (pieces 13-14): DS4's pairs 0<->1/2<->3 and the AR_* shapes are today's device logic; P9 is OFF the critical path ("filling P7's gaps", PLAN-migration.md:344-345) | absent | the units keep the shapes as ModelSpec/Topology facts until P9's per-engine G3 ("switched only where its G3 is at least today's", ARCH 6:719-720); the env deletions for EP/TP happen in U2/U3 with the facts, not the chooser |
| R8 | The tuning rows (section 3's verdicts) need a reader: the file exists but "Nothing reads these files yet - the engines don't" (tuning/ds4.toml:10-12); the file's own header names P3's resolver and P6's kernel registry (items 3, 6) as the consumers | the generator landed (P2a item 7, 70faf13921); the seven files + loader + pins landed by the P6a wave (p6-tuning-tomls, merged 72643e3f93); the kernel registry (P6 item 3), the arch rows (item 6) and names.csv (item 5) are NOT landed | P3 items 1/3 (claims read answer_reserve from the tuning table; Evictables' ranks) + P6 items 3/5/6; until then the compiled defaults carry the values - the env deletions land per unit as each mechanism moves |
| R9 | The Turbo registry (piece 20): turbo_drop/turbo_skip move under `turbo::enabled` (DET-6 lint) | P6 item 8 (on the critical path before P7) | P6; U4 carries the move |
| R10 | One sampler (ARCH 8): DS4's fused sample/verify (pipe_sample, verify_multi) must not regress when P8's one sampler lands | absent (P8 item 1) | P8's G3 per engine; DS4's kernels stay model-side (ARCH 8:781 - "One sampler replaces >= 8 samplers (A9 2.6)"; the comment at :779 names the current shapes - QFN kernels/cuda/sampler.cu + core/verify.cpp - and DS4's fused sample/verify joins them, only at G3 parity) |
| R11 | artifact::Source (piece: pack loading, ds4_packinfo.cpp DSE1): load time only, not decode speed | absent (P8 item 3) | P8 (Ds4Source adapter; no forced repack, S-21) |
| R12 | The ERNIE_RX helper GPU has NO ARCH 18 row: its dlopen library allocates on a device the main runtime does not drive - today it bypasses MEM-1 entirely | nearest owner: exec::Plan ExpertHome peer (P9) | open question Q2: E2 in P7 (ledger routing behind the ernx_api interface) or deferred to P9; until then the helper's allocations stay off-ledger and are named in the release notes (MEM-1's allowlist entry keeps its phase line) |
| R13 | 1M context (CTX-4) and exact math (DET-1) are `pending: P7` (spec.lock:16,74): the elastic caches are how DS4/ERNIE reach 1M; the port must not lose them or bend the sums | this port | U2/U4's GM 1M step + G2 at the 1214 row are the pinned verification |
| R14 | The gate baselines themselves: the two DS4 PERF-3 rows (mangonel SPEC:231, mortar SPEC:233) are marked "re-measure on a clean stamped build" (PERF-8) - an A/B against a stale number is void; ERNIE has no PERF-3 row of its own (it rides the ds4 engine), its references being ERNIE55.md section 6's field numbers | ARCH 21:1219-1226 lists the stale-build root cause and the clean EP-branch measurement (bench/clean-1215c) as a pending measured input; SPEC:231's source note says the clean EP-branch build is being measured | the manager owes the clean-build re-measure before U1's G3 (GPU list in the report) |
| R15 | Card time: every gate needs mangonel 4xT4 (DS4's production box) + mortar 9070 (ERNIE's); Paul P40 idle-only for the 2xP40 ERNIE case | - | the report's GPU list; ~20 gate rounds spread over P7 (PLAN-migration.md:336-338) |

---

## 5. Open questions for the manager (detail in REPORT-p7-prep-ds4.md)

Q1 unit count vs the migration row (L x3, 24-35 h vs this design's 4+2 units, ~36.5-47 h: DS4 29.5-36 + ERNIE 7-11): PLAN-UPDATE candidate.
Q2 ERNIE_RX: E2 in P7 or deferred to P9 (R12).
Q3 conv::Store timing vs U4 (R5).
Q4 recent_s: re-gate DS4's give-way when P0's p90 lands (R3).
Q5 the pointer-table A/B inside U2's G3 on T4 if P2.5 says pointer tables (R4).
Q6 the clean-build re-measure of the DS4 rows (SPEC:231,233) before U1 (R14).
Q7 the solo-loop removal's gate coverage (SCHED-1/2; U4).
Q8 the report's tracking status (the plan says untracked; the run brief says commit - house precedent commits).
