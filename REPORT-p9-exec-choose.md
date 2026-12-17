# REPORT-p9-exec-choose.md - P9 item 1: exec::choose, one parallel plan for every engine (library + tests only)

PLAN-p9-exec-choose.md, base `8136ddd990` (int-14b review). CPU-only throughout - no GPU, no engine, no
`nvidia-smi`; nothing outside the worktree was read, listed or written. The plan's one item (`exec::choose`
(L)) is done as three commits: the library (step 1), the tests (step 2), this report (step 3). No engine
switches to it - P9 item 3 is per engine, later (`maya_exec_choose` is linked by its own test and nothing
else, verified by grep of every CMakeLists in engines/, src/, serve/).

## What changed

`runtime/exec/` joins `runtime/mem` as the runtime's second library home: `exec::choose(facts, model shape,
config)` answers with the one parallel plan - the layer split / tensor parallel / expert parallel per card
set, the link each step's traffic takes (NVLink, P2P on one socket, the host bounce across sockets, none),
and the expected per-step cost - from probed topology facts. Pure, header-only, no I/O, no refusal
(PLAT-5 lives in the caller); the design is N-way by construction (PLAT-3): the card count, the socket
groups and the link matrix are facts, so mangonel's 2+2, the fake 8-card box and an NVLink V100 box are
five different inputs to one chooser, not five choosers. sm_70 and older are kept (PLAT-1): nothing reads a
capability except to compare cards with each other.

| Step | Commit | Files |
|---|---|---|
| 1 - the library | `5189ebba0d` | `runtime/exec/include/saguaro/exec/facts.hpp` (97), `plan.hpp` (61), `rules.hpp` (115), `choose.hpp` (441); `CMakeLists.txt` +11 (`maya_exec_choose`, out of the `MAYA_BUILD_TESTS` guard like `maya_mem_planner`) |
| 2 - the tests | `947ee64658` | `runtime/exec/tests/choose_test.cpp` (406, `@rule PLAT-3`); `CMakeLists.txt` +7 (`exec_choose_test`); `spec.lock` (PLAT-3's `pending: P2` becomes the pin - the pending list shrinks by landing tests, VER-1); the three library bugs the tests caught, fixed in the same pass (below) |
| 3 - this report | (this commit) | `REPORT-p9-exec-choose.md` |

The shapes follow ARCH 6 (`Topology`/`StagePlan`/`ExpertHome`/`Plan`/`Comm`, narrowed to what item 1
lands): `facts.hpp` - `DeviceFact` (id, name, VRAM, NUMA node, compute capability), `LinkFacts` (the
p2p/nvlink matrices in GB/s indexed by device id + the host ring's measured bandwidth), `ModelShape`
(layers, experts, weight bytes, hidden, activation dtype), `ChooseConfig` (batch, TP cap, the allow flags)
and `TopoSummary`, the topology reduced to the shapes the rules match on. `plan.hpp` - `CommKind`
(none/nvlink/peer/host-bounce - the P9 item 2 implementations picked up per step), `StagePlan` (the card
set, the layer range, tp/ep, the within and hand-off links, the cost), `ExpertHome` (dev | -1 sharded),
`Plan` (the stages, the expert homes, the total, the rule that fired, the notes). `choose.hpp` - the cost
model in one documented paragraph (ring all-reduce / all-to-all `2*(w-1)/w` of the step's activation bytes
per layer, one hand-off per boundary, the peer's share twice per layer, each divided by the link the facts
give it, decimal GB/s, milliseconds; compute time is not modelled - the engine's own split search prices a
decode window), the VRAM-proportional layer split, `to_string`.

**The measured rules are data, not code** (the plan's words): `rules.hpp`'s `measured_rules()` is six rows
in match order, each a topology window + comparisons against `TopoSummary` and the plan shape it dictates;
a new measured box is a new row, not a new branch (the tuning-table pattern, CFG-5's compiled tables,
applied to placement):

| Row | Matches | Dictates | Where the measurement lives |
|---|---|---|---|
| `one-card` | n = 1 | one stage, tp = ep = 1, no Comm | mortar's one card; ARCH 6 "Metal: single device, no Comm" |
| `nvlink-flat` | every pair NVLink | one stage over every card, EP/TP spans the box over NVLink | ARCH 6: "an NVLink V100 box is a different LinkMatrix" |
| `socket-pairs` | homogeneous, P2P present, P2P only within sockets, every socket the same card count >= 2 | one stage per socket; EP (MoE) / TP within the pair over P2P; stages across sockets on the pair's own link | ARCH 6 two-plus-two-concurrency ("TP and EP stay within a socket pair ... stages go across sockets"); mangonel 2+2 (R26); DS4's EP pairs default `0:1,2:3` (ds4_model.cu:18507) |
| `peer-tier` | mixed, no P2P, the smallest card under half the largest's VRAM | the layers on the big card; the small card a peer expert tier over its own link, `kPeerHotShare` = 0.45 of each layer's experts | Paul's P40 + 1080; SAGUARO_PEER_HOT's measured 0.45 (generate.cpp:5927); peer_experts.cpp's host route without P2P (:145-166) |
| `no-p2p-split` | no P2P anywhere | layer split, one card per stage, hand-offs on the host bounce | the plan's rule: layer split is the default for a no-P2P box |
| `mixed-split` | mixed cards | layer split, hand-offs on the pair's own link | gpu_roles.py (Main runs the last stage, the others Helper); docs/SETTINGS.md's "gpu" row |

No row matched -> the conservative default answers under `layer-split-default`: the layer split across
every card, each hand-off on the best link the facts show. The chooser never refuses (PLAT-5).

**The three bugs the tests caught** (fixed in step 2's commit, disclosed here): the two stage loops read
the split's cuts one off (`g < cuts.size()`, not `g + 1` - every stage but the first ended at the last
one's boundary); `split_layers`' more-stages-than-layers branch returned per-stage counts where the
callers read cut points; and the `peer-tier` row's `small` field was inverted (it required the small card
NOT to be small, so Paul fell through to `no-p2p-split`). `socket-pairs` also gained `homo = 1` mid-pass:
the plan's rule is layer split for a MIXED box, and the measured 2+2 was identical cards - a mixed pair
with P2P between them now takes `mixed-split`, not `socket-pairs`.

## The facts it needs (the plan's first ask)

`choose()` probes nothing - like `mem::Planner` it is handed facts. The probe that fills `TopologyFacts`
is P9 item 3's wiring; every figure it needs already has a source in the tree:

| Fact | Source today |
|---|---|
| per card: id, name, VRAM, compute capability | `cudaGetDeviceProperties` (the engines read it at load; the mem planner's fixtures carry the VRAM figures) |
| per card: NUMA node | `strata::platform::numa_node_of_pci(bus_id)` (engines/qfn/src/platform/numa.cpp:18; the mem planner's `DeviceFact.node` is the same figure) |
| the P2P matrix (GB/s per pair) | `cudaDeviceCanAccessPeer` + the timed copy - `src/kernels/peer_probe.cu`'s ladder is the measured shape; expert_cache.cpp:218, ds4_model.cu:3446 and ling_model.cu:2941 probe it per allocation today |
| the NVLink matrix | the driver's figures (nothing in this tree probes them; the fake V100 box stands in until a box exists) |
| the host bounce's measured bandwidth | MM3's `SAGUARO_LINK_PICK` is timed at load today (docs/FEATURES.md's link-pick row); until a ring is measured, the table's `kHostBounceDefaultGbs` = 15.75 stands in - the tree's measured PCIe 3.0 x16 figure (strata/core/pcie_fast_link.hpp:11), the slowest link a production host's cards hang off |
| the model shape | the catalog geometry (tools/qwen4/models.json's `num_hidden_layers`/`hidden_size`; the production fixtures' 40 layers / 8 experts / hidden 2048) |
| the config's levers | `config::Resolved`'s exec slice does not exist yet - `ChooseConfig` is the stand-in (P9 item 3 wires the resolver) |

## How each engine's current choice maps onto it (the plan's second ask)

From docs/FEATURES.md's "Several GPUs" table, ARCH 6 and the code:

| Engine | Today's choice | On the plan |
|---|---|---|
| QFN / Qwen4 (mangonel 4xT4) | `--layer-split auto`: the priced placement search (generate.cpp:6449+), ONE GPU per stage (split_devs 1..n-1), `SAGUARO_P2P_HANDOFF` at the boundaries, the split ring (decide_split_ring); Qwen4 EP across all four T4s (qwen4-ep-build, ARCH 6 - not in this tree) | the stages are `StagePlan`s; the hand-off's link is the plan's per-boundary `CommKind` (Peer where the pair has P2P, HostBounce across). Granularity differs: today splits per card (4 stages), the measured rule (ARCH 6 two-plus-two) dictates 2 stages with EP-2 within each pair - open question O2 |
| QFN peer device (Paul P40 + 1080) | `--peer-device`: the second GPU as an adaptive expert-cache tier, rows over P2P where it exists, the host route where it does not (peer_experts.cpp:145-166); SAGUARO_PEER_HOT 0.45's measured hot-pair share | the `peer-tier` row exactly: the layers on the P40, the 1080 serving `round(8 x 0.45)` = 4 experts of every layer over the host bounce |
| DS4 | `SAGUARO_DS4_EP` default pairs `0:1,2:3` (ds4_model.cu:18507) - EP within socket pairs; `--tp` with the exact peer-VRAM all-reduce | the `socket-pairs` row's grouping IS the EP pairs' default; the within-pair TP is `StagePlan::tp` over `CommKind::Peer` |
| MM3 | `--tp` groups of 4/2 with the layer-split fallback; `SAGUARO_LINK_PICK` timed at load; `SAGUARO_MM3_HOST_STAGE` | FlatAll (the TP groups) / LayerSplit (the fallback); the link pick is today's probe of the same LinkMatrix the plan consumes |
| IK2 | `--tp N` (kTpMax); dual-GPU expert split (FEATURES.md) | within-stage TP; the expert split is `ep` + the `ExpertHome` spread |
| Hy4 | TP over the cards (token windows ~30% faster, CHANGELOG 2026-11-21) | within-stage TP |
| Ling | `--layer-split N0,N1`, opt-in `--tp`, mapped-PCIe signaling | LayerSplit + within-stage TP |
| GLM | parts + auto layer split for EXL3; TP not taken (v1.1.75) | LayerSplit |
| the Mac (QFN Metal) | one device, no Comm | the `one-card` row |

## Tests run and their results (CPU-only, the plan's modules, one at a time)

Environment: 40 cores, cmake 3.31.6, g++ 14.2.0, `TMPDIR=scratch`; `scratch/build` configured
`-G Ninja -DCMAKE_BUILD_TYPE=Release -DMAYA_BUILD_TESTS=ON -DMAYA_NATIVE_EXPERTS=OFF` (the int-14b
report's flags: no third_party/llama.cpp, no CUDA toolkit).

| What | Result |
|---|---|
| cmake configure | rc 0 |
| `ninja exec_choose_test` | rc 0, clean under maya_warnings (-Wall -Wextra; also `-fsyntax-only -Werror` on the headers) |
| `runtime/exec/tests/choose_test.cpp` (the plan's five topologies: mangonel 4xT4 two-socket, mortar one card, Paul P40 + GTX 1080 no P2P, the fake 4xV100 NVLink box, the fake 8-card box - plus the rule table's rows, the fallback, the levers, the edges, the cost arithmetic) | **1744 checks OK**, rc 0; via ctest: 1/1 |
| `tools/spec/trace.py --check` | rc 0 - "ok (129 DECIDED rules covered or pending)"; PLAT-3 left the pending list (coverage 17/129) |

The test's pins, in brief: mangonel -> `socket-pairs`, two stages of 20 layers, EP-2 within the pair over
P2P, the hand-off over the host bounce, the expert homes spread over each pair, the cost 0.0172032 ms at
batch 1 (and linearly at batch 4); EP-off -> TP-2 with the experts sharded (dev -1); the TP cap binds;
the dense variant has no expert homes. mortar -> `one-card`, no Comm, no cost. Paul -> `peer-tier`, the
P40 runs every layer, 160 of the 320 expert homes on the 1080 over the host bounce, the peer move's cost
at the 15.75 default. The V100 box -> `nvlink-flat`, EP-4 over NVLink, the 1.5x all-to-all (0.0098304 ms).
The 8-card box -> `socket-pairs` N-way: four stages of 10 layers, three host-bounce hand-offs. The
no-P2P and mixed defaults, the fallback (uneven sockets with P2P crossing them: `layer-split-default`,
per-boundary links), the edges (no cards, one layer over two cards, more stages than layers,
`split_layers`' cuts) and the words (`comm_name`, `to_string`).

Not run, by the task's constraint and disclosed: the full-tree build and the full ctest (only the plan's
named module ran); no GPU code exists in this change, so no CUDA/HIP build is owed by it - the engines are
untouched (the diff is 7 files: the 4 new headers, the test, CMakeLists.txt, spec.lock).

## GPU work owed to the manager

None from this change - it is a CPU-only library and its tests; no engine switched, no card-side check
exists for it. What P9 owes beyond this item, for the record: item 2 (the `Comm` implementations -
NcclComm/RcclComm, PeerComm, HostBounceComm), item 3 (each engine switched one at a time, only where its
G3 is at least today's speed - the card-side gates), and the load-time probe that fills `TopologyFacts`
on each host (the sources table above). P9's exit ("exec::choose equals today's live placements (or
better, G3) on every host") is item 3's, not this item's.

## Open questions

1. **The report's tracking status.** The plan's last line says "REPORT-p9-exec-choose.md untracked"; the
   run instruction says write it and commit it. Committed, force-added past the shared info/exclude that
   names it (line 1673) - the house way (REPORT-int-14b.md `edc1808e66`, REPORT-p11-os-prep.md
   `83697113de`, REPORT-p5-fuzz-replay.md `09aae7cdf8` all did the same and disclosed it).
   `tools/test_repo_tidy.py` will name it until the merge drops it, per the house pattern.
2. **Stage granularity on mangonel.** Today's QFN `--layer-split auto` splits per card (4 stages on 4
   cards); ARCH 6's measured rule (two-plus-two: TP/EP within a socket pair, stages across sockets)
   dictates 2 stages with EP-2 within each pair, which is what `socket-pairs` answers. P9's exit compares
   choose() against today's live placements on every host - the manager's G3 decides whether the measured
   2-stage shape or today's per-card split wins on mangonel; if the per-card split wins, the row's data
   changes (a new row, not a new branch).
3. **Qwen4 EP across all four T4s.** ARCH 6 names qwen4-ep-build's EP-across-4 (12-15) as a live
   placement, and "TP and EP stay within a socket pair" as the measured rule - the two pull different ways
   for EP (all-to-all across sockets vs within). The chooser answers EP-within-pair (the rule); if the
   4-way EP's measurement wins, that is a LinkMatrix fact or a new row. The build is not in this tree, so
   nothing here could check.
4. **The cost model prices communication only** (documented in choose.hpp's header): compute time belongs
   to the engine's split search (QFN's priced placements, generate.cpp:6449+). P9 item 3 may want a
   compute term in the plan; the arithmetic's shape (bytes / link) does not change.
5. **The host bounce's default.** `kHostBounceDefaultGbs` = 15.75 (the tree's measured PCIe 3.0 x16
   figure) stands in until the probe measures the ring per box; the fake facts pin the default's path.
6. **ExpertHome is a plan-level home.** Where an expert is cached at run time is residency policy
   (SCHED-7, D-022's counters-first path), orthogonal to the plan; the peer-tier's 0.45 share is the
   plan's figure, the engine's profile picks which experts.
7. **The probe does not exist as one place.** P9 item 3 either builds one probe in runtime/ or wires each
   engine's load to fill `TopologyFacts` (the sources table above says every figure has one); the chooser
   itself stays pure either way.

## Rules checked

PLAT-3 (multi-GPU designs are N-way and topology-aware - pinned by the new test, spec.lock's pin updated,
VER-1); PLAT-5 (the chooser never refuses; the fallback row answers); PLAT-1 (sm_70 and older kept - no
capability gate anywhere in the library); VER-1 (the pending list shrank by landing tests, trace.py --check
rc 0); ARCH 6 / PLAN-migration P9 item 1 (the plan object, the chooser; item 2's Comm and item 3's engine
switches are explicitly not this item); D-014/PLAT-6 respected by omission (nothing here reads a
toolchain). No test weakened (the only test change is the new module; spec.lock's PLAT-3 line moved from
pending to pinned, the shrink VER-1 allows).

No GPU, no engine, no `nvidia-smi`; no path outside the worktree; relative paths only; scratch under
`scratch/` (gitignored); named-path commits, no `git add -A`; no `cd ..`, no `git stash`, no
`pkill -f`/`pgrep -f`; only the plan's test module, run one at a time; no sub-agents; no questions asked;
no Co-Authored-By / Claude-Session / Assisted-by lines.