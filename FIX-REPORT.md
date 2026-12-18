# FIX-REPORT.md - p3-memory-modes: the REVIEW-RESULT.md (FIX-FIRST) findings, fixed

Review: `REVIEW-RESULT.md` (commit `2e191e4120`, diff `90e6c05592..dfc0cf26d2` + the review) against
`PLAN-p3-memory-modes.md` incl. its closing UPDATE (Ken 12-17, D-041) and `REPORT-p3-memory-modes.md`.
Verdict FIX-FIRST on one item (F1, the missing UPDATE) + one medium (F2) + three nits (F3, F4, F5).
**Every finding is fixed**; five commits, one per finding:

| finding | commit | files |
|---------|--------|-------|
| F1 (FIX-FIRST) - UPDATE D-041 not implemented | `b9b29c71b8` | `engines/qfn/include/strata/core/memory_modes.hpp`, `engines/qfn/src/program/generate.cpp`, `engines/qfn/src/core/memory_modes_test.cpp`, `runtime/platform/include/saguaro/platform/lock.hpp`, `engines/qfn/CMakeLists.txt` |
| F2 (medium) - `host_arena()` lost its thread-safe first-use init | `9114bce2a8` | `engines/qfn/src/core/layer.cpp` |
| F3 (nit) - unsynchronised load-time globals undocumented | `f60490274b` | `runtime/platform/src/lock.cpp`, `runtime/platform/include/saguaro/platform/lock.hpp` |
| F4 (nit) - misleading fix line on the VmPin-short arm | `3bece6fc4e` | `runtime/platform/src/lock.cpp`, `runtime/platform/include/saguaro/platform/lock.hpp`, `runtime/platform/tests/lock_test.cpp` |
| F5 (nit, informational) - device-share loop leaves the CUDA device on the last card | `8fdc0fce81` | `engines/qfn/src/program/generate.cpp` |

## F1 (blocking, plan conformance) - the UPDATE (D-041) is now implemented: FIXED

The plan's closing UPDATE binds: *"there is NO force_config. A failed dedicated pin continues on SHARED
with a loud load line + /metrics saguaro_pin_failed (p3-force does the reporting); do not add or read
force_config here."* The delivered code did the opposite (read `o.settings.force_config`, stopped with
ERR-12 `config_invalid` + exit 1 on a failed pin, continued shared only under `force_config`, labelled
FORCED). The rework follows the review's own sketch:

- **`memory_modes.hpp`**: `dedicated_verdict` loses the `force_config` parameter and the stop arm -
  `ModeVerdict` is now `{mode, pin_failed, short_by, short_where}`: pin ok -> dedicated; pin failed ->
  **shared, `pin_failed`**, no stop path exists. `ForceState` / `force_state_of` / `forced_line` are
  **removed** (the FORCED label and p3-force's ARCH 5.2a reporting fields were force_config's machinery;
  D-041's parenthetical assigns the reporting to p3-force, which will define the fields on the plan
  result itself). `pin_failed_line(v, pin_line)` replaces `forced_line` - the loud line: the pin's
  numbers and the fix (lock.hpp's `pin_failure_line`), the shortfall, and "the load continues SHARED";
  no FORCED label. The header's THE FAILED PIN block and the verdict/lines comments carry D-041.
- **`generate.cpp`**: the dedicated step **no longer reads `o.settings.force_config`** (the only read
  on this path; the settings schema's `force_config` key itself stays - it is p3-force's hook, and
  setup/gate/tooling still write and validate it). The stop arm (`ERR config_invalid` + `return 1`) is
  replaced by the loud continuation: `saguaro generate: WARNING: the dedicated pin failed: <pin_line> -
  short <X> GiB <where>; the load continues SHARED (...)` on stderr, and on the protocol
  `INFO memory_mode=shared pin_failed=1 short_by=<n> short_where=<w>`. `dedicated_run` stays false on
  the failed pin (the give-way gates of step 3 stand - shared mode's responses), the locked/backed
  bytes stand (nothing silently given back). The dedicated success INFO line drops the now-dead
  `forced=0` key (`INFO memory_mode=dedicated locked_bytes=... vram_backed_bytes=...`; no consumer of
  `forced` exists anywhere in serve/). Comments aligned (the dedicated-step block, the settings-read
  comment: "force_config is not read here - it stays a p3-force hook").
- **`lock.hpp` + `engines/qfn/CMakeLists.txt`**: the two comments that described the stop/FORCED
  behaviour now describe D-041's.
- **`memory_modes_test.cpp`** reworked per the review's note: the verdict block is three checks (pin
  holds -> dedicated; failed pin -> shared + `pin_failed` + the numbers; no stop arm exists to test)
  and the lines block pins `pin_failed_line` (leads with the failed pin, carries the fix and the
  shortfall, says the load continues SHARED, no FORCED). The plan's "forced -> shared" test seat is
  now "failed pin -> shared" - the behaviour the UPDATE names.

**The `saguaro_pin_failed` decision** (the review left it open: "emitted here or explicitly left to
p3-force - confirm with Ken"; unattended, so decided here): the UPDATE's parenthetical reads as
p3-force's, so the `/metrics` counter named `saguaro_pin_failed` is **left to p3-force**; what this
job delivers is its source - the `pin_failed=1` INFO fact, which rides the server's existing generic
key=value ingestion (`serve/server.py:1886-1891`) and already reaches `/metrics` through the generic
spread of `engine.info` (`serve/server.py:7026`). p3-force's row then names the counter officially.
This is the conservative reading: the failure is reported loudly and is machine-readable today, and
no p3-force reporting surface is built here.

**Not done here (the manager's, per the review's timing note)**: `ref/SPEC-saguaro.md`'s MEM-11 and
CTX-7 rows and `ref/DECISIONS.md` still carry the pre-UPDATE force_config behaviour (D-041 is not in
DECISIONS.md yet). The plan file's UPDATE is the later word and the brief makes plan conformance
binding, so the code was reworked to the UPDATE; the SPEC/DECISIONS amendment is a doc decision for
the manager/Ken. The review's "do not merge until the plan/SPEC and the code agree on one behaviour"
stands: the code now agrees with the PLAN; the SPEC needs its two rows amended to match.

## F2 (medium) - `host_arena()` thread-safe first-use init: FIXED

`engines/qfn/src/core/layer.cpp`: the bare `if (g_arena_ptr == nullptr) { ... }` check-then-create is
restored to a thread-safe first-use init - `static std::once_flag` + `std::call_once` around the
original construction (the dedicated flag and the TTM limit are still read inside the init, and
`g_arena_ptr` stays the handle `host_arena_set_dedicated`'s already-exists check reads, so the
"mode fixed at first use" semantics are unchanged). p3-mem-thread-pregrow / p3-grow-path moving the
first ensure off the main thread can no longer turn it into a data race / double creation. The
review's alternative (an explicit first-use-on-main-thread assertion) was not taken - call_once makes
the guarantee unconditional instead of conditional on a debug build.

## F3 (low) - unsynchronised load-time globals: FIXED (comments)

`runtime/platform/src/lock.cpp`: one-line comments on `aligned_maps()`' side map and
`windows_locked_total()` - both unsynchronised by design, the library's contract is load-time
single-threaded use; a future multi-threaded caller must serialise. `lock.hpp`'s `LockArena` class
note carries the same sentence (the header is where a caller looks). No behaviour change.

## F4 (low) - the misleading fix line on the VmPin arm: FIXED

`runtime/platform/src/lock.cpp` `pin_failure_line`'s Linux arm: when the failing figure is `VmPin`
(the review's case - mlock succeeded, `cudaHostRegister` refused, rlimit over the ask), the line no
longer blames the box's RAM or the cgroup's memory cap; it now says the locked pages never became
pinned bytes - the DMA registration refused them (cudaHostRegister, or the driver's pinned-memory
ceiling: ROCm's TTM limit) - and points at the driver/dmesg, noting LimitMEMLOCK is not the binding
figure for that arm (the rlimit gates the mlock, so the arm's verdict is limit-independent at any
limit). The text covers the ROCm arm's TTM refusal too (the old limit-led lines misnamed that case
as well). The `VmLck`-short arms are untouched: the plan's ERR-12 example to the digit, the
unlimited-limit cgroup/RAM arm and the sufficient-limit RAM arm keep their exact lines. `lock.hpp`'s
doc comment follows. `lock_test.cpp` pins the review's case (+2 checks): the registration refusal
fails on VmPin, and its line under a sufficient limit names the registration and not `memory.max`.

## F5 (low, informational) - the device left on the last card: FIXED (cheap)

`engines/qfn/src/program/generate.cpp`: the dedicated step's device-share loop now ends with
`cudaSetDevice(primary_device)` under the same non-Metal guard as the loop's per-card pick, so the
rest of the load sees the device state it would see without the dedicated step. The review called it
harmless on this base; it is now harmless by construction.

## Tests (CPU only, the plan's modules only, one at a time, `TMPDIR` under `scratch/`, `CUDA_VISIBLE_DEVICES=`)

- `memory_modes_test` - built (`scratch/build-qfn`) and run: **Passed, `memory_modes_test: 47 checks OK`**
  (was 49: the two ForceState/forced-line checks went with the removed API; the verdict block 5 -> 3,
  the lines block reworked 3 -> 4 + the 3 dedicated-load checks kept).
- `lock_test` - built (`scratch/build`, warning-free) and run: **Passed, `lock_test: 67 checks OK`**
  (was 65; +2 from F4's pin). The plan's ERR-12 example checks still pass to the digit.
- `mem_ledger_test` - re-run beside them: **Passed, `mem_ledger_test: 150 checks OK`** (file unchanged).
- `generate.cpp` + `layer.cpp` syntax-checked rc 0 after F1/F2/F5 (`g++ -std=c++20 -fsyntax-only`,
  the scratch stub `cuda_runtime.h` + `-DSTRATA_VERSION -DCUDART_VERSION`, the int-p3b review's
  method). No test module beyond the plan's three ran; no assertion was weakened (F1's rework removes
  checks that pinned removed API - the review names the rework itself).

## GPU tests owed to the manager (none run here - no GPU, no engine build, no `nvidia-smi`)

Carried from `REPORT-p3-memory-modes.md`, with the CB2 steps reworked for D-041 (the review: steps 2
and 4 needed rework once F1 landed):

- **The engine's CUDA build** (the `strata` target with `lock.cpp` + the dedicated wiring) - compile +
  link, the engine's ctest with `memory_modes_test` under a GPU toolkit, and the CB2 steps below.
- **The HIP build** (mortar / the gfx cards): `engine_lock_ops`'s ROCm arm, the VmPin-only pin check,
  the TTM refusal path (now also F4's line arm on a real VmPin short), the HostArena's dedicated
  all-at-load on the TTM-capped backend, and the bounce-ring interaction past it.
- **The Metal build** (macOS): the wired-limit check arm + the P10 note on the load line.
- **The Windows build**: the `VirtualLock` / `SetProcessWorkingSetSizeEx` arm - compile-only on this
  tree (never compiled here); F3's comment sits on that arm's global.
- **The real-mlock load** on a box with `LimitMEMLOCK=infinity`, and a real registration refusal
  (F4's arm) if the box can produce one.
- **CB2 mangonel steps** (test configs only, never the gate, never production):
  1. Build the engine on mangonel + the manager's usual CB2 smoke first (the shared path must not move).
  2. **(reworked) A failed pin continues shared - it does NOT stop**: a test config with
     `"settings": {"memory_mode": "dedicated"}` run as a user whose `RLIMIT_MEMLOCK` is under the
     plan's host lock (the default 8 MiB does it). Expected now: the load goes on - the loud
     `WARNING: the dedicated pin failed: VmLck <have> of <want> GiB: LimitMEMLOCK is 8 MiB in
     saguaro.service; run ./saguaro.sh --setup or set LimitMEMLOCK=infinity - short <X> GiB host; the
     load continues SHARED (...)` line, `INFO memory_mode=shared pin_failed=1 short_by=...`, READY,
     and a chat round trip on shared mode's responses (the qe4 give-way / pressure thread stand).
     (The old expectation - exit 1, no READY - is D-020's stop, superseded by D-041.)
  3. **The fix arm**: `LimitMEMLOCK=infinity` (or `./saguaro.sh --setup`), the same dedicated config.
     Expected: the dedicated load line, `INFO memory_mode=dedicated locked_bytes=...
     vram_backed_bytes=...` (the `forced=0` key is gone), VmLck/VmPin at or over the plan, READY, a
     chat round trip.
  4. **(reworked) The force_config arm is gone**: there is no force_config on the pin path. A config
     that still carries `"force_config": true` parses (the schema key stays - p3-force's hook) and is
     ignored by the dedicated step; the run behaves as step 2 (failed pin -> shared, loudly). What
     step 4 used to test (forced continues shared labelled FORCED) no longer exists.
  5. **Shared default unchanged**: a config with no `memory_mode`: the load behaves as 1.3.x - no
     lock, no check, no `INFO memory_mode=` line.
  6. The retag-only give arm still needs the broker wiring (p3-grow-path) - not testable on this
     base; the mechanism stays pinned by `memory_modes_test`.

## Left as-is (decided, not overlooked)

- **`REPORT-p3-memory-modes.md`** is the coder's record of the pre-UPDATE run and is left unamended;
  its CTX-7 / D-020 rows and CB2 steps 2/4 describe the force_config behaviour this branch no longer
  has - this report supersedes those passages (the review assigned the report rework to the F1
  decision, which landed here).
- **`ref/SPEC-saguaro.md` MEM-11/CTX-7 + `ref/DECISIONS.md` D-041**: the manager's (see F1).
- **The report's open questions 1, 2, 4, 6** (the lock arena vs the live copies, the process-wide
  figures, the held device-share reserve, the Windows compile) are unchanged by these fixes. Open
  question 3 (the glue's `ForceState` meeting p3-force's fields) is moot - `ForceState` is removed;
  p3-force defines the fields on the plan result per ARCH 5.2a, and `pin_failed=1` is the fact its
  `saguaro_pin_failed` row reports on.
- `serve/qfn_engine.py` never touched (never needed - the INFO lines ride the server's existing
  generic ingestion; `serve/server.py` unchanged). Setup's OS preparation untouched (P11).

## Run discipline

No GPU anywhere (no CUDA/HIP test binary, no engine build, no `nvidia-smi`); stayed inside the
worktree (relative paths only); temp files and logs under `scratch/`; committed after each finding
(named-path `git add`, never `git add -A`; this report committed with `-f` - the file is on the
repo's info/exclude, the house way for REPORT-*/FIX-REPORT files the brief names); no Co-Authored-By
/ Claude-Session / Assisted-by lines; no sub-agents; no questions asked; ran ONLY the test modules
the plan names (`memory_modes_test`, `lock_test`, `mem_ledger_test`), one at a time; no `cd`, no
`git stash`, no `pkill -f`/`pgrep -f`.