# REPORT-prefill-pipe-explore - issue #27's follow-up: a wrong b/a must not lock in on repeated same-size prompts

Base b2f9803186 (branch saguaro/q1-prefill-pipe-explore, on top of saguaro/q1-prefill-pipe-stale). Plan:
PLAN-prefill-pipe-explore.md. The base fix is REPORT-prefill-pipe-stale.md (commit 1de4f0e609); its "open gap" -
the section this plan builds on - is the part of that report's root cause that says a stale r plans (near-)uniform
chunks, so `pipe_auto::fit`'s 1.25x size-spread gate refuses to fit and the base fix's new 2x replace-at-once rule
never gets a first fit to fire on, until externally varied reads (the reporter's per-request `strata_tune.prefill_pipe`
A/B traffic) re-fitted it.

Commits: 153ebe271c (the fix + its tests), e4843fb966 (the CHANGELOG bullet), this report. No GPU touched; the
plan_chunk hunk is verified by a stub mirror, not a real build (no nvcc on this host - see "Left to the manager").

## 1. The gap (from the base, restated)

The base fix keys the saved `--prefill-pipe auto` row by the setup and replaces it at once when the run's first fit
is more than 2x off it (`pipe_auto.hpp` kAdopt, `Estimator::add`'s `from_saved_` branch). But a fit only forms once
a stage's ring spans `kMinSpread` = 1.25x between its chunk sizes' 20th and 80th percentiles (`pipe_auto.hpp`
`fit`). While the saved value is unchecked - or a fresh run has no fit yet - a workload of same-size prompts plans
every read in the same chunks, the spread never forms, the first fit never arrives, and the 2x rule never fires. The
base report's box read a 12K prompt in 1024-token chunks under a saved 92 for 14-59 reads until varied A/B traffic
broke the lock-in. This plan closes that gap: while the value is unchecked, plan about one read in five at a chunk
size >= 1.25x away from the plan's, so the fit forms within a few reads; stop as soon as the value is checked.

## 2. The fix (commit 153ebe271c; smallest change in pipe_auto.hpp / prefill.cpp, as the plan asks)

- `pipe_auto.hpp` - `Estimator::explore(planned_chunks)` (new): returns true for about every `kExploreEvery` = 5th
  eligible read while the value in force is not this run's own checked fit. The gate is
  `if (settled_ && !from_saved_) return false;` - so a saved value explores until `from_saved_` clears (the base
  fix's check in `add`), and a fresh run (`!settled_`) explores until it settles; once checked/settled, never again.
  Eligibility is `planned_chunks >= kExploreMinChunks` = 4: a prompt the plan in force cuts in 4 or more chunks only
  (the plan's "prompts >= 4 chunks only"). The counter `explore_n_` counts eligible reads, so the cadence is one
  eligible read in five.
- `pipe_auto.hpp` - `explore_chunk(c, cap)` (new, free): the exploring read's chunk size for a read the plan cuts in
  `c`-token chunks. At least `kMinSpread` away from `c`, **downward** where there is room - half of `c` on the 256
  grid, clamped to >= 512 (the least chunk a stage records, `prefill.cpp` `pa_sample`'s `T < 512` skip) - because
  smaller chunks give the exploring read *more* of them than a planned read, enough of the ring's sizes for the fit's
  20th/80th-percentile spread gate. Upward the exploring read would carry fewer chunks than a fifth of the ring and
  the gate could never pass, so downward is the only direction that forms a fit at a 1-in-5 cadence. With no room
  down (`c < 640`, where 512 would be less than 1.25x away) it doubles, at most `cap`.
- `prefill.cpp` - `Prefill::plan_chunk`: after `pipeline_chunk` picks the plan's chunk `c`, under `pa.mu` (the
  estimator is not thread-safe; the caller locks) it asks `pa.est.explore((n + c - 1) / c)` and, when true, sets
  `c = pipe_auto::explore_chunk(c, impl_->T)`. Gated on `c > 0 && g_pipe_req < 0.0 && pipe_auto_on()`: a per-request
  `strata_tune.prefill_pipe` value (`g_pipe_req >= 0`) is the caller's own and is never explored; only the auto path
  explores. Everything else in `plan_chunk` is unchanged, so a settled/checked run plans exactly as before.
- The header's top comment and the `Estimator`'s constant block carry the rationale; the CHANGELOG bullet is extended
  (commit e4843fb966). No docs file beyond the CHANGELOG (the plan names only the CHANGELOG).

Behaviour note: this changes the chunk size - and so the output bits, as a chunk size always has - of about one read
in five *while the value is unchecked* (a fresh run's measuring phase, or a saved value before its first fit). Once
the value is checked the plan is byte-for-byte what it was. A run that never had a saved value and sees only
same-size prompts now measures its b/a instead of planning by its seed forever.

## 3. Files changed

- `engines/qfn/include/strata/prefill/pipe_auto.hpp` - `explore()`, `explore_chunk()`, `kExploreEvery`,
  `kExploreMinChunks`, `explore_n_`, header comment.
- `engines/qfn/src/prefill/prefill.cpp` - the `plan_chunk` hook (one hunk).
- `engines/qfn/src/prefill/pipe_auto_test.cpp` - three new test blocks (below).
- `CHANGELOG.md` - the issue #27 bullet extended.
- `scratch/` (not committed, gitignored): `pipe_auto_test` + `.log`, `n2_syntax_check` + `.log`, `build.log`,
  `report-stale.md` (a copy of the base report read from git history for the gap).

## 4. Tests run and results (CPU only; no GPU, no engine binary, no CUDA/HIP binary, no nvidia-smi)

The plan names one test module - `pipe_auto_test` (engines/qfn/CMakeLists.txt:3015-3019: header-only, `include/` +
cxx_std_17, no GPU). This host has no nvcc, so the full engine build / ctest is not possible here; the module was
built standalone exactly as its CMake target does and run against the tree (log `scratch/pipe_auto_test.log`):

    g++ -std=c++17 -O1 -Wall -Wextra -I engines/qfn/include \
        engines/qfn/src/prefill/pipe_auto_test.cpp -o scratch/pipe_auto_test
    ./scratch/pipe_auto_test        # rc=0, "pipe_auto_test: OK"

- New tests (`pipe_auto_test.cpp:281-355`):
  - **The plan's case.** Repeated same-size 12K reads under a planted 92 against a true-b/a-900 rig (2 stages,
    b 150 ms, a 1/6 ms a token): the estimator plans by `chunk_for_ratio` on the value in force, asks `explore()`,
    and feeds the chunks it would have read - exactly `plan_chunk`'s per-read loop. Result: **replaced at once by the
    first fit after 2 reads (1 of them exploring), in force 900** - so the plan's "within N reads" is **N = 2**, and
    `saved` is 92, `from_saved()` cleared, `r0` within 15 % of 900. The saved 92 plans 1024-token chunks (the issue
    #27 shape); the exploring read goes down to 512, the ring spans 1.25x, the fit forms and replaces at once.
  - **No exploring after a check.** After the replace, `est.explore(12)` and `est.explore(1000)` both return false.
  - **A fresh run** (no saved value) on same-size 24K reads settles within a few reads too (the exploring read gives
    it its spread), fits b/a within 15 % of 900, and stops exploring at settling (`!est.explore(12)`).
  - **`explore_chunk` pinned:** 1024->512, 1536->768, 2048->1024, 6144->3072, 768->512 (half on the 256 grid,
    clamped to >= 512); 512 is >= `kMinSpread` away from 1024/768/640; with no room down (512 < 640) it doubles
    (512->1024, and 512->768 when the buffers' chunk is 768).
- The pre-existing estimator / chunk-rule / saved-row tests pass unchanged (the diff adds, it does not alter the
  settled path): "saved 1536 -> 593 after 8 reads", the four rig fits, the issue #4 sweep, the row round-trips.
- serve-tests / tools-tests were not run: the plan names no module of theirs, and the diff touches none of their
  subjects (no serve/, no Python, no setup writers). `tools/test_repo_tidy.py` is named by no plan and is discussed
  under "open questions", not run.

The `plan_chunk` hunk in `prefill.cpp` is **not** compiled here (no nvcc). It was verified by a stub mirror - the
same types and calls, the `plan_chunk` body copied verbatim - built and run under `-Wall -Wextra`
(`scratch/n2_syntax_check`, clean): with auto on and a saved 92 in force, planning 12K reads five times explores 1
and plans 4 (the exploring read at 512, the planned at 1024), i.e. the 1-in-5 cadence and the hook's wiring behave.

## 5. Left to the manager (GPU)

1. The end-to-end card check (the base report's owed item, now with the exploring read in the path): plant a stale
   row (b/a ~92, any format that loads) in `prefill-pipe.txt` beside the expert profile, start a layer split with
   `--prefill-pipe auto`, and issue **repeated same-size prompt reads** (e.g. a 12K prompt several times in a row -
   the workload that locked in). Expected: the start line shows the saved row, the plan line prints it as "saved: not
   yet checked by this run"; about one read in five plans a different (downward) chunk size; within a few reads the
   first fit logs "replaced the saved b/a 92 at once: more than 2x off this run's first fit"; and the next same-size
   read plans the corrected (larger) chunks at the box's measured speed. This is the card version of the unit test's
   planted-92 case and it is the one thing this change must be seen to do on a real split.
2. A full CUDA engine build on a card host (no nvcc here) and `ctest -R pipe_auto_test`, to compile `prefill.cpp` /
   `generate.cpp` as part of the engine (the standalone build above covers the header's logic only; the `plan_chunk`
   hunk is stub-mirror-verified, not build-verified).

## 6. Open questions

1. **Report tracking vs the plan's "untracked".** The plan's last line says "REPORT-prefill-pipe-explore.md
   untracked"; the run instruction says to commit it. Committed per the run instruction, force-added past the shared
   `info/exclude` (line 1671 names this file), the house way for these reports - the same conflict the base report hit
   and resolved the same way. Note `tools/test_repo_tidy.py`'s TASK regex flags any *tracked* `REPORT-*.md`, and
   `FIX-REPORT.md` is already tracked in this tree (commit b2f9803186 disclosed it as matching the regex, committed
   by run-instruction order, to be dropped at the merge). The base report was later untracked by review
   (`git rm --cached`, 03893b2ed3) on that test's account. Disposition left to the manager: this report (and
   FIX-REPORT.md) match the regex and should be dropped from the tree at the merge per house pattern.
2. **The `c < 640` edge.** When the plan in force is already below 640-token chunks, `explore_chunk` doubles (goes
   up), and an upward exploring read carries fewer chunks than a fifth of the ring, so the fit's spread gate may not
   pass and the lock-in could persist for a value pinned at the 512 floor. The issue #27 case (a stale 92 planning
   1024) is >= 640 and explores down, which works; a stale value small enough to plan sub-640 chunks is less common
   and is not covered by a test. Worth a card look if a box ever shows it.
3. **The cadence counts eligible reads.** "One read in five" is one *eligible* (>= 4-chunk) read in five; on a
   workload where most reads are short the cadence stretches. Intended (short reads are not worth exploring and
   give too few chunks to matter), but noted.
4. **Exploring is tied to the checked state, not to spread.** `explore()` stops only when the value is checked /
   settled; it does not stand down early once the ring already spans 1.25x from naturally varied reads. Harmless
   (a varied workload forms its fit and checks the value anyway) but it means a mixed workload still explores its
   1-in-5 until the first fit.