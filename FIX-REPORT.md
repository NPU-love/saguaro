# FIX-REPORT - REVIEW-RESULT.md (p3-foreign-pressure) findings -> what changed or why not

Scope: the two majors (M1, M2) and the eight nits (N1-N8) of REVIEW-RESULT.md, fixed on this branch.
Two fix commits (`75472ae790` the library+test pair N1+N2, `9d725dda6b` the engine-side M1+M2+N3+N4 -
the engine's four share the rewritten `foreign_pressure_step` and cannot be split by hunk), this report
last. Verification was CPU-only and worktree-contained: the plan's two named test modules rebuilt from
the CMake seats' sources and run one at a time (pressure_test 74 checks rc 0 - 69 before plus the 5 new
pins below; host_pressure_test 92 checks rc 0, unchanged), and `generate.cpp`
`-fsyntax-only -std=c++20 -Wall -Wextra` over the real CUDA headers rc 0 with the file's one
pre-existing warning (`p2p_ok`, generate.cpp:12893). Binaries and logs under scratch/
(`scratch/pressure_test_fix`, `scratch/host_pressure_test_fix`, `scratch/*_fix*.log`,
`scratch/syntax_fix.log`). No GPU, no engine built or run, no `nvidia-smi`; no `serve/qfn_engine.py`
touched (none needed - the fixes are engine-source and runtime-library only); `serve/server.py`
untouched (see N7).

## The fixes

- **M1 - `gw_press` never reset: FIXED** (`9d725dda6b`). The press state is now a per-card vector
  (`FpDevState{pressed, paused_bytes, since}`, generate.cpp ~18395) and the `cleared` branch of
  `foreign_pressure_step` resets that card's `pressed` alongside the regrow - the reset the qe4 code
  did every round. `gw_press` (eidle_tick's bar, generate.cpp's `fp_recompute`) is the OR over the
  cards, so the bar rises back when the last pressed card clears and MEM-9's behavioural take-back
  works again: after one exhaustion the kept slots stop parking at the 0 s bar for the process's life.
  The fix deliberately takes N4's shape (below) because a single global flag cannot be reset per card.

- **M2 - the device pause never reached /metrics: FIXED** (`9d725dda6b`). Every exhausted settle now
  prints `INFO foreign_pressure=1 fp_paused_bytes=N fp_pause_s=S` (the INFO keys are the engine
  section's carriers - serve/server.py folds `engine.info` in, verified), so /metrics carries the
  flag, the accumulated bytes AND the standing seconds WHILE the pause stands - the host half's
  `fp_host=1` shape, delivered for the device half. The clear's line prints
  `INFO foreign_pressure=<the OR over the cards> fp_paused_bytes=<the clearing card's>` before
  zeroing that card's bytes, so a second card still exhausted keeps the flag at 1 (with N4). The
  report's CB2 step 2 ("/metrics carries foreign_pressure=1 and fp_paused_bytes") now holds; the
  manager's card test should pass on the delivered code.

- **N1 - PSI-only host pressure posted nothing: FIXED** (`75472ae790`, pressure.hpp `beat_host`).
  Fixed on the POST side, not the predicate side: the plan names PSI/MemAvailable as the host's
  figures and the test pins `host_under_pressure` (PSI alone is pressure), so while pressed the round
  is floor-INDEPENDENT - the shortfall under the floor when there is one, else the bounded round
  (`host_step_bytes`) - and the beat posts it. A stalled-but-roomy host now runs the give order's
  gentle end (the tier's coldest experts first, then the parks, then the unpin) instead of entering
  the pressed state and doing nothing; the state machine, the enter line and the pure predicate agree.
  Pinned by a new pressure_test case (a PSI-only beat posts the bounded round; the calm posts the
  take-back clear and the press ends).

- **N2 - the dedicated-mode test passed vacuously: FIXED** (`75472ae790`). Both ends. The library:
  `beat()` now returns early when `cfg_.shared_mode` is false, so MEM-11's dedicated silence is an
  invariant of `beat()` itself, not only of the `start()` that never runs - a future refactor that
  moves the guard cannot pass the test silently. The test: the dedicated case carries the FULL sampler
  set (the `card_total` sampler the vacuity came from, plus a calm host sampler) and a shared-mode
  contrast monitor on the SAME samplers posts the 8 MiB ask - the dedicated silence it pins is now
  the mode's, demonstrated against figures that would post.

- **N3 - stale asks ran after the clear: FIXED** (`9d725dda6b`). Both drains (`foreign_pressure_step`,
  `foreign_host_tick`) now run the batch from its FIRST clear and drop the asks queued before it:
  those asks answered pressure that has ended, and the clear's `regrow()`/take-back reverses what
  they would give, so running them first was bounded churn (the table gives, then gives back). Asks
  after the clear are the fresh ones and run as before.

- **N4 - `fp_active` one global flag for all cards: FIXED** (`9d725dda6b`, with M1). Per-card press
  state, the flags ORed over the cards: `fp_active` / `gw_press` are recomputed (`fp_recompute`) after
  every per-card change; `slot_grow_or_end` and `eidle_tick` keep reading the ORs unchanged. Card A's
  clear no longer drops the flags or prints `sched.resume` while card B is exhausted - the resume line
  and its seconds belong to the card that cleared, `paused_bytes` is per card, and B's next exhausted
  settle keeps the ORs up without flapping the accounting.

## The nits not changed (and why)

- **N5 - the own-use figure is the Ledger's device view, not P2 item 3's per-process sources: NOT
  CHANGED - disclosed dependency, confirmed real.** The exact Linux per-process sources (NVML
  per-process, DRM fdinfo) do not exist in the tree yet (`runtime/mem/include/saguaro/mem/
  platform_use.hpp:8-14` says they land with the gate wiring, P2 item 5). The substitution is
  disclosed in the report, `DeviceUseFigures::own_used` is the slot ProcessUse will fill, and no
  decision in this branch changes when it does. Writing the sources here would be P2 item 5's job,
  not a review fix.

- **N6 - the admission-side refusal still refuses: NOT CHANGED - disclosed scope, the plan's wording
  read as the review reads it.** The grow path delivers the plan's item 3 (a claim whose allocation
  FAILS because a foreign process took the memory waits, `slot_grow_or_end` -> return 2 under
  `fp_active`/`fp_host_active`). A NEW admission that does not fit is a capacity refusal at admission
  - a different mechanism, the report's disclosed p3-grow-path ClaimBook rewrite. Changing admission
  semantics here would widen this branch past its plan.

- **N7 - server.py's dead `saguaro_ram_pressure_stage` gauge: NOT CHANGED - not cheap, and the review
  itself defers it.** Removing the wiring (serve/server.py:7162-7172) breaks `serve/test_park_budget.py`,
  which pins the gauge end to end (injects `INFO ram_pressure_stage=N`, asserts the exported gauge and
  its absence); the fix is the gauge wiring AND that test's cases together. That serve module is not
  one of the plan's two named test modules, so the change could not be verified under this run's test
  rule (only pressure_test and host_pressure_test may run), and an unverifiable serve change is worse
  than the harmless absent gauge ("Absent while the engine says nothing" - the wiring's own comment).
  Left for the next bl31-shaped cleanup, as the review names it.

- **N8 - the removed opt-outs and the moved band default: NOT CHANGED - plan-mandated and disclosed.**
  "Replace both with one path" is the plan's own words; `SAGUARO_VRAM_GIVEWAY` / `SAGUARO_RAM_PRESSURE`
  removal, the env-list ripple and `qsa_set_kv_window_band`'s 512 MiB default all follow from it and
  are on the record (docs/SETTINGS.md's REMOVED rows, the report's disclosures). Reverting any of it
  would re-add what the plan removed.

## Verification (CPU-only, worktree-contained; binaries and logs under scratch/)

- `pressure_test` rebuilt from `runtime/mem/tests/pressure_test.cpp` + `src/gpu/fake/gpu_fake.cpp`
  (the CMakeLists.txt:2340-2345 seat's sources/flags, `-std=c++20 -Wall -Wextra`, zero warnings):
  **74 checks rc 0** (`scratch/pressure_test_fix`, `scratch/pt_fix_build.log`) - the 69 before, plus
  the N2 shared-mode contrast and the N1 round (PSI-only posts the bounded round; the calm posts the
  take-back clear). No existing check weakened or reversed - the test diff is additive except the
  dedicated case's sampler set, which the review asked for.
- `host_pressure_test` rebuilt from engines/qfn/CMakeLists.txt:303-307's three sources:
  **92 checks rc 0** (`scratch/host_pressure_test_fix`, `scratch/hp_fix_build.log`,
  `scratch/hp_fix_run.log`) - the unchanged library re-run as the plan's other named module.
- The plan's two modules ran one at a time and nothing else. `generate.cpp`
  `-fsyntax-only -std=c++20 -Wall -Wextra -DSTRATA_VERSION` over `/usr/local/cuda/include`: rc 0,
  the one warning the pre-existing `p2p_ok` (`scratch/syntax_fix.log`). `serve/qfn_engine.py` and
  `serve/server.py` untouched (0-line diffs), so no regeneration was needed.

## GPU work owed to the manager (none run here - no GPU, no engine, no `nvidia-smi`)

Unchanged from REPORT-p3-foreign-pressure.md's list, plus the fixes' own share of it: the engine's
CUDA build with the rewiring and these fixes (the syntax-check above is a CPU-only parse, not a
build), the HIP/Metal/Windows builds, the mortar CB2 game-pressure steps 1-7 (step 2 now has the
`foreign_pressure=1` + `fp_paused_bytes` + `fp_pause_s` INFO keys on /metrics to check, and the
take-back after the game leaves - M1 - is behavioural and wants the live card), a multi-card box's
per-card press accounting if one is to hand (N4), and the real dedicated-mode run.