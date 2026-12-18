VERDICT: FIX-FIRST

# REVIEW-RESULT p3-foreign-pressure - the engine half of P3 item 11 (one foreign-pressure path)

Scope: `git diff 90e6c055921b4fa4e485f9c1a789ec3f406d2f1b..HEAD` - 17 files, +1748/-321 (16 code files +1408/-321
plus the report), 6 commits: `4444e3d29f` step 1 (pressure.hpp), `cb09952f12` step 2 (the serve-loop rewiring),
`743d5f82a9` step 3 (the grow-path wait), `580d0ccab5` step 4 (pressure_test + the inverted-`device_pressure_want`
bug it caught), `377b7d22ca` item B (oom_priority), `fb4749d353` the report. Reviewed against
PLAN-p3-foreign-pressure.md (numbered items 1-4 + ADDED items A and B) and REPORT-p3-foreign-pressure.md.
The shape is right and honestly reported: one path (PressureMonitor senses, posts; `Broker::external_pressure` /
`Broker::regrow` give) replaces the qe4 gate and the bl31 stage ladder; the pressure thread never touches the
Broker or the device (injected samplers, mutex+deque); shared-mode-only; item A's order compiled and walked;
item B a validated config key. Two major findings block: a lost reset that degrades the engine for its whole
lifetime after one pressure event (M1), and the plan's /metrics half of item 2 not delivered for the device
pause (M2). Nits after. No test was weakened or turned from answered to refused (the test diffs are additive).

## Findings (by severity)

Blocking: none beyond the two majors below.

### Major

- **M1 - `gw_press` is never reset: one exhaustion event degrades the engine for its whole life**
  (`engines/qfn/src/program/generate.cpp:18605`). `foreign_pressure_step` sets `gw_press = true` when a card's
  table is exhausted, and NOTHING ever sets it back - the clear path (`generate.cpp:18592-18602`) runs the
  regrow and the resume line but not the reset; the only other occurrence is the initializer
  (`generate.cpp:18335`). The qe4 code this replaced recomputed it every round (`gw_press = false;` then
  re-derived per card - the removed block at the old `giveway_step`'s tail), so the bar dropped under pressure
  and rose back with it. As delivered, `eidle_tick`'s bar (`generate.cpp:24797`: `gw_press ? gw_park_s : eidle_s`)
  drops to `gw_park_s` - default **0.0 s** (`generate.cpp:18330-18334`) - the first time any card's table is
  exhausted, and stays there until the engine restarts: every kept (idle-but-cached) slot then parks after one
  continuity tick, so conversations park and re-restore from disk constantly for the rest of the process. This
  breaks MEM-9's "when memory returns, regrowth is automatic" in its behavioural half and the plan's item A
  "Take back when the pressure ends" on the device side. The fix is one line in the `cleared` branch (reset
  `gw_press` when no card stands pressed - cf. M4 for the multi-card shape), but it must be deliberate: the
  flag is per-process while pressure is per-card.

- **M2 - the device pause never reaches /metrics: `INFO foreign_pressure=1` is never emitted**
  (`engines/qfn/src/program/generate.cpp:18454,18599`). Plan item 2 (and SPEC MEM-9, ref/SPEC-saguaro.md:57):
  "Pause cause, bytes and length go to logs and `/metrics`." The logs carry all three (`sched.pause{by=foreign,
  cause=game,dev,short}` at `generate.cpp:18611`, `sched.resume{cause=game,paused_ms}` at :18596,
  `mem.pressure_exit{seconds}` in pressure.hpp:363). /metrics does not: the engine's INFO keys are the only
  carrier (server.py spreads `engine.info` into the engine section, serve/server.py:7024-7027 - verified), and
  the engine emits `foreign_pressure=0` at start (`generate.cpp:18454`) and `foreign_pressure=0
  fp_paused_bytes=N` on resume (:18599) - never `foreign_pressure=1`, and never the bytes while the pause
  stands (`fp_paused_bytes` accumulates at :18607 but is only printed and zeroed on the resume line). So during
  a game hold /metrics shows `foreign_pressure=0` with no pause facts; afterwards it shows the bytes but no
  cause or seconds. The host half proves the omission is an oversight, not a choice: it emits
  `INFO fp_host=1` (`generate.cpp:24372`) and `fp_host=0 fp_host_want_bytes=N` on the clear (:24365).
  The report's own CB2 step 2 expects "/metrics carries foreign_pressure=1 and fp_paused_bytes" - the manager's
  card test would fail on the delivered code.

### Nits

- **N1 - PSI-only host pressure is sensed, logged, and then does nothing**
  (`runtime/mem/include/saguaro/mem/pressure.hpp:401-415`). `host_under_pressure` (:174-177) counts PSI some
  avg10 > 10 alone as pressure - pinned by the test (pressure_test.cpp:247-252) - but `beat_host` posts
  `want = min(host_step, host_short_by)` and `host_short_by` (:167-170) is 0 unless MemAvailable is under the
  floor, so a stalled-but-roomy host enters the pressed state, logs `mem.pressure_host_enter{...want=0}`, and
  never posts: `fp_host_active` never stands and the item A order never runs. Defensible against the plan
  (item A's trigger is the MemAvailable floor) but the state machine, the enter line and the pure predicate
  disagree; either post a floor-independent want or keep PSI out of the enter decision.
- **N2 - the dedicated-mode test's "beat posts nothing" passes vacuously**
  (`runtime/mem/tests/pressure_test.cpp:397-424`). That case sets no `card_total` sampler, so `total = 0` and
  `device_pressure_want` returns 0 (pressure.hpp:121) whatever the mode - and `beat()` itself never checks
  `shared_mode` (the guard is only `start()`, pressure.hpp:281). Production is safe (the thread exists only
  after a successful `start()`), but the check pins less than its label claims; give the dedicated case the
  full sampler set (or assert `beat()` is a no-op when not started) so a future refactor that moves the guard
  cannot pass it silently.
- **N3 - stale asks run after the clear** (`generate.cpp:18566-18602`). The monitor posts an ask every beat
  while pressure stands; a lagging drain leaves them queued, and after the pressure lifts the next drain runs
  the stale asks first (the table can still give bytes although the card is ours again) before the clear's
  `regrow()` takes them back - transient churn, bounded by the queue depth. Draining asks posted before a
  queued clear would be tidier.
- **N4 - `fp_active` is one global flag for all cards** (`generate.cpp:18395,18594,18606`). On a multi-card
  box, card A's clear sets `fp_active = false` and prints `sched.resume` while card B is still exhausted; B's
  next exhausted settle re-sets it and prints `sched.pause` - the pause accounting flaps and the resume
  seconds are misattributed. (M1's fix should take this shape into account: per-card press state, the flag
  ORed over cards.) Single-card boxes (mortar) are unaffected.
- **N5 - the own-use figure is the Ledger's device view, not P2 item 3's per-process sources (disclosed,
  dependency real).** The plan names "P2 item 3's ProcessUse: NVML per-process, DRM fdinfo, Mac
  host_statistics64 approximate". Confirmed in the tree: the exact Linux per-process sources do not exist yet
  - `runtime/mem/include/saguaro/mem/platform_use.hpp:8-14` says they "land with the gate wiring (P2 item 5 /
  the release gate)" and carries only the host figures and the approximate device delta. The substitution is
  disclosed (report, "Disclosures"), the struct slot (`DeviceUseFigures::own_used`) is the one ProcessUse will
  fill, and the decisions are unchanged by it - accepted as a disclosed dependency, not a skipped item.
- **N6 - the admission-side refusal still refuses (disclosed, scope read).** Plan item 3 ("a claim whose
  allocation fails because a foreign process took the memory is paused/waits, never refused") is delivered on
  the GROW path (`slot_grow_or_end` returns 2 under `fp_active`/`fp_host_active`, `generate.cpp:19072-19073` -
  the caller's existing wait path, verified at :19053). A NEW admission that does not fit is still refused
  (`slot_admit_fit`'s `no_room` -> BRA); the report discloses the rewrite as p3-grow-path's ClaimBook job and
  not this branch's dependency. My read of the plan's wording ("allocation fails") is the grow path, which is
  delivered - a capacity refusal at admission is a different mechanism - so I do not treat this as a missing
  item; the manager may weigh it differently (P3-BREAKDOWN's p3-grow-path row is the record).
- **N7 - server.py still wires the dead `saguaro_ram_pressure_stage` gauge** (serve/server.py:7163-7173): the
  engine no longer emits `ram_pressure_stage`, so the Prometheus gauge is simply absent ("Absent while the
  engine says nothing" - the comment's own clause). Harmless; server.py is untouched per the brief; noted so
  the next bl31-shaped cleanup catches it.
- **N8 - the old opt-outs are gone and one default moved (disclosed, plan-mandated).** `SAGUARO_VRAM_GIVEWAY`
  and `SAGUARO_RAM_PRESSURE` are removed (env_reads_allow, env_switches, the repeatable-switch list - all
  verified below), so shared mode has no off switch but `memory_mode: dedicated` (MEM-11). One default moves
  with it: `qsa_set_kv_window_band` (`generate.cpp:18325-18329`) now receives the 512 MiB band by default
  where the unset old gate passed 0. Both follow from the plan's "Replace both with one path" and are
  disclosed (docs/SETTINGS.md's two REMOVED rows, the report); listed so the OFF-behaviour question is answered
  on the record rather than by surprise on a card box.

## Verification (this review - CPU-only, worktree-contained; binaries and logs under scratch/)

- **The plan's two named test modules, rebuilt from source and run one at a time, both green:**
  `pressure_test` - 69 checks, rc 0 (built `runtime/mem/tests/pressure_test.cpp` + `src/gpu/fake/gpu_fake.cpp`,
  the CMakeLists.txt:2340-2345 seat's own sources/flags, `-std=c++20 -Wall -Wextra`, zero warnings;
  `scratch/pressure_test_review`, log `scratch/pt_review_build.log`); `host_pressure_test` - 92 checks, rc 0
  (`engines/qfn/CMakeLists.txt:303-307`'s three sources; `scratch/host_pressure_test_review`). The counts
  match the report's. No other test module was run (the plan names only these two).
- **The engine's rewiring compiles clean against the real CUDA headers** (CPU-only parse): `generate.cpp` and
  `layer.cpp` `-fsyntax-only -std=c++20` over `/usr/local/cuda/include` - rc 0, zero warnings
  (`scratch/syntax_review2.log`, `scratch/syntax_review3.log`). `settings_file_test.cpp` `-fsyntax-only` rc 0.
  `serve/test_settings_load.py` `py_compile` OK; `config/settings.toml` tomllib-parsed: 8 top-level keys,
  matching `kSettingsKeys` (settings_file.hpp:51-54) with `oom_priority` among them. The real CUDA/HIP/Metal/
  Windows builds and the engine's ctest under a GPU toolkit are the manager's (the report's list stands).
- **The env-tool claims re-run:** `tools/check_env_ban.py` rc 0 ("3116 reads, all in the allowlist (2263
  pairs)"); `tools/gen_env_switch_table.py --check` rc 0. Both removed names are absent from every getenv in
  `generate.cpp` and from `config/env_reads_allow.txt` / `serve/env_switches.py` /
  `tools/test_repeatable_switches.py` (grep); `tools/test_settings_doc.py`'s coverage list still carries
  `SAGUARO_RAM_PRESSURE` and the docs' REMOVED row still names it, so the doc pin holds (that module is not
  plan-named and was not run).
- **Generated files untouched:** `serve/qfn_engine.py` and `serve/server.py` are 0-line diffs. The BWAIT reason
  "game" is already in the driver's set (serve/qfn_engine.py:715,1955-1960) and the server's `CARD_IN_USE`
  clause is already there (serve/server.py:314,4886-4914) - both claims verified in the untouched files; no
  regeneration was needed or done.
- **Locks, threads, stdout:** `fp_mu` (generate.cpp:18393) is held only for the queue push (post lambda,
  :18448-18449) and the drains (:18570-18578, :24344-24350) - every Broker/arena/park call runs outside it;
  the monitor's `mu_` guards only its cv (pressure.hpp:286-288) and `beat()` takes no lock; the Ledger's
  `table()` snapshot takes the ledger's own mutex (runtime/mem/include/saguaro/mem/ledger.hpp:309) - no nested
  acquire of a non-reentrant lock anywhere in the new path. The pressure thread writes no stdout: it pushes to
  the deque and logs to stderr (pressure.hpp:436-443, one line per write); every BWAIT/INFO/sched line is
  printed by the serve thread (:18596-18613, :24356-24372), so no interleaving is introduced. Teardown stops
  the thread before the Ledger/cards it samples are freed (`fmonitor.stop()` at generate.cpp:30260, after
  `VramLive::stop()`); the destructor is a second net (pressure.hpp:275).
- **Behaviour with the feature quiescent:** with no foreign process a beat posts nothing (pinned by
  pressure_test.cpp:323-326) and the queue stays empty, so `foreign_pressure_step` / `foreign_host_tick`
  return at their `reqs.empty()` guards (:18580) and the serve loop's actions are unchanged; the always-on
  surface is the 1 Hz sampler thread (cudaMemGetInfo queries, /proc reads, Ledger snapshots), the one start-up
  INFO line, and N8's band default. The arena's `set_pin_paused` is additive - the default path
  (`pin_paused_ == false`) takes the identical branch (host_arena.hpp:536,546-551).
- **Item B spot-checks:** the posture block runs only with `--settings-file` and never under `--plan`
  (generate.cpp:4045,4060); the CAP_SYS_RESOURCE read-back log (:4082-4093) and the non-Linux not-applicable
  log (:4099-4103) are as the plan names; the key is validated CFG-1/ERR-12-style exactly like `memory_mode`
  (settings_file.hpp:131-141) and the two new refuses are pinned (settings_file_test.cpp:152-153).
- **Diff scan:** no secrets, no paths outside the repo (the only absolute paths in the new code are the kernel
  interfaces the feature reads: `/proc/self/oom_score_adj`, `/proc/pressure/memory`); no test assertion
  weakened or reversed - every test diff line is additive (settings_file_test.cpp +4 checks, test_settings_load.py
  one key added to the seeded set).

## Plan conformance

| PLAN-p3-foreign-pressure item | status |
|---|---|
| 1. `pressure.hpp`: the `pressure` thread (shared only), foreign VRAM = card use - our own (P2 item 3's ProcessUse per platform), host from PSI/MemAvailable, posts `external_pressure(where, dev, want)`, never touches the device | done (`4444e3d29f`) - shared-mode-only `start()` (pressure.hpp:280-292), the posted `PressureRequest{where,dev,want,host}` (:237-242), injected samplers only; the own-use figure is the Ledger's device view until P2 item 5's exact per-process sources exist (N5 - verified absent in platform_use.hpp:8-14, disclosed) |
| 2. Serve loop: `Broker::external_pressure`, the table gives in order; exhausted -> conversations pause (BWAIT game until p3-pause-engine), decode pauses if needed; cause/bytes/seconds in logs + /metrics; 600 s idle unload stays | done in mechanism (`cb09952f12`): the drain + give + `gw_press`/BWAIT/`fp_active` at generate.cpp:18566-18615, the regrow K/V-first-then-experts pinned by pressure_test.cpp:363-368; the 600 s unload is the server's and untouched (0-line server.py diff). But: /metrics half short (M2 - `foreign_pressure=1` never emitted, bytes only on resume) and the take-back lost on the device side (M1 - `gw_press` never reset) |
| 3. A claim whose allocation fails because a foreign process took the memory is paused/waits, never refused | done for the allocation-failure path (`743d5f82a9`, generate.cpp:19072-19073 -> the caller's existing wait path); the admission-side capacity refusal stays until p3-grow-path - my read of the wording plus the report's disclosure (N6) |
| 4. gpu::fake tests (fake foreign process): give order, regrow order, heartbeat reason, nothing in dedicated; run ONLY those + the host_pressure tests | done (`580d0ccab5`): all four pinned (pressure_test.cpp:338-368 give/regrow order, :371-394 exhaustion + the "game" reason, :396-442 dedicated's silence + the shared thread; N2 notes the dedicated check's vacuity); this review re-ran exactly the two named modules, both green |
| A. Host RAM pressure, the same table: expert tier -> park idle -> unpinned new K/V; pinned counted in the floor; log + /metrics each step; take-back; tests for order/floor/take-back | done (`4444e3d29f` + `cb09952f12`): `kHostGiveOrder`/`host_give_plan` (pressure.hpp:199-227, pinned pressure_test.cpp:263-283), `foreign_host_tick` walking the order (generate.cpp:24340-24444), `own_pinned` in the floor check (pressure.hpp:167-177, pinned :254-260), `mem.host_give` per step + `fp_host`/`fp_host_want_bytes` INFO keys, take-back on the clear (regrow + re-pin, :24357-24368); the floor/take-back pinned on the fake backend (pressure_test.cpp:444-473). N1: a PSI-only stall posts nothing |
| B. `oom_priority` setting (engine_first/neutral/engine_last -> oom_score_adj +500/0/-500), CAP_SYS_RESOURCE said in the log, default neutral, Linux only / elsewhere accepted + logged N/A | done (`377b7d22ca`): settings.toml entry (env=false), `settings_file.hpp` validation (:131-141), the apply block (generate.cpp:4051-4104) with the read-back log and the not-applicable branch, the drift pins moved together (settings_file_test.cpp, test_settings_load.py) - all re-verified above |
| REPORT with "Rules checked" (MEM-9, MEM-10, SCHED-11, D-008) + CB2's mortar steps | done (`fb4749d353`): the report carries both, plus D-038/MEM-11/CFG-1 and the GPU-work list; its /metrics claim is the one place the report overstates what the code delivers (M2) |

Rules checked: MEM-9 (ref/SPEC-saguaro.md:57 - one mechanism via the MEM-7 table: delivered, the qe4 gate and
the bl31 ladder are gone and the Broker table is the one path; the game wins: delivered; regrowth automatic
K/V-first: delivered and pinned, but the behavioural take-back is broken - M1 - and the /metrics half of
"cause, bytes and length go to logs and /metrics" is short - M2), MEM-10 (:58 - the 600 s idle unload is the
server's, untouched; the host floor is the new path's, not a cap), SCHED-11 (:133 - the BWAIT heartbeats carry
"game", a reason the server's driver set already carries, qfn_engine.py:715; no server deadline added),
D-008 (ref/DECISIONS.md:22 - foreign pressure through the give-way table, regrow K/V first: delivered as the
one path, pinned by pressure_test + broker_test). Also checked where the diff touches them: MEM-11 (:59 -
dedicated never starts the thread, logged once; the lock-and-pin half is p3-memory-modes'), D-038 (the
unloaded-model wait is the server's CARD_IN_USE clause, already in server.py:4886-4914 - verified untouched;
the entry's own text file, DECISIONS-ken-review-r3.md, is not in this worktree - DECISIONS.md:9 points at it),
CFG-1/ERR-12 (:250, :183 - oom_priority stops the load like memory_mode's). VER-6: this review's own
conformance - the table above and this line.

## GPU work owed to the manager (none run here - no GPU, no engine, no `nvidia-smi`)

Carried by REPORT-p3-foreign-pressure.md's list (the engine's CUDA build with the rewiring + this review's
syntax-check result, the HIP/Metal/Windows builds, the mortar CB2 game-pressure steps 1-7, the real
dedicated-mode run). This review ran no GPU, no engine, no `nvidia-smi`; its two test runs are CPU-only on
gpu::fake and the pure host-pressure library.

## Run compliance

REVIEW-RESULT.md the only file written (and committed, named-path add - never `git add -A`); no code edited, no
`serve/qfn_engine.py` touched; relative paths only, nothing outside the worktree read, listed or written;
scratch/ for the two test binaries and the logs (`scratch/pressure_test_review`,
`scratch/host_pressure_test_review`, `scratch/*review*.log`, the two diff dumps); the plan's two test modules
run one at a time and nothing else; no sub-agents; no questions asked; no `cd`/`cd ..`, no `git stash`, no
`pkill -f`/`pgrep -f`; no Co-Authored-By / Claude-Session / Assisted-by lines. `tools/review_lint.py` run
against this file - OK.