# REPORT-mu-2-mac-drain - MU-2: PressureMonitor's asks drain into the Metal arena (give at warn/critical, regrow), replacing pressure_tick

Branch `saguaro/q1-mu-2-mac-drain`, base int-14g (beta.6/7 line). The plan: PLAN-mu-2-mac-drain.md.
CPU only - no GPU, no engine run, no nvidia-smi; the Metal tree cannot build on this Linux host (the
plan says so), so every Apple-side check is listed for the Mac in section 5. Commits: b68ada2ac
(the stopgap merge, below), 63a283435 (step 1), 32426a922 (step 2), and this step's (docs + report).

## 1. What changed and why

MU-3 (merged in int-14g) gave PressureMonitor the Mac sampler and the decision table
(mac_pressure.hpp: a warn gives 1.5 GB, a critical half the pool in use, the 2 s same-level window,
the share-rising counted rule, the 10 s hold, the hysteresis regrow room) and the monitor now posts
`PressureRequest{Where::unified, 0, want}` - but nothing drained them (mu-3's FIX-REPORT: "Where::unified
is not on this base, so the monitor's asks have no drain until MU-2's wiring"). On beta.7 nothing
shrank the 14.4 GB arena when macOS was short: first-turn TTFT p50 802 s vs rc3's 53 s (Mac 12-19
00:25). The beta.8 stopgap (saguaro/q1-mac-pressure-tick-restore, e6b4e458c) restored
`Window::pressure_tick` until this wiring. This branch merges that stopgap (b68ada2ac - clean: HEAD
was its ancestor) and DELETES it in the same change that wires the real path (the plan step 1: "delete
the stopgap pressure_tick in the same change").

The wiring, in the shared code (testable here) with the Apple side kept to four seams:

* **NEW `runtime/mem/include/saguaro/mem/unified_drain.hpp`** - the drain half:
  * `UnifiedArenaEvictable` - the arena as the give-way table's rank-7 Evictable on unified
    (DESIGN-metal-unify 6's MU-2 row: "the arena as `experts` Evictable rank 7 on unified"):
    owner `experts`, rank READ from the compiled table's `expert_vram_cache` step (D-002),
    releasable on `Where::unified` only, `release` = the arena's give (capped at the ask),
    `offer` = the arena's grow-back within the room. Ops injected (the engine wires the Metal seams;
    the CPU test a fake arena).
  * `UnifiedGiveDrain` - the two gates the Mac's 12-19 interim measurement added (INPUT paragraph):
    - GATE 1, skip when available is high: a give is skipped while macOS's available share
      (`kern.memorystatus_level`, %) stands at or above `kUnifiedGiveSkipPct` (30%). The level lags
      its own count by seconds - the measured warn band is 8-23%, the stale warn at 46% freed 0.00,
      and the arena wore 16.1 -> 9.3 GB on warns that no longer matched the memory. An unknown share
      (-1) never skips. The skip says one `mem.unified_skip` line per stand.
    - GATE 2, hysteresis on a dry give: when a give freed NOTHING (the arena is at its least layout),
      further gives are suppressed until the CLEAR resets them (the device path's two-round rule,
      `kUnansweredRoundsToStop`, is the sibling). One `mem.unified_dry` line.
    - The CLEAR runs `Broker::regrow()` (K/V first, then experts - D-008) and says one
      `mem.unified_clear` line; a give that freed bytes says `mem.unified_give{want,freed}` and the
      Broker's one-line-per-give `mem.give{...rank=7}` rides with it (MEM-7).
* **`engines/qfn/src/program/generate.cpp`** (the serve loop):
  * the four Metal seams declared under `SAGUARO_GPU_METAL` (`window_arena_give`, `window_arena_grow`,
    `window_unified_used`, `window_unified_free`);
  * the arena's Evictable + a unified `Broker` (free bytes = `window_unified_free()` - the room under
    the engine's footprint cap, NOT macOS's available-now: D-046 "free bytes judged against the cap")
    + the `UnifiedGiveDrain` (give through `Broker::external_pressure(Where::unified, 0, want)`,
    CLEAR through `Broker::regrow()`, pct read from `mac_pressure_state()` at the quiet point);
  * `fmonitor`'s `Samplers::mac` set to MU-3's adapter on Apple (`mac_sample_pressure`,
    `pool_used` = the arena's bytes in use - the stopgap's figure; the critical give's basis). Before
    this the engine's monitor never set the Mac slot, so the Mac sampler MU-3 wrote never ran;
  * `foreign_unified_tick()` drains the queue at `park_tick`'s pace (about once a second, with or
    without the conversation cache, on the serve thread between steps - the stopgap's quiet point),
    with the card drains' stale-before-clear rule (REVIEW N3: asks queued before a CLEAR are dropped);
  * the card-0 drain no longer picks the unified asks up as device asks (they carry dev 0; the
    predicate now excludes `Where::unified`).
* **`engines/qfn/metal/src/engine/window.cpp`** (Apple-only, minimal):
  * the stopgap DELETED: `pressure_tick()` + its four `press_*` members + `kv_fit`'s call. Reference-
    free again (grep over engines/qfn/metal finds only comments); `mem_pressure()` stays for
    `kv_short`'s level read (1.3.11: a critical gives an idle K/V back), as cec236b63 restored it.
  * `Window::arena_give` (give_way by_size - stream.h:75-77's rule: an idle arena macOS compressed is
    mostly not resident - with the gave-back log line the Mac's acceptance reads),
    `Window::arena_grow` (grow_back bounded by mac_facts.hpp's `pressure_regrow_fits` - the n-gram
    table's reserve included; this is mu-3 review N1's "one line at MU-2 wiring time"),
    `Window::unified_free` (footprint_cap less the process footprint) and the four seams.
* **`engines/qfn/metal/CMakeLists.txt`**: MU-3's adapter (`runtime/mem/platform/mac/mac_pressure.cpp`)
  compiled into the strata target the way the top tree seats it (this project cannot see the
  `saguaro_mem_mac_pressure` target) - the lock.cpp precedent. The Apple API calls live only there.
* **Docs** (the mu-3 review left them to MU-2's wiring): `docs/SETTINGS.md`'s hand-written
  `SAGUARO_METAL_PRESSURE` row and `docs/METAL.md`'s RAM paragraph now describe the shared-mode
  pressure path (gates included; GLM's own pressure_tick and its `0` switch unchanged -
  `src/metal/glm_metal.cpp` keeps its own).

Out of scope here, by the plan: DESIGN's full MU-2 row also names idle conversations' parts parking
at ranks 3/6 (Q2), K/V growth through claims + `Broker::grow` on `mem`, and `regrow()` on claim
release / park / trim / reclaim - the conversations' and K/V sides of the table. This job is the
arena's drain (the plan's step 1 wording and its acceptance); those rows stay open in DESIGN.

## 2. Files

| file | change |
|---|---|
| `runtime/mem/include/saguaro/mem/unified_drain.hpp` | NEW: the arena's Evictable + the gated drain |
| `runtime/mem/tests/unified_drain_test.cpp` | NEW: the plan's CPU test (step 2) |
| `CMakeLists.txt` | the `unified_drain_test` seat (after mac_pressure_test's) |
| `engines/qfn/src/program/generate.cpp` | the seams' declarations, the sampler wiring, the unified Broker/Evictable/drain, `foreign_unified_tick`, the card-drain exclusion |
| `engines/qfn/metal/src/engine/window.cpp` | the stopgap deleted; `arena_give`/`arena_grow`/`unified_free` + the four seams |
| `engines/qfn/metal/CMakeLists.txt` | the adapter compiled into strata |
| `docs/SETTINGS.md`, `docs/METAL.md` | the mu-3-left wording, updated |

## 3. Tests run and their results (the plan's named modules, one at a time)

* **`unified_drain_test`** (NEW, ctest #102) - the plan step 2's "CPU tests with mu-4's fake
  unified-memory host: warn -> give, clear -> regrow, no thrash (hysteresis), K/V growth beside it
  (D-019 reserve)". gpu::fake's unified mode (MU-4) is the "as a Mac" pool (64 MiB pool, 20 MiB
  capacity); a `FakeArena` mirrors the Metal tree's give_way / grow_back at the test's scale (whole
  slots retired/revived; the pool's ceiling stands in for `pressure_regrow_fits`); the REAL
  PressureMonitor's Mac beat (scripted samples, `beat_at`'s clock), the REAL Broker and the REAL
  UnifiedGiveDrain run the whole path. Pinned (63 checks):
  - warn -> give: the ask on `Where::unified`, the arena's 3 slots back through rank 7, the pool's
    free grown, the `mem.unified_give` and `mem.give{...rank=7}` lines present;
  - clear -> regrow: the 10 s hold + the hysteresis room post the CLEAR, the slots revived, the pool
    back to its shape, the press over;
  - no thrash: the counted rule (a lasting warn whose share rose posts nothing, the arena stands);
    GATE 1 (the M2 Max's stale warn at 46%: the monitor posts, the drain skips, the arena HOLDS ITS
    FILL across five beats - the 32 GB Mac's acceptance - and answers once the share falls under the
    bar); GATE 2 (a give that freed NOTHING suppresses the flogging until the CLEAR resets it);
  - K/V growth beside it: the K/V takes the freed room from the SAME pool (2 + 1 MiB), one byte past
    the 20 MiB capacity refuses - D-019's reserve (the OS working set counted once) never eaten; the
    regrow with no room under the cap leaves the arena given ("the rest when macOS has the memory"),
    with the room back it fills to the cap (D-046);
  - plus: the rank read from the compiled table (7), the owner, the Where filter, the release cap,
    the drain ignoring the card's and the host's asks, MEM-11's dedicated silence.
  Result: build rc 0; **63 checks OK** run directly (scratch/run_unified_drain.log) and through
  ctest (scratch/run_unified_drain_ctest.log, test #102 Passed).
* **`tools/check_non_linux.py`** (plan step 3; "pass check_non_linux / ci-metal-configure if it has
  landed" - check_non_linux HAS landed, ci-metal-configure has NOT: nothing in the tree names it
  beyond this plan). Result: **rc 0** on the final tree (scratch/check_non_linux_final.log; an
  earlier run after step 1, scratch/check_non_linux_mu2.log, identical verdict). 42 SKIPs, all the
  tool's named-and-never-hidden kinds (Apple-SDK headers, no ggml checkout, the pool_affinity world)
  - none from this diff. The verdict line: 633 kernel entry points declared, 550 called, all defined
  in every backend.
  - generate.cpp's phase-2 SKIP is PRE-EXISTING on this base (the tool's `host_includes` lacks
    `runtime/mem/include`, `runtime/sample/include`, `src` and the Apple `sys/sysctl.h` - the failure
    is at generate.cpp:1's `mem_route.hpp` and :92's Apple guard, none of it this diff). To verify
    THIS diff anyway: generate.cpp compiled by hand in the tool's non-Linux world
    (`-DSAGUARO_GPU_METAL=1 -U__linux__`, the metal_compat stubs first, the missing include paths
    added, a scratch stub for the Apple `sys/sysctl.h`): **rc 0, zero output**
    (scratch/gen_nonlinux.o, scratch/gen_nonlinux.err). The step-1 commit carries this record.
* Not run (the brief: only the plan's named modules, one at a time): the full ctest suite, the
  serve/tools suites, the engine builds. `mac_pressure_test` / `pressure_test` were NOT re-run -
  this diff changes neither their sources nor the monitor's Mac beat (the test drives the monitor as
  it stands).

## 4. The Mac's acceptance test (the plan's deliverable)

Reference: saguaro/q1-mac-arena-fill 711ae3251 (NOT in this repository - DESIGN-metal-unify 1; the
Mac agent fetches it). Its scenario + numbers are the acceptance; the M2 Max 32 GB is the box.

1. **The soak's first-turn TTFT lands back in rc3's band.** The beta.7 soak ran at first-turn TTFT
   p50 802 s vs rc3's 53 s because nothing drained the arena under pressure. On the 32 GB M2 Max,
   the arena-fill scenario with `memory_pressure -S -l warn` (and a `-l critical` round) during the
   2-chat decode: first-turn TTFT p50 within rc3's band (~53 s, seconds not hundreds), heartbeats
   continue through the gives, memory free does not sit at 11-13% with the arena whole.
2. **The gave-back lines are present.** During the warns, stderr carries
   `strata metal stream: macOS's memory pressure - the expert arena gave back N slots (X GB of RAM);
   the arena is Y GB now` (Window::arena_give) with the monitor's
   `mem.pressure_mac_enter/give` and the drain's `mem.unified_give` + the Broker's
   `mem.give{from_owner=experts,...rank=7}`; after ~10 s normal,
   `strata metal stream: the expert arena grew back X GB (N slots) ...` (Window::arena_grow) with
   `mem.pressure_mac_clear` + `mem.unified_clear`.
3. **The arena holds its fill (the INPUT's gate, on the box).** With warns arriving while the
   available share is high (the 46% case): `mem.unified_skip{available_pct=...}` lines and the arena
   NOT shrinking; no warn storm over 10 min (the counted rule + the 10 s hold); after an empty give,
   `mem.unified_dry` and no further gives until the clear. The arena ends the soak at (or near) its
   planned fill, not worn down (16.1 -> 9.3 GB must not repeat).
4. **Fresh-chat decode at ~39K context: >= 20.8 tok/s** (the arena-fill reference's number; v1.3.11
   was 18.2) - the regrow puts the arena back, so decode keeps its hit rate.
5. **K/V beside the arena (D-019's reserve, on the box):** a growing conversation's K/V takes the
   arena's give-back (kv_room's room grows); the engine's footprint stays under `footprint_cap`
   (`pressure_regrow_fits` bounds the regrow, the n-gram reserve included); nothing refuses inside
   `max_context`.
6. **The Metal build's compile checks** (section 5's first item) carry the wiring: window.cpp's
   seams, the adapter compiled into strata, generate.cpp's block.

## 5. GPU / Mac work owed to the manager

* **The Metal build** (the Mac agent): `strata` compiles + links with the four seams, the
  `Window::arena_give/arena_grow/unified_free` members and MU-3's adapter compiled into the target
  (engines/qfn/metal/CMakeLists.txt's strata source list). The Metal tree cannot build on this Linux
  host - the plan says so - so this diff's Apple side is verified reference-free instead (no
  `press_*`/`pressure_tick` left in engines/qfn/metal; grep clean) and by generate.cpp's non-Linux
  world compile (section 3).
* **The acceptance soak** (section 4) on the M2 Max 32 GB, after the build check.
* **`SAGUARO_METAL_PRESSURE`'s remaining readers**: window.cpp's `mem_pressure()` (kv_short's level
  read, kept) and glm_metal.cpp's own pressure_tick (GLM, untouched). The env_reads_allow.txt entry
  for window.cpp stays valid (the read stands); no new env reads were added.
* No GPU card test is owed from this diff: no CUDA/HIP code path changed (the generate.cpp edits are
  `SAGUARO_GPU_METAL`-guarded; the card-drain predicate edit is backend-neutral and covered by the
  CPU test's shape). The engine's CUDA/HIP builds were not run here (no nvcc on this box; the
  manager's CUDA sm_75 check per MANAGER-COMPILE-CHECK.md covers the tree if wanted - the diff's
  shared-code surface is one header + one predicate).

## 6. Open questions

1. **Gate 1's bar (30%).** Chosen from the INPUT's measured numbers (the warn band 8-23%, the stale
   46% one freed nothing). It is one constant (`kUnifiedGiveSkipPct`) with one test pin; the Mac
   acceptance (section 4.3) confirms or moves it. A Mac whose warns legitimately arrive above 30%
   (a much bigger box, or a different macOS build's level mapping) would need the bar raised.
2. **The stopgap on beta.8.** `saguaro/q1-mac-pressure-tick-restore` (merged into q1-int-14h,
   8bfd373f7) carries `Window::pressure_tick`. This branch deletes it; when MU-2 lands on the beta.8
   line the two meet and the resolution is THIS diff's deletion (the manager's merge call - the
   stopgap's own commit message says it lives "until MU-2 wires PressureMonitor's asks").
3. **The drain's pace.** `park_tick`'s ~1 s, the stopgap's quiet point (between windows, serve
   thread). During a very long solo reply the give can wait for the reply's park ticks (they run
   during it - 30280's "a long solo reply" call). If the acceptance shows the give landing too late
   under a rising critical, the drain can also ride the card settle (`elastic_idle`'s may_give point)
   - one call site, no design change.
4. **The monitor's `mac_given_` vs the drain's actual give.** The monitor counts what it POSTED; the
   drain may skip some (the gates). The CLEAR's regrow room is then larger than what was really
   given - harmless (grow_back revives only retired slots; the fits lambda bounds the rest), but the
   log's `given=` is the posted figure. If the acceptance wants the honest figure, the drain's
   counters (`given()`) are the source and one protocol line could carry them.
5. **DESIGN's wider MU-2** (section 1's last paragraph): the conversations' ranks 3/6 parking on
   unified, K/V through claims + `Broker::grow`, `regrow()` on claim release - still open in
   DESIGN-metal-unify 6; this plan scoped MU-2 to the arena's drain.
6. **`ci-metal-configure`** - named by the plan, absent from the tree (nothing beyond this plan
   names it). If it lands, it must pass with this diff's CMake changes (the adapter in the strata
   source list).

## 7. Process notes

Committed after each numbered step (the merge b68ada2ac carries the stopgap in so step 1's change
deletes it in the same change); named-path adds only, never `git add -A`; no Co-Authored-By /
Claude-Session / Assisted-by lines; no push. No GPU, no engine run, no nvidia-smi; no path outside
the worktree; scratch/ for every log (scratch/run_unified_drain*.log, scratch/check_non_linux_*.log,
scratch/gen_nonlinux.*, scratch/build_unified_drain.log, scratch/cmake_configure.log, scratch/hdr_check.cpp
+ scratch/stubs/ for the manual compiles); serve/qfn_engine.py untouched; no sub-agents; relative
paths only; the plan's named test modules only, one at a time.