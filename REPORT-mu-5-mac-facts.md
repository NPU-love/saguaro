# REPORT-mu-5-mac-facts - 1.4 P3 item 17 (MU-5): arena_budget.h -> runtime/mem/platform/mac_facts.hpp (pure, Linux-tested); the Mac samplers deduplicated with mac_memory.hpp

Base: `dc22ce06f7` (int-14d, the REVIEW-RESULT commit). Branch `saguaro/q1-mu-5-mac-facts`. Four step commits
(`3c5b725099`, `f86c761404`, `5c38584f59`, `2025360814`) + this report. CPU only (Linux): the new header is pure
(no Metal/Apple APIs); nothing here ran a GPU, an engine or `nvidia-smi`.

The plan (PLAN-mu-5-mac-facts.md, per ref/DESIGN-metal-unify.md's MU-5 row + 3.1's arena_budget.h row + section 4,
ref/PLAN-migration.md item 17, ref/DECISIONS-ken-metal-unify.md): move the arena budget arithmetic from the Metal
tree's `arena_budget.h` into `runtime/mem/platform/mac_facts.hpp` as pure functions over plain inputs, unit-tested
on Linux in ctest; deduplicate the Mac samplers with `mac_memory.hpp`; delete the duplicated copies the plan names
(W:3311-3340 - found by content); the Metal code calls the new header and must still compile on the Mac (the call
sites kept mechanical; section 3 says what the Mac build must check); no SAGUARO_* env knobs.

## 1. What changed

### Step 1 - `3c5b725099`: the arithmetic moves, body-identical, Linux-tested

- **`runtime/mem/platform/mac_facts.hpp`** (new, the plan's named path): arena_budget.h's whole rule under namespace
  `saguaro::mem` (the runtime/mem convention): the `ArenaMem` plain inputs (RAM, working set, allocated, available,
  ple, proc_footprint, filecache_min + the three override fields), `kGB` / `kLeaveShare` / `kResidentLeaveShare` /
  `kBigMac` / `kFileCacheHeadroom`, `arena_keep`, `footprint_cap`, `resident_cap`, `footprint_base`, `arena_avail`,
  `arena_ple_reserve`, `arena_budget`, `FootprintPlan` / `footprint_plan`, `resident_fits`, `arena_shrink`,
  `kPressureStep` / `kPressureHold` / `PressureStep` / `pressure_step`, `pressure_regrow_fits`, `arena_grow`,
  `arena_fill_plan`. The measured-history comments move verbatim - including the reason the hysteresis exists
  (MU-3's config keeps it, per DESIGN section 4). Body-identity diff-verified against the base's header (the only
  difference: the namespace-closing line; the file's new header comment names the new home + the move).
- Pure as the plan requires: no Metal, no Apple APIs, no env reads, no I/O - plain inputs in, numbers out. The
  callers keep their `SAGUARO_METAL_*` env reads into the struct's fields, exactly as before (no knob moved, none
  added).
- **The test moves with the policy** (DESIGN 3.1: "arena_budget_test.cpp (159) moves with the policy to
  runtime/mem/tests, where it runs on Linux CI"): `engines/qfn/metal/tests/arena_budget_test.cpp` ->
  **`runtime/mem/tests/mac_facts_test.cpp`** (git mv; the only differences from the base's file are the header
  comment, the include line and `using namespace saguaro::mem;` - the 62 checks are byte-identical, diff-verified).
- **`CMakeLists.txt`** (top level): the `mac_facts_test` seat under `MAYA_BUILD_TESTS`, next to the other
  runtime/mem CPU tests (include dir `runtime/mem`, `maya_warnings`, `add_test`).
- The old header stays in this commit (the Metal call sites still include it); it is deleted in step 2.

### Step 2 - `f86c761404`: the Metal tree calls the new header

- **`engines/qfn/metal/src/engine/window.cpp`**: `#include "platform/mac_facts.hpp"`; every use of the moved rule
  qualified `saguaro::mem::` (kv_mem's declaration + definition, stream_arena's plan lines, arena_regrow, kv_room,
  pressure_tick, ple_auto_window_bytes); the comments that cited arena_budget.h cite mac_facts.hpp.
- **`engines/qfn/metal/src/engine/stream.cpp`**: the same include; `ExpertStream::wanted`'s `resident_fits` and the
  wire-the-arena `kBigMac` qualified.
- **`engines/qfn/src/program/generate.cpp`** (inside its `SAGUARO_GPU_METAL` block only): the include +
  `probe_metal_facts`'s `saguaro::mem::ArenaMem` / `saguaro::mem::arena_keep` - the planner's `MetalFacts`
  `os_allowance` read (CTX-3a's one-source rule: the plan cannot drift from what the engine keeps beside macOS).
- **`engines/qfn/metal/CMakeLists.txt`**: `strata_metal_kernels` gains `runtime/mem` on its include path (the
  window/stream include); the `strata` target's `src/engine` entry - which existed only for generate.cpp's
  arena_budget.h include - becomes `runtime/mem` (the p3-plan-at-load comment updated).
- **`engines/qfn/metal/src/engine/arena_budget.h`**: `git rm` (213 lines).
- No arithmetic changed anywhere in this step: the same functions under the new namespace (step 1's body-identity
  covers the rule; this step is the rewiring, kept mechanical as the plan requires).

### Step 3 - `5c38584f59`: the samplers deduplicated with mac_memory.hpp, the W:3311-3340 copies deleted

**`engines/qfn/include/strata/platform/mac_memory.hpp`** (the shared home of the macOS readings) gains the two
sampler shapes the Metal window duplicated:

- `MacVmPages` / `mac_vm_pages`: `host_statistics64 HOST_VM_INFO64`'s five counts - free, purgeable, inactive,
  speculative, `external_page_count` as `file_backed` - in pages, plus the page size; false off macOS / on failure;
  the raw figures under mac_facts.hpp's `arena_avail` ("what macOS can give now without paging anything out").
- `MacPressureState` / `mac_pressure_state`: `kern.memorystatus_vm_pressure_level` + `kern.memorystatus_level` in
  one read (the 4-byte types the sysctls are; level 0 / pct -1 when unreadable) - the two figures the pressure
  hysteresis works with.
- `mac_memory_pressure()` now delegates to `mac_pressure_state` (same return: the raw level, 0 unknown), so the
  level sampler exists once in the header.
- `mac_host_memory` / `mac_swap_used` / `mac_process_memory` untouched (their consumers: generate.cpp,
  expert_source.cpp, conversation_memory.cpp - all parse clean, section 2).

**`engines/qfn/metal/src/engine/window.cpp`**: the two named copies' raw bodies are gone (the plan's W:3311-3340,
found by content - the line numbers had moved):

- `mac_avail_now()` (the W:3311-3321 copy) and stream_arena's `avail_now` lambda (a third copy of the same reader,
  W:1556-1564) now compose `mac_vm_pages` under `saguaro::mem::arena_avail`; the lambda's phys-minus-allocated
  fallback kept.
- `mem_pressure()` (the W:3323-3340 copy) keeps only its policy - the 0.5 s cadence, the `SAGUARO_METAL_PRESSURE=0`
  gate, the raw-level-to-0/1/2 mapping - over `mac_pressure_state`; no sysctl read of its own.
- `proc_mem()`'s `task_info` body (W:1521-1533, the DESIGN 3.1 row's third reader) is replaced by
  `mac_process_memory` (footprint/rss, 0/0 on failure as before).
- Grep-verified: no `task_info` / `host_statistics64` / `memorystatus` sampler is left in window.cpp.

Behaviour notes (every reachable case identical):

- a pressure-level read failure mapped to normal before (`v=1` -> 0) and now (0 -> 0);
- the page size comes from `host_page_size()` in the new reader (the header's existing pattern, the same value
  `vm_page_size` gave on macOS - the same bytes computed);
- `mac_memory_pressure()` reads one extra sysctl per call (the pct figure it discards), at its call frequency
  (conversation_memory's swap sampling) negligible;
- `mac_process_memory` additionally fills compressed/major_faults/reads (a `getrusage`); `proc_mem` ignores them -
  one cheap syscall per call.

Kept, not among the job's named copies (open question 2): the `hw.memsize` / `vm.vm_page_filecache_min` reads that
fill `ArenaMem`'s `phys` and `filecache_min` (kv_mem, stream_arena, ple_auto_window_bytes, one more site) - MU-2 /
MU-3 rework those paths; and `mac_host_memory`'s own `host_statistics64` read (a different output shape; three
consumers - left untouched to preserve its behaviour exactly).

### Step 4 - `2025360814`: the workflow + the CI inventory follow the test's move

- **`.github/workflows/macos.yml`**: the qfn-metal job's "CPU tests" step ran `./build-qfn-metal/arena_budget_test`
  - that binary no longer exists (the test moved with the policy; the metal tree's glob no longer builds it), so
  the step is out and the job is build + link + the engine's `--help`, as its header comment now says, with the move
  noted where the step was. The yaml parses (the documented venv python, `yaml.safe_load`); the file's other jobs
  untouched.
- **`docs/design/arch14/gpuless-ci.md`**: the four `arena_budget_test` mentions updated the same way (the qfn-metal
  row, the metal tests-glob row, the macOS summary, the manager's-GPU list).

### Files (12 + the report)

| file | what |
|---|---|
| `runtime/mem/platform/mac_facts.hpp` | new: the moved rule, pure, namespace `saguaro::mem` (218 lines) |
| `runtime/mem/tests/mac_facts_test.cpp` | the moved test (git mv; 62 checks byte-identical) |
| `CMakeLists.txt` | the `mac_facts_test` ctest seat under `MAYA_BUILD_TESTS` |
| `engines/qfn/metal/src/engine/arena_budget.h` | deleted (213 lines) |
| `engines/qfn/metal/tests/arena_budget_test.cpp` | deleted (moved to runtime/mem/tests/) |
| `engines/qfn/metal/src/engine/window.cpp` | the include + qualifications; the three samplers deduplicated |
| `engines/qfn/metal/src/engine/stream.cpp` | the include + the two qualifications |
| `engines/qfn/src/program/generate.cpp` | the Metal-block include + `probe_metal_facts`'s qualifications |
| `engines/qfn/include/strata/platform/mac_memory.hpp` | the two new readers + the delegating `mac_memory_pressure` |
| `engines/qfn/metal/CMakeLists.txt` | the two include-path entries |
| `.github/workflows/macos.yml` | the qfn-metal job's dead test step out |
| `docs/design/arch14/gpuless-ci.md` | the four mentions updated |

## 2. Tests run and their results (CPU only, one at a time)

| what | command | result |
|---|---|---|
| the plan's named unit test, in ctest | `ctest --test-dir scratch/build -R "^mac_facts_test$" --output-on-failure` | **1/1 passed** (test #10; 62 checks, "all passed", 0 FAIL - `scratch/run_mac_facts.log`); the binary run directly: rc 0 |
| full top-level configure | `cmake -S . -B scratch/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DMAYA_BUILD_TESTS=ON -DMAYA_NATIVE_EXPERTS=OFF` (the int-p3a/b/c/d flags) | rc 0 (`scratch/configure.log`) |
| full top-level build | `ninja -C scratch/build` | **rc 0, 226/226 steps, zero warnings** (`scratch/build_full.log`) |
| generate.cpp, the documented syntax-check shape (non-metal) | `g++ -std=c++20 -fsyntax-only -DSTRATA_VERSION='"1.3.10"' -I scratch/mu5/stub -I /usr/local/cuda/include -I engines/qfn/include -I runtime/mem/include -I runtime/mem -I runtime/platform/include -I include -I src engines/qfn/src/program/generate.cpp` | **rc 0, zero output** (`scratch/mu5/syntax_nonmetal.log`) |
| generate.cpp, the Metal path (the changed block) | the same + `-DSAGUARO_GPU_METAL` (the scratch stub: `sys/sysctl.h` + the two `strata::gpu` names the Metal path uses - the metal_compat chain's stand-in; the real CUDA toolkit headers for `<cuda_runtime.h>`, parse only) | **rc 0, zero output** (`scratch/mu5/syntax_metal.log`) - `probe_metal_facts`'s new include + qualifications compile |
| mac_memory.hpp's two other consumers | `g++ -fsyntax-only` over `expert_source.cpp`, `conversation_memory.cpp` (same include set) | **rc 0, zero output** each |
| the new readers + the window's composition shapes | `scratch/mu5/check_mac_memory.cpp`: `mac_vm_pages` / `mac_pressure_state` / `mac_memory_pressure` / `mac_process_memory` on the Linux arm + mac_avail_now's composition, mem_pressure's mapping, proc_mem's adapter, byte-shape for byte-shape | compiled `-Wall -Wextra` **zero warnings**, run **rc 0 "ok"** |
| the moved arithmetic | `diff` of the base's arena_budget.h body vs the new header's body | identical (only the namespace-closing line) |
| the moved test | `diff` of the base's arena_budget_test.cpp vs the new mac_facts_test.cpp | only the header comment, the include, the `using` - the 62 checks byte-identical |
| macos.yml | `yaml.safe_load` (the documented venv python) | OK |

Not run (and why): the full ctest suite - the plan names the one unit test and the brief runs only the plan-named
test modules, one at a time (the build + the syntax checks are verifications, not test modules); the engines/qfn
sub-build - the engine-side changes are the metal-guarded generate.cpp block (parsed, row 5) and the header (parsed
via its three consumers, rows 5-6); the Metal build - macOS only (section 3). No serve/ or tools/ suite: no Python
surface, no generated file touched (no env read moved - `config/env_reads_allow.txt` owes no regeneration),
`serve/qfn_engine.py` + `engines/qfn/serve` 0-line diff (no extract tool owed).

## 3. What the Mac build must check (the plan: "say in the REPORT what the Mac build must check")

The Metal TUs cannot build on Linux (macOS-only: mach/mach.h, metal-cpp, mtl_rt), and the metal CMake project
refuses non-APPLE configure - so the rewiring is verified on Linux only as far as generate.cpp's parseable block +
the arithmetic/test bodies go. The Mac build (macos.yml's qfn-metal job, next push, or the manager's Mac) must check:

1. **The configure + build of `engines/qfn/metal`** - the include-path rewiring is the main risk: window.cpp +
   stream.cpp compile `"platform/mac_facts.hpp"` (via `strata_metal_kernels`' new `runtime/mem` entry) and
   `"strata/platform/mac_memory.hpp"` (via the existing `engines/qfn/include` export); generate.cpp's
   `probe_metal_facts` compiles the same include via the `strata` target's entry - all under metal_compat, which
   this host cannot reproduce.
2. **`./build-qfn-metal/saguaro-qfn --help`** - the engine starts (the job's step; touches no GPU).
3. **`runtime_hello`** - the metal project's one ctest entry.
4. **On the Mac's hardware**: the load lines' numbers unchanged - the arithmetic is body-identical and the samplers
   read the same sysctls, so the arena plan line, kv_room's lines and the pressure give/grow lines must come out
   the same; the arena-regrow scenario (MU-2's acceptance card) covers the pressure path formally.
5. The moved test runs in the top-level ctest suite (`MAYA_BUILD_TESTS=ON`) wherever that suite runs - including a
   Mac, if the manager runs it there (Q5's build + CPU suites).

## 4. GPU work owed to the manager (none run here - no GPU, no engine, no `nvidia-smi`)

- This job needs no GPU at all (pure arithmetic + header rewiring + a CPU test). For completeness:
  - the Metal build + the parity herd + `runtime_hello` on a Mac (section 3) - contributor-Mac territory;
  - the arena-regrow / pressure scenario on the M2 Max - MU-2's acceptance, after MU-2 lands;
  - the top-level ctest GPU block + the engines/qfn GPU suite - untouched by this job; the manager's runbook as
    usual (CONTRIBUTING.md's V100 round etc.).
- The CUDA toolkit headers were used only for `g++ -fsyntax-only` parses (no object compiled, nothing linked, no
  binary run; the commands in section 2): the documented syntax-check shape needed `<cuda_runtime.h>` on this host.

## 5. Open questions for the manager

1. **The two thin wrappers left in window.cpp.** The plan's "Deletes the W:3311-3340 copies" was carried as
   deleting the raw sampler bodies - the sysctl / host_statistics / task_info reads now exist only in
   mac_memory.hpp. `mac_avail_now()` and `mem_pressure()` remain as composition / cadence wrappers (six call sites
   for the first; pressure_tick's 0.5 s cadence + env gate + mapping for the second), because inlining the
   composition six times and pushing the pressure policy into `pressure_tick` (which MU-3 deletes) would be less
   mechanical than the plan asks. If the clause is read as "the functions themselves gone", the follow-up is
   mechanical.
2. **The reads kept outside the job's named copies.** `ProcMem`'s struct stays (its `{footprint, rss}` shape is
   used at seven sites; only its `task_info` body moved to `mac_process_memory`), as do the `hw.memsize` /
   `vm.vm_page_filecache_min` reads that fill `ArenaMem` (MU-2/MU-3 rework those paths) and `mac_host_memory`'s
   internal `host_statistics64` read (a different output shape; three consumers - merging it into `mac_vm_pages`
   would touch behaviour for no gain in this job). mac_memory.hpp therefore holds two host_statistics64 read
   sites; say the word if MU-3's PressureMonitor consolidation wants one.
3. **The plan's input parenthetical "(RAM, wired limit, footprint, pressure level)".** The moved struct keeps its
   existing fields - there is no wired-limit field in it (the wired limit is planner.hpp's `MetalFacts`
   `wired_limit_bytes`, which generate.cpp's `probe_metal_facts` fills alongside `arena_keep`). The arithmetic +
   its 62 pinned checks were treated as the contract (a redesign would break the move's body-identical property).
   If MU-2 wants the wired limit inside `ArenaMem`, that is a new change with new checks.
4. **`mac_memory_pressure()`'s extra read.** It now reads both pressure sysctls per call (the return unchanged;
   the extra read is the discarded pct figure) - negligible at its call frequency; the alternative (a second raw
   level reader) is the duplication this job removed.
5. **No CI lane runs the top-level ctest yet** (gpuless-ci.md's own note + its item 4): `mac_facts_test` runs
   wherever the manager runs the suite (this tree's included - 1/1 green). Wiring a ctest lane is that doc's open
   item, not this job's; the macos.yml qfn-metal job is build-only now - if the Mac CI should run the moved test,
   the job would need a top-level configure (the doc's item 1).
6. **The report's tracking**: committed per the run brief (the int-p3a/b/c/d + int-14d precedent), force-added by
   named path past the shared `info/exclude` line that names it (the house pattern); PLAN-mu-5-mac-facts.md left
   in the tree as the run found it.

## 6. Rules checked / constraints honoured

- **No GPU**: no CUDA/HIP test binaries, no engine, no `nvidia-smi` load; the CUDA toolkit headers only for
  `-fsyntax-only` parses (section 4).
- **Worktree-contained**: every path relative; every temp file, build dir and log under `scratch/`
  (`scratch/build`, `scratch/mu5/`, the configure/build/run logs); nothing read, listed or written outside the
  worktree (no /tmp, no /opt/llm except the documented venv python for the one yaml parse, no other /data/llm
  folders).
- **No `cd` / `cd ..`, no `git stash`, no `pkill -f` / `pgrep -f`**; the plan's named test only, one at a time;
  no sub-agents; no questions asked - unattended through to the committed report.
- **Commits**: one per numbered step + the report; `git add` of the named paths only (no `git add -A`; the report
  `add -f` past the shared exclude, the house pattern); plain commit messages; no Co-Authored-By / Claude-Session /
  Assisted-by lines (grep over the range: 0); no push.
- **No SAGUARO_* env knobs**: mac_facts.hpp + the new mac_memory.hpp readers read no env (the plan's "No SAGUARO_*
  env knobs"); window.cpp's existing reads are untouched where they were; no env read moved, so no generated
  file's ledger owes a change.
- **No test weakened**: the moved test's 62 checks are byte-identical to the base's file (diff-verified); the
  arithmetic is body-identical (diff-verified).
- **`serve/qfn_engine.py` never edited** (not touched at all - no extract tool owed); `engines/qfn/serve`
  untouched.
- ref/ + PLAN read as the plan directs; the W:3311-3340 copies found by content (the line numbers had moved, as
  the plan says).