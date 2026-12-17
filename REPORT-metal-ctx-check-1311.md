# REPORT-metal-ctx-check-1311 - 1.3.11: the load-time context check runs (and prints) on Metal

Run: `saguaro-q1-metal-ctx-check-1311`, base `84a81a62e8` (the 1.3.11-dev line: 1.3.9 + p40-dense-f32-thresholds),
plan `PLAN-metal-ctx-check-1311.md`. No GPU touched: no CUDA/HIP test binaries, no engine run, no nvidia-smi -
every check below is CPU-only (g++ on this host) or a scratch compile. The Mac Metal build and the on-Mac load are
the manager's (the list below).

## What the plan asked, and what happened

The plan: v1.3.10 prints "the configured --max-context N is [not] guaranteed at load: ..." on CUDA/HIP
(`guarantee_ctx_at_load` ~7685, `kv_ctx_guarantee.hpp:54` on the 1.3.10 lineage) but the Mac's 1.3.10 load printed
no such line - only the Metal backend's own "the K/V at the configured context: 2 slots x 1048704 cells = 30.4 GB
... macOS compresses and swaps for it". Make the check run on Metal with unified memory's numbers, expose need/room
the way CUDA/HIP does so ctx-bar-unbacked's metric works on the Mac, test it.

**A fact the plan's premise needs, stated first:** this worktree is the 1.3.11-dev line, which forked from 1.3.9
(`6741fa171e`) *before* the 1.3.10 lineage's guarantee landed (paul-kv-180k item 3, `f4189040cb`, on
`saguaro/q1-rel-1310` and friends). The CUDA/HIP check does not exist in this tree at all - it reaches no backend
here yet, and will arrive with the 1.3.10 merge. The Metal side was therefore built Metal-native on this tree (its
own pure header beside `arena_budget.h`, the window's own figures), not by porting the CUDA/HIP block - so the
merge later has nothing to collide with on the Metal side (the CUDA/HIP block, when it merges, is inert on Metal:
its `checked` gate is false there, see step 1).

| plan item | commit | what |
|---|---|---|
| 1. find why the check is skipped on Metal | `408765821d` (empty - investigation only) | the findings, file:line, below |
| 2. run it on Metal with unified memory's numbers | `3b0a459075` | `ctx_check.h` + `Window::ctx_figures`/`window_ctx_figures` + the generate.cpp block: the same warning/guaranteed lines, never a refusal |
| 3. expose need/room the way CUDA/HIP does | `a5374e95e5` | the HMEM/KMEM gauge lines from the window's figures (`metal_kv_note` beside `kmem_note`) |
| 4. tests | `bd93eb4123` | `ctx_check_test.cpp` (26 checks, CPU) + the macos.yml qfn-metal job runs it + the doc rows |
| CHANGELOG bullet (1.3.11) | `7e3ba3cca8` | under the unreleased 1.3.11 heading |
| this report | (this commit) | force-added past the shared info/exclude (`REPORT-*.md`), the house way |

## Step 1 - why the check is skipped on Metal (file:line)

The check itself lives on the 1.3.10 lineage: `guarantee_ctx_at_load`
(`engines/qfn/include/strata/core/kv_ctx_guarantee.hpp:54` there) and its load block
(`engines/qfn/src/program/generate.cpp:~7685` on `saguaro/q1-rel-1310`). Three gates, the first two binding on a Mac:

1. **unified memory** - the verdict gate is `v.checked = f.known && f.max_context > 0 && f.reserved > 0`
   (`kv_ctx_guarantee.hpp:54`), and `reserved` is `qsa_kv_host_reserved_bytes()`: the KV-streaming **pinned host**
   K/V copies' reserve (`SAGUARO_KV_HOST_ELASTIC`; `host_elastic_on`'s `cudaHostRegister`/`cudaHostGetDevicePointer`
   probe, `src/core/layer.cpp:757`; the pools made at `layer.cpp:3507`). Metal pins no host copies - the window's
   K/V is unified memory, lazily backed as conversations grow (`Window::kv_resize`,
   `metal/src/engine/window.cpp:3362`; the K/V never refuses a request within `--max-context`, `5e736824f0`) - so
   `reserved == 0`, `checked == false`, and the block (which carries **no** backend guard - it runs, inert) prints
   nothing. The Metal line the Mac did print is the window's own (`window.cpp:1908` on the 1.3.10 lineage,
   `5e736824f0`; not in this tree's `add_slots`, `window.cpp:1879`): `slots x max_cells x kv_cell_bytes`.
2. **the RAM reading is Linux/Windows-only** - the block takes `cf.available = min(hm.available, hm.commit)` from
   `detail::host_available_memory`; its `__APPLE__` branch (`src/core/expert_source.cpp:473-482`) leaves `commit`
   at 0, so `available`/`room` would read 0 on macOS even with facts. Metal's own reading is `mac_avail_now()`
   (`arena_budget.h`'s `arena_avail`, `window.cpp:3292`) and its floor `arena_keep + arena_ple_reserve`
   (`arena_budget.h:80,109` - `kv_room`'s own rule, `window.cpp:3484`).
3. **the --serve path / the gauge** - the host tier the check keys on is serve-mode only
   (`qsa_set_host_elastic_main(o.serve)`, `generate.cpp:6621`), and the HMEM line the server's context bar reads
   for need (`serve/qfn_engine.py:1450-1457` -> `info["context_ram"]`; the sibling branch's `_context_unbacked`)
   is emitted only with elastic slots and a nonzero whole (`generate.cpp`'s `kmem_note`: `if (!eslots_on) return;`
   + `h[1] > 0`) - never on Metal, so ctx-bar-unbacked's metric has nothing to read on the Mac. (Its server-side
   room read is also `/proc`-based - `tools/host_mem.py` - and returns None on macOS; open question 1.)

## Step 2 - the check on Metal (`3b0a459075`)

- **`engines/qfn/metal/src/engine/ctx_check.h`** (new, 79 lines; the `arena_budget.h` pattern - pure arithmetic,
  no GPU, no allocation, testable without a Mac): `CtxFigures` (the window's numbers), `ctx_room` (available less
  the guard's floor, 0 at or under - `kv_room`'s own rule), `metal_ctx_check` -> `CtxCheckVerdict` (the CUDA/HIP
  `CtxVerdict`'s shape): `need` = slots x cells x per-cell bytes (the window's load line's figure), `room` =
  `ctx_room`, `fits` = `need <= room` (the CUDA/HIP boundary), `ctx_fits` = the largest context the room holds for
  the same slots, rounded **down** (never over-answering - the CUDA/HIP guarantee's rule), `why` = the one line in
  the guarantee's shape ("%.2f GB of K/V for the sessions at that context (%.2f GB room: what macOS can give less
  the keep floor)" - GB, the window's line's unit).
- **`engines/qfn/metal/src/engine/window.cpp`**: `Window::ctx_figures` (:3461 - the figures off the window:
  `max_cells_`, `slots_.size()`, `kv_cell_bytes()`; `held`/`per_slot` = the K/V buffer bytes now, `vram_parts`' kv
  per slot with the drafting slots' drafter sets attributed to the slot that drafts; `available` = `mac_avail_now()`;
  `keep` = `arena_keep + arena_ple_reserve`; `known` = the reading succeeded) and the `window_ctx_figures` seam
  (:3689 - false: the window is not up; the caller prints nothing, as the CUDA/HIP block prints nothing without its
  facts).
- **`engines/qfn/src/program/generate.cpp`**: the include + seam declaration in the Metal block at the top (:5, :9)
  and the check after the batch slots' init (:12495-12528, `#if defined(SAGUARO_GPU_METAL)` - the window's last
  load piece, so every session the server can hold exists): the 1.3.10-rc5 warning/guaranteed lines in the same
  shape, the consequence clause the Mac's truth - a conversation past the room "runs on memory macOS compresses and
  swaps for - slower, never refused" (the CUDA/HIP clause's "may be refused" is false on Metal: `5e736824f0`'s K/V
  never refuses a request within `--max-context`). **A warning, never a refusal** (the 1.3.10-rc5 rule; refusal +
  override wait for 1.4). The block sits inside the serve setup - the CLI single-shot path prints nothing (open
  question 5).

The plan's Mac case, through the arithmetic (the test pins it): 2 slots x 1048704 cells x 14494 B = **30.40 GB**
of K/V (the window's line prints 30.4 GB); 17.8 GB available less the 7.5 GB floor (arena_keep's 7 GB + the
n-gram reserve) = **10.30 GB** of room -> not fits -> the warning, with **355319** as the context the room holds
for the same two slots. A roomy box (80 GB available) prints the guaranteed line.

## Step 3 - need/room exposed the way CUDA/HIP does (`a5374e95e5`)

ctx-bar-unbacked reads need off the engine's HMEM line - which the Mac never emitted. `generate.cpp` now carries
the Metal figures in the same stdout lines the server already parses (`metal_kv_note`, :17012, driven by
`kmem_note`'s existing call sites - the load (:17077) and the serve loop's refresh points (:18184, :19443,
:24063, and after each request :29081) - re-emitted when the figures change):

- `HMEM <held> <whole> <slots> <per-slot bytes...>` - `whole` is the K/V at the configured context for every
  session (the figure the step-2 check judges; the server's `need`), `held`/per-slot the K/V buffer bytes the
  window holds now (the server's `held`, off need per its UPDATE 1). The lazily-backed start makes `held` small at
  load and growing with the conversations - exactly the growth the bar's red tail is for.
- `KMEM 1 0 0 <available> <room>` - one unified "card": device 0, no slot budget (Metal has none), `free` = what
  macOS can give now, `givable` = the room past the guard's floor (the plan's room; the sibling branch's UPDATE 1
  adds `givable` onto room).

A failed RAM reading prints HMEM but no KMEM (no room to claim). The parse shapes are the server's existing ones
(`serve/qfn_engine.py:1450-1470`; the fixtures `serve/test_dashboard.py`'s `QFN_HMEM`/`QFN_KMEM` pin the same
shapes - not re-run here, the plan names no serve module). **The server-side consumption on macOS is the context
bar branch's follow-up** (open question 1): its `ram_available_bytes()` is `/proc`-based and returns None there,
so the red tail stays hidden until that branch reads the engine's figures or grows a macOS path - the engine side
(the plan's step 3) is done.

## Step 4 - tests (`bd93eb4123`)

- **`engines/qfn/metal/tests/ctx_check_test.cpp`** (new, 139 lines; the `arena_budget_test` pattern - no GPU, plain
  arithmetic, exit 0 = every check passed): 26 checks - the plan's Mac case (need/room/ctx_fits exact, the why
  line's three figures), the roomy box that fits, the `fits` boundary (the room exactly the need fits; a byte under
  does not), `ctx_fits` rounding down (k x per-slot + (per-slot - 1) answers k, never k + 1), the room at/under the
  floor (0, never negative), the unchecked shapes (no reading / no window / no slots / no cells / no context / no
  per-cell), the solo slot (need 15.2 GB, ctx_fits 710638), and HMEM's whole == the check's need (the one figure
  the server reads).
- **`.github/workflows/macos.yml`**: the qfn-metal job's CPU tests step runs `ctx_check_test` beside
  `arena_budget_test` (the CMake glob builds it; the job's comment carries both).
- **`docs/design/arch14/gpuless-ci.md`**: the two rows that say what the qfn-metal job runs now name both tests.

### Tests run and their results (all CPU-only, one at a time)

| check | result |
|---|---|
| `g++ -std=c++20 -Wall -Wextra -Werror -O1` build + run of `ctx_check_test.cpp` | **26/26 OK, rc 0** |
| same under `-fsanitize=address,undefined` | **26/26 OK, rc 0** |
| negative control 1: `fits` `<=` -> `<` (scratch copy of the header) | rc 1 - the boundary check FAILs (as intended) |
| negative control 2: `ctx_fits` round-down -> up | rc 1 - three checks FAIL (as intended) |
| negative control 3: the room's floor clamp removed | rc 1 - the negative-room check FAILs (as intended) |
| Metal-path compile check on Linux: the step-2 block (:12496-12527) and the step-3 lambda (:17001-17036), extracted **verbatim by line range** from `generate.cpp` into a scratch TU against the real `ctx_check.h` with a stubbed seam | `-Wall -Wextra -Werror` clean; the run prints the warning line and both gauge lines, in the server's parse shapes (HMEM `237469696 30399831552 2 ...` -> pinned/whole/slots; `KMEM 1 0 0 17800000000 10300000000` -> w=4, device/total/free/givable) |

The scratch TU, the negative controls and their outputs live under `scratch/metal-ctx-check-1311/` (uncommitted).
`window.cpp` and the real `generate.cpp` need the Mac toolchain - the qfn-metal CI job (this push) and the
manager's Mac are their compile check (the list below). No serve/tools test module was run: the plan names none,
and nothing under `serve/` or `tools/` changed.

## GPU / real-box list for the manager

1. **The Mac Metal build** - the qfn-metal CI job compiles `engines/qfn/metal` (engine + every glob-built test,
   including the new `ctx_check_test`) on every push; a real Mac build + `saguaro-qfn --help` is the launch check.
2. **The Mac load, the plan's case** - a 1.3.11 Metal engine at 2 x 1M on the M2 Max prints the warning line at
   load (30.4 GB of K/V against the room the box's available reading leaves, with the context the room holds) and
   the HMEM/KMEM lines on stdout; a box with room prints the guaranteed line. The lines' figures against
   `vm_stat`/the window's own line are the check of the arithmetic on the real box.
3. **`ctx_check_test` through CI** - the macos.yml qfn-metal CPU tests step (runs on the push of this branch).
4. **A long-context run on the Mac** (optional) - the check prints and changes nothing: the K/V path
   (`kv_room`/`kv_resize`/`add_slots`) is untouched, so the 1.3.9-equivalent behaviour stands; a run confirms it.

## Open questions

1. **The context bar's server side on macOS** (the sibling `saguaro/q1-ctx-bar-unbacked` branch): its
   `ram_available_bytes()` is `/proc`-based (`tools/host_mem.py`) and returns None on macOS, so the red tail stays
   hidden even with the engine's HMEM/KMEM present. The fix is that branch's: read the engine's KMEM `givable`
   (now emitted on Metal) or grow a macOS RAM path (`vm_stat`'s free + purgeable + the file cache - the
   `arena_avail` rule). The engine side this plan asked for (step 3) is done.
2. **The 1.3.10 merge**: when the guarantee lineage merges into 1.3.11, its CUDA/HIP block (`generate.cpp:~7685`
   there) is inert on Metal (`reserved == 0` -> `checked == false`, nothing printed) - no double line. Two things
   for the merge owner: the block's `min(hm.available, hm.commit)` reads 0 on macOS (`__APPLE__` leaves `commit`
   0 - harmless while `reserved == 0`, wrong the day a Mac ever pins host copies), and consider
   `#if !defined(SAGUARO_GPU_METAL)` on that block so the Metal path is one check, not two. This tree's Metal
   block is `SAGUARO_GPU_METAL`-guarded and collision-free either way.
3. **The per-cell figure**: the test pins the arithmetic on 14494 B/cell (back-computed from the plan's "30.4 GB"
   at 2 x 1048704); the real `kv_cell_bytes()` is the model's (the p2-planner report's figure for Qwen4's Metal
   K/V is 13600 B/cell - q8_0 + the indexer's key). The engine prints its own; the test does not claim the model's.
4. **KMEM's Metal semantics** (`budget` 0 - no slot budget; `free` = macOS available; `givable` = the room past
   the floor): ctx-bar's UPDATE 1 consumes `givable`; any future Monitor consumer of `slot_memory` should know
   Metal's "card" is the unified box, not a card's slot budget.
5. **Serve-only**: the check runs in the serve setup (the Mac's shape - the server drives the engine). The CLI
   single-shot Metal path prints nothing (its window comes up later, `generate.cpp:29874`'s `ver.init`); the
   guarantee is about the sessions a server holds, so this is deliberate - say so if a CLI line is wanted.
6. **The 1.3.11 heading/VERSION merge collision** (flagged by the p40-dense-f32-thresholds review) stands - the
   release owner's; this run touched neither VERSION nor the heading.

## Rules checked

- **The plan, item by item**: 1 (investigation, `408765821d`), 2 (the check on Metal, `3b0a459075`), 3 (the
  gauges, `a5374e95e5`), 4 (the CPU test + the compile check, `bd93eb4123`), the CHANGELOG bullet
  (`7e3ba3cca8`), this report (force-added past the shared info/exclude's `REPORT-*.md`, the house way).
- **SPEC CTX-3 / RULE-context-wins-over-caches** (the plan's own rule tags): the load proves what it can and says
  so; nothing is refused in 1.3.x (the warning's shape is the 1.3.10-rc5 rule - refusal + override wait for 1.4);
  a conversation within `--max-context` is never refused mid-answer on Metal either (the K/V path is untouched).
- **No GPU**: no CUDA/HIP test binary, no engine, no nvidia-smi - every result above is g++ on this host or a
  scratch compile; the card/Mac work is the manager's (the list above).
- **The worktree boundary**: every path relative and inside the worktree; `ref/` read (nothing plan-relevant in
  it - the Mac figures come from the plan's own quote); temp files and command output under `scratch/`; no `cd`,
  no `git stash`, no `pkill -f`/`pgrep -f`. One command was refused by the rule system for using `cd` (the
  negative-control setup); it was re-run without it - no path outside the worktree was read, listed or written.
- **One test module at a time, the plan's own**: `ctx_check_test` (the plan names "CPU test of the Metal
  arithmetic" - this is it) and the scratch compile checks; no serve/tools module run (none named, none changed).
- **Commits**: one per numbered step + the CHANGELOG + this report; `git add` named files only (the step-2/step-3
  split of `generate.cpp`'s three hunks by a scratch patch, `scratch/metal-ctx-check-1311/step2.patch`); no
  `git add -A`; no Co-Authored-By / Claude-Session / Assisted-by lines.
- **`serve/qfn_engine.py`**: untouched (the task's "never edit by hand" rule - moot here: this tree's copy says
  "This file is the source: edit it directly" and the extractor the rule names does not exist in this tree; the
  HMEM/KMEM parsers it already carries are the Metal lines' consumers, unchanged).
- **Unattended**: no question asked; every plan step carried through to the committed report. No sub-agents.