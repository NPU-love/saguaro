# REPORT-p3-plan-at-load - 1.4 P3 item 1: the P2 planner at load + `saguaro-qfn --plan`

Base: `saguaro/q1-int-p3a` (manager 12-16). CPU-only. Branch: `saguaro/q1-p3-plan-at-load`, three commits:

| commit | step | what |
|--------|------|------|
| `f96bec7a28` | 1 (pure half) | `strata/core/load_plan.hpp` - the verdict, the lines, the constants, the fact parsers - over the P2 planner (`saguaro::mem`), with `load_plan_test.cpp` (34 checks) and its CMake seat |
| `f2b468c914` | 2-3 (engine) | generate.cpp: the facts probes, the demand (Q16), the two moments at load (the physical gate + the guarantee point), the `--plan` CLI, `--vision-loan-mib`; `NativeDense::served_weight_bytes`; the Metal CMake include path |
| `3740e7bba6` | 4 (server + pins) | `/health` carries `over_allocated`; `serve/test_paul_kv_180k.py` gains `PlanAtLoadPins` (the rc5 WARNING pin stays) |

Steps 1-3 share generate.cpp's wiring (the probes feed both the load's plan and `--plan`), so they went in
as one engine commit; step 4 is the server and the tests. No test weakened; the rc5 pin is untouched.

## The manager's override (ref/DECISIONS-ken-p3.md, Ken 12-16)

The plan's text (and P3-BREAKDOWN Q3) says "invalid -> stop". The manager's note overrides it, and the
override is what shipped: **an over-allocated context is NEVER refused at load or in setup.** The config
loads; the load line warns with the numbers; `/metrics` + `/health` carry `over_allocated`; only the model
that **physically cannot run** - the weights that must stay past a card's capacity after the named
overheads and the user's caps (PLAT-5, ERR-12) - stops, with the one `config_invalid` line, before the
weights load. Two consequences for this branch:

- Plan step 4's "change the rc5 WARNING to the stop deliberately" is **not done** - the rc5 WARNING
  (`generate.cpp:8093-8100`, pinned at `serve/test_paul_kv_180k.py:286`) stays exactly as 1.3.10-rc5 left
  it, and its pin passes unchanged. The new behavior is pinned **beside** it (`PlanAtLoadPins`).
- The Monitor page's red unbacked segment and top notice (1.3.11's `ctx-bar-unbacked` /
  `ctx-overalloc-notice`) are **not in this tree** and out of scope here; this branch delivers the flag
  they will read.

`force_config` (CTX-7) stays a p3-force hook: the planner has no `forced` field yet (ARCH 5.2a) and nothing
at load needs one - an invalid plan warns and flags, it does not stop.

## What changed

### Step 1 - the pure glue (`f96bec7a28`)

`engines/qfn/include/strata/core/load_plan.hpp` (new, pure: no GPU, no I/O, no allocation beyond the
result - the `kv_ctx_guarantee.hpp` pattern):

- `LoadVerdict { kValid, kOverAllocated, kPhysicallyInfeasible }` and `load_verdict()`: the physical-fit
  test and nothing else refuses - some `DeviceLine.must > capacity` is infeasible; otherwise the planner's
  `valid` splits valid / over-allocated. **A plan with no device lines at all (the facts are wrong) is never
  a refusal** - it reads as over-allocated, the warn-and-go side: a box the probe could not read loads as
  1.3.10 did.
- `config_invalid_line()` - the one ERR-12 line: need vs have per device, per node and the pinned total
  (one line per short kind, `;`-joined), the largest term, and the suggestions (largest G at this context,
  largest context at this G, nearest pair) when any G or context saves it; when none does, the line says so
  ("no G or context saves it - the weights that must stay do not fit").
- `over_allocated_line()` - the warning's numbers: the guarantee asked for, the room, where the shortfall
  is largest, the way out ("the load goes on (the config loads, flagged over_allocated)").
- `guaranteed_line()` - OBS-4's line: what the load proved the machine holds.
- The named-overhead constants (D-007, MEM-3): `kActivationOverheadBytes = 1503238554` (1.4 GiB, qfn_fit's
  `ACTIVATIONS_GIB`, the figure the production fixtures carry) and `named_overhead_device_bytes(reserve)` =
  that plus `--vram-reserve-mib` - `named_overhead_device_bytes(700) == 2237241754`, the fixtures'
  `overhead_device` exactly. **Stopgap until P2 item 4 wires `load_overheads.hpp`'s meter** (nothing calls
  the meter yet); the host side stays 0 until then (the fixtures carry none).
- The fact parsers (pure; the sysfs/driver readers are the caller's): `parse_meminfo_total` (MemTotal kB ->
  bytes, serves /proc/meminfo and the node meminfo files), `parse_ttm_pages_limit` (the page count),
  `parse_wired_limit_mib` (MiB -> bytes). Malformed or absent reads **0 - unknown, never a wrong number**;
  the term then does not bind.

`engines/qfn/src/core/load_plan_test.cpp` (new): 34 CPU checks - the parsers' edges, the constants against
the production fixtures, Paul's 2x512K valid, 4Mx2 over-allocated **never refused**, 30 GiB weights and a
`vram_cap_mib` under them physically infeasible, the Mac's 2x1M over-allocated (Q15), wrong facts never a
refusal, the three lines' numbers. CMake seat beside `settings_file_test` under `SAGUARO_BUILD_TESTS`
(`engines/qfn/CMakeLists.txt:546-548`; the `runtime/mem/include` path is already the tree's, p2-route-allocs).

### Steps 2-3 - the engine (`f2b468c914`)

**The facts** (generate.cpp's anonymous namespace, `generate.cpp:3326-3471`) fill `saguaro::mem::
MachineFacts`:

- `probe_card_facts` (CUDA/HIP): each card's **total** VRAM (`cudaMemGetInfo`'s total - the driver's own
  figure, the plan's "per card total VRAM") and its NUMA node (`numa_place.hpp`'s `device_numa_node`, -1
  unknown; the card's pinned K/V share is checked on that node, CTX-3a). The current device is restored. A
  card the driver cannot read is skipped; no cards at all is the planner's invalid-by-absence, which the
  glue never refuses on.
- `probe_host_facts`: MemTotal + the cgroup limit (the platform and `expert_source.hpp` readers - the
  tightest limit of the group and its ancestors), the per-node MemTotal shares (the node meminfo files;
  empty = one node), the ROCm TTM `pages_limit` (CTX-3a: DMA-pinned host memory is at most it;
  `/sys/module/ttm/parameters/pages_limit`, else amdgpu's; pages x the page size, 0 = unknown). Linux only;
  elsewhere they stay 0/empty (the planner's defaults).
- `probe_metal_facts` (`SAGUARO_GPU_METAL`): the three CTX-3a figures - the pool (`hw.memsize`; on Apple
  the RAM **is** the pool, counted once), the OS allowance (the engine's own macOS keep-free,
  `arena_budget.h`'s `arena_keep` - the one place that formula lives, so the plan cannot drift from what
  the engine keeps beside macOS; `engines/qfn/metal/CMakeLists.txt` gains that include path), the
  recommended working set (the Metal runtime's `cudaMemGetInfo` total **is**
  `recommendedMaxWorkingSetSize`) and the raised `iogpu.wired_limit_mb` (`sysctlbyname`, 0 = not raised).

**The demand** (Q16 - the pack's real sizes, not qwen4_fit's estimate), `plan_demand()`:

- `weights_must_bytes` - the caller's: the manifest's before the weights move (`WeightTable::pool_bytes`
  with the load's skip set - the natively served matrices, the native head, the native embed - plus
  `NativeDense::served_weight_bytes`), the loaded tensors' after (the arenas' and the native dense
  projections' device bytes, the same figures the VRAM lines count).
- `NativeDense::served_weight_bytes` (new, `native_dense.hpp:45` / `native_dense.cpp:253`): the whole
  model's served matrices - the same walk and filters as `served_names`/`weight_bytes_for` (eligible name,
  supported type, 2-D, each rounded to the granule) but reading the **GGUF headers only**: no canonical
  table, no device, no weights loaded. An estimate of the served set: a matrix `load` would refuse is
  counted here too - the load refuses it either way, with its own error.
- `expert_bytes` from `expert_layout().total` (the pack's real expert bytes); `kv_bytes_per_token` =
  `qsa_kv_bytes_per_cell(g) x n_qsa_layers` (the engine's own figure, 10560 B/token on Paul's Qwen4);
  `kv_resident_cells` = `o.kv_resident` as configured; `overhead_device_bytes` = the constants above;
  `vision_loan_bytes` = `--vision-loan-mib` (new flag; D-031, counted inside the guarantee; 0 = none
  measured, the term does not bind). **server.py's `vision_loan_args` already passed `--vision-loan-mib`
  (from `configs/vision-memory.json`); the engine lacked the flag - it reads it now.**
- `PlanConfig` from the engine's options and the settings block: the context, the rows (`--batch`), G
  (`full_context_conversations` - the sentinel the settings reader resolved against the config's
  "parallel"), the user's caps (`vram_cap_mib` per card, `ram_cap_mib`; MEM-10, a negative reads as none).

**The two moments at load** (both after the settings read; Ken 12-16's rule at both):

1. **The physical gate** (`generate.cpp:5441-5470`) - between the manifest's `pool_bytes` (5436) and the
   arena's malloc (5471, the first allocation the load makes): the plan over the manifest's demand.
   `kPhysicallyInfeasible` -> the one `config_invalid` line to stderr **and** the protocol
   (`ERR config_invalid: ...`), `return 1`, before the weights load. This is the load's only refusal.
2. **The guarantee point** (`generate.cpp:8107-8146`) - after the rc5 `guarantee_ctx_at_load` block
   (8078-8106, **unchanged**): the plan over the **loaded** pack's real sizes. Valid -> the plan table
   (`saguaro::mem::to_string`) and OBS-4's guaranteed line (stderr) + `INFO over_allocated=0` (serve).
   Over-allocated -> `WARNING:` with `over_allocated_line`'s numbers + `INFO over_allocated=1
   plan_shortfall_bytes=N` - and the load **goes on** (no return in the block; the pin checks it). The
   native head loads after this point and the manifest's estimate never counted it, so neither does the
   plan (documented at the block).

The INFO line is what the server carries: `serve/qfn_engine.py:1209-1212` and `serve/server.py:1886-1891`
parse INFO facts generically (multi-pair lines included), so **no driver change was needed** - `over_allocated`
(and `plan_shortfall_bytes`) flow into the engine's facts on their own.

**`--plan` (step 3)** (`generate.cpp:4043-4190`): `saguaro-qfn --plan --settings-file <config> [--json]` -
the planner on the machine's real facts and the config's demand, **no weights, no GPU kernels** (the device
facts are driver queries, not launches; `engines/qfn/src/plan/plan_main.cpp` is the precedent). Needs
`--settings-file` (usage error 2); the config's own args (`--max-context`, `--batch`/`--slots`, `--native`,
`--pack`) price the plan, an explicit argv flag winning; the geometry comes from the model's GGUF (a
canonical pack's is the compiled one). Exit **0 valid / 1 invalid / 2 usage or read error** - the printed
verdict, never a refusal. The JSON is `saguaro::mem::to_json`'s form (below).

### Step 4 - the server and the pins (`3740e7bba6`)

- `serve/server.py` `/health` (10705+; the flag computed at 10728): carries the engine's `over_allocated`
  flag - absent until the engine says it (an older engine's, or a load that has not planned yet).
  `/metrics` already carries it (and `plan_shortfall_bytes`) among the engine's INFO facts - no change
  needed there.
- `serve/test_paul_kv_180k.py`: the rc5 WARNING pin (`EngineSourcePins.test_the_load_proves_the_guarantee_
  and_refuses_the_config`, :286) **untouched and passing**; new class `PlanAtLoadPins` (5 tests) pins the
  new behavior at its sources: the glue + its CMake seat + the test's checks-OK line; the physical gate's
  position (between `pool_bytes` and the arena's malloc, the one verdict it checks, `config_invalid_line` +
  the protocol ERR + `return 1`); the guarantee point (the loaded sizes, the three lines, the two INFO
  forms, **no return in the block**); the `--plan` CLI (the flags, `--settings-file` required, the demand's
  parts, `to_json`, `return r.valid ? 0 : 1`, before `protocol_init`); `/health`'s flag. The module
  docstring's property list gains the p3-plan-at-load bullet.

## `--plan --json`'s shape (for p3-update-check, p3-setup-validity)

Exactly `saguaro::mem::to_json`'s form (`runtime/mem/include/saguaro/mem/planner.hpp:594`), one line, all
bytes integers, all booleans true/false:

```json
{"valid": true,
 "guarantee": {"conversations": 2, "context": 524288},
 "pools": {"kv_total_bytes": 0, "kv_window_bytes": 0, "kv_pinned_bytes": 0,
           "weights_must_bytes": 0, "expert_bytes": 0, "overheads_bytes": 0, "vision_loan_bytes": 0},
 "experts": {"vram_bytes": 0, "ram_bytes": 0, "ssd_bytes": 0},
 "unified": false, "unified_capacity_bytes": 0, "host_capacity_bytes": 0, "host_pinned_capacity_bytes": 0,
 "devices": [{"id": 0, "need_bytes": 0, "have_bytes": 0, "ok": true}],
 "nodes":   [{"id": 0, "need_bytes": 0, "have_bytes": 0, "ok": true}],
 "pinned":  {"need_bytes": 0, "have_bytes": 0},
 "shortfall_bytes": 0, "largest_term": "device 0",
 "suggestions": {"max_g": 0, "max_context": 0, "pair_g": 0, "pair_context": 0}}
```

`valid` is the planner's own verdict (the guarantee fits); the load's three-way `LoadVerdict` is the glue's
(`load_verdict()`), not in the JSON - a consumer that must tell over-allocated from physically-infeasible
reads `devices[].ok` (a false there with weights over capacity is the physical case). `unified` is true on
Apple's one-pool machines. `suggestions` are zero when nothing saves it.

## Test results (CPU-only, run one at a time)

| module | result |
|--------|--------|
| `mem_planner_test` (the planner's table test, rebuilt standalone; its root-ctest seat untouched) | **183 checks OK** |
| `mem-plan` CLI on the four production fixtures (`tests/fixtures/mem_planner/`) | **0 / 0 / 0 / 1** (paul, mortar, mangonel valid; mac over-allocated - the int-p3a precedent) |
| `load_plan_test` (the glue's CPU test, rebuilt from the current headers) | **34 checks OK** |
| `serve.test_paul_kv_180k` | **18 tests OK** (13 existing + 5 new; the rc5 pin among them) |
| `serve/server.py` `py_compile` | OK |

The engine's own code could not be compiled here (no CUDA/HIP toolkit): the new blocks and probes were
syntax-checked standalone against the fake CUDA shim (`src/gpu/fake/compat`, `-std=c++20 -Wall -Wextra`,
rc 0 - the engine is C++20, `engines/qfn/CMakeLists.txt:121`), and `native_dense.cpp` with the new function
(its one error is the pre-existing `cudaStreamWaitEvent` the shim lacks). The full builds are owed to the
manager below.

## GPU work owed to the manager (none run here - no GPU, no engine, no `nvidia-smi`)

1. **Builds**: the engine on CUDA (Paul's sm_61 P40 and the CUDA boxes), HIP gfx906, and Mac Metal (the
   `arena_budget.h` include path in `engines/qfn/metal/CMakeLists.txt` is new); `load_plan_test` under the
   engine's ctest (`SAGUARO_BUILD_TESTS`).
2. **CB1 - each production config loads valid**: on mangonel, mortar, Paul and the Mac,
   `saguaro-qfn --plan --settings-file <config>` -> exit 0 and the plan table; then a real load -> the
   guaranteed line + `INFO over_allocated=0`, and `/health` / `/metrics` carrying `over_allocated: 0`.
3. **The impossible config stops with its numbers**: on each box, a config whose weights that must stay do
   not fit a card after the overheads and the caps (e.g. `vram_cap_mib` under the weights) -> the one
   `ERR config_invalid: ...` line (stderr **and** the protocol), exit 1, **before the weights load** (the
   arena is never allocated).
4. **The over-allocated config warns and flags, never refuses** (Paul 4Mx2 is `load_plan_test`'s case): a
   real load at an over-allocated context -> the `WARNING:` line with the numbers, `INFO over_allocated=1
   plan_shortfall_bytes=N`, the load goes on, `/health` + `/metrics` carry `over_allocated: 1`.
5. **`--plan --json`**: the JSON parses and its figures match the table's; feed it to p3-update-check and
   p3-setup-validity when those branches land (the shape above is theirs to read).
6. **The TTM `pages_limit` unit** on the ROCm box (pages x the page size; the reader takes
   `/sys/module/ttm/parameters/pages_limit`, else amdgpu's) and the **Metal figures** on the Mac
   (`hw.memsize` pool, `arena_keep` allowance, `recommendedMaxWorkingSetSize`, `iogpu.wired_limit_mb` -
   0 when not raised).
7. **The overhead constants against measured loads**: `named_overhead_device_bytes(700) == 2237241754` is
   the fixtures' constant (activations 1.4 GiB + the 700 MiB reserve) until P2 item 4 wires
   `load_overheads.hpp`'s meter - verify it against a real card's measured deltas.
8. **The vision loan on a real card**: `--vision-loan-mib` from `configs/vision-memory.json` (the server's
   `loan_args` already passed it) - verify it is counted inside the guarantee (D-031).

## Open questions for the manager

1. **Canonical packs' `--plan` weights**: the manifest's demand reads the pack's `index.txt`
   (`WeightTable::pool_bytes`). Production packs are native (the skip set empties the arena of the natively
   served matrices); if a **canonical** pack's `index.txt` carries expert rows, `--plan`'s `weights_must`
   would overcount them (the canonical expert bytes ride `expert_bytes` separately). Legacy path, no
   canonical pack in the tree to check against - left as is; the load's own gate shares the figure, so the
   two agree by construction.
2. **`kv_resident_cells` = `o.kv_resident` as configured**: 0 (the default before the setup wires it) reads
   as a 0-cell window - conservative (the planner charges the whole K/V pinned to host regardless of the
   window). The elastic-window figure is not read yet; a stopgap until the planner grows the field.
3. **The native head at the guarantee point**: it loads after the plan runs and the manifest never counted
   it, so neither does the plan (documented at the block). If a future change moves the head earlier, the
   demand must follow.
4. **The rc5 WARNING pin**: kept per the manager's override; if 1.4's setup work later turns the warning
   into a stop for some configs, the pin's comment (:285, "1.3.x, Ken 12-16: a warning") is the place to
   revisit.
5. **`serve/qfn_engine.py`**: untouched - the INFO parsing is generic in both drivers, so the flag flows
   without it. (This tree has no `engines/qfn/serve/server.py` nor `tools/saguaro/extract_qfn_engine.py`;
   per int-p3a's review, `3b064de7d9` made `serve/qfn_engine.py` the source.)

## Rules checked

- **No GPU anywhere**: no CUDA/HIP test binary, no engine build, no `nvidia-smi`; the engine's code was
  syntax-checked against the fake CUDA shim only; the card steps are listed above.
- **Worktree containment**: relative paths only; every temp and build artifact under `scratch/` (the test
  binaries, the syntax-check wrappers); nothing written outside the worktree.
- **The plan's test modules only, one at a time**: mem planner tests (183 + the CLI's 0/0/0/1), the glue
  test (34), `serve/test_paul_kv_180k.py` (18) - in that order, each its own run.
- **Commit after each step**, `git add` of the named files only (never `-A`), no Co-Authored-By /
  Claude-Session / Assisted-by lines; the report force-added past the shared `info/exclude` that names
  `REPORT-*.md` (the house way, int-p3a's precedent).
- **The manager's override applied** (ref/DECISIONS-ken-p3.md): over-allocation warns and flags, never
  refuses; only the physically impossible stops; the rc5 pin stays.
- **No test weakened**: the rc5 WARNING pin and every existing test pass unchanged; the new pins are
  additive. No `cd`, no `git stash`, no `pkill -f`; no sub-agents; no questions asked (unattended).
- **`serve/qfn_engine.py` not hand-edited** (it was not needed - see open question 5).