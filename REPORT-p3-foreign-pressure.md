# REPORT-p3-foreign-pressure - 1.4 P3 item 11 (engine half): give back to other programs through the table; the game wins on mortar

Base `saguaro/q1-int-p3b` (`90e6c05592`). Plan: `PLAN-p3-foreign-pressure.md` (ref: `ref/ARCH-saguaro.md` 2.1's
`pressure` row + 5.3 + 5.7, `ref/SPEC-saguaro.md` MEM-9/MEM-10/MEM-11/SCHED-11, `ref/DECISIONS.md` D-008/D-038,
`ref/P3-BREAKDOWN.md`'s p3-foreign-pressure row). CPU only: no GPU, no engine build, no `nvidia-smi` - the
engine's real builds and the card tests are the manager's, listed below.

## Summary

- **5 commits, one per plan step plus item B** (`4444e3d29f` step 1, `cb09952f12` step 2, `743d5f82a9` step 3,
  `580d0ccab5` step 4 + the bug it caught, `377b7d22ca` item B) + this report. 16 files, +1408/-321; two are
  new (`runtime/mem/include/saguaro/mem/pressure.hpp`, `runtime/mem/tests/pressure_test.cpp`).
  `serve/qfn_engine.py` and `serve/server.py` are **untouched** - the engine's `BWAIT`/`INFO` lines ride the
  server's existing handling (verified below, not changed).
- **ONE path replaces the two mechanisms** (MEM-9: "Give-back to another process uses the MEM-7 table (one
  mechanism)"): the qe4 VRAM give-way (`giveway_step`, gate `SAGUARO_VRAM_GIVEWAY`, OFF by default) and the
  bl31 host-RAM stage ladder (`ram_pressure_tick`'s `rp_stage` beat, `SAGUARO_RAM_PRESSURE`) are gone. In their
  place a `PressureMonitor` (step 1's `pressure.hpp`) samples each card's foreign use and the host, posts
  `PressureRequest`s, and the serve loop gives through `Broker::external_pressure` and regrows through
  `Broker::regrow` - the same compiled table the grow path uses.
- **The `pressure` thread never touches the device** (ARCH 2.1): it samples through injected readers and posts
  to a mutex+deque the serve loop drains at the quiet settles; the give runs on the serve thread.
- **Item A (host RAM, the same table)**: the compiled `kHostGiveOrder` (expert_ram_tier -> park_idle_conversations
  -> kv_host_unpinned), the process's own pinned host bytes counted IN the floor check (they cannot swap - the
  real Linux OOM risk), and step 3's `HostArena::set_pin_paused` (a growing conversation's NEW K/V host copy goes
  to ordinary swappable memory).
- **Item B (oom_priority is a SETTING)**: a new config key `oom_priority` (engine_first | neutral | engine_last ->
  `/proc/self/oom_score_adj` +500 / 0 / -500), default neutral (= today), Linux only, the CAP_SYS_RESOURCE clause
  said in the log when it is not permitted.
- **Tests, the plan's, run one at a time as the plan names them**: `pressure_test` **69 checks OK** (ctest and a
  standalone build), `host_pressure_test` **92 checks OK** (standalone). `generate.cpp` + `layer.cpp`
  syntax-checked rc 0 against the real CUDA headers. No test module beyond the two named ran.
- **The bug step 4's test caught** (disclosed below): `device_pressure_want`'s guard and shortfall were inverted -
  the give-back ran backwards. Fixed to qe4's shrink direction; the test pins it end to end.

## What changed, per step

### Step 1 - the library: `runtime/mem/include/saguaro/mem/pressure.hpp` (`4444e3d29f`)

Header-only and pure like the rest of `runtime/mem` (ARCH 0): the decisions are functions over the sampled
figures. The `pressure` thread's SENSING and DECIDING half - the Broker is the GIVING half, the serve loop carries
the asks from one to the other.

- **The foreign figure** (MEM-9's "foreign VRAM = card use - our own"): `DeviceUseFigures{dev, card_used,
  own_used, valid}` + `foreign_device_bytes` (card use minus our own, clamped at 0; `valid` false - unknown is
  not pressure). P2 item 3's `ProcessUse` is the own-use source per platform (NVML per-process / DRM fdinfo exact
  on Linux, `task_vm_info.phys_footprint` once on the Mac, the `mem_get_info` delta labelled approximate on
  Windows); until the exact Linux per-process sources land with the gate wiring (P2 item 5), the runtime's own-use
  figure is the Ledger's per-device view - this process's device use to the byte the Ledger saw.
- **The bounded round** (QEngine proved on mortar): `device_pressure_want` - qe4's `vram_giveway::shrink_ask`
  restated on the card-use figure - and `pressure_answered` + `kUnansweredRoundsToStop = 2` (qe4's quarter rule on
  the samples: a give's bytes count as answered when the card's use fell by at least a quarter of them; two
  unanswered rounds - another hand took the bytes straight back - stop the asking until the pressure clears, the
  tug-of-war P125y c3 paid for).
- **The host figure** (the plan's item A): `HostUseFigures{available, psi_some10, own_pinned}` (every term
  optional - unreadable is `nullopt`, never zero), `host_short_by` / `host_under_pressure` (PSI some avg10 over
  `kHostPsiBar = 10.0` or MemAvailable under `kHostFloorBytes = 2 GiB`, bl31's measured bars restated), with the
  plan's pinned-counting rule - the process's own pinned host bytes count IN the floor check (they cannot be
  reclaimed by the kernel, so they are never credited back the way `park_policy`'s `pressure_need` credits its
  tier).
- **Item A's host give order, compiled** - the `kGiveWayOrder` pattern (D-002's discipline applied to item A),
  read never retyped: `kHostGiveOrder` = expert_ram_tier -> park_idle_conversations -> kv_host_unpinned, with
  `host_give_plan`'s per-step amounts and `short_by` (the rest is the pause path's - the game wins, a running
  answer is never ended for it); the take-back reverses it.
- **`PressureRequest{where, dev, want, host}`** is what posts to the serve loop (`want == 0` is the CLEAR).
- **`PressureMonitor`**: shared-mode-only `start()` (MEM-11 / ARCH 5.7: dedicated never starts the thread -
  returns false), the 1 Hz beat thread over `beat()` (the test drives beats directly), the enter/exit/unanswered
  log lines with the pressure's seconds (`mem.pressure{...}`, the house logger's shape, `set_log_sink` for the
  test), and the SCHED-11 wait reasons (`kWaitReasonGame = "game"`, `kWaitReasonCardInUse = "card in use by
  another program"`).

### Step 2 - the serve loop's one foreign-pressure path (`cb09952f12`)

`engines/qfn/src/program/generate.cpp`: the `SAGUARO_VRAM_GIVEWAY` gate + `giveway_step` and the
`SAGUARO_RAM_PRESSURE` `rp_stage` beat + `ram_pressure_tick` are gone; in their place:

- A `PressureMonitor` (step 1's) samples each card's foreign use (`cudaMemGetInfo`'s total-free minus the Ledger's
  device view) and the host (PSI some avg10 + MemAvailable under the cgroup limits, our own PINNED host bytes
  counted in the floor check), and posts `PressureRequest`s to a mutex+deque the serve loop drains. A per-card
  Broker group (one per card - `ExpertVramEvictable` answers on the Where and the dev, so each card's rank-7
  evictable stands in its own broker), the free-bytes source the card's real free figure, and the expert RAM tier
  (rank 5, `ExpertRamEvictable` over the source's `relieve_ram_floor`/`restore_resident`) in a host broker.
- **`foreign_pressure_step`** (the old `giveway_step`'s quiet settle): a device ask runs through
  `external_pressure`; exhausted, the game wins - `gw_press` drops the elastic-idle bar (kept slots park and give
  their slot VRAM too), the running conversations' heartbeats carry the wait (`BWAIT game` - SCHED-11; BPAUSE
  cause game arrives with p3-pause-engine), `fp_active` makes a growing slot's failed allocation WAIT (step 3),
  and the pause's cause/bytes/seconds ride `sched.pause` + the INFO keys `foreign_pressure` / `fp_paused_bytes`
  (/metrics' engine section); a clear runs `Broker::regrow()` - K/V first, then experts (D-008) - and says the
  resume's seconds (`sched.resume`).
- **`foreign_host_tick`** (the old `ram_pressure_tick`'s `park_tick` seat) walks the plan's item A order:
  (1) the expert RAM tier gives way (rank 5 through the Broker, re-read from disk later, the setup's resident
  floor never given), (2) idle conversations park to disk (`persist_slot`, the session dir holds them, at most
  two a tick), (3) a growing conversation's NEW K/V host copy goes to ordinary swappable memory
  (`HostArena::set_pin_paused` - the arena's next chunk stays pageable and stages through the bounce ring, slower
  alive; `layer.cpp`'s `qsa_set_host_unpin`); the take-back on the clear (the tier's offer grows back
  rate-limited, new K/V copies pin again). Every step logs one `mem.host_give` line; the INFO keys `fp_host` /
  `fp_host_want_bytes`.
- **Shared mode only** (MEM-11): dedicated logs "foreign give-back off: dedicated mode" and never starts the
  thread; the 600 s idle unload (MEM-10) is the server's and stays.
- `engines/qfn/src/core/layer.cpp` + `layer.hpp`: `qsa_set_host_unpin` / `qsa_host_unpin` (item A step 3's
  engine-side entry). `runtime/mem/include/saguaro/mem/host_arena.hpp`: `set_pin_paused` / `pin_paused` + the
  `make_chunk_locked` branch (additive - the default path is byte-identical). `host_pressure.hpp` stays as the
  pure library its test pins (the engine no longer reads it; the new path's floor reuses its bars - a
  header-comment-only change).
- **The knobs keep their qe4 names** as the new path's tuning: `SAGUARO_VRAM_GIVEWAY_MIB` (the card's free
  RESERVE - the #2065 paging line, 512 on Linux, by default), `_STEP_MIB` (256, QEngine's per-step bound: the most
  the table gives per post), `_BAND_MIB` (512, the resident K/V window's hysteresis band - the window's own
  mechanism, `qsa_set_kv_window_band`), `_PARK_S` (while the table gave all it can, `ELASTIC_IDLE`'s bar drops to
  this). The gate itself (`SAGUARO_VRAM_GIVEWAY`) and `SAGUARO_RAM_PRESSURE` are **removed** - their
  `env_reads_allow` pairs (2268 lines, both names confirmed absent), `env_switches` entries and the
  repeatable-switch classifications follow (`check_env_ban.py` rc 0 - 3116 reads, all in the allowlist, 2263
  pairs, both names confirmed absent; `gen_env_switch_table --check` rc 0, the two names out of NEUTRAL);
  `docs/SETTINGS.md`'s two rows say REMOVED and point at the new path.

### Step 3 - a claim whose allocation fails WAITS, never refused (`743d5f82a9`)

`slot_grow_or_end`'s memory-failure path (MEM-9: "A claim whose allocation fails because a foreign process took
the memory is paused, never refused"): when the foreign pressure stands (`fp_active` - a card's table exhausted by
another process; `fp_host_active` - the host's item A give order running) the growing slot's failed allocation
returns 2 - the caller's existing wait path (the slot is held back, the group retries it later) - instead of
ending the answer `ram`/`vram`/`length`. The game wins and the answer waits; when the memory is back the pressure
clears (the regrow, K/V first then experts) and the grow retries. The wait's heartbeat (`BWAIT game` / `memory`)
and its cause/bytes/seconds are `foreign_pressure_step`'s, once a second - not this path's, which the caller
retries every window (a per-call `BWAIT` would storm). Without the pressure the ending is exactly as it was.

### Step 4 - the gpu::fake tests, and the bug they caught (`580d0ccab5`)

`runtime/mem/tests/pressure_test.cpp` (registered beside `host_arena_test`, links `maya_gpu_fake`): the fake
foreign process (`grab_vram` / `release_vram`) IS the game-pressure case the plan names. It pins:

- the pure decisions - `foreign_device_bytes`, `device_pressure_want` (qe4's shrink restated), `pressure_answered`
  + the two-round stop, the host bars with the pinned bytes counted, item A's compiled `kHostGiveOrder` and
  `host_give_plan`'s per-step amounts and `short_by`;
- the monitor over gpu::fake - the grab shows as foreign use, a beat posts the device ask, the drain runs it
  through `Broker::external_pressure` with the table's give order (K/V rank 3 before experts rank 7), and the
  clear runs `Broker::regrow` K/V first then experts (D-008);
- the exhaustion the heartbeat reason names (the table dry, `given < want`, `kWaitReasonGame` is "game" - the
  game wins, the server's pause accounting keys on `cause="game"`);
- nothing in dedicated mode (MEM-11: `start()` false, `beat` posts nothing, `running()` false) and the thread
  posts in shared mode;
- item A step 3 - `HostArena::set_pin_paused`: while the host is short a NEW K/V host chunk stays PAGEABLE (no
  registration, the bounce ring in place, `registered_bytes` unmoved) and the take-back re-pins new chunks.

**THE BUG IT CAUGHT**: `device_pressure_want`'s guard and shortfall were inverted - it computed `free - reserve`
(positive only when free stood ABOVE the card's free reserve) and returned 0 exactly when the reserve was
breached, i.e. the give-back ran backwards, asking for bytes when the card was roomy and staying silent when the
game had taken the reserve. `generate.cpp` sets `device_reserve` to the qe4 trigger (`SAGUARO_VRAM_GIVEWAY_MIB`,
`gw_lim.below_bytes`), so the ask is the shortfall UNDER the reserve (`reserve - free`) while a foreign process is
on the card, capped by the bounded round. Fixed to qe4's shrink direction (`free = total - card_used`; 0 when free
>= reserve or no foreign bytes; else `min(step, reserve - free)`); the test's monitor-over-gpu::fake case pins it
end to end (a 48 MiB grab on a 64 MiB card with a 24 MiB reserve posts `want = 8 MiB`).

### Item B - the OOM posture is a setting (`377b7d22ca`)

A new config key `oom_priority` (engine_first | neutral | engine_last, default neutral = today's posture) maps to
the engine process's `/proc/self/oom_score_adj`: engine_first +500 - the engine yields so the desktop/game
survives and the server restarts it, the conversations returning from their saved sessions (MEM-9's game wins;
the shared/gaming PC's answer); neutral 0; engine_last -500 - a dedicated LLM server protects the engine.

- `config/settings.toml`: the entry (type string, the three choices, default neutral, `env = false` - a setting
  goes to the file, never env, rule MEM-9, the doc naming the CAP_SYS_RESOURCE clause).
- `settings_file.hpp`: read into `Settings` (the sixth mapped key - `kSettingsKeys` + the parse validating the
  string and the three choices; an unknown or out-of-choices value stops the load as CFG-1/ERR-12 the way
  `memory_mode`'s does).
- `generate.cpp`: applied right after `--settings-file` loads - Linux writes `/proc/self/oom_score_adj` and logs
  the posture; lowering below 0 needs CAP_SYS_RESOURCE, so engine_last reads the value back and the log says what
  the kernel kept when it refused (the engine runs at the posture it got); elsewhere (Mac/Windows) the key is
  accepted and logged as not applicable. `--plan` is a dry run (no engine starts), so the posture is not touched
  there.
- The drift pins move together **without being run** (the plan's rule): `serve/test_settings_load.py`'s
  every-seeded-key case carries `oom_priority` (all eight now) and its schema pin is computed from both sources;
  `engines/qfn/tests/core/settings_file_test.cpp`'s known-key set, valid-block read, neutral default and the two
  refuses (a wrong type, an out-of-choices value) follow - all compile/parse clean (`settings_file_test.cpp`
  `-fsyntax-only` rc 0, `test_settings_load.py` `py_compile` OK, `settings.toml` tomllib-valid with the eight
  top-level keys matching `kSettingsKeys`). Not an env switch, so no `env_reads_allow` / `env_switches` /
  `docs/SETTINGS.md` / `ENGINE_CHECKED` ripple (those carry SAGUARO_* reads; this is a config-file key,
  `env = false`).

## Rules checked

- **MEM-9** (foreign pressure, shared mode the default): give-back to another process uses the MEM-7 table - ONE
  mechanism (the qe4 give-way and the bl31 stage ladder are replaced by `Broker::external_pressure` over the same
  compiled table the grow path uses). On a gaming-PC host the game wins: give back everything evictable (the
  bounded rounds, `_STEP_MIB` a post), pause running conversations (`gw_press` drops the elastic-idle bar so kept
  slots park and give their slot VRAM too), pause decoding entirely if needed (`fp_active` makes a growing slot's
  failed allocation WAIT). The 600 s idle unload stays (the server's, MEM-10). Paused requests get heartbeats
  (`BWAIT game`). Pause cause, bytes and length go to logs (`sched.pause` / `sched.resume`, `mem.pressure*`,
  `mem.host_give`) and /metrics (`foreign_pressure`, `fp_paused_bytes`, `fp_host`, `fp_host_want_bytes` - the
  engine's INFO keys, which `server.py` spreads into the /metrics engine section). When memory returns, regrowth
  is automatic: K/V first, then experts (`Broker::regrow`, D-008). A claim whose allocation fails because a
  foreign process took the memory is paused, never refused (step 3). A request arriving while the model is
  unloaded and a foreign process holds the card waits with heartbeats (reason "card in use by another program")
  and starts by itself when memory frees - D-038's clause, the server's `CARD_IN_USE` handling (`serve/server.py`,
  already there, untouched); no load happens while the foreign process holds the memory.
- **MEM-10** (mortar-class hosts): nothing loads at boot; the idle unload after `idle_unload_s` (600 s) is the
  server's and stays whatever this thread does; the user caps (`vram_cap_mib`, `ram_cap_mib`) lower capacity for
  the planner - unchanged here. The host floor check (item A) is the new path's, not a cap.
- **SCHED-11** (waiting is visible): stream heartbeats carry queue position and the wait reason - the engine's
  `BWAIT <slot> <reason>` lines carry `game` (`kWaitReasonGame`) while a foreign process holds the card and the
  table has given all it can, and `card in use by another program` (`kWaitReasonCardInUse`) for D-038's unloaded
  clause. There is no server default deadline (the server's rule). The reason tokens are the server's
  (`serve/qfn_engine.py`'s `BPAUSE`/`BRESUME`/`BWAIT` handling keys on memory/game/vision/card_in_use/
  deadlock_break); `pause_seconds_total{cause="game"}` is the server's accounting from `BRESUME`'s paused_ms.
- **D-008** (the decision): foreign pressure through the give-way table; on mortar a game wins (give back
  everything, pause conversations, pause decode); heartbeats; automatic regrow K/V first - delivered as the one
  path above (the regrow is `Broker::regrow`, K/V first then experts, pinned by `pressure_test` and
  `broker_test`). Dedicated-server mode's half (foreign give-back off) is p3-memory-modes' and untouched here;
  this branch's thread is shared-mode-only, which is the decision's dedicated clause's engine half.
- **D-038** (a memory-caused refusal contradicts CTX-1): a request arriving while the model is unloaded and a
  foreign process holds the card waits (heartbeats, reason "card in use by another program") and starts
  automatically when memory frees; the game still wins (no load while the foreign process holds the memory). The
  engine's side is `kWaitReasonCardInUse` (the reason token); the wait-and-auto-start is the server's
  `CARD_IN_USE` clause (`serve/server.py`, already there). `gpu_busy` stays removed from the error set.
- **MEM-11** (dedicated mode): the `pressure` thread is never started in dedicated - `PressureMonitor::start()`
  returns false, `beat()` posts nothing, and the engine logs "foreign give-back off: dedicated mode" (the gate
  `fp_shared`). Dedicated's lock-and-pin-check half is p3-memory-modes'; this branch only keeps the thread off
  there. Shared stays the default - what Paul, mortar and mangonel run.
- **CFG-1 / ERR-12** (an unknown or invalid key stops the load): item B's `oom_priority` is validated in
  `settings_file.hpp` the way `memory_mode`'s is (a wrong type or an out-of-choices value stops the load, naming
  the key), and the server validates the block before the spawn (`serve/server.py` over
  `tools/settings_schema.py`, untouched).

## CB2 mortar game pressure (the plan's acceptance: "CB2 mortar game pressure")

Mortar: the gaming PC (a game can grow beside the engine). Shared mode (MEM-11 - Paul, mortar and mangonel run
shared). These are the manager's card steps; the engine build with the wiring is step 1 of the list below. The
CPU-side mechanism is pinned by `pressure_test` (the give order, the regrow, the heartbeat reason, dedicated's
silence, item A's order/floor/take-back); what only a real card can show is the game actually taking the memory
and the engine giving it back under live decode.

1. **Build** the engine on mortar (CUDA; the `strata` target now compiles `pressure.hpp`'s monitor + the
   rewired `generate.cpp`) and the manager's usual CB2 smoke first - the rewiring must not move the no-pressure
   path (with no foreign process, a beat posts nothing and the serve loop is byte-identical to 1.3.x's).
2. **Game pressure, shared mode**: load a model with the expert cache + the give-way knobs
   (`SAGUARO_VRAM_GIVEWAY_MIB` = the card's free reserve, `_STEP_MIB`, `_PARK_S`), start a conversation that
   grows its K/V, then launch a game (or any VRAM-grabbing process) on the same card until free falls under the
   reserve. Expected: the `pressure` thread posts, the serve loop gives through the table (the expert caches,
   rank 7, first - one `mem.give{from_owner=experts,...,for_conv=none}` line per give), the game wins; the
   running conversation's heartbeats carry `BWAIT <slot> game`; if the table is exhausted the decode waits
   (`fp_active`) and the answer is NEVER ended `ram`/`vram`/`length`; `/metrics` carries `foreign_pressure=1` and
   `fp_paused_bytes`, the log `sched.pause{by=foreign,cause=game,...}`.
3. **The game frees the card**: exit the game. Expected: the next beat posts the clear, the serve loop runs
   `Broker::regrow()` - K/V first, then experts (D-008) - the conversation resumes (`sched.resume{cause=game,
   paused_ms=...}`), `foreign_pressure=0`, and the regrowth is automatic (MEM-9).
4. **The answered rule (the tug-of-war)**: a process that takes what the card gives straight back (re-grabs in a
   loop). Expected: after two unanswered rounds the asking stops (`mem.pressure_unanswered{...}`) until the
   pressure clears - the cache is not stripped in a war it cannot win (P125y c3's lesson).
5. **Item A, host RAM pressure**: constrain the host (a cgroup memory limit, or a RAM-hungry process) until
   MemAvailable drops under the floor (2 GiB by default) or PSI some avg10 rises over 10. Expected: the give runs
   in the plan's order - (1) the expert RAM tier gives way (rank 5 through the Broker; the prompt path reads those
   experts from the pack again, decode stays alive; the setup's resident experts are never given), (2) idle
   conversations park to disk (the session dir holds them), (3) a growing conversation's NEW K/V host copy goes
   to swappable memory (`set_pin_paused` - the arena's chunks stay pageable); the process's own PINNED bytes count
   in the floor check; every step logs one `mem.host_give` line; `/metrics` carries `fp_host`. On the clear (30 s
   of calm) the take-back runs - the tier grows back rate-limited, new K/V copies pin again.
6. **Dedicated mode (MEM-11)**: a config with `"memory_mode": "dedicated"`. Expected: the load logs "foreign
   give-back off: dedicated mode", the `pressure` thread never starts, and a game taking the card does NOT trigger
   give-back (the dedicated guarantee is locked; the give-way between our own owners is `retag_give`, p3-memory-
   modes').
7. **oom_priority (item B)**: a config with `"oom_priority": "engine_first"` (and `engine_last`, and `neutral`).
   Expected: `/proc/<pid>/oom_score_adj` reads +500 / -500 / 0; the load logs the posture; for `engine_last`
   without CAP_SYS_RESOURCE the log says what the kernel kept (the engine runs at the posture it got). On a
   non-Linux box the key is accepted and logged as not applicable.

## GPU work owed to the manager (none run here - no GPU, no engine, no `nvidia-smi`)

- **The engine's CUDA build** (the `strata` target with `pressure.hpp` + the rewired `generate.cpp` +
  `layer.cpp`'s `qsa_set_host_unpin`) - compile + link (this tree syntax-checked `generate.cpp` + `layer.cpp`
  against the real CUDA headers, rc 0, the file's one warning the pre-existing `p2p_ok`; the real build is the
  card box's), and the engine's own ctest with `pressure_test` under a GPU toolkit (it is CPU-only on gpu::fake,
  but the engine's GPU ctest run is the manager's).
- **The HIP build** (mortar / the gfx cards): the `pressure` thread's card-use sampling on the ROCm backend
  (`hipMemGetInfo`), the host sampler's `/proc/pressure` + MemAvailable reads, and the give-way under live decode.
- **The mortar game-pressure test** (the CB2 steps above - the only place the game actually takes the card and
  the engine gives it back under live decode).
- **The Metal build** (macOS): the `pressure` thread's unified-memory sampling (`task_vm_info.phys_footprint`
  approximate own-use, the memory guard's available for the host) - compile-only on this tree.
- **The Windows build**: the `mem_get_info` delta own-use source (labelled approximate) + the `oom_priority`
  key's not-applicable log - compile-only on this tree.
- **The real dedicated-mode run** (CB2 step 6) on a box with the guarantee locked (p3-memory-modes' wiring).

## Disclosures

- **The bl31 stage ladder is REPLACED, not carried over**: PLAN-bl31's staged host-RAM response (the
  conversation-cache hold, the PLE row cache shrink, the expert RAM tier's lent slots, the swap-in signal) is
  replaced by the plan's item A order (expert RAM tier -> park idle -> unpinned K/V). The bl31 ladder's
  conversation-cache hold and PLE shrink have NO counterpart in the new order (the plan's replacement - item A
  names the three steps); the cache's own budget rule (`park_policy`) is unchanged, and the swap-in signal
  (bl31's third sense) is not in the new host figure (PSI + MemAvailable only) - a box whose swap-in rises with
  MemAvailable above the floor is not pressure on the new path. `host_pressure.hpp` stays as the pure library its
  test pins; the engine no longer reads it.
- **The admission-side never-refuse is p3-grow-path's, not this branch's**: the plan's item 3 ("a claim whose
  allocation fails ... is paused/waits, never refused") is implemented for the GROW path here (`slot_grow_or_end`
  waits under pressure). The ADMISSION path's refusal (`slot_admit_fit`'s `no_room` -> `BRA`) still refuses - its
  rewrite onto `ClaimBook` + `Broker::grow` ("a growth the table cannot serve WAITS (BWAIT memory) and never ends
  ram/vram/length") is p3-grow-path's wave-C job, which is NOT a dependency of this branch (P3-BREAKDOWN's
  p3-grow-path row). D-038's unloaded-model "card in use by another program" wait is the server's `CARD_IN_USE`
  clause (`serve/server.py`, already there). A growing conversation that arrives while the table is exhausted
  waits (step 3); a NEW admission that does not fit is still refused until p3-grow-path lands.
- **Item A step 3's unpin is the arena path's**: `set_pin_paused` pauses the pinning of NEW HostArena chunks (the
  K/V host copies the arena sub-allocates). The engine drives it from `foreign_host_tick` via
  `qsa_set_host_unpin`. Chunks already pinned are untouched (unpinning a standing registration would move the
  device aliases the kernels hold), and the bounce ring itself still pins (small, staging needs it).
- **The own-use figure is the Ledger's device view until the exact sources land**: the monitor's `own_used` is
  the Ledger's per-device view (every routed allocation recorded) - this process's device use to the byte the
  Ledger saw. P2 item 3's `ProcessUse` per-platform sources (NVML per-process / DRM fdinfo exact on Linux) land
  with the gate wiring (P2 item 5); the subtraction and the decisions are the same whatever fills the figure
  (`pressure.hpp`'s header names the sources). The Windows `mem_get_info` delta is labelled approximate.
- **BPAUSE cause game arrives with p3-pause-engine**: until then the running conversations' wait rides `BWAIT
  game` heartbeats (SCHED-11); the plan names this ("BPAUSE cause game, via p3-pause-engine's call once merged;
  until then BWAIT game"). `serve/qfn_engine.py` already handles both (`BWAIT <slot> <reason>` is a slot line,
  reason "game" in its set).
- **The bug step 4 caught** is disclosed above (the inverted `device_pressure_want`): the give-back ran backwards
  in step 1's committed code; step 4's test caught it and the fix is in the same commit. Without the test the
  path would have given bytes when the card was roomy and stayed silent when the game had taken the reserve.

## Open questions

1. **The band knob's role in the new path**: `SAGUARO_VRAM_GIVEWAY_BAND_MIB` (512) is kept as the resident K/V
   window's hysteresis band (`qsa_set_kv_window_band` - the window's own give/grow mechanism, design 3.5/3.6),
   NOT the expert-cache give-way's. The new expert-cache path clears on `foreign == 0` (the card is ours again),
   not on a free band top - qe4's band hysteresis (trigger vs band top) does not apply because the new trigger is
   the foreign process's presence, not a free level. Whether the window's band should also gate the cache give's
   clear (a free-level hysteresis beside the foreign-presence one) is the manager's call on mortar.
2. **The host figure's swap-in sense**: bl31 sensed swap-in rising (`/proc/vmstat` pswpin) as a third pressure
   signal; the new host figure is PSI + MemAvailable only (the plan's item A names those two). A box whose
   swap-in rises with MemAvailable above the floor is not pressure on the new path. Whether to add the swap-in
   signal back (it was the 12-07 incident's lesson - a lone swapped-in page is noise) is open.
3. **The per-card Broker group's memory**: one Broker per card (each card's rank-7 evictable stands in its own
   broker, since `ExpertVramEvictable` answers on the Where and the dev). Whether a single Broker with a
   per-device table walk would serve (and simplify) is a design question for the broker owner.
4. **`oom_priority`'s machine-use answer**: the plan says the default is neutral "unless the setup's machine-use
   answer says otherwise: a shared/gaming PC suggests engine_first". The engine default stays neutral; the SETUP
   (the config the setup writes) chooses engine_first for a gaming PC. Whether the setup should write
   `oom_priority=engine_first` on mortar-class hosts (and `engine_last` on a dedicated LLM server) is the setup's
   call (P11), not this branch's.
5. **The exhausted-table decode pause's length**: `fp_active` makes a growing slot's failed allocation WAIT, and
   decode pauses entirely if needed - but the plan does not name a maximum wait (SCHED-11: "There is no server
   default deadline"). Whether an unbounded wait under a long game session is acceptable, or whether a
   client-set `max_wait_s` should end it (`wait_expired`, D-038's optional deadline), is open.