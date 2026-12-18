# REPORT-mu-3-mac-pressure - 1.4 P3 item 19 (MU-3): the Mac pressure samplers into PressureMonitor

Base: saguaro/q1-int-14d (dc22ce06f7). Plan: PLAN-mu-3-mac-pressure.md; ref/DESIGN-metal-unify.md 4
("macOS pressure") + 6 (MU-3 row), ref/PLAN-migration.md P3 item 19, ref/SPEC-saguaro.md MEM-9 /
MEM-14. No card ran, no GPU code was built, no engine was run: CPU host build + ctest only
(`CUDA_VISIBLE_DEVICES=`, `TMPDIR=$PWD/scratch`, logs under scratch/). Branch
saguaro/q1-mu-3-mac-pressure, 5 commits, no push. This report is committed with `git add -f`: the
shared repo's info/exclude lists this exact path, and the run brief's "commit it" wins over the
exclude (the int-14d precedent's disclosed deviation - the tracking status the only one); disclosed
here for the manager to keep or drop.

## 1. What changed, per step (commit per step, named paths)

**Step 1 (c52f0f498d) - the sampler interface and the decisions, pure and Linux-tested.**
- NEW `runtime/mem/include/saguaro/mem/mac_pressure.hpp`: the Mac sampler's vocabulary and the
  decision table, header-only and pure like the rest of runtime/mem:
  - `MacUseFigures` - one sample: `valid`, `level` (0 normal / 1 warn / 2 critical), `pct`
    (kern.memorystatus_level, % of RAM available), `phys` (hw.memsize), `pool_used` (the engine's
    unified-pool bytes in use - the critical give's basis), plus `footprint`
    (task_vm_info.phys_footprint), `wired_limit` (iogpu.wired_limit_mb) and `swap_used`
    (vm.swapusage) carried for the log line and the reconcile (the decisions do not read them).
  - `MacPressureConfig` - THE METAL TREE'S SETTINGS as config, per DESIGN 4 ("which become the Mac
    sampler's config"): `warn_give` = arena_budget.h's kPressureStep (1.5 GB), `hold_ms` =
    kPressureHold (10 s), `same_level_ms` = 2 s (arena_budget.h:163-164). The M2 Max measurement
    that motivated each rule stays in the comments (the plan's requirement).
  - `mac_pressure_step()` - arena_budget.h:166-178's pressure_step restated in plain integers:
    a warn gives 1.5 GB, a critical half `pool_used`, at most every 2 s at one level, and a warn
    that lasts gives again ONLY when the last give-back did NOT raise the share (the M2 Max lag
    rule - a give whose share rose was answered; giving again was "for nothing"); normal over the
    10 s hold with bytes given and a warn floor recorded gives the hysteresis room
    `(pct - floor)/100*phys - warn_give` (the timer-only grow-back's warn storms excluded).
  - `mac_regrow_fits()` - arena_budget.h:185-187's pressure_regrow_fits restated: within the
    round's limit and under the engine's own cap, never the OS's keep.
- `runtime/mem/include/saguaro/mem/pressure.hpp`: `Samplers::mac` (null: Mac sampling off - the
  sampler interface), `Config::mac`, `beat_at(now)` (the beat at an injected time - the CPU test's
  clock; `beat()` is this at steady_clock::now()), `beat_mac()` restating Window::pressure_tick's
  state machine (W:3352-3380: was / since / warn floor / pct-at-last-give, plus the monitor's own
  posted-give counter), posting `PressureRequest{Where::unified, 0, want, false}` - the give runs
  through `Broker::external_pressure(unified, 0, want)` at a quiet point (the MEM-7 table: idle
  conversations park before the arena shrinks, Q2) and the CLEAR (want 0) through
  `Broker::regrow()` (K/V first, then experts, D-008) - the same path the Linux samplers' asks
  take. Log lines `mem.pressure_mac_enter / _give / _clear` in the house shape; `mac_pressed()`
  accessor; the dedicated-mode guard (MEM-11) covers the Mac slot because it lives in `beat_at`.

**Step 2 (11faa3424e) - the thin Mac adapter (Apple API calls only there).**
- NEW `runtime/mem/platform/mac/mac_pressure.cpp` + `runtime/mem/include/saguaro/mem/mac_pressure_mac.hpp`:
  `mac_sample_pressure(pool_used)` - the six reads and nothing else:
  kern.memorystatus_vm_pressure_level (1/2/4 -> 0/1/2; unreadable: invalid sample),
  kern.memorystatus_level, hw.memsize, task_info(TASK_VM_INFO).phys_footprint (MEM-3's one
  process figure), iogpu.wired_limit_mb (MEM-11's dedicated figure; 0 unset), vm.swapusage.
  No state, no decisions, no caching (the thread beats at 1 Hz; window.cpp's 0.5 s cache was a
  per-window decode-loop artifact). The window's SAGUARO_METAL_PRESSURE=0 switch is NOT ported:
  the pressure thread runs in shared mode only, and an env read here would need an
  env_reads_allow entry for a switch the mode already carries.
- `CMakeLists.txt`: the APPLE-gated `saguaro_mem_mac_pressure` STATIC target beside maya_mem_planner
  (the Linux build never compiles the adapter; the Mac build is its compile check).

**Step 3 (15245cff82 + comment fix 416d6c4fb5) - the ctest seat over recorded Mac-like sequences.**
- NEW `runtime/mem/tests/mac_pressure_test.cpp` (45 checks) + its CMake seat beside pressure_test.
  The plan's three cases, as recorded sample sequences over an injected clock (`beat_at`):
  - **pressure rising / a game starting** (on unified memory a game IS a pressure level - there is
    no second process's card use to read): calm posts nothing; warn at 18% posts the 1.5 GB ask on
    `Where::unified` dev 0 with the enter line (level, pct, footprint); the same level within 2 s
    posts nothing; the warn 3 s later with the share UNMOVED gives again (the give did not take);
    3 s later with the share ROSE (23%) nothing posts (the counted rule - the M2 Max's
    second-give-for-nothing); critical gives half the pool (7 of 14 GB);
  - **the drain**: the posted asks run through `Broker::external_pressure(Where::unified, 0,
    want)` - the whole 10 GB given, K/V (rank 3) before experts (rank 7);
  - **pressure falling -> regrow**: normal posts nothing inside the 10 s hold; over the hold with
    the share within a step of the 18% floor the hysteresis holds; the share clearing the floor by
    a step posts the CLEAR; `Broker::regrow()` then offers K/V first, then experts (D-008); the
    calm after posts nothing more (the given counter reset);
  - the pure table's full give/regrow grid (including the boundaries: exactly 10 s holds, exactly
    the cap fits, no floor / unknown share never regrow) and `mac_regrow_fits`' four cases;
  - dedicated mode posts nothing whatever the Mac sampler says (MEM-11, REVIEW N2's pattern);
    the null Mac sampler runs the beat without a Mac beat.

**Step 4** - this report.

## 2. Files

| File | Change |
|---|---|
| runtime/mem/include/saguaro/mem/mac_pressure.hpp | NEW - the sampler figures, the config, the decisions |
| runtime/mem/include/saguaro/mem/pressure.hpp | Samplers::mac, Config::mac, beat_at, beat_mac, mac_pressed, the mac state |
| runtime/mem/platform/mac/mac_pressure.cpp | NEW - the adapter (Apple calls only; __APPLE__-gated body) |
| runtime/mem/include/saguaro/mem/mac_pressure_mac.hpp | NEW - the adapter's declaration (Apple-gated) |
| runtime/mem/tests/mac_pressure_test.cpp | NEW - the ctest seat (45 checks) |
| CMakeLists.txt | the APPLE-gated saguaro_mem_mac_pressure target + mac_pressure_test |

## 3. Tests run and results (CPU-only, the plan's named modules, one at a time)

Environment: `/opt/llm/saguaro/.venv` host, 40 cores, `CUDA_VISIBLE_DEVICES=` and
`TMPDIR=$PWD/scratch` for every run (the int-14d pattern); configure
`-G Ninja -DCMAKE_BUILD_TYPE=Release -DMAYA_BUILD_TESTS=ON -DMAYA_NATIVE_EXPERTS=OFF`.

| Run | Result |
|---|---|
| cmake configure (scratch/build) | rc 0 (scratch/configure.log) |
| build mac_pressure_test | rc 0 (scratch/build_mac_pressure.log) |
| ctest -R "^mac_pressure_test$" | **Passed** - "mac_pressure_test: 45 checks passed" |
| build + ctest -R "^pressure_test$" (regression: pressure.hpp changed) | rebuilt against the changed header, **Passed** |

A first standalone run caught the one real defect: my mac_pressure.hpp COMMENT stated the counted
rule backwards ("gives again only when the share rose"); the code was the faithful arena_budget.h
transcription all along, the test failed on it, and 416d6c4fb5 fixed the comment and the test
labels to the measured direction. No test was weakened.

## 4. Design decisions and deviations (the plan's "otherwise ... say so")

1. **mu-5-mac-facts is NOT merged into this base** (no runtime/mem/platform/mac_facts.hpp exists
   on it; `git log` shows no MU-5 merge). Per the plan, the inputs stay PLAIN: the sampler returns
   numbers (`MacUseFigures`), `mac_regrow_fits` takes the cap as a plain `uint64_t`, and no
   ArenaMem/MetalFacts struct is introduced. MU-5 (or MU-2's Mac wiring) maps its facts onto these.
2. **Window::pressure_tick and mem_pressure (W:3311-3380) are NOT deleted here.** The plan's card
   column lists their deletion, but the Metal tree cannot be built on this host, and the replacement
   path's other halves (the unified Evictables, the serve loop's drain of `Where::unified` asks,
   the arena's give_way/grow_back offers) are MU-2's, not merged either. Deleting unverifiable code
   would break the Mac build with no way to check the replacement; the deletion belongs with the
   Mac integration that wires `mac_sample_pressure` into the engine (open question 1).
3. **`given` is the monitor's posted-give counter**, not the arena's actual given_bytes (the
   monitor cannot see the table's answer). It gates the regrow conservatively ("something was
   asked"); if the table gave less than asked, the counter overstates - the CLEAR then offers what
   the pool actually has free (Broker::regrow bounds by free bytes), so the excess is inert. MU-2
   may wire the real figure through the sampler if the distinction ever matters.
4. **`mac_regrow_fits` is not called by the monitor.** Like today's grow_back fits lambda
   (W:3368-3370), the bound belongs to the offer side (the serve loop / the arena binding's
   offer callback), which knows the footprint and the cap; the monitor posts the CLEAR and the
   room as the log's figure. The function is tested and shipped for that caller.
5. **qe4's answered/suppression rules were not ported to the Mac path** - they are card-use-based
   (card_used deltas); macOS's pressure level carries its own lag rules (the 2 s window, the
   counted rule), which ARE the Mac path's answered rule.
6. The CLEAR posts `PressureRequest{Where::unified, dev 0, 0}` per DESIGN 4's
   `external_pressure(unified, 0, want)`; dev 0 is the design's own figure (one GPU per Mac).

## 5. What the Mac build must check (the adapter is mechanical; none of it ran here)

1. `saguaro_mem_mac_pressure` compiles on macOS (mach/task_info, sysctl, struct xsw_usage).
2. The six reads answer on the gate Mac: `kern.memorystatus_vm_pressure_level` present (1/2/4);
   `kern.memorystatus_level` in 0..100; `hw.memsize`; `task_info.phys_footprint` nonzero and
   tracking Activity Monitor's Memory; `iogpu.wired_limit_mb` returns 0 when unset (the common
   case) and the raised value when set; `vm.swapusage.xsu_used`.
3. The engine wiring (MU-2's or the integration's): construct PressureMonitor with
   `samplers.mac = []{ return mac_sample_pressure(arena_used_bytes); }`, drain
   `Where::unified` asks through the Broker at quiet points, then delete Window::pressure_tick /
   mem_pressure and the 0.5 s cache.
4. **The card check the plan names (item 19, owed to the manager/Mac gate):**
   `memory_pressure -S -l warn` for 60 s then `-l critical` for 30 s during a 2-chat decode:
   give amounts (1.5 GB per warn event, half the pool at critical), heartbeats continue, regrow
   after 10 s normal, and NO warn storm over the following 10 min (the M2 Max case the hysteresis
   exists for). Also DESIGN 8.7's figures: bytes given per event, heartbeat gaps, time to first
   regrow, the warn count.
5. MU-5 later deduplicates this copy with mac_memory.hpp / arena_budget.h (the readers exist in
   three places until then; this branch adds the pressure path's one copy deliberately).

## 6. GPU / card tests owed (none run here - the cards serve other work)

- None on this host: no CUDA/HIP test binaries, no engine, no nvidia-smi. The Mac card check of
  item 5.4 above is the only card work this item owes, and it is the Mac gate's (a physical Mac is
  required - nothing in this branch runs on the Linux cards).

## 7. Open questions

1. **Who wires the sampler into the engine?** This branch ships the interface, the decisions and
   the adapter; the engine-side construction (and the pressure_tick deletion) needs MU-2's unified
   Evictables and the serve loop's `Where::unified` drain to exist. Listed as the Mac build's
   check 3 - the manager sequences it with MU-2.
2. **`pool_used`'s source on the Mac** is the caller's argument (today's arena_used_bytes,
   W:3360). If MU-2 retags the arena under the Ledger, the figure should come from the Ledger's
   unified view instead - one line at wiring time.
3. **The dropped SAGUARO_METAL_PRESSURE=0 off-switch**: if anyone A/B-tests the pressure path on
   the Mac with the thread running, they need it back as a config knob (not an env read) - Ken's
   call whether it is wanted at all given dedicated mode is the off switch.
4. **Warn with an unknown share pins the floor at -1** (no regrow until a warn arrives with a
   readable share). Same as today's window.cpp (press_floor_ keeps its value); judged acceptable
   (unknown is not pressure), but a Mac observation would confirm kern.memorystatus_level is never
   unreadable while the level sysctl is.