# mac-slotgive-review — review of the Mac agent's Metal give-way commits for 1.3.11

Base reviewed: `git diff v1.3.10..HEAD` (2 commits from the Mac session, IQ3 model):

- `71a5ac6e76` metal: an idle conversation's K/V gives way — past the footprint cap or under critical memory pressure the idle slot used longest ago is saved and its K/V gives its cells back; a slot taking a shorter conversation trims its K/V
- `114e782fc6` metal: a parked slot gives back its last turn save's whole capture too — the core's session carves were never the memory

No `ref/` directory was present.

## Verdict: MERGE

No real problems found. The two commits are correct, Metal-only-guarded, save-safe, and consistent with the
engine's existing give-way discipline (`vram_reclaim` / `vram_park_pick`, q1-rc3 / paul-kv-180k-2). The CUDA/HIP
build is unaffected (verified by compiling the one shared changed file for CUDA and by symbol analysis). The
CPU-only `arena_budget_test` passes, including the new checks. **No `mac-slotgive-review fix:` commits were
needed** — there was nothing real to fix, and the plan says to leave style alone. A few non-blocking
observations and one open question are listed at the end for the manager.

## What changed

Four files, +176 lines, no deletions:

| file | lines | role |
|---|---|---|
| `engines/qfn/metal/src/engine/arena_budget.h` | +21 | two new pure helpers: `kv_idle_give`, `kv_take_cap`; adds `<cstdint>` |
| `engines/qfn/metal/src/engine/window.cpp` | +68 | `Window::kv_short / kv_holds / kv_give / kv_take` + the four C entry points `window_kv_short / _holds / _give / _take` |
| `engines/qfn/metal/tests/arena_budget_test.cpp` | +14 | CPU-only checks for `kv_idle_give` and `kv_take_cap` on the M2 Max 32 GB numbers |
| `engines/qfn/src/program/generate.cpp` | +73 | host wiring, **all under `#if defined(SAGUARO_GPU_METAL)`**: declarations, `metal_give_why`/`metal_give_t`, the `vram_reclaim` Metal branch, the `eidle_tick` 2 s look, the `slot_admit_fit` trim, and the admission give-way loop |

Behaviour: on the Mac, an idle conversation's decode-window K/V is now given back (the conversation is saved
first) when the engine's footprint passes its cap or macOS pressure is critical; a batch slot taking a shorter
conversation trims its K/V to it; and a parked slot's last turn-save capture (`TurnHold::adopt_cap`) is released.
Through 1.3.10 a batch slot's K/V on the Mac only grew and the CUDA give-way never ran here.

## Findings (reviewed line by line)

### 1. Correctness — OK

- `kv_idle_give` (arena_budget.h:198): `level >= 2 || footprint + grow > footprint_cap(m)`. A warn (1) alone is
  left to the streamed arena (`pressure_step`); only critical (2) or over-cap triggers the idle K/V give-way.
  Matches the stated rule. Doubles, no overflow.
- `kv_take_cap` (arena_budget.h:205): keeps `cap` when `cap <= first` or within two growth steps of `want`;
  otherwise `min(max_cells, max(first, round_up(want, step)))`. Never trims below `first` (32768) and never below
  what the incoming conversation needs (`round_up(want) >= want`), so it cannot starve the conversation it takes.
  Traced all five test cases by hand — all correct.
- `Window::kv_short` (window.cpp:3479): `grow = (to - s_->cap) * kv_cell_bytes()` with `to = round_up(want)` when
  `want > cap` else `cap`; `to >= cap` always, so `grow >= 0`. Reason string is `snprintf`'d into a fixed 160-byte
  buffer (truncation-safe) and `footprint_parts` is appended as a `std::string` — no overflow.
- `Window::kv_give` (window.cpp:3495): early-returns unless `kv_holds()`; sets `used = 0`, `shrink_to = -1`,
  resizes to `min(max_cells_, kKvFirst)`, returns the footprint delta clamped `>= 0`. With `used = 0`, `kv_resize`
  keeps 0 cells, so the freed K/V is left uninitialised — intended, since the host saved the conversation and
  zeroes the session next, and a resume re-copies the K/V from cell 0.
- `Window::kv_take` (window.cpp:3504): no-op unless `to < cap`; clears `shrink_to` and trims via `kv_resize`
  (keeps the cells below `to`), then `arena_regrow`. Operates on the slot selected by `Use` (the batch slot being
  admitted), so it cannot disturb slot 0's `shrink_to`.
- `vram_reclaim` Metal branch (generate.cpp:24610-24621): order is `persist_slot` (save) → `window_kv_give` →
  `session_zero` → `turn_slot[j].adopt_clear()`. `Window::reset()` (what `session_zero` calls on Metal,
  session.cpp:470-477) zeroes the running-state buffers (gst/ghist/pleHist/tail/dead) — disjoint from the K/V
  buffers `kv_give` resizes — so the two do not conflict.
- The admission give-way loop (generate.cpp:25621) is bounded: each `vram_reclaim(0, -1)` that returns 0 parks
  exactly one slot and removes it from candidacy (`holds` becomes false), so the loop terminates; a return of 1
  (nothing left) or 2 (not now) also ends it. The request then proceeds to the existing fit/refusal path.
- `g` (ModelGeometry) and `ids` used in the new Metal blocks are the same variables the adjacent, already-compiling
  CUDA code uses (generate.cpp:24629, 25654) — scoping confirmed by the clean CUDA compile of the common code.

### 2. Thread safety against the decode/read threads — OK (with one observation, see Open questions)

The Metal window (`g_the_window`) has no internal lock; `Window::Use` (window.cpp:217) swaps the `s_` slot pointer
unlocked, so the engine serialises window use on the host side. The new code follows that discipline:

- The only mutating shrink, `window_kv_give`, runs **only inside `vram_reclaim`**, which returns 2 (does nothing)
  while `conc_serving || in_prompt_read || adm_active || share_live || cy_held_n > 0 || pipe_inflight()`
  (generate.cpp:24585-24586) — i.e. only when no read/window is in flight. This is exactly the existing CUDA
  give-way guard.
- `window_kv_take` runs in `slot_admit_fit` (generate.cpp:18476-18477), the admission path that already performs
  device-quieting work (`device_sync`/`slot_fit`, generate.cpp:18481-18492) and is preceded by `pipe_drain()`
  (generate.cpp:21800).
- `window_kv_holds` (generate.cpp:24599) is inside `vram_reclaim`, after the in-flight guard.
- `window_kv_short` is read-only and mirrors the existing `window_kv_room` (which in fact writes more — it sets
  `s_->shrink_to`, window.cpp:3572). The new read-only checks are no more exposed than the pattern they follow.

### 3. Metal-only guards / CUDA-HIP unaffected — OK (verified by build)

- Every new call site and declaration in `generate.cpp` is inside `#if defined(SAGUARO_GPU_METAL)`:
  declarations generate.cpp:2-16, `metal_give_why` 7741-7745, `metal_give_t` 23884-23888, `slot_admit_fit`
  18472-18478, `eidle_tick` 24373-24381, `vram_reclaim` 24597-24621 / 24637-24647, admission 25591-25625.
- `arena_budget.h` is included only by Metal files (no CUDA/HIP source includes it); `window.cpp` and the rest of
  `metal/` are not referenced by `engines/qfn/CMakeLists.txt` (the CUDA build).
- **Build check (compile-only, no GPU used):** configured the QFN CUDA build
  (`cmake -S engines/qfn -B scratch/build-cuda -DSAGUARO_ENABLE_CUDA=ON`, CUDA 13.1, arch sm_120) and compiled the
  target's changed source `generate.cpp` with the target's own flags (`g++ 14.2 -O3 -std=c++20 -Wall -Wextra`,
  CUDA includes): **EXIT 0, no errors, no warnings**. `nm` on the resulting object shows **no references** to
  `window_kv_short/_holds/_give/_take` — the guards fully exclude the Metal code from the CUDA build.

### 4. No session save dropped — OK

- The save is `persist_slot(j, false, {}, false, "...", true)` (generate.cpp:24609), the shared pre-existing
  mechanism (RAM conversation cache / `--session-dir`), called **before** `kv_give` gives the K/V back. The
  Metal-specific additions run only after it, so they cannot drop a save CUDA would not also drop.
- `turn_slot[j].adopt_clear()` (generate.cpp:24621, commit 2) releases only the `adopt_*` fields — the redundant
  host capture `TurnHold::adopt_cap` (generate.cpp:13414,13420) — **not** the turn-save tracking (`track`, `dir`,
  `seq`, …). The queued/landed turn saves are untouched, so this frees the ~15 KB/token capture without losing the
  conversation. The comment's claim ("the save above did without it or took it, and nothing else adopts it once the
  slot holds nothing") matches the code.

### 5. No running answer ended — OK

- `vram_park_pick` (vram_park_pick.hpp) only returns a slot with `holds && !busy && b != keep`; `busy` is
  `active || reading || partial || queued/paused/being-read/stopping` (generate.cpp:24595-24596). An actively
  decoding or reading slot is never parked, and `vram_reclaim` bails with 2 while any window/read is in flight.
  The slot asking (`keep`) is never parked.

### 6. Session carve is untouched reserved VM (0 resident) — claim verified in code

- Solo session carve: `mmap(nullptr, solo_carve, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANON, -1, 0)` on Metal
  (generate.cpp:6882-6890); batch-slot carves identical (generate.cpp:7231-7238). Anonymous mmap = reserved address
  space, demand-pageed, not a Metal buffer.
- `session_zero`'s Metal path (session.cpp:470-477) does **not** write the session's device buffers — it calls
  `window_reset` and resets the PLE counters, then returns. The decode window holds the K/V and running state in
  its own Metal buffers (`Window::Slot::kq/vq/...`, resized by `kv_resize`), not in the carve.
- So the carve stays reserved/untouched after `session_init`; the memory that actually grows is the window K/V and
  the turn-save captures (Malloc Large), which is what these commits address. The commit's framing ("the core's
  session carves were never the memory") is accurate.

## Rules checked

- [x] Correctness of the new logic (helpers, window methods, host wiring) — no bugs found.
- [x] Thread safety against decode/read threads — mutating ops guarded by `vram_reclaim`'s in-flight check / the
      drained admission path; read-only ops match the existing `window_kv_room` pattern.
- [x] Nothing runs on CUDA/HIP builds — all new code under `SAGUARO_GPU_METAL`; CUDA compile clean, no Metal symbols.
- [x] No session save dropped — `persist_slot` before `kv_give`; `adopt_clear` touches only the redundant capture.
- [x] No running answer ended — `vram_park_pick` skips busy slots; `vram_reclaim` bails while a window/read is in flight.
- [x] Session carve is untouched reserved VM (0 resident) — anonymous mmap, not written by `session_zero`, window holds K/V.
- [x] Every changed symbol exists with the right signature/includes (see Build below).
- [x] Style left alone (no style nits acted on, per the plan).

## Build, symbols and tests run (and results)

Symbol/signature check (Metal sources cannot build here — no Metal toolchain on this Linux host):

- `window_kv_short/holds/give/take` — declared generate.cpp:11-14, defined window.cpp:3785-3802; signatures match
  (`const SessionState*`, `int64_t`, `std::string&`, `uint64_t` return). `Window::kv_short/kv_holds/kv_give/kv_take`
  declared window.cpp:236-239, defined 3479-3510.
- Helpers used by the new code all exist: `kv_mem` (3527), `kv_cell_bytes` (403/3398), `proc_mem`/`ProcMem`
  (1527-1533), `mem_pressure`/`MemPressure{level,pct}` (3328-3329), `footprint_cap` (arena_budget.h:86),
  `footprint_parts` (3545), `arena_regrow` (3514), `kv_resize` (3408), `kKvFirst/kKvStep` (58), `max_cells_` (398).
- Includes: `arena_budget.h` adds `<cstdint>` for `int64_t` (used by `kv_take_cap`); `window.cpp` already includes
  `<cstdio>`, `<string>`, `<cstring>`, `<cmath>` (used by the new `snprintf`/`to_string`/`string` code).

Commands run (no GPU; all output/artifacts under `scratch/`):

1. `cmake -S engines/qfn -B scratch/build-cuda -DSAGUARO_ENABLE_CUDA=ON -DCMAKE_BUILD_TYPE=Release -DSAGUARO_BUILD_TESTS=OFF`
   — configured OK (CUDA 13.1, arch sm_120).
2. `make -C scratch/build-cuda -f CMakeFiles/strata.dir/build.make CMakeFiles/strata.dir/src/program/generate.cpp.o`
   — **EXIT 0**, `generate.cpp` (the `strata`/saguaro-qfn target's source, the only changed file the CUDA build
   compiles) compiles clean under `-Wall -Wextra`. (I compiled the changed file rather than relinking the unchanged
   dependency tree; a relink is unaffected by this Metal-only diff.)
3. `nm -C` on the object — **no** `window_kv_*` references (guards exclude the Metal code from CUDA).
4. `g++ -std=c++20 -O2 -Wall -Wextra -o scratch/arena_budget_test engines/qfn/metal/tests/arena_budget_test.cpp`
   and ran it — **all passed** (EXIT 0), including the new `kv_idle_give` (5 cases) and `kv_take_cap` (5 cases)
   checks on the M2 Max 32 GB numbers. This is the CPU-only test module for the changed `arena_budget.h`.

## Open questions / notes (non-blocking — none required a fix commit)

1. **Metal decode/read threading (for the manager to confirm on the Mac).** `eidle_tick` calls the read-only
   `window_kv_short(nullptr, 0, ...)` (generate.cpp:24379) *before* `vram_reclaim`'s in-flight guard. If any Metal
   configuration serves a decode/prompt-read window on a thread concurrent with the serve loop's idle path (e.g.
   `SAGUARO_STAGE_SERVE` stage threads), this read-only check could overlap a window's use of the window's `s_`
   slot pointer. It is read-only (a possibly stale give-way decision at worst; the mutating `vram_reclaim` stays
   guarded, and the next 2 s tick retries), and it mirrors the existing `window_kv_room` usage — but I could not
   confirm from the code alone that Metal never runs a window concurrent with the idle path. Worth a confirmation;
   not a merge blocker.
2. **Admission give-way baseline.** The admission loop measures growth against slot 0's cap
   (`window_kv_short(nullptr, grows_to, ...)`, generate.cpp:25620-25621) even when the request is admitted to a
   batch slot. This matches the existing `window_kv_room(n + max_new + 8, ...)` hook directly above it
   (generate.cpp:25596, also slot 0), and the engine-wide `foot > cap` / critical-pressure checks still fire, with
   the idle tick catching later growth — so it is a consistent approximation, not a defect. Noted for awareness.
3. The Metal-specific `generate.cpp` blocks and `window.cpp`/`arena_budget.h` could not be compiled here (no Metal
   toolchain); they were verified by reading (signatures, scopes, includes). The Mac session built and ran them
   (commit messages report served-smoke 6/6, restart-saves 6/6, long-ctx 6/6, arena_budget_test all passed).

## GPU tests left to the manager (not run here — no GPU / no Metal toolchain on this host)

- Metal runtime: `served-smoke`, `restart-saves` (`vision_smoke --saves`), `tools/qwen4/long_ctx_check.py`
  (long-ctx grow-200k / grow-ctx / restore / pair), and the M2 Max 32 GB memory measurements (vmmap / footprint /
  the idle give-way parks) referenced in the commit messages.
- CUDA: a full `strata` (saguaro-qfn) build + runtime suite, if a full relink/runtime check is wanted beyond the
  `generate.cpp` CUDA compile and symbol check done here.