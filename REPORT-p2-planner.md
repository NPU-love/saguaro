# REPORT-p2-planner - the pure mem::Planner + `--plan` (PLAN-migration P2 item 8)

Run: branch `saguaro/q1-p2-planner` off `d252157ace` (Saguaro 1.3.10), 2026-12-16. Unattended, one agent, no
sub-agents. **No GPU anywhere in this run**: no CUDA/HIP binary built or run, no engine, no nvidia-smi; the
planner is pure arithmetic over machine facts, and every test is a CPU-only byte-count check. The plan's own
words: "A pure library ... `--plan` prints it; nothing is refused yet ... No GPU."

## 1. What the plan asked for, and what landed

PLAN-p2-planner.md (ref/PLAN-migration.md P2 item 8, ARCH 5.2 + CTX-3a, SPEC MEM-*/CTX-*, DECISIONS):

| Ask | Landed |
|---|---|
| A pure library: machine facts (VRAM per card, RAM, NUMA nodes, memory kinds, TTM limit, the Metal limit) + a config in; valid/invalid with the numbers per pool out | `src/mem/planner.hpp` - `maya::mem::plan()`: facts + demand + config in, `PlanResult` out (verdict, the pools, need vs have per device/node/kind, shortfall, largest term, suggestions). No allocation, no I/O, no device in the plan itself |
| The pools: weights, experts, K/V at full context x conversations, named overheads as constants until item 2 measures them | All four in `PlanResult`: `weights_must`, `expert_bytes` (sized VRAM/RAM/SSD), `kv_total`/`kv_window`/`kv_pinned`, `overheads`. The overheads are the named constants of today (activations 1.4 GiB + the 700 MiB reserve per card on Linux, the 3.0 GiB `--reserve-gib` on Metal); driver/workspace/graphs/comm are 0 until P2 item 2 measures them (D-007, MEM-3) |
| `--plan` prints it; nothing is refused yet | `src/mem/plan_main.cpp` - the `mem-plan` CLI: `mem-plan --plan FILE [--json]` prints the table (or the machine-readable form for P3's `--update` check, CTX-8/D-033) and exits 0 valid / 1 invalid / 2 usage. Nothing is refused: no admission change, no engine change, no load-time change - the exit code is the printed verdict. ARCH 3's `saguaro-<family> --plan <config>` ("runs the planner without loading weights") lands on the engine binaries in P3 (item 12's `--update` check runs the engine's own `--plan`, ARCH 5.2b; they need a GPU toolkit to build - the `strata-plan` precedent, `engines/qfn/src/plan/plan_main.cpp`, "what makes it testable without a GPU", is the planner on its own) |
| Table tests: the four production configs as fixtures | `tests/fixtures/mem_planner/{mangonel,mortar,paul,mac}.txt` + `tests/mem_planner_test.cpp`'s table test - each fixture's verdict and numbers pinned (section 4) |
| REPORT with each fixture's verdict + numbers, "Rules checked" | This report (sections 4, 6) |

The task plan frames this as PLAN-migration P2 item 8; the table tests and this report also discharge P2 item
9 ("The planner report on all four production configs: valid/invalid with numbers (rv-Q4)"). PLAN-migration's
P2 exit names that report `REPORT-planner-production.md` - this report is that content under the name
PLAN-p2-planner.md gives, for the VER-6 conformance review ("a review lists every one as done (commit) or
missing").

Decisions taken inside the plan's bounds, recorded here:

- **`maya::mem`, not `saguaro::mem`** - ARCH's `saguaro::mem` Planner is `maya::mem` in today's tree, by the
  p1-gpu-fake precedent, verbatim from that job: "ARCH's gpu::fake is maya::gpu::fake in today's tree; the
  library target leaves this guard when the runtime's first consumer lands" (saguaro/q1-p1-gpu-fake's
  CMakeLists.txt; its REPORT-p1-gpu-fake.md: "ARCH's `gpu::fake` is `maya::gpu::fake` in today's tree (the
  top-level project's namespace)"). The fake layer is not in this branch off 1.3.10. The library target
  (`maya_mem_planner`, INTERFACE) sits under `MAYA_BUILD_TESTS` like `maya_gpu_fake` did; it leaves the
  guard when P3's load becomes its first consumer.
- **The library is header-only** - pure arithmetic; the `maya_plan`/`maya_artifact` precedent (a header-only
  boundary cannot introduce a duplicate-symbol bug into validated code).
- **The fixture format is the library's own** (`key value` lines, `#` comments) - the tree's one JSON reader
  is the .strata manifest parser (`src/strata_fmt/sf_json.h`, ported from Strata's `ink_json.h`), not a config
  reader, and production configs are JSON read by the setup/load work (ARCH 4; P2a item 6's
  `config/settings.toml`). The format is the test's and the standalone CLI's single minimal input, and it
  carries comments JSON cannot.
- **The Mac fixture's shape** - the plan names none for the Mac; the fixture uses docs/METAL.md's documented
  defaults: context 1048576 ("32K to 1M, 1M recommended") and parallel 2 ("1 to 3 (default 2)"). See open
  question 1.

## 2. Files and commits

| Commit | Files | What |
|---|---|---|
| `a697621b0f` | `src/mem/planner.hpp` (new), `CMakeLists.txt` | Step 1: the library - facts/demand/config structs, `plan()` (ARCH 5.2's arithmetic with CTX-3's/CTX-3a's capacity rules and D-019's figures), `parse()`, `to_string()`/`to_json()`; `maya_mem_planner` under `MAYA_BUILD_TESTS` |
| `d83d217d29` | `tests/fixtures/mem_planner/*.txt` (4 new), `src/mem/plan_main.cpp` (new), `src/mem/planner.hpp`, `CMakeLists.txt` | Step 2: the four production fixtures (every figure cited to its in-tree source in the file headers), the `mem-plan` CLI, the `mem_plan` target; the parse fix the CLI flushed out (the value reader read the whole stream instead of the line's fields) |
| `f0167a1046` | `tests/mem_planner_test.cpp` (new), `src/mem/planner.hpp`, `CMakeLists.txt` | Step 3: the test module - 183 checks; two bugs it flushed out, fixed here (`kMiB` was 1024 instead of 2^20, so the caps' MiB→bytes conversion was 1024x small; the test's own fixture reuse accumulated devices across fixtures); the `mem_planner_test` target with `WORKING_DIRECTORY` at the source root |
| this commit | `REPORT-p2-planner.md` | Step 4: this report |

No other file is touched: `serve/`, `engines/`, `saguaro.py`, `setup.py` and the Python fit tools are all
untouched (the planner is a new library beside them; P3 wires it into the load, P11 deletes the fit models).

## 3. What the planner computes (ARCH 5.2, CTX-3, CTX-3a, D-019)

```
capacity(d)       = vram(d) - named overheads(d) - vram_cap cut(d)
capacity(h)       = min(MemTotal, cgroup) - max(4 GiB, 10 %) - ram_cap_mib - host overheads   (swap never counts)
capacity(h, node) = the node's share of that (CTX-3a: each card's pinned K/V on its own node)
capacity_pinned   = capacity(h), and on ROCm min(capacity(h), TTM pages_limit)
unified (Apple)   = min(pool - OS allowance, recommendedMaxWorkingSetSize, the raised iogpu.wired_limit_mb)
valid <=>         every d: must(d) + guar(d) <= capacity(d);  every node: its pinned share <= its capacity;
                  pinned total <= capacity_pinned;   (unified: the one pool holds must + the whole K/V)
```

- **The K/V pool** is `G x max_context x kv_bytes_per_token` (G = `full_context_conversations`, default
  `parallel`): with `--kv int8` the whole K/V sits in pinned RAM as it fills and the newest `kv_resident_cells`
  (32768, `KV_RESIDENT`) of each layer also sit on the cards - so the pool is counted once against the pinned
  host capacity and its VRAM window against each card. On Metal the K/V is q8_0 + the indexer's key (13600
  B/token) and lives in the one pool, counted once.
- **The experts are a cache, never a validity term** (CTX-3: the guarantee is the context x G, the weights that
  must stay, the fixed overheads and the vision loan): they are sized into what is left - the card's room after
  the guarantee, then the pinned room after the K/V (TTM-bound on ROCm), then the SSD. That is why every
  production host still runs at any expert count, and it matches the fit table's own verdicts (section 4).
- **The invalid output is CTX-3's**: need vs have per device, per node and per kind, the largest term, the
  shortfall, and the suggestions - the largest G at this context, the largest context at this G, and the pair
  closest to the request (product bounded by the request's; validity is monotone in G and context, so each axis
  is a binary search over the same pure `core()`; equal products tie to the larger G).
- **The node-share split is exact** through a portable `mul_div` (the product needs more than 64 bits; the tree
  has no `__int128` - MSVC lacks it and the engines build with it).
- **The vision loan (D-031)** has its seam (`vision_loan_bytes`, counted on the lending card) at 0 until
  MEM-13's `vision-memory.json` measures it.

## 4. The four fixtures: verdicts and numbers

The model is Qwen4-35B-A3B UD-Q4_K_XL on all four hosts (the production model in ref/SPEC-saguaro.md's PERF-3
rows). Demand, shared: the model GGUF 24719106144 B (tools/qwen4/models.json; the 11.5 GB n-gram table is a
separate file read from RAM/SSD, never VRAM - not a pool); the dense share the catalog geometry's own
`dense_fraction` estimate (routed = 40x8x3x2048x512 = 1006632960 params; dense = 3e9 - routed; fraction
1993367040/35e9) → weights_must 1407835755 B (1.31 GiB), experts 23311270389 B (21.71 GiB); K/V 10560 B/token
on CUDA/HIP (10 QSA layers x 1056 - qwen4_fit's `KV_BYTES_LAYER`, the figure paul-kv-180k-2's report pins) and
13600 B/token on Metal (q8_0 + the indexer's key - qwen4_fit's `metal_kv_gib`, METAL.md's "13.3 KB a cell");
resident window 32768 cells. Machines from tools/qwen4_fit.py's HARDWARE table; config shapes from the plan
("mangonel 4xT4 16x1M, mortar 9070 XT 2x1M, Paul P40 2x512K") and docs/METAL.md for the Mac. Every figure is
pinned by `tests/mem_planner_test.cpp` (exact bytes, section 5).

### mangonel - 4x T4, 251 GiB RAM, 2+2 sockets, 16 x 1M - **VALID**

```
K/V pool 165.00 GiB (pinned host 165.00, VRAM window 5.16)   weights 1.31   experts 21.71 -> VRAM 21.71 / RAM 0 / SSD 0
overheads 8.33 GiB (4 cards x 2.08)   host capacity 225.90 GiB (251 - floor(10 %))
device 0..3   need 1.62 GiB, have 12.92 GiB   ok          (15 GiB - the 2.08 GiB overheads; the even weight/window split)
node 0, 1     pinned K/V 82.50 GiB, have 112.95 GiB   ok  (the 2+2 split: two cards per node)
pinned total  165.00 GiB vs 225.90 GiB   ok
```

Cross-check: every expert in VRAM - the fit table's own 4x T4 "VRAM" verdict for UD-Q4_K_XL (docs/MODELS.md).
The 16-conversation guarantee is host-heavy (165 GiB of pinned K/V) and the cards carry it easily - the shape
the live box runs (parallel 8, qfn_fit's SPLIT_PARALLEL note; parallel does not enter the memory plan, G does).

### mortar - RX 9070 XT 16 GiB, 96 GiB RAM, TTM 49 GB, 2 x 1M - **VALID**

```
K/V pool 20.62 GiB (pinned 20.62, window 0.64)   weights 1.31   experts 21.71 -> VRAM 11.96 / pinned RAM 9.75 / SSD 0
overheads 2.08 GiB   host capacity 86.40 GiB (96 - max(4 GiB, 9.6 GiB))   pinned capacity 45.63 GiB (the TTM line)
device 0   need 1.96 GiB, have 13.92 GiB   ok
node 0     pinned K/V 20.62 GiB, have 86.40 GiB   ok
pinned total  20.62 GiB vs 45.63 GiB   ok   (CTX-3a's TTM check: the pinned kind is at most pages_limit)
```

Cross-check: experts split VRAM + RAM tier - the fit table's "VRAM + RAM" for the 9070 XT. The TTM line binds
below the host (45.63 < 86.40) and still leaves 25.0 GiB of pinned room after the K/V.

### Paul - Tesla P40 24 GiB, 32 GiB RAM, 2 x 512K - **VALID**

```
K/V pool 10.31 GiB (pinned 10.31, window 0.64)   weights 1.31   experts 21.71 -> VRAM 19.96 / pinned RAM 1.75 / SSD 0
overheads 2.08 GiB   host capacity 28.00 GiB (32 - the 4 GiB floor)
device 0   need 1.96 GiB, have 21.92 GiB   ok
node 0     pinned K/V 10.31 GiB, have 28.00 GiB   ok
pinned total  10.31 GiB vs 28.00 GiB   ok
```

Cross-check: experts VRAM + a 1.75 GiB RAM tier - the fit table's "VRAM + RAM" for the P40. Note what this
says about the paul-kv-* history: the 164K/180K struggles were the old slot-based admission's, not the
guarantee's - CTX-3 asks that the guarantee physically exist, pinned or not, and with `--kv int8` the whole K/V
sits in pinned RAM as it fills.

### the Mac - M2 Max 32 GB unified, 25.00 GiB working set, 2 x 1M - **INVALID** (the CTX-8/D-033 case)

```
K/V pool 26.56 GiB   weights 1.31   overheads 3.00 (--reserve-gib)   experts 21.71 -> SSD 21.71 (streamed)
unified capacity 25.00 GiB = min(32 - 7 [macOS], 25.0 [recommendedMaxWorkingSetSize], wired not raised)
unified pool   need 30.87 GiB, have 25.00 GiB   ->  VERDICT: invalid - short 5.87 GiB (largest term: unified K/V)
suggestions:  largest G at this context: 1 | largest context at this G: 816708 | nearest pair: 2 x 816708
```

The K/V alone (26.56 GiB) is past the working set. This is exactly the rv-Q4/D-033 case the P2 exit exists
for: "Invalid ones go to the manager before P3 ships, with the CTX-8 offer text ready" - the offer here is
(1) the suggested valid context 816708 at 2 conversations (or 1 at the full 1M), (2) `force_config: true`,
(3) cancel. The trained context 262144 would be valid - need 10.95 GiB (K/V 6.64 + weights 1.31 + the 3.00
reserve) against the 25.00 GiB working set, leaving 14.05 GiB for the expert arena (14.05 of the 21.71 GiB of
experts resident, 7.66 streamed); METAL.md's setup sizes this Mac's arena to 13.4 GiB (14.4 GB), pictures
counted, and the 240K read was measured with it (open question 1).

## 5. Tests run and their results

CPU-only, the plan's one test module, run one at a time:

- **`mem_planner_test`: 183 checks OK** (direct run, then `ctest -R mem_planner_test` 1/1 - the same module,
  its registered run). Build: `cmake -B scratch/build-p2-planner -G Ninja -DMAYA_BUILD_TESTS=ON
  -DMAYA_NATIVE_EXPERTS=OFF` (no CUDA/HIP/SYCL; NATIVE_EXPERTS off - no network fetch) configure rc 0;
  `ninja mem_plan mem_planner_test` rc 0; `g++ -std=c++20 -Wall -Wextra -Werror -Isrc -fsyntax-only` over the
  header, the CLI and the test clean. No other test module was run (the plan names none).
- What the 183 checks cover: the helpers' arithmetic (`mul_div` exact against small-reference arithmetic and
  saturating past it; `even_split` sums exact; `sub_sat`); **ARCH 5.2's own three tests** - the 8 x 1M config
  on a fake 8 GB GPU + 16 GB RAM host rejected with its numbers (short 75698798592 B, the card alone fitting
  its must + window; suggestions 1 / 152520 / pair 8 x 152520, each pinned maximal by re-planning at the
  suggestion and one past it), the asymmetric two-node host where only node 1 is full rejected for node 1
  (node 1 keeps 596523236 B, the split K/V asks 1384120320 of it; even one conversation's split overflows it,
  so no G helps at this context and the fitting context at G=2 is 56488), and the fake ROCm host with TTM
  49 GiB rejecting 60 GiB of pinned K/V (the host and node both fit - the TTM line alone is the refusal, and
  without it the same plan is valid); the Metal capacity as the min of the three terms (the wired limit binding
  only when raised, the OS allowance off the pool first); the user caps (MEM-10) lowering card and host
  capacity; the vision loan (D-031) on the lending card; G defaulting to parallel; the window capped at the
  context; the cgroup limit as the room when smaller; the parser's round trip and its six refusals;
  `to_json`/`to_string` carrying the verdict; and the table test pinning the four fixtures' verdicts and
  exact byte counts (section 4).
- **`mem-plan` run on the four fixtures**: mangonel/mortar/Paul exit 0 (valid), the Mac exit 1 (invalid) -
  the outputs in section 4, kept under `scratch/p2-planner/*.plan.txt`.

## 6. Rules checked

- **CTX-3** (config validity: the guarantee physically exists; invalid with the numbers + a suggestion) -
  the planner IS this rule's computation; the test pins the rule's own example (8 x 1M on 8 GB + 16 GB) and
  the suggestion maximality on three configs.
- **CTX-3a** (capacity per place and kind: per NUMA node, pageable vs pinned separate, ROCm TTM, the Metal
  min-of-three) - the node check, the pinned capacity, the TTM test and the Metal test each pin it.
- **MEM-4** (load-time plan: `must + guarantee <= capacity - headroom` per device, per node, per kind; prints
  the guaranteed context x G and the table) - the library computes exactly this and `--plan` prints it; the
  load-time use is P3's.
- **MEM-10** (the user caps `vram_cap_mib`/`ram_cap_mib` lower capacity for the planner) - pinned.
- **D-019** (host capacity = min(MemTotal, cgroup) - max(4 GiB, 10 %) - ram_cap_mib; unified minus the OS
  working set; swap never counts) - the formulas, pinned (the 4 GiB floor case, the 10 % case, the cgroup case).
- **D-031** (the planner counts the vision tower's peak loan inside the guarantee) - the seam exists and is
  counted on the lending card; 0 until MEM-13 measures it (open question 3).
- **D-033/CTX-8** (the planner reports valid/invalid with numbers on all four production configs; the
  machine-readable form for the update check) - section 4 is the report; `--json` is the form.
- **VER-1's rule tags**: this tree has no P0 spec infrastructure yet (no `spec.lock`, no `tools/spec/trace.py`
  - P0 item 1 lands them); the `@rule` tags for CTX-3/CTX-3a/MEM-4/MEM-10 wait for it, the same position
  p1-gpu-fake's report recorded ("this tree has no spec.lock / tools/spec yet, so the new tests carry no
  @rule tags"). Until then the test file's header names the rules it pins.
- **The process rules**: worktree-only (relative paths; no path outside; scratch/ for temp files and outputs);
  no GPU (no CUDA/HIP binary, no engine, no nvidia-smi); one commit per step with named-path adds (no
  `git add -A`); no `git stash`; no sub-agents; no questions asked; the plan's one test module run one at a
  time; no attribution lines; `serve/qfn_engine.py` untouched (nothing generated from it changed).

## 7. GPU tests owed to the manager

None owed to merge - nothing here touches a GPU and the library has no runtime consumer yet. Listed for the
record, in the order they fall due:

1. **The live production configs through `mem-plan --plan`** on each host (the fixtures here are reconstructed
   from the tree's own machine table - tools/qwen4_fit.py's HARDWARE row per host - because the live configs
   live outside this worktree; the live figures may differ in detail: mangonel's parallel, the Mac's context,
   mortar's actual TTM pages_limit). The manager can run the built `mem_plan` against each host's config
   exported to the fixture format.
2. **P2 item 2's named-overhead measurement** (D-007/MEM-3: driver delta, cuBLAS/hipBLASLt workspace, graph
   pools, NCCL/RCCL, vision runtime at load) replacing the constants - a card run per host; the verdicts here
   are insensitive at the margin (mangonel has 11.3 GiB/card of slack; the Mac's invalidity is 5.87 GiB past
   the pool and overheads can only widen it).
3. **P3's load-time use**: the engine's load runs the same `plan()` and stops on invalid (ERR-12) - a card run
   per host, and the GM gate's per-config reconcile (ARCH 5.1) reading the plan table.
4. **R26** (NUMA-blind placement slowing DMA across QPI) is guarded by "per-node capacity + HostArena per
   node (CTX-3a); G3 on mangonel (2+2 sockets)" - that G3 is the card-side witness for the even per-node
   split this fixture assumes.

## 8. Open questions

1. **The Mac's production context.** The plan names no shape for the Mac; the fixture uses docs/METAL.md's
   documented defaults (1M recommended, parallel 2) and comes out invalid - which is the honest CTX-3 answer
   for that shape and the CTX-8 case the exit exists for. But if the live Mac config runs 262144 (the trained
   context, the measured 240K read), it is valid: need 10.95 GiB against the 25.00 GiB working set, 14.05 GiB
   left for the expert arena (the planner keeps 14.05 of the 21.71 GiB of experts resident, the rest
   streamed). METAL.md's setup sizes this Mac's arena to 13.4 GiB (14.4 GB) with pictures counted, and the
   240K read was measured with a 14.4 GB arena - the two land within ~0.7 GiB by different arithmetic
   (METAL.md's sizing counts the picture tower and the grow margin the fixture's flat 3.00 GiB reserve does
   not). The manager should confirm the live config's context before any CTX-8 offer text goes out; the
   fixture and the test pin the 1M shape as documented.
2. **The dense/expert split is an estimate.** The catalog geometry's `dense_fraction` (qwen4_fit.py: the
   active parameters less the routed a token uses, over all of them) stands in until the engine's
   `ModelSpec::describe` (ARCH 3) reads the split from the artifact; the tree carries no measured dense
   figure for Qwen4. The split moves the expert tier sizing, not any verdict here (every card has gigabytes
   of slack past its guarantee).
3. **The named overheads are today's constants.** Activations 1.4 GiB + the 700 MiB reserve per card (Linux),
   3.0 GiB `--reserve-gib` (Metal); driver/workspace/graphs/comm are 0. P2 item 2 measures them at load
   (D-007); until then the planner is optimistic by whatever they turn out to be - bounded above by the
   slack in section 7 item 2.
4. **mangonel's per-node MemTotal is the even 2+2 split** - the tree carries no per-node meminfo figure. An
   uneven split moves the node capacities by a few GiB; the 30.45 GiB/node of slack (112.95 vs 82.50) absorbs
   any real 2+2 asymmetry, and R26's G3 is the witness.
5. **mortar's TTM figure**: CTX-3a names "49 GB on mortar" (decimal); the fixture uses 49e9 B. If the live
   pages_limit differs, the pinned-capacity number moves; the verdict does not (20.62 GiB of pinned K/V is
   far under either reading, and the expert RAM tier's 9.75 GiB sits inside the room it leaves).
6. **The pair suggestion's tie-break** (equal product → larger G) is this item's policy choice; CTX-3 names
   "the pair closest to the request" without one. The larger G keeps more conversations at a shorter context,
   which suits the agent traffic; a manager call changes one comparison in `plan()`.
7. **The even layer split** (weights, window and pinned K/V split evenly across cards) is P2's model; the
   live split's exact stage sizes (the "11,24,36" shape for Flash-Next) are a placement detail P5's
   engine-side placement owns. An uneven split moves per-device needs by a few hundred MiB - inside every
   slack here.
8. **The fixture format is the library's own.** The tree's JSON reader is the minimal .strata manifest parser
   (`src/strata_fmt/sf_json.h`) - not a config reader; production configs are JSON, and reading them is
   P2a's/P3's config work (ARCH 4; P2a item 6's `config/settings.toml`). If P3's `--update` check wants real
   configs read directly, the config reader lands with that work - or the caller exports configs to the
   fixture format. P11's setup (item 2: "fit = `--plan`", deleting the six Python fit models) is where the
   config-to-planner path settles.

(End of REPORT-p2-planner.md)