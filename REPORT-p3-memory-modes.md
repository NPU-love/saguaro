# REPORT-p3-memory-modes - 1.4 P3 item 8: shared (default) and dedicated memory modes; the pin check; force continues shared

Base `saguaro/q1-int-p3b` (`90e6c05592`). Plan: `PLAN-p3-memory-modes.md` (ref: `ref/ARCH-saguaro.md` 5.7,
`ref/SPEC-saguaro.md` MEM-9/MEM-11/CTX-7/ERR-12, `ref/DECISIONS.md` D-008/D-020, `ref/P3-BREAKDOWN.md`'s
p3-memory-modes row). CPU only: no GPU, no engine build, no `nvidia-smi` - the engine's real builds and the
card tests are the manager's, listed below.

## Summary

- **4 commits, one per plan step** (`66ea8542b4` step 1, `21f9e856ee` step 2, `855e681e83` step 3,
  `fcce94edbb` step 4) + this report. 11 files, +1868/-20; `serve/qfn_engine.py` and `serve/server.py`
  untouched (the engine's INFO lines ride the server's existing generic key=value ingestion).
- **The library** (`runtime/platform`): the platform lock library - Linux mlock of 2 MiB-aligned arenas then
  DMA registration via the Ledger backend, ROCm `hipHostMalloc` within TTM (a lock counts only when `VmPin`
  shows it), Windows `SetProcessWorkingSetSizeEx` + `VirtualLock` (compile-only), macOS the wired-limit check
  (the Metal heaps are P10 - the load line says so). The pin check reads `/proc/self/status`'s `VmLck`/`VmPin`
  and `RLIMIT_MEMLOCK` through injected seams (fake status file, fake rlimit reader).
- **The mode** (`memory_mode: dedicated`, the settings block - config-file only, CFG-1/CTX-7): at load the
  engine locks the guarantee's host share + the expert RAM tier (the HostArena goes all-at-load), backs the
  guarantee's device share into the Ledger pool, then CHECKS: `VmLck` AND `VmPin` >= plan (ROCm: `VmPin`),
  VRAM backed == plan. A failed pin stops the load with ERR-12's numbers and the fix (D-020); `force_config`
  (CTX-7) is the only way past - it continues SHARED, labelled FORCED, with p3-force's fields (ARCH 5.2a).
- **Dedicated's give-way rules**: the foreign-pressure responses are not started (the qe4 VRAM give-way and
  the host-RAM pressure monitor thread are gated off; p3-foreign-pressure's `Broker::external_pressure` is
  "shared mode only"); the own give-way's one rule gets its entry (`retag_give` over `Ledger::retag` - locked
  chunks move between owners, nothing unpins). Shared stays the default - what Paul, mortar and mangonel run.
- **Tests, the plan's five, run one at a time as the plan names them**: `lock_test` **65 checks OK**,
  `memory_modes_test` **49 checks OK**, `mem_ledger_test` **150 checks OK** (unchanged, re-run). The engine's
  `generate.cpp` + `layer.cpp` syntax-checked rc 0 (c++20, the scratch stub `cuda_runtime.h` - the int-p3b
  review's method); both configures rc 0; `raw_alloc.py` rc 0; `check_env_ban.py` rc 0 (3118 reads).
- **Setup's OS preparation untouched** (the plan's P11 rule). No test module beyond the three named ran.

## What changed, per step

### Step 1 - the platform lock library (`66ea8542b4`)

- `runtime/platform/include/saguaro/platform/lock.hpp` (new) + `runtime/platform/src/lock.cpp` (new):
  - `LockOs` (linux_mlock / windows_workingset / macos_wired) + `detect_lock_os()`.
  - `LockOps` (the injected shapes - the `HostArenaOps` pattern): alloc / free / lock / unlock / reg / unreg /
    log. `platform_lock_ops()` fills the platform's defaults (Linux: the 2 MiB-aligned anonymous mapping - the
    raw mapping's head kept in a side map so the aligned interior frees whole - plus `mlock`/`munlock`;
    Windows: `VirtualAlloc` + `VirtualLock` with the working-set ceiling raised beside the lock,
    **compile-only**; macOS: nothing - false, ARCH 17.1's "no mlock path"). With a `Backend&`, reg/unreg go
    through the Ledger backend's `register_host`/`unregister_host` (the plan's "DMA registration via the
    Ledger backend"). `rocm_lock_ops()`: the arena arrives pinned - the backend's pinned host alloc
    (`hipHostMalloc`) within the TTM limit (an ask past the limit is **refused, never truncated** - the fix
    step 4's test caught); no mlock, no registration.
  - `LockArena`: `lock()` / `lock_range()` at load only, never the step path (ARCH 2.4's rule); a refusal
    leaves what stands (the check reports it, nothing silently given back or retried); `release_all()` in
    unreg -> unlock -> free order; the caller-owned range is unlocked, never freed.
  - The pin check: `PinFigures` (`VmLck`, `VmPin`, the Windows locked working set, the macOS wired limit;
    `known` false = unreadable), `parse_status_field_kb` (kB -> bytes; malformed / absurd / absent read as
    unknown, never a wrong number - `load_plan.hpp`'s first_uint rule), `read_pin_figures(path)` (the fake
    status file's seam), `read_lock_limits(LimitReader)` (the fake rlimit's seam; `real_lock_limits()` =
    `getrlimit(RLIMIT_MEMLOCK)`, `~0` = unlimited), `pin_check(want, figures, rocm, os)` (Linux CUDA:
    `VmLck` AND `VmPin` >= want; ROCm: `VmPin` only - D-039; Windows: the working set; macOS: the wired
    limit), `pin_failure_line()` (D-020's ERR-12 line, the plan's example's shape to the digit:
    `VmLck 12.0 of 96.4 GiB: LimitMEMLOCK is 8 MiB in saguaro.service; run ./saguaro.sh --setup or set
    LimitMEMLOCK=infinity`; an unlimited limit points at the cgroup / the RAM; a limit over the ask says the
    RAM stopped it; Windows names the privilege grant; macOS names the sysctl), `macos_wired_fix_line()`,
    `kMetalHeapLoadNote` (the P10 note the load line carries).
- `CMakeLists.txt`: `saguaro_platform_lock` STATIC, defined out of the `MAYA_BUILD_TESTS` guard (the
  `maya_mem_planner` pattern - P3's load links it without tests).

### Step 2 - `memory_mode: dedicated` (`21f9e856ee`)

- `engines/qfn/include/strata/core/memory_modes.hpp` (new - the pure glue, the `load_plan.hpp` pattern):
  `MemoryMode` + `memory_mode_of`/`memory_mode_name` (the settings string; anything not exactly "dedicated"
  reads as the default); `DedicatedLoadPlan` + `dedicated_load_plan(r)` (the host lock = `kv_pinned` +
  `expert_ram`; the device share = the plan's per-card guarantee lines; `device_total`); `vram_backed_matches`
  (== is the rule, not >=); `ForceState` + `force_state_of` (p3-force's fields - ARCH 5.2a's `forced`,
  `guaranteed`, `configured`, `short_by`; the pin case fills them here so the load line, the FORCED label and
  /metrics' future `saguaro_forced` speak one vocabulary); `dedicated_verdict` (ok -> dedicated; failed + no
  force -> **stop**; failed + force -> **shared, FORCED**); `forced_line` (ARCH 5.2a's shape over the pin's
  numbers) + `dedicated_load_line` (with the macOS P10 note).
- `engines/qfn/src/core/layer.cpp` + `layer.hpp`: `host_arena_set_dedicated(ttm_limit_bytes)` - the flag the
  arena is made with, called at the settings read before the arena's first use (false after - the mode is
  fixed at first use, and the caller says so); the arena singleton restructured around it (`g_arena_ptr`);
  `host_arena_on()`'s dedicated arm (dedicated mode rides the arena - ARCH 5.6's all-at-load).
- `engines/qfn/src/program/generate.cpp`:
  - the includes (`memory_modes.hpp`, `saguaro/mem/host_arena.hpp`, `saguaro/platform/lock.hpp`);
  - `probe_ttm_pinned_limit()` extracted from `probe_host_facts` (the plan's facts and the arena's TTM limit
    read the same figure through one probe);
  - `engine_lock_ops()` (Linux CUDA: the platform's aligned mlock'd arena + the route's
    `routed_cudaHostRegister` - the Ledger's recording path, MEM-1; ROCm: the route's `cudaMallocHost` IS
    `hipHostMalloc` within TTM, no mlock no registration, `VmPin` the only figure; Metal: false);
  - at the settings read: the HostArena goes all-at-load (the TTM limit probed there - the arena is made at
    the first pool's make, before the plan's facts exist);
  - the plan block's dedicated step (after the verdict's lines): the lock arena over the host lock (held for
    the process's lifetime, the Ledger's rule), the HostArena's `ensure_all` per node (the plan's pinned K/V
    share pre-registered at load, nothing after - N5), the device share's `routed_cudaMalloc` under the kv
    Scope recorded into the pool's backed bytes (P2's route records, P3's DeviceArena allocates THROUGH the
    Ledger; the reserve held for the process's lifetime), then the CHECK against `/proc/self/status` + the
    rlimit + the VRAM backed. A failed pin: the one ERR-12 `config_invalid` line (the numbers and the fix),
    `ERR` on the protocol, exit 1. `force_config`: the FORCED load line + `INFO memory_mode=shared
    forced=1 short_by=... short_where=...`, the load goes on shared (the locked/backed bytes stand - nothing
    silently given back; the guarantee is bookkeeping-only from here, CTX-5). Success: the dedicated load
    line + `INFO memory_mode=dedicated forced=0 locked_bytes=... vram_backed_bytes=...`.
- CMake: the `runtime/platform` include + `lock.cpp` compiled into the `strata` target (the
  `backend_cuda.cpp` one-source-per-link shape) and into the Metal build's `strata` target + include.

### Step 3 - dedicated's give-way rules (`855e681e83`)

- `generate.cpp`: the qe4 VRAM give-way's `gw_on` gated on `!dedicated_run` (this base's foreign-pressure
  response - free VRAM under the trigger means another process has the card), and the host-RAM pressure
  monitor thread (`rp_on && o.serve`) + its `ram_pressure_tick` gated the same way - p3-foreign-pressure
  replaces both with `Broker::external_pressure`, "shared mode only" (`broker.hpp` + P3-BREAKDOWN's
  p3-foreign-pressure row). A forced load runs shared (`dedicated_run` stays false), so both stand there.
- `memory_modes.hpp`: `retag_give(ledger, chunk, to)` - the own give-way's one entry (ARCH 5.7: "internal
  give-way - same, by retagging locked chunks; nothing unpinned"): `Ledger::retag` moves a committed chunk's
  owner and conversation; the unused guarantee is backed but lent to evictables by retag ("experts use it
  until K/V needs it"); the HostArena's sub-allocation retag rides the same rule for the arena's chunks.
  The engine's chunk-level give-way rewiring onto the broker is p3-grow-path's (the Broker is not wired into
  `generate.cpp` on this base); what this step delivers is the gates, the rule's entry point and this note.

### Step 4 - the tests (`fcce94edbb`)

- `runtime/platform/tests/lock_test.cpp` (new; top-level ctest `lock_test`, beside `mem_ledger_test` - the
  plan's "beside" seat): the plan's "lock success", "partial lock -> stop with numbers" and "ROCm VmPin
  rule", on the plan's fake seams (fake `/proc/self/status` file, fake rlimit reader, fake `LockOps`, fake
  backend) - plus the Windows/macOS arms' checks and lines, the status parser, the arena's refusal and
  release order, the platform's default ops (the real 2 MiB alignment checked without mlock; the real-mlock
  arm runs only under this box's rlimit and skips itself below 2 MiB - deterministic by construction), the
  registration through the Ledger backend, and the ROCm pinned-alloc shape. The test caught one library bug:
  `rocm_lock_ops` truncated an ask past the TTM limit instead of refusing it (truncation broke the alloc
  contract's whole-or-nothing) - fixed in the same commit.
- `engines/qfn/src/core/memory_modes_test.cpp` (new; the engine's standalone ctest, beside `load_plan_test`):
  the plan's "forced -> shared" (the verdict's three arms) and "retag-only give" (the Ledger's retag moves a
  committed chunk's owner; the fake backend's free counter never moves - nothing unpins; wrong-dev / unknown
  chunk fail and move nothing; the HostArena's sub-allocation retag rides the same rule), plus the mode
  parse, the byte plan over the REAL planner (paul's box + the Qwen4-35B-A3B demand), the VRAM-backed == plan
  check and the lines.
- `CMakeLists.txt` + `engines/qfn/CMakeLists.txt`: the two registrations (the engine's with `Threads::Threads`
  for the Ledger's mutex, the `qfn_prefetch_test` pattern).

## Files

| file | change |
|------|--------|
| `runtime/platform/include/saguaro/platform/lock.hpp` | new - the library's declarations |
| `runtime/platform/src/lock.cpp` | new - the platform calls (Linux/Windows/macOS arms) |
| `runtime/platform/tests/lock_test.cpp` | new - the CPU test (65 checks) |
| `CMakeLists.txt` | `saguaro_platform_lock` + `lock_test` |
| `engines/qfn/include/strata/core/memory_modes.hpp` | new - the glue (mode, byte plan, verdict, lines, `retag_give`) |
| `engines/qfn/src/core/memory_modes_test.cpp` | new - the CPU test (49 checks) |
| `engines/qfn/include/strata/core/layer.hpp` | `host_arena_set_dedicated` declared |
| `engines/qfn/src/core/layer.cpp` | the arena's dedicated flag + singleton restructure + `host_arena_on`'s arm |
| `engines/qfn/src/program/generate.cpp` | the includes, `probe_ttm_pinned_limit`, `engine_lock_ops`, the arena setup at the settings read, the plan block's dedicated step, the two give-way gates |
| `engines/qfn/CMakeLists.txt` | the include + `lock.cpp` into `strata` + `memory_modes_test` |
| `engines/qfn/metal/CMakeLists.txt` | `lock.cpp` + the include into the Metal `strata` |

## Tests run and their results (CPU only, one at a time, the plan's three and nothing else)

- `lock_test` - `cmake --build scratch/build --target lock_test` rc 0 (warning-free under `maya_warnings`),
  then `CUDA_VISIBLE_DEVICES= TMPDIR=$PWD/scratch ctest --test-dir scratch/build -R '^lock_test$'`:
  **100% pass, `lock_test: 65 checks OK`**.
- `mem_ledger_test` - built and run the same way: **100% pass, `mem_ledger_test: 150 checks OK`** (the file
  is unchanged; the plan names it beside the new tests).
- `memory_modes_test` - the engine's standalone configure (`scratch/build-qfn`,
  `-DSAGUARO_BUILD_TESTS=ON -DSAGUARO_BUILD_CONVERSATION_TESTS=ON`) rc 0, then
  `ctest --test-dir scratch/build-qfn -R '^memory_modes_test$'`: **100% pass,
  `memory_modes_test: 49 checks OK`**.
- `generate.cpp` + `layer.cpp` syntax-checked rc 0 (`g++ -std=c++20 -fsyntax-only` against the scratch stub
  `cuda_runtime.h`, `-Iengines/qfn/include -Isrc -Iinclude -Iruntime/mem/include -Iruntime/platform/include`
  - the int-p3b review's method; the two stub-driven bugs it caught in the new code - the missing
  `host_arena.hpp` include and a `defined()` misused outside a preprocessor directive - were fixed before
  the first commit of steps 2/3 landed).
- Top-level configure rc 0 (`scratch/build`, the int-p3b flags); `tools/lint/raw_alloc.py` rc 0;
  `tools/check_env_ban.py` rc 0 (3118 reads, all in the allowlist - no new env reads; the engine's new
  allocation calls go through the route).
- Not run (the plan's rule): every other test module. The GPU tests are the manager's, listed below.

## Rules checked

- **MEM-11** (dedicated mode): `memory_mode: dedicated` in the settings block (the schema's value; the
  engine reads it through `--settings-file` - CFG-1/CTX-7's source rule). At load: the guarantee's host
  share + the expert RAM tier locked (`DedicatedLoadPlan.host_lock_bytes` = `kv_pinned` + `expert_ram`;
  the lock arena mlocks 2 MiB-aligned pages and registers them for DMA; the HostArena goes all-at-load -
  `host_arena_set_dedicated` + `ensure_all` per node); the guarantee's device share physically allocated
  into the Ledger pool (the route's `cudaMalloc` under the kv Scope records it - P2's route records, P3's
  DeviceArena allocates THROUGH the Ledger). The load check: `VmLck` AND `VmPin` >= plan (Linux), `VmPin`
  only (ROCm - "a lock is counted only when `VmPin` shows it, because hipHostRegister does not pin"), the
  locked working set (Windows), the wired limit (Apple - setup offered the raise, the check confirms it took
  effect); VRAM backed == plan. A failed pin stops the load with the numbers and the fix (ERR-12's line);
  `force_config` is the only way past - it continues shared, labelled FORCED. Shared stays the default, and
  what Paul, mortar and mangonel run (the mode is opt-in per config; nothing about the shared path changed
  byte for byte - the dedicated step is inside `if (o.settings.memory_mode == "dedicated")`).
- **MEM-9** (foreign pressure, off in dedicated): the foreign give-back is off in dedicated mode - the
  qe4 VRAM give-way and the host-RAM pressure monitor thread (this base's foreign-pressure responses) are
  gated on `!dedicated_run`; p3-foreign-pressure's `Broker::external_pressure` is "shared mode only"
  (`broker.hpp`), and when that job lands its pressure thread must not start in dedicated either (the gate
  variable is there for it). Shared keeps MEM-9 unchanged: give-back via the table, the game wins on mortar,
  heartbeats, regrow K/V first.
- **CTX-7** (force): `force_config` is read from the config file's settings block only (`settings_file.hpp`
  - never env, never the command line; the server validates before the spawn). It is the ONLY way past a
  failed dedicated pin (`dedicated_verdict`: failed + no force -> stop; failed + force -> shared, FORCED).
  A forced load always runs shared (ARCH 5.2a: "dedicated promises locked bytes a forced config cannot
  lock"). The request-time rules (no refusal within `max_context`; the pause/wait path) are p3-force's and
  untouched here; the gate never runs forced (p3-force's row).
- **D-008** (the decision): dedicated-server mode delivered - lock the guaranteed RAM (`host_lock_bytes`),
  reserve the VRAM at load (the device share backed into the pool), foreign give-back off (the gates),
  load-time pin check (`pin_check` + the ERR-12 stop), internal give-way still works (`retag_give` over
  `Ledger::retag`; the HostArena's sub-allocation retag beside it).
- **D-020** (no silent fallback): a failed pin stops the load with the numbers and the fix -
  `pin_failure_line`'s shape is the decision's example to the digit (`VmLck 12.0 of 96.4 GiB: LimitMEMLOCK
  is 8 MiB in saguaro.service; run ./saguaro.sh --setup or set LimitMEMLOCK=infinity`), and the stop is the
  one ERR-12 `config_invalid` line on stderr + the protocol, exit 1. `force_config` is the only way past
  (continues shared, labelled FORCED). Setup prepares the OS (`LimitMEMLOCK=infinity`, the Windows privilege
  check, the Mac wired-limit offer) - **untouched** (the plan's P11 rule); the load check confirms the
  offer took effect (`pin_check`'s macOS arm reads `iogpu.wired_limit_mb`).

## CB2 mangonel test config (the plan's acceptance: "pin failure stops; forced continues shared")

Mangonel: 4x Tesla T4, CUDA 13, 2+2 NUMA (`docs/RELEASE-CHECKS.md`). Production mangonel runs SHARED
(MEM-11) - these are test configs only, never the gate, never production (p3-force's rule's shape). The
engine build with the wiring is step 1 of the list below.

1. **Build** the engine on mangonel (CUDA; the `strata` target now compiles `lock.cpp` + the dedicated
   wiring) and the manager's usual CB2 smoke first (the wiring must not move the shared path).
2. **Pin failure stops**: a test config with `"settings": {"memory_mode": "dedicated"}`, run as a user whose
   `RLIMIT_MEMLOCK` is under the plan's host lock (the default 8 MiB does it: `prlimit --memlock=8388608
   <engine> --settings-file <config> ...`, or a systemd unit without `LimitMEMLOCK=infinity`). Expected:
   exit 1, and the one ERR-12 line with mangonel's numbers -
   `ERR config_invalid: VmLck <have> of <want> GiB: LimitMEMLOCK is 8 MiB in saguaro.service; run
   ./saguaro.sh --setup or set LimitMEMLOCK=infinity` (`<have>`/`<want>` from `/proc/<pid>/status` and the
   plan's `kv_pinned + expert_ram`); no dedicated line, no READY.
3. **The fix arm**: `sudo systemctl edit saguaro` -> `LimitMEMLOCK=infinity` (or `./saguaro.sh --setup`),
   daemon-reload, restart, the same dedicated config. Expected: the dedicated load line (the host share +
   the expert RAM tier locked, the device share backed, the pin holds), `INFO memory_mode=dedicated
   forced=0 locked_bytes=... vram_backed_bytes=...`, `VmLck`/`VmPin` in `/proc/<pid>/status` at or over the
   plan's figures, READY, and a chat round trip (the guarantee serves).
4. **Forced continues shared**: back to the small-memlock run, the same config with
   `"force_config": true`. Expected: the load goes on, labelled FORCED -
   `FORCED: guaranteed <g> x <ctx>, configured <g> x <ctx>, short <X> GiB host - the dedicated pin failed:
   VmLck ...; the load continues shared (...)` + `INFO memory_mode=shared forced=1 short_by=...`, READY, a
   chat round trip; the qe4 give-way / host-pressure responses stand (shared mode's).
5. **Shared default unchanged**: a config with no `memory_mode` (or `"shared"`) on the same box: the load
   behaves as 1.3.x - no lock, no check, no `INFO memory_mode=` line, the qe4/pressure responses as before.
6. **The retag-only give arm** needs the broker wiring (p3-grow-path) - not testable on this base; the
   mechanism is pinned by `memory_modes_test` (the Ledger's retag moves a committed chunk; the free counter
   never moves).

## GPU work owed to the manager (none run here - no GPU, no engine, no `nvidia-smi`)

- **The engine's CUDA build** (the `strata` target with `lock.cpp` + the dedicated wiring) - compile + link
  (this tree syntax-checked it against a stub, rc 0; the real build is the card box's), the engine's own
  ctest with `memory_modes_test` under a GPU toolkit, and the CB2 steps above.
- **The HIP build** (mortar / the gfx cards): `engine_lock_ops`'s ROCm arm (`routed_cudaMallocHost` IS
  `hipHostMalloc`), the `VmPin`-only pin check, the TTM refusal path (an ask past `pages_limit` refused),
  the HostArena's dedicated all-at-load on the TTM-capped backend, and the bounce-ring interaction past it.
- **The Metal build** (macOS): the wired-limit check arm + the P10 note on the load line (ARCH 17.1: the
  heaps are P10; `lock.cpp`'s macOS arm compiles to the `sysctlbyname` read only).
- **The Windows build**: the `VirtualLock` / `SetProcessWorkingSetSizeEx` arm - **compile-only on this
  tree** (never compiled here); the privilege grant is setup's check (P11).
- **The real-mlock load** on a box with `LimitMEMLOCK=infinity` (the CB2 step 3 arm) and the VmLck/VmPin
  figures against a real dedicated load.

## Open questions

1. **The lock arena vs the live copies**: the lock arena locks the plan's `host_lock_bytes` as its own
   mlock'd reserve; the engine's live K/V host copies (the session pools) and the expert RAM tier's actual
   pages are not themselves `mlock`ed by it (the arena's chunks carry the DMA registration via
   `ensure_all`/adoption). Whether the guarantee's bytes should BE the arena's pages (the arena as the K/V
   source - p3-grow-path's DeviceArena/broker wiring) or the existing copies should be `lock_range`d is
   that job's decision; this step delivers the plan's numbers locked + registered + checked, and the locked
   set is never unpinned by any existing path (the rule holds for it by construction).
2. **The figures are process-wide**: `VmLck`/`VmPin` count the process's bytes, not the guarantee's - the
   session's `cudaHostAlloc`/`cudaHostRegister` copies add to `VmPin` (the engine pins K/V host copies
   today). On a dedicated box the guarantee's bytes dominate, and MEM-11's wording is process-level, but
   the check cannot attribute figures per owner; a per-owner figure would need the Ledger's own backed
   counters as the source (MEM-3's reconcile shape) - noted for the manager's call.
3. **p3-force's fields meet here**: the pin case fills `forced`/`guaranteed`/`configured`/`short_by` in the
   glue's `ForceState` (ARCH 5.2a's shape). When p3-force lands (the plan result carries them, /metrics'
   `saguaro_forced`, /health's `forced`), the two meet - reconcile the glue's `ForceState` with the plan
   result's fields at that merge (the invalid-plan case - guaranteed = the planner's largest fitting pair -
   is p3-force's, not this job's).
4. **The device-share reserve is held, not consumed**: the guarantee's device share is `cudaMalloc`ed and
   recorded at load and held for the process's lifetime; the admission path still allocates the windows
   per conversation as today. Consuming the reserve is p3-grow-path's DeviceArena work.
5. **The INFO lines ride the generic ingestion**: `memory_mode=`/`forced=`/`short_by=` reach the server's
   `engine.info` through the existing key=value reader (no server change); /metrics' `saguaro_forced` and
   /health's `forced` are p3-force's rows.
6. **The Windows arm is compile-only** (never compiled on this tree) - the manager's Windows build is its
   first compile; the `SetProcessWorkingSetSizeEx` call's exact shape (the working-set ceiling beside the
   lock) is the plan's text's reading, to be confirmed there.

## Run discipline (the brief's rules)

No GPU anywhere (no CUDA/HIP test binary, no engine build, no `nvidia-smi`); stayed inside the worktree
(relative paths only; the one outside path is the documented venv python for the two lints); temp files and
logs under `scratch/` (the stub `cuda_runtime.h`, the smoke, the configure/build logs); committed after each
numbered step (named-path `git add`, never `git add -A`; no Co-Authored-By / Claude-Session / Assisted-by
lines); no sub-agents; no questions asked; ran ONLY the test modules the plan names (`lock_test`,
`memory_modes_test`, `mem_ledger_test`), one at a time; `serve/qfn_engine.py` never edited (never touched);
setup's OS preparation untouched (P11); no `cd`, no `git stash`, no `pkill -f`/`pgrep -f`.