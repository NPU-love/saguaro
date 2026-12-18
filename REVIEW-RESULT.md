VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT p3-foreign-pressure (re-review) - the engine half of P3 item 11 (one foreign-pressure path)

Scope: `git diff 90e6c055921b4fa4e485f9c1a789ec3f406d2f1b..HEAD` - 19 files, +2170/-431. This is a RE-REVIEW of
the first review (e0ca7b5545, FIX-FIRST) after the two fix commits and the fix report: `75472ae790` (the
library+test pair, N1+N2), `9d725dda6b` (the engine side, M1+M2+N3+N4), `0f3f34ff8d` (FIX-REPORT.md), on top of
the six branch commits (`4444e3d29f` step 1, `cb09952f12` step 2, `743d5f82a9` step 3, `580d0ccab5` step 4,
`377b7d22ca` item B, `fb4749d353` the report) and the first review. Reviewed against
PLAN-p3-foreign-pressure.md (numbered items 1-4 + ADDED items A and B), REPORT-p3-foreign-pressure.md,
FIX-REPORT.md and the first REVIEW-RESULT.md.

**The two majors are FIXED and verified in the code; the four nits N1-N4 are FIXED; N5-N8 stand as disclosed
dependencies / plan-mandated changes / a harmless deferral, none of them a missing plan item.** No test was
weakened or turned from answered to refused (the test file is net-new; the dedicated-mode case's sampler set was
widened as the first review asked - a strengthening). The plan's two named test modules were rebuilt from source
and re-run, both green (pressure_test 74 checks, host_pressure_test 92 checks). No blocking finding: every plan
item is done with a commit. Two low nits for the record (a multi-card /metrics accounting note and the N1
resolution's scope), neither against the plan's single-card (mortar) acceptance.

## The first review's findings - what the fixes did

### M1 (major) - `gw_press` never reset: FIXED

The press state is now per-card (`FpDevState{pressed, paused_bytes, since}`, `generate.cpp:18403-18408`, one per
card, `fp_dev(gv_parts)`), and the `cleared` branch of `foreign_pressure_step` resets THAT card's `pressed`
alongside the regrow (`generate.cpp:18620-18631`) - the reset the qe4 code it replaced did every round.
`gw_press` and `fp_active` are recomputed as the OR over the cards (`fp_recompute`, `generate.cpp:18413-18418`),
so `eidle_tick`'s bar (`generate.cpp:24843`: `gw_press ? gw_park_s : eidle_s`) rises back with the pressure and
MEM-9's behavioural take-back works: after one exhaustion the kept slots stop parking at the 0 s bar for the
process's life. Verified: the only writer of `gw_press` is `fp_recompute` (serve thread), the only reader is
`eidle_tick` (serve thread, :24843) - no data race; `fp_active` is atomic.

### M2 (major) - the device pause never reached /metrics: FIXED

Every exhausted settle now prints `INFO foreign_pressure=1 fp_paused_bytes=N fp_pause_s=S`
(`generate.cpp:18646-18652`), so /metrics carries the flag, the accumulated bytes AND the standing seconds WHILE
the pause stands. The clear's line prints `INFO foreign_pressure=<the OR over the cards> fp_paused_bytes=<the
clearing card's>` before zeroing that card's bytes (`generate.cpp:18627-18630`), so a second card still exhausted
keeps the flag at 1 (with N4). The INFO keys are the engine section's carriers and server.py folds them
generically (`serve/server.py:1886-1891` parses any `key=value`, `:7024-7027` spreads `engine.info` into the
engine section) - the new `fp_pause_s` key rides without a server change (server.py is a 0-line diff). The report's
CB2 step 2 ("/metrics carries foreign_pressure=1 and fp_paused_bytes") now holds. **No stdout storm:** the line
is behind `if (short_by == 0) return;` (`generate.cpp:18633`) and the whole drain behind `reqs.empty()`
(`:18602`); the monitor posts at 1 Hz and suppresses after two unanswered rounds (`pressure.hpp:380-393`), so the
line is bounded (~once a second under pressure, then quiet), not per settle.

### N1 - PSI-only host pressure posted nothing: FIXED (on the post side)

`beat_host` now posts a floor-INDEPENDENT round while pressed - the shortfall under the floor when there is one,
else the bounded round (`pressure.hpp:415-416`: `want = min(step, short_by); if (want == 0) want = step;`) - so a
stalled-but-roomy host (PSI some avg10 over the bar, MemAvailable fine) runs the give order's gentle end instead
of entering the pressed state and doing nothing. The state machine, the enter line and the pure predicate
(`host_under_pressure`, which the test pins as counting PSI alone as pressure) now agree. Pinned by a new
pressure_test case (a PSI-only beat posts the bounded round; the calm posts the take-back clear and the press
ends). See the scope note below.

### N2 - the dedicated-mode test passed vacuously: FIXED (both ends)

The library: `beat()` now returns early when `cfg_.shared_mode` is false (`pressure.hpp:309-310`), so MEM-11's
dedicated silence is an invariant of `beat()` itself, not only of the `start()` that never runs. The test: the
dedicated case carries the FULL sampler set (the `card_total` sampler the vacuity came from, plus a calm host
sampler) and a shared-mode contrast monitor on the SAME samplers posts the 8 MiB ask - the dedicated silence it
pins is now the mode's, demonstrated against figures that would post.

### N3 - stale asks ran after the clear: FIXED (both drains)

Both drains run the batch from its FIRST clear and drop the asks queued before it: `foreign_pressure_step`
(`generate.cpp:18603-18605`) and `foreign_host_tick` (`generate.cpp:24396-24398`). Those asks answered pressure
that has ended, and the clear's `regrow()`/take-back reverses what they would give, so running them first was
bounded churn. Asks after the clear are fresh and run as before.

### N4 - `fp_active` one global flag for all cards: FIXED (with M1)

Per-card press state, the flags ORed over the cards (`fp_recompute`, `generate.cpp:18413-18418`); `slot_grow_or_end`
(:19110) and `eidle_tick` (:24843) keep reading the ORs. Card A's clear no longer drops the flags or prints
`sched.resume` while card B is exhausted - the resume line and its seconds belong to the card that cleared
(`generate.cpp:18620-18631`), and a second card's press keeps the ORs up without flapping the accounting.

### N5-N8 - not changed, each with its reason (verified, accepted)

- **N5 - the own-use figure is the Ledger's device view, not P2 item 3's per-process sources.** Confirmed real:
  the exact Linux per-process sources (NVML per-process, DRM fdinfo) do not exist in the tree -
  `runtime/mem/include/saguaro/mem/platform_use.hpp:8-14` says they "land with the gate wiring (P2 item 5 / the
  release gate)". The substitution is disclosed (report, "Disclosures"), `DeviceUseFigures::own_used` is the slot
  ProcessUse will fill, and no decision in this branch changes when it does. A disclosed cross-branch dependency
  (the same shape as p3-plan-at-load's F2, which the manager ruled not blocking), not a skipped item - but the
  manager may weigh it, so it is carried in the conformance table, not buried.
- **N6 - the admission-side refusal still refuses.** The grow path delivers the plan's item 3 (a claim whose
  allocation FAILS because a foreign process took the memory waits, `slot_grow_or_end` -> return 2 under
  `fp_active`/`fp_host_active`, `generate.cpp:19102-19111`). A NEW admission that does not fit is a capacity
  refusal at admission - a different mechanism, the report's disclosed p3-grow-path ClaimBook rewrite, not a
  dependency of this branch. My read of the plan's wording ("allocation fails") is the grow path, which is
  delivered; not treated as a missing item.
- **N7 - server.py's dead `saguaro_ram_pressure_stage` gauge.** Harmless (the engine no longer emits
  `ram_pressure_stage`, so the gauge is simply absent - "Absent while the engine says nothing", the wiring's own
  comment); server.py is untouched per the brief. The FIX-REPORT's reason for not removing it (it breaks
  serve/test_park_budget.py's pins, and that module is not one of the plan's two runnable test modules, so the
  change could not be verified under this run's test rule) is sound. Left for the next bl31-shaped cleanup.
- **N8 - the old opt-outs are gone and one default moved.** `SAGUARO_VRAM_GIVEWAY` and `SAGUARO_RAM_PRESSURE` are
  removed (env_reads_allow, env_switches, the repeatable-switch list - re-verified below), and
  `qsa_set_kv_window_band` now receives the 512 MiB band by default where the unset old gate passed 0. Both follow
  from the plan's own "Replace both with one path" and are disclosed (docs/SETTINGS.md's two REMOVED rows, the
  report). Listed so the OFF-behaviour question is answered on the record.

## Nits (this review - low, non-blocking, for the record)

- **L1 - on a multi-card box /metrics' `fp_paused_bytes` is the last-settling card's, not the total across pressed
  cards** (`generate.cpp:18627-18629,18651-18652`). The press state is per-card (N4) but the INFO keys are one
  global pair in /metrics (server.py folds `engine.info` last-writer-wins), so each card's exhausted settle prints
  its own `fp_paused_bytes` and the exported gauge reflects whichever card settled last. The clear's line prints
  the OR for the flag but the clearing card's bytes. Exact on the plan's target - mortar, a single-card gaming PC
  (the report's own scope: "mortar: the gaming PC") - and a forward-looking note for a multi-card box, not a
  defect against this plan. The first review's N4 already routed the per-card shape; this is its residual.
- **L2 - the N1 fix extends the host give order to PSI-only stalls, broader than item A's stated trigger.** Plan
  item A's trigger is "MemAvailable ... drops below a floor" (the memory guard's available on Mac); the new
  `beat_host` posts the bounded round whenever `host_under_pressure` stands, which counts PSI some avg10 > 10 alone
  (`pressure.hpp:174-177`, pinned by the test). So a transient PSI spike on a busy gaming PC with MemAvailable
  over the floor now runs the give order (the expert RAM tier's coldest experts, up to two parks a tick, the new
  K/V unpin) where before the fix it entered the pressed state and posted nothing. This is one of the two
  resolutions the first review offered ("either post a floor-independent want or keep PSI out of the enter
  decision") and the coder took the first; the give is bounded per round, gentle (coldest first), and reverses on
  30 s of calm (`pressure.hpp:428-438`). Defensible, but the manager may want to confirm a transient PSI spike
  should evict the expert tier and park conversations on a shared PC. Not blocking.

## Verification (this re-review - CPU-only, worktree-contained; binaries and logs under scratch/)

- **The plan's two named test modules, rebuilt from source and run one at a time, both green:**
  `pressure_test` - **74 checks, rc 0** (built `runtime/mem/tests/pressure_test.cpp` + `src/gpu/fake/gpu_fake.cpp`
  + `src/gpu/fake/compat/cuda_compat.cpp`, the CMakeLists.txt:2340-2345 seat's own sources, `-std=c++20 -Wall
  -Wextra`, zero warnings; `scratch/pressure_test_rev3`, build log `scratch/rev3_pt_build.log`, run log
  `scratch/rev3_pt_run.log`). The 74 = the 69 before plus the N2 shared-mode contrast and the N1 round.
  `host_pressure_test` - **92 checks, rc 0** (`engines/qfn/CMakeLists.txt:303-307`'s three sources;
  `scratch/host_pressure_test_rev3`, `scratch/rev3_hp_build.log`, `scratch/rev3_hp_run.log`) - the unchanged
  library re-run as the plan's other named module. The counts match FIX-REPORT's. No other test module was run
  (the plan names only these two).
- **The engine's rewiring + fixes compile clean against the real CUDA headers** (CPU-only parse): `generate.cpp`
  `-fsyntax-only -std=c++20 -Wall -Wextra -DSTRATA_VERSION` over `/usr/local/cuda/include` with the strata target's
  include set (engines/qfn/include, src, include, runtime/mem/include) - rc 0, the file's one pre-existing warning
  (`p2p_ok`, generate.cpp:12893; `scratch/rev3_syntax_gen.log`). `layer.cpp` rc 0; its 5 warnings (:620, :4116,
  :4187, :4479, :4629) are ALL pre-existing - the base `90e6c05592`'s layer.cpp produces the identical 5 at the
  +11-shifted lines (`scratch/rev3_syntax_layer_base.log`), and the diff's only layer.cpp change is the +11-line
  `qsa_set_host_unpin`/`qsa_host_unpin` block at :1304-1314, outside every warning. `settings_file_test.cpp`
  `-fsyntax-only` rc 0 zero warnings. The real CUDA/HIP/Metal/Windows builds and the engine's ctest under a GPU
  toolkit are the manager's (the report's list stands, plus the fixes' share).
- **Item B spot-checks:** `config/settings.toml`'s `[settings.*]` set is 8 keys matching `kSettingsKeys`
  (settings_file.hpp:51-54) with `oom_priority` among them (type string, the three choices, default neutral,
  `env = false`, rule MEM-9, the doc naming the CAP_SYS_RESOURCE clause - settings.toml:40-46); the key is
  validated CFG-1/ERR-12-style exactly like `memory_mode` (settings_file.hpp:131-141); the posture block runs only
  when not `--plan` (`generate.cpp:4060`), is Linux-only (`:4061`), reads the value back and logs what the kernel
  kept for `engine_last` without CAP_SYS_RESOURCE (`:4077-4093`), and logs not-applicable elsewhere (`:4099-4103`).
- **Env-tool claims re-run:** `tools/check_env_ban.py` rc 0; `tools/gen_env_switch_table.py --check` rc 0. Both
  removed names are absent from every getenv in `generate.cpp` and from `config/env_reads_allow.txt` /
  `serve/env_switches.py` / `tools/test_repeatable_switches.py` (grep). (These are the report's claims; the two
  tools are CPU-only and not test modules, run as checks.)
- **Generated files untouched:** `serve/qfn_engine.py` and `serve/server.py` are 0-line diffs (`git diff --stat`
  over both = empty). The BWAIT reason "game" is already in the driver's set and the server's `CARD_IN_USE` clause
  is already there (both verified in the first review's read of the untouched files); no regeneration was needed
  or done. The new INFO key `fp_pause_s` rides server.py's generic INFO fold with no server change.
- **Locks, threads, stdout:** the fixes add no lock and no thread. `fp_dev` is a plain vector touched only by
  `foreign_pressure_step`/`fp_recompute` (serve thread); `gw_press` is a plain bool written by `fp_recompute` and
  read by `eidle_tick`, both on the serve thread (`eidle_tick` calls `elastic_idle` -> `foreign_pressure_step` at
  :24822 and reads the bar at :24843 in the same function) - no nested acquire, no race. `fp_active`/`fp_host_active`
  stay atomic. The pressure thread still writes no stdout (it pushes to the deque and logs to stderr); every
  BWAIT/INFO/sched line is printed by the serve thread. Teardown still stops the thread before the Ledger/cards it
  samples (`fmonitor.stop()` after `VramLive::stop()`, per the first review).
- **Behaviour with the feature quiescent is unchanged (byte-identical paths):** with no foreign process a beat
  posts nothing, the queue stays empty, and `foreign_pressure_step`/`foreign_host_tick` return at their
  `reqs.empty()` guards (`generate.cpp:18602,24392`) - the M2 INFO line is behind `short_by == 0` and a queued
  ask, so it never fires without pressure. The always-on surface is the 1 Hz sampler thread, the one start-up INFO
  line (`foreign_pressure=0 fp_host=0`, :18472), and N8's band default. The arena's `set_pin_paused` is additive
  (the default `pin_paused_ == false` path is byte-identical, per the first review).
- **Diff scan:** no secrets, no paths outside the repo (the only absolute paths in the new code are the kernel
  interfaces the feature reads: `/proc/self/oom_score_adj`, `/proc/pressure/memory`); no test assertion weakened
  or reversed - `runtime/mem/tests/pressure_test.cpp` is net-new (added in `580d0ccab5`) with **0 deleted
  `check()` lines** across the whole branch (`git diff` grep = 0); the dedicated-mode case's sampler set was
  widened (a strengthening the first review asked for), and the N1/N2 cases are pure additions.

## Plan conformance

| PLAN-p3-foreign-pressure item | status |
|---|---|
| 1. `pressure.hpp`: the `pressure` thread (shared only), foreign VRAM = card use - our own (P2 item 3's ProcessUse per platform), host from PSI/MemAvailable, posts `external_pressure(where, dev, want)`, never touches the device | done (`4444e3d29f`) - shared-mode-only `start()` (pressure.hpp:280-292) and now `beat()` (:309-310, N2), the posted `PressureRequest{where,dev,want,host}`, injected samplers only; the own-use figure is the Ledger's device view until P2 item 5's exact per-process sources exist (N5 - verified absent in platform_use.hpp:8-14, a disclosed cross-branch dependency, the slot ProcessUse fills) |
| 2. Serve loop: `Broker::external_pressure`, the table gives in order; exhausted -> conversations pause (BWAIT game until p3-pause-engine), decode pauses if needed; cause/bytes/seconds in logs + /metrics; 600 s idle unload stays | done (`cb09952f12` + the M1/M2/N3/N4 fixes `9d725dda6b`): the drain + give + `gw_press`/BWAIT/`fp_active` at generate.cpp:18588-18653, the regrow K/V-first-then-experts pinned by pressure_test; /metrics now carries the device pause WHILE it stands (M2 - `foreign_pressure=1 fp_paused_bytes fp_pause_s` on every exhausted settle, folded generically by server.py); the take-back is whole (M1 - the per-card press resets on the clear, the eidle bar rises back); the 600 s unload is the server's and untouched (0-line server.py diff) |
| 3. A claim whose allocation fails because a foreign process took the memory is paused/waits, never refused | done for the allocation-failure path (`743d5f82a9`, generate.cpp:19102-19111 -> the caller's existing wait path, return 2 under `fp_active`/`fp_host_active`; without the pressure the ending is exactly as it was); the admission-side capacity refusal stays until p3-grow-path - my read of the wording plus the report's disclosure (N6) |
| 4. gpu::fake tests (fake foreign process): give order, regrow order, heartbeat reason, nothing in dedicated; run ONLY those + the host_pressure tests | done (`580d0ccab5` + the N1/N2 fixes `75472ae790`): all four pinned (give/regrow order, exhaustion + the "game" reason, dedicated's silence now non-vacuous with the shared-mode contrast); this re-review rebuilt and re-ran exactly the two named modules, both green (74 + 92 checks) |
| A. Host RAM pressure, the same table: expert tier -> park idle -> unpinned new K/V; pinned counted in the floor; log + /metrics each step; take-back; tests for order/floor/take-back | done (`4444e3d29f` + `cb09952f12` + the N1 fix `75472ae790`): `kHostGiveOrder`/`host_give_plan`, `foreign_host_tick` walking the order (generate.cpp:24378-24462), `own_pinned` in the floor check, `mem.host_give` per step + `fp_host`/`fp_host_want_bytes` INFO keys, take-back on the clear; the floor/take-back/order pinned on the fake backend; N1 now posts a bounded round for a PSI-only stall too (L2 notes the scope) |
| B. `oom_priority` setting (engine_first/neutral/engine_last -> oom_score_adj +500/0/-500), CAP_SYS_RESOURCE said in the log, default neutral, Linux only / elsewhere accepted + logged N/A | done (`377b7d22ca`): settings.toml entry (env=false), `settings_file.hpp` validation (:131-141), the apply block (generate.cpp:4051-4104) with the `--plan` guard, the read-back log and the not-applicable branch, the drift pins moved together (settings_file_test.cpp, test_settings_load.py) - all re-verified above |
| REPORT with "Rules checked" (MEM-9, MEM-10, SCHED-11, D-008) + CB2's mortar steps | done (`fb4749d353`, plus FIX-REPORT `0f3f34ff8d`): the report carries both, plus D-038/MEM-11/CFG-1 and the GPU-work list; its /metrics claim (the first review's M2) is now delivered by the fix |

Rules checked: MEM-9 (ref/SPEC-saguaro.md:57 - one mechanism via the MEM-7 table: delivered, the qe4 gate and
the bl31 ladder are gone and the Broker table is the one path; the game wins: delivered; regrowth automatic
K/V-first: delivered and pinned; the behavioural take-back is now whole - M1 fixed - and the /metrics half of
"cause, bytes and length go to logs and /metrics" is now delivered - M2 fixed), MEM-10 (:58 - the 600 s idle
unload is the server's, untouched; the host floor is the new path's, not a cap), SCHED-11 (:133 - the BWAIT
heartbeats carry "game", a reason the server's driver set already carries; no server deadline added), D-008
(ref/DECISIONS.md:22 - foreign pressure through the give-way table, regrow K/V first: delivered as the one path,
pinned by pressure_test + broker_test). Also checked where the diff touches them: MEM-11 (:59 - dedicated never
starts the thread, now an invariant of `beat()` too - N2; the lock-and-pin half is p3-memory-modes'), D-038 (the
unloaded-model wait is the server's CARD_IN_USE clause, already in server.py - verified untouched; the entry's own
text file is not in this worktree), CFG-1/ERR-12 (:250, :183 - oom_priority stops the load like memory_mode's).
VER-6/VER-6a/VER-6b: this review's own conformance - the table above and this line.

## GPU work owed to the manager (none run here - no GPU, no engine, no `nvidia-smi`)

Carried by REPORT-p3-foreign-pressure.md's list and FIX-REPORT.md's "GPU work owed" section: the engine's CUDA
build with the rewiring AND these fixes (this re-review's syntax-check is a CPU-only parse, not a build), the
HIP/Metal/Windows builds, the mortar CB2 game-pressure steps 1-7 (step 2 now has the `foreign_pressure=1` +
`fp_paused_bytes` + `fp_pause_s` INFO keys on /metrics to check, and the take-back after the game leaves - M1 -
is behavioural and wants the live card), a multi-card box's per-card press accounting if one is to hand (N4/L1),
the serve-side pins the fix could not verify here (serve/test_park_budget.py's `ram_pressure_stage` gauge - N7),
and the real dedicated-mode run. This re-review ran no GPU, no engine, no `nvidia-smi`; its two test runs are
CPU-only on gpu::fake and the pure host-pressure library.

## Run compliance

REVIEW-RESULT.md the only file written (and committed, named-path add - never `git add -A`); no code edited, no
`serve/qfn_engine.py` touched; relative paths only, nothing outside the worktree read, listed or written;
scratch/ for the two test binaries, the base-layer.cpp extract and the logs (`scratch/pressure_test_rev3`,
`scratch/host_pressure_test_rev3`, `scratch/rev3_*.log`, `scratch/layer_base.cpp`, the fix diffs); the plan's two
test modules run one at a time and nothing else; no sub-agents; no questions asked; no `cd`/`cd ..`, no `git
stash`, no `pkill -f`/`pgrep -f`; no Co-Authored-By / Claude-Session / Assisted-by lines. `tools/review_lint.py`
run against this file - OK.