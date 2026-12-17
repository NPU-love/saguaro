# mac-slotgive-review - review of the coder's review (REVIEW-RESULT.md)

Verdict: MERGE

## Verdict line

MERGE - the coder's work conforms to the plan, its report is accurate (every claim re-verified
independently, none missed), and the two Mac-session Metal commits under review contain no real
problems. No FIX-FIRST trigger: no required item is missing, no test was weakened or turned
refused, no assertion changed from "answered" to "fails".

## What I reviewed

- The brief's diff `git diff 114e782fc6..HEAD` is the coder's single commit `0fcedbb4c4`:
  `REPORT-mac-slotgive-review.md` (+188, no code). The coder changed no code - nothing hidden
  behind the report.
- The plan's binding review target is `git diff v1.3.10..HEAD` (= `d252157ace..HEAD`): the two
  Mac-session commits `71a5ac6e76` (an idle conversation's K/V gives way) and `114e782fc6` (a
  parked slot gives back its last turn save's capture), +4 files, +176/-0, plus the report. I
  re-reviewed all of it line by line myself, rather than taking the report's word.
- No PLAN-UPDATE or RCA file is named by the plan; none is present in the worktree. No `ref/`
  directory (the report's note is accurate).

## Findings by severity

### Blocking (FIX-FIRST): none

### Non-blocking observations (none require a code change)

1. Two of the report's line references are off by one (cosmetic): the four C entry points start
   at `engines/qfn/metal/src/engine/window.cpp:3784` (report says 3785-3802), and
   `session_zero`'s Metal block is `engines/qfn/src/core/session.cpp:471-478` (report says
   470-477). Every other reference checked is exact.
2. The report's open question 1 (could `eidle_tick`'s read-only `window_kv_short`
   generate.cpp:24379 overlap a window use on another thread?) - I traced it to an answer: on a
   Metal configuration it cannot. `eidle_tick` runs only on the serve-loop thread (its two call
   sites, generate.cpp:24762 and 24792); the stage threads that could serve windows concurrently
   exist only with a layer split (`stages` is populated only under `multi_gpu`,
   generate.cpp:5829-5830, and a Mac is one device); the only other thread that can touch the
   window is the admission bells thread, which is confined to `adm_run` (generate.cpp:23691-23737:
   started inside `adm_run`, joined by its destructor before `adm_run` returns) and `adm_run`
   itself runs on the serve-loop thread, so `eidle_tick` never runs while it lives; and
   `Verifier::run` on Metal ignores the pool and runs the window synchronously
   (engines/qfn/src/core/verify.cpp:3663-3673). The mutating `kv_give` stays behind
   `vram_reclaim`'s in-flight guard (generate.cpp:24585-24586) regardless. The manager's Mac
   experience remains the final word, but the code supports "no overlap".
3. The report's open question 2 (the admission give-way measures growth against slot 0's cap,
   generate.cpp:25620-25621, even when the request goes to a batch slot) is a consistent
   approximation, not a defect: the pre-existing `window_kv_room` hook directly above it
   (generate.cpp:25596; window.cpp:3770 "(a solo request: slot 0)") is slot 0's too, the
   engine-wide `foot > footprint_cap` / critical-pressure checks still fire, and the 2 s idle tick
   catches later growth. Left as the coder left it: noted for awareness.
4. Pre-existing, not introduced by this diff, noted only because the plan says "never drop
   saves": `vram_reclaim` saves only `if (sj.cached)` (generate.cpp:24609, the shared
   pre-existing line) and then zeroes the session unconditionally - the new Metal branch
   (generate.cpp:24610-24621) behaves exactly like the CUDA branch beside it, so it cannot drop a
   save CUDA would not also drop. In practice an idle, non-busy slot holds a saved conversation
   (the Mac served check in `114e782fc6`'s message: park 2 s after an answer, next turn resumes
   from disk and recalls).

## The brief's checks, each with file:line

1. **Correctness bugs** - none found.
   - `kv_idle_give` (engines/qfn/metal/src/engine/arena_budget.h:198): `level >= 2 || footprint
     + grow > footprint_cap(m)`; warn (1) alone left to the streamed arena. Doubles, no overflow.
     All 5 new test cases hand-traced against `footprint_cap(m2)` = 26.8 GB
     (arena_budget_test.cpp:152,159-164) - all correct.
   - `kv_take_cap` (arena_budget.h:205): keeps `cap` when `cap <= first` or within two steps of
     `want`, else `min(max_cells, max(first, round_up(want)))` - never trims below `first`
     (32768) nor below what the incoming conversation needs. All 5 cases hand-traced and run
     (arena_budget_test.cpp:165-170).
   - `Window::kv_short` (window.cpp:3479): `to >= s_->cap` always, so `grow >= 0`; the reason is
     `snprintf`'d into a fixed 160-byte buffer (truncation-safe) then appended as a `std::string`.
   - `Window::kv_give` (window.cpp:3495): `used = 0` before `kv_resize` (window.cpp:3408: `keep =
     min(used, min(old, cap))` = 0) so the resized-to-32768 K/V is uninitialised - safe because
     the host saves first (generate.cpp:24609), `session_zero` follows (generate.cpp:24616), and a
     resume re-copies the K/V from cell 0.
   - `Window::kv_take` (window.cpp:3504): no-op unless `to < cap`; keeps the cells below `to`;
     clears `shrink_to`; acts on the `Use`-selected slot only.
   - `vram_reclaim` Metal branch (generate.cpp:24610-24621): order `persist_slot` (save) ->
     `window_kv_give` -> `session_zero` -> `turn_slot[j].adopt_clear()`. `session_zero`'s Metal
     path (session.cpp:471-478) calls `Window::reset` (window.cpp:1822-1845), which zeroes only
     the running state (gst/ghist/pleHist/tail/dead) - disjoint from the K/V buffers `kv_give`
     resizes. `adopt_clear` (generate.cpp:13420) releases only the redundant `TurnHold::adopt_cap`
     capture (generate.cpp:13414): the park consumes it (generate.cpp:13808-13819), a background
     writer holds its own `shared_ptr` reference, and nothing adopts it once the slot holds
     nothing.
   - The admission give-way loop (generate.cpp:25613-25623) terminates: each `vram_reclaim(0,-1)`
     returning 0 parks exactly one slot (BIDLE) and removes it from candidacy (`kv_holds` false
     after `kv_give`), a return of 1 (nothing left) or 2 (in flight) ends it; `admit_give` is set
     from `starts_prompt` (vram_park_pick.hpp:51-57) around the loop and reset to `Never` after.
   - `metal_give_why` is always set before a Metal park: on Metal the only `vram_reclaim` callers
     are the two new sites (generate.cpp:24379, 25621), both after a `window_kv_short` that fills
     it; the CUDA budget callers (generate.cpp:17819, 17840) live in `solo_vram_fit`, installed
     only with `eslots_on` (generate.cpp:17018-17021), which requires `slot_cells >= 0` - never on
     Metal (the window holds the K/V; `slot_cells` stays -1).
2. **Behaviour with the feature OFF unchanged (byte-identical paths)** - proven, not argued.
   - Every new call site and declaration is under `#if defined(SAGUARO_GPU_METAL)`: declarations
     generate.cpp:9-15, `metal_give_why` 7741-7745, `slot_admit_fit` 18472-18478, `metal_give_t`
     23884-23886, `eidle_tick` 24373-24381, `vram_reclaim` 24597-24600 / 24610-24621 /
     24637-24647, admission 25591-25625. The `#else` branches keep the original CUDA lines
     verbatim (e.g. generate.cpp:24599-24600, 24623-24635).
   - I preprocessed `generate.cpp` at v1.3.10 and at HEAD with the CUDA target's own flags and
     diffed: the outputs are byte-identical except 17 `guard_device_wait` diagnostic strings whose
     only difference is the `__LINE__` number (deltas 7/12/73 - exactly this diff's insertions;
     the `__FILE__` string differs only because the v1.3.10 copy sits in scratch/). No code path
     for a non-Metal build changes. HIP is excluded by the same guards (`SAGUARO_GPU_METAL`
     undefined there); the plan names only the CUDA target to build.
   - CUDA build: `arena_budget.h` is included only by Metal sources (window.cpp:18, stream.cpp)
     and `window.cpp`/`arena_budget.h` are referenced by no CMake target (the CUDA globs are under
     engines/qfn/src only, engines/qfn/CMakeLists.txt:3083-3145; metal/ has its own
     engines/qfn/metal/CMakeLists.txt). `generate.cpp` is the only changed file the CUDA build
     compiles - the `strata` target's single object (scratch/build-cuda/CMakeFiles/strata.dir/
     build.make).
3. **Locks, threads, stdout interleaving** - no new locks are taken or nested anywhere in the
   diff; the new code adds no mutex. Thread safety per finding 2 above and the report's section 2
   (which I re-verified): the mutating `window_kv_give` runs only inside `vram_reclaim`, which
   returns 2 while `conc_serving || in_prompt_read || adm_active || share_live || cy_held_n > 0
   || pipe_inflight()` (generate.cpp:24585-24586); `window_kv_take` runs in the admission path
   behind `pipe_drain()` (generate.cpp:21799) and the fit's own `device_sync` (generate.cpp:
   18481-18484); `window_kv_holds` (generate.cpp:24599) is inside `vram_reclaim` after that
   guard; `window_kv_short` is read-only and mirrors the existing `window_kv_room` (window.cpp:
   3567-3572, which writes more - it sets `s_->shrink_to`). No running answer can end:
   `vram_park_pick` (engines/qfn/include/strata/program/vram_park_pick.hpp:37-46) picks only
   `holds && !busy && b != keep`, `busy` covering active/reading/partial/queued/paused/being-read/
   stopping (generate.cpp:24595-24596). stdout: the only new output lines go to stderr as single
   `fprintf` calls (generate.cpp:24638-24641); the `BIDLE %d` stdout line and its `fflush`
   (generate.cpp:24647-24648) are the shared pre-existing ones, so the server's parsing is
   unchanged. No interleaving hazard added.
4. **Generated file** - `serve/qfn_engine.py` is not in the diff (the diff touches only the four
   code files and the report); no generated file changed, so the source+generator rule is not
   engaged. No build-system file changed either; no new files were added to any target.
5. **Tests that really exercise the change** - `engines/qfn/metal/tests/arena_budget_test.cpp`
   (+14, purely additive - no existing check touched or weakened) calls the two new helpers
   directly on the M2 Max 32 GB numbers; I rebuilt and ran it: 70/70 checks pass, EXIT 0, clean
   `-Wall -Wextra` compile. The window.cpp/generate.cpp wiring is Metal-only code that cannot
   build on this host (the plan says so); it was exercised on the Mac by the runs cited in the
   commits' messages (served-smoke 6/6, restart-saves 6/6, long-ctx 6/6) - those are GPU tests,
   listed below for the manager.
6. **No paths outside the repo, no secrets** - the full diff scanned: no absolute paths, no URLs,
   no credentials, no keys. The report and the code reference only in-repo paths.

## Plan conformance (binding)

Every numbered item the PLAN requires, and every REPORT requirement:

1. **Item 1 - review the diff (v1.3.10..HEAD) line by line: correctness, thread safety against
   the decode/read threads, Metal-only guards, no session save dropped, no running answer ended,
   the session-carve claim** - DONE (commit `0fcedbb4c4`, the report's findings 1-6). I
   re-verified every claim independently: all correct. The session-carve claim checks out in
   code: the solo carve is an anonymous `mmap(..., MAP_PRIVATE|MAP_ANON, -1, 0)` under Metal
   (generate.cpp:6882-6890), the batch-slot carves identically (generate.cpp:7231-7238) -
   reserved, demand-paged address space, not Metal buffers; `session_zero`'s Metal path does not
   write them (session.cpp:471-478); the window holds the K/V and running state in its own
   buffers (window.cpp:3408-3453).
2. **Item 2 - build: every changed symbol exists with the right signature and includes; the
   CUDA/HIP build is unaffected (build the CUDA QFN target)** - DONE (commit `0fcedbb4c4`, the
   report's sections "Build, symbols and tests" and finding 3), with one documented scope note I
   completed myself: the coder configured the CUDA QFN build and compiled the target's only
   changed source with the target's own flags plus an `nm` symbol check, and said so plainly
   ("I compiled the changed file rather than relinking the unchanged dependency tree"). I
   reproduced all of it (compile EXIT 0, zero warnings; zero `window_kv_*`/`metal_engine`
   references in the object) and then ran the literal full target build: `make -C
   scratch/build-cuda strata -j40` - EXIT 0, `saguaro-qfn` linked, the only warnings pre-existing
   nvcc #177-D notes in unmodified `.cu` kernels. Every symbol/signature/include claim in the
   report verified (declarations generate.cpp:9-15 match window.cpp:3784-3802; the helpers
   `kv_mem`/`kv_cell_bytes`/`proc_mem`/`mem_pressure`/`footprint_cap`/`footprint_parts`/
   `arena_regrow`/`kv_resize`/`kKvFirst`/`kKvStep`/`max_cells_` all exist where cited; `<cstdint>`
   added for `int64_t`, window.cpp's `<cstdio>`/`<string>`/`<cstring>`/`<cmath>` present).
   Nothing was silently deferred; the verification record is complete.
3. **Item 3 - fix real problems in "mac-slotgive-review fix:" commits; leave style alone** -
   DONE (commit `0fcedbb4c4`): there are no real problems (I found none independently), so no fix
   commits were needed - the plan's conditional is satisfied - and style was left alone (the diff
   contains no style-only changes).
4. **REPORT requirement - verdict (MERGE / MERGE-WITH-NITS / REWORK), findings with file:line,
   "Rules checked"** - DONE (commit `0fcedbb4c4`): the report opens with "## Verdict: MERGE", its
   findings carry file:line (all verified, two off by one - observation 1 above), and it has a
   "Rules checked" section. Its GPU-test list for the manager is present and correct.

No item is missing; nothing was deferred by the coder. The coder's three open questions are
legitimate notes, two of which I resolved above (observation 2) and one of which is a documented
approximation (observation 3).

## Rules checked

Rules checked: none touched

(The diff changes no SPEC-governed behaviour: the Metal give-way reuses the existing give-way
machinery - `vram_reclaim`'s order, `vram_park_pick`'s recency split and busy guards - verbatim
from q1-rc3-fixes/paul-kv-180k-2, whose in-code comments cite SPEC MEM-7/D-002/CTX-1; that SPEC
document (plans/arch-next/SPEC-saguaro.md) is not in this branch, and no rule's text or ordering
is altered by these commits. tools/review_lint.py is likewise not present in this worktree.)

## GPU tests left to the manager (I ran none - no GPU, no Metal toolchain here)

- Metal runtime on the Mac (all cited as passed in the two commits' messages; re-run at the
  manager's discretion): `served-smoke`, `restart-saves` (`vision_smoke --saves`),
  `tools/qwen4/long_ctx_check.py` (grow-200k / grow-ctx / restore x2 / pair), and the M2 Max
  32 GB memory measurements (vmmap / footprint / the idle give-way parks, the
  SAGUARO_METAL_KEEP_FREE_GB=16 served check).
- CUDA: the `saguaro-qfn` runtime suite. The build is now verified on this host (full target
  EXIT 0; the binary is at scratch/build-cuda/saguaro-qfn - I did not run it).

## What I ran (no GPU; outputs under scratch/)

1. `g++ -std=c++20 -O2 -Wall -Wextra -o scratch/review_arena_budget_test
   engines/qfn/metal/tests/arena_budget_test.cpp` + run - 70/70 ok, EXIT 0.
2. `/usr/bin/c++` (14.2.0) compile of `engines/qfn/src/program/generate.cpp` with the CUDA
   target's own defines/flags/includes (`-O3 -DNDEBUG -std=c++20 -Wall -Wextra`, CUDA 13.1
   includes) - EXIT 0, no warnings; `nm -C` on the object: zero `window_kv_*` / `metal_engine`
   references.
3. `make -C scratch/build-cuda strata -j40` - the full CUDA QFN target - EXIT 0, `saguaro-qfn`
   linked (plan item 2's literal build, completed here).
4. `c++ -E -P` of `generate.cpp` at v1.3.10 (`git show` into scratch/) and at HEAD with the
   target's flags, `cmp`/`diff` - byte-identical except 17 `__LINE__` diagnostic numbers (finding
   2 above).
5. Read-only git/cmake/grep analysis of the diff, the CMake globs, `vram_park_pick.hpp`,
   `session.cpp`, `verify.cpp`, and the call sites named above.