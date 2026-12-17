# REPORT-p3-conv-owned-kv - 1.4 P3 item 6 (part 2): the conversation owns its K/V chunks; a row is a view bound at admission

Base `saguaro/q1-int-p3a` = `bcd95ddcbc`. **Three commits, in the order the work went** (item 3's tests land
beside item 1's module, item 2's wiring last - the plan's numbering, the commits' order noted here):

| # | plan item | commit | what |
|---|-----------|--------|------|
| 1 | item 1 | `a349e1ff7f` | `engines/qfn/src/program/conv_chunks.{hpp,cpp}` - the conversation-owned K/V registry + its `strata_engine` seat |
| 3 | item 3 | `c6111d14a8` | `conv_chunks_test.cpp` - the plan's four checks on a fake window and fake backend (56 checks) |
| 2 | item 2 | `97be6ac70f` | the binding's arm chosen at load and named at start: `overrides.{hpp,cpp}` (CFG-2/CFG-3), `slot_binding.{hpp,cpp}` (PERF-7), `vmm_window.hpp`, generate.cpp's start block, `serve/env_switches.py` regenerated, `overrides_test` + `slot_binding_test` (31 + 35 checks) |

**No GPU anywhere:** no CUDA/HIP test binary run, no engine run, no `nvidia-smi`. The engine's translation
unit with the change is COMPILE-verified only (object build under the CUDA 13.1 toolkit, g++ 14.2); the
card work is listed for the manager below. Temp builds and logs live in `scratch/` (`build-qfn`,
`build-qfn-cuda`), nothing outside the worktree.

## Item 1 - the registry (`a349e1ff7f`)

`program::conv_chunks::ConvChunks` is the registry the plan names: per conversation, its chunk handles per
card per state part, tagged in the Ledger under `Owner::kv` and the conversation id.

- `own(conv, dev, part, handles)` registers a conversation's chunks and charges their bytes to its Ledger
  row **exactly once** (MEM-6, `note_alloc`, `Where::device`); re-registering moves the charge with the
  handles (the conversation grew), still counted once. `release` gives them back and un-charges.
- `bind(slot, conv)` maps the conversation's chunks for the slot's card into the slot's window through
  `Window::map_range`'s `take()` - the conversation's own handles, so no chunk is ever made behind the
  registry's back. `unbind(slot)` unmaps **without freeing** (LIFE-I2): the conversation keeps its handles
  and its charge.
- One row at a time (SCHED-3): `bind` refuses a second slot while another holds the conversation; binding
  the same slot again is a no-op true. Binding is for admission and resume only - the module has no
  per-step entry point at all.
- The window is an **interface**, not a `VmmRange`: the module talks to the Ledger (header-only) and an
  injected `Window`, never to a driver, so the whole rule runs on CPU. Production reaches a slot's elastic
  `VmmRange` through `vmm_window.hpp`'s thin adapter (item 2); the test binds a recorder.
- Seat: `strata_engine`'s sources (`CMakeLists.txt`), so the engine links it; the test compiles it
  standalone (the `vmm_grow_test` pattern).

## Item 3 - the CPU tests (`c6111d14a8`)

`conv_chunks_test.cpp` - a fake window (records maps/unmaps, stores bytes per chunk handle) and a fake
Ledger backend (`ledger_test`'s shape). The plan's four checks, one block each:

1. **bind/unbind keeps the bytes charged once** (MEM-6): `own()` charges 3 chunks; three bind-unbind cycles
   neither re-charge nor un-charge - the Ledger row stands at its charge throughout (nine maps, nine unmaps).
2. **a second slot cannot bind a bound conversation** (SCHED-3): the refused slot maps nothing; the same
   slot again is a no-op true; once unbound, another slot may bind it.
3. **unbind frees nothing** (LIFE-I2): the conversation keeps its 3 handles and its charge; the window's
   chunk store still holds the bytes; a second unbind is idempotent.
4. **a captured-pointer checksum survives a remap**: the window's base is fixed; across an unbind-rebind of
   the same conversation, the FNV-1a checksum read through the same base matches bitwise, and each slot
   still maps its own chunk (ARCH 20 item 3's shape, on a fake).

Plus a second conversation is independent (its own chunks, charge, binding). **56 checks OK.**

## Item 2 - the arm is chosen at load, named at start (`97be6ac70f`)

PERF-7: "a runtime probe at load picks the binding per device: remap where VMM is supported and the
load-time self-test passes, device pointer tables otherwise. Windows (WDDM, HIP-Windows) uses pointer
tables until a measured run passes." ARCH 5.5: "the load line names the choice per device." The plan's
override: one registered, expiring test override, `binding=copy`, read through `SAGUARO_OVERRIDE` only,
printed at start, refused in production configs, so CB1 A/B's remap against copy in ONE load.

**`program/overrides.{hpp,cpp}`** - SAGUARO_OVERRIDE's gates, the config module CFG-2 names for the name
(the one `getenv("SAGUARO_OVERRIDE")` in the tree lives in `load_from_env`). CFG-3, rule by rule:

- *registered names only* - an unregistered name is refused ("not a registered override");
- *each with an expiry* - a registration carries the engine version at which it dies; an expiry until 1.5
  dies WITH 1.5 (`expired()` compares component-wise, equal counts as reached);
- *printed at start* - `start_lines()`: one line per active entry (name=value + the registration's reason)
  and per refusal, and generate.cpp prints them at start;
- *none in production configs* - a production load refuses EVERY entry, registered or not. The engine's
  production signal: a `--settings-file` load IS the production one (the server validates the model
  config's settings block before it spawns the engine, CFG-1), so a standalone run is the test context the
  override exists for.

The parse is pure (text + version + flag in, active/refused out): ',' and ';' separate, whitespace trims,
a malformed entry is refused with its reason, a re-registration replaces the name.

**`program/slot_binding.{hpp,cpp}`** - the verdict as DATA (CFG-2: tables in code), one row per
(backend, OS):

| backend / OS | arm | the line it stands on |
|---|---|---|
| CUDA on Linux | **remap** | the probe's verdict (ARCH 20, REPORT-vmm-remap.md); a bind is gated per device on the card's VMM support and the 10-iteration load self-test (ARCH 5.5) |
| CUDA on Windows | copy | WDDM uses pointer tables until a measured run passes (PERF-7) |
| CUDA, other OS | copy | no measured verdict off Linux yet (PERF-7) |
| HIP on Linux | copy | the measured verdict is pending - REPORT-vmm-remap.md is not in this tree |
| HIP on Windows | copy | PERF-7 |
| Metal | copy | Metal starts on pointer tables (PERF-7, Q11) |

`register_binding()` puts the one override in - name `binding`, values `copy|remap`, expiry `1.5`, the
plan's reason - and `choice()` lets an active override move the row (CFG-4: override wins), so CB1 sets
`SAGUARO_OVERRIDE=binding=copy` (or `=remap`) for its A/B. `start_lines()` is the load line: the choice,
the backend, the row's reason, and the override when it moved the choice.

**`program/vmm_window.hpp`** - the thin adapter `conv_chunks.hpp` names: a row's window IS a `VmmRange`,
and `VmmWindow` forwards `map_range`/`unmap`/`chunks` to it and nothing else. A template over the range
type so the forwarding is unit-tested against a recording fake; the engine instantiates it with
`strata::core::VmmRange` (its methods live in `vmm.cpp` - the card run checks the driver).

**`generate.cpp`** - the two includes, and at start, right after `--settings-file`'s read and before the
serve protocol's first act: `register_binding()`, `load_from_env(STRATA_VERSION, production)`, and the
override and binding lines on stderr. **The engine's behavior is otherwise byte-identical** - see the seam
below.

**`serve/env_switches.py`** - regenerated by its tool (`tools/gen_env_switch_table.py`, `--check` green):
the scan now sees the one sanctioned `getenv("SAGUARO_OVERRIDE")`. Not hand-edited; `serve/qfn_engine.py`
untouched (this tree has no `engines/qfn/serve/`).

### The remaining seam - why the admission/resume call sites are not in this commit

The plan's item 2 says admission/resume call bind/unbind instead of the device copy. The mechanism is
landed and the copy stands byte-for-byte because **two prerequisites are not in this tree**, and a call
site without them could only be fabricated:

1. **A conversation identity.** The engine has no `ConvId` at any admission/resume call site:
   `copy_to_slot(b, ids, ...)` / `copy_from_slot(b, ...)` (generate.cpp:18657/18710) carry token ids and
   slot indices; SCHED-3's "conversation hint" the server sends does not reach the engine today. `bind()`
   needs a conversation to bind.
2. **Conversation-owned chunks.** Today the K/V is COPIED between slot sessions (`conversation_kv_copy` /
   `conversation_checkpoint_copy`), and the windows' chunks belong to the per-card **slot budget**, given
   back on trim and park (docs/design/kv-vram-elastic.md §3.6: "Every slot session keeps its own streamed
   states and its own window; the windows of one card draw on that card's ONE budget"). Making the chunks
   the conversation's - stable across slots, so a resume BINDS instead of copies - means rewiring that
   ownership against the budget/give path, plus ARCH 5.5's per-device gates (VMM support, the 10-iteration
   load self-test whose tool `tools/bench/vmm_remap_bench.cu` is not in this tree) and the probe's measured
   verdict (REPORT-vmm-remap.md, not in this tree - which is also why the HIP row is copy pending).

When those land, the arm opens at exactly the two call sites: `bind` where `copy_to_slot`/`copy_from_slot`
copy, gated on `slot_binding::choice` being remap for the stage's card; `unbind` at slot teardown and a
slot's admission to ANOTHER conversation - **never on a pause** (Q8: a paused conversation keeps its
slot; with the arm closed nothing unbinds at all, so today's pause path is untouched by construction).

## Test results (CPU-only, one module at a time - the plan's "Run ONLY" list)

| module | result |
|---|---|
| `overrides_test` (new, item 2) | **31 checks OK** - the six gate groups: active entry + start line; unregistered refused; bad value refused naming the allowed ones; expiry below/at/past; production refuses everything; the parse's separators/trims/malformed/re-registration |
| `slot_binding_test` (new, item 2) | **35 checks OK** - the verdict table's every row with its reason; the `binding` registration through the registry's own gates; the choice with and without the override (a refused or expired one leaves the table's choice); the start lines; the adapter's forwarding against a recording fake |
| `conv_chunks_test` (new, item 3) | **56 checks OK** - the plan's four checks (above) |
| `vmm_grow_test` | Passed (regression) |
| `vmm_grow_ownership_test` | Passed (regression) |
| `vmm_test` | **GPU - not built, not run** (it includes `cuda_runtime.h` and links `strata_engine`; owed to the manager's card, below) |

Build verification: cmake configure rc 0 (CPU, `SAGUARO_BUILD_CONVERSATION_TESTS=ON`) and rc 0 (CUDA,
`-DCMAKE_CUDA_COMPILER=/usr/local/cuda/bin/nvcc`, arch 80); `overrides.cpp`, `slot_binding.cpp`,
`conv_chunks.cpp` compile in the engine's context (`strata_engine`'s objects); **`generate.cpp` compiles
as its object** under the CUDA 13.1 toolkit (V13.1.115) with the change - the one verification a
CPU-only base allows short of a card. `tools/gen_env_switch_table.py --check` rc 0.

## GPU work owed to the manager (none run here - no GPU, no engine, no `nvidia-smi`)

1. **`vmm_test`** on a VMM-capable card: build the engine's test suite and run it (it skips itself with a
   line where the card has no virtual memory - the run should say which).
2. **The full `strata` link + the start lines on a real load**: the load's stderr should carry
   `saguaro generate: K/V binding: remap - CUDA on Linux: ...` (and the override lines when
   `SAGUARO_OVERRIDE` is set); a `--settings-file` load should print the refusals instead of activating
   anything. Only `generate.cpp`'s object was compiled here - the link is unverified.
3. **CB1's A/B** (admission/resume ms, G1/G3) once the arm opens: `binding=copy` against the verdict in
   one load - the override is in and tested; the measurement waits on the seam above.
4. **ARCH 20's remap verdict per backend/OS** (REPORT-vmm-remap.md): it fills the HIP-on-Linux row and
   confirms the CUDA-on-Linux one; the table here is conservative (copy) wherever a report is absent.

## Rules checked

- **MEM-6** - a conversation's K/V is charged once, to the conversation: `own()` charges via `note_alloc`
  (`Owner::kv`, the conv id); bind/unbind never re-charge or un-charge - proven by `conv_chunks_test`
  block 1 (three cycles, the row unmoved).
- **LIFE-I1** - authoritative state in exactly one tier: the registry holds the handles, a window holds a
  mapping, and until the arm opens the copy remains the only mover - no tier gained or lost a copy.
- **LIFE-I2** - no copy outside the record: `unbind` frees nothing (the handles go back to the
  conversation's list, the bytes stay); the remap arm, when it opens, maps instead of copying (PERF-7's
  point); today's copy path is untouched.
- **SCHED-3** - a conversation keeps its row from admission to IDLE or PAUSED, rows never rotate: the
  registry refuses a second slot for a bound conversation (`conv_chunks_test` block 2); the module has no
  per-step entry point; the arm's future call sites are admission/resume only, and a pause never unbinds
  (Q8).
- **PERF-7** - the binding is picked at load by the probe's verdict: the table remaps only where the
  verdict says so (CUDA-on-Linux), copy elsewhere with each row's spec line; Windows/Metal on pointer
  tables (copy standing in until the tables land); the override is CB1's A/B knob; the 0.5% bar belongs to
  the pointer-table arm's own A/B (the manager's).
- **CFG-2** - no `getenv` outside the config module except `SAGUARO_LOG` and `SAGUARO_OVERRIDE`: the one
  read of the name is in `overrides.cpp`; `serve/env_switches.py` regenerated by its tool.
- **CFG-3** - registered names only, each with an expiry, printed at start, none in production configs:
  every gate is `overrides_test`'s blocks 1-6; the engine refuses a production (`--settings-file`) load;
  the release gate's own check is an open question below.
- **CFG-4** - the override wins: `slot_binding_test` block 3 (an active `binding` moves the row; a refused
  or expired one leaves the table's choice).

## Open questions for the manager

1. **The production signal.** The engine treats a `--settings-file` load as the production config (CFG-1's
   chain). If CB1 runs THROUGH serve with a settings block, `SAGUARO_OVERRIDE` would be refused there -
   confirm CB1 runs standalone, or name a different production signal (a config key, a build flag).
2. **The release gate's half of CFG-3** ("none in production configs (the release gate checks)"): the
   engine refuses; `tools/release_gate.py` / `tools/config_names.py` (CFG-3's reviewed names CSV) carry no
   override check yet - who adds it, and does `binding` join the CSV as an experiment row with its 1.5
   expiry?
3. **The HIP-on-Linux row** is copy pending REPORT-vmm-remap.md; if mortar's gfx1201 verdict is remap, the
   table's one line flips (the test pins the row, so the flip comes with a test change).
4. **The seam's carrier.** The two prerequisites (a conversation identity the serve protocol carries; the
   conversation-owned chunk allocation with the budget/give-path rewiring and ARCH 5.5's per-device gates)
   are not in this tree and not in this plan's three items - which worktree/plan carries them? Until one
   does, the arm stays closed and the copy stands, by design.