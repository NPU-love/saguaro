# REPORT-p2-planner-report - the run's report (PLAN-p2-planner-report.md)

Run: branch `saguaro/q1-p2-planner-report` off `1ac682b9f6`, 2026-12-16. Unattended, one agent, no
sub-agents. **No GPU**: no CUDA/HIP binary built or run, no engine, no nvidia-smi; the planner is pure
arithmetic, every test a CPU-only byte-count check (the plan's words: "No GPU.").

The deliverable the plan names - per config **fits / over-allocated (flagged) / cannot run**
(ref/DECISIONS-ken-p3.md's CHANGE), the numbers per pool, and the planner's figure vs the engine's own load
line - is **REPORT-p2-planner-production.md** (commit `9ef95b3b18`); this file is the run's record, in the
REPORT-p2-planner.md precedent.

## 1. What the plan asked for, and what landed

| Ask | Landed |
|---|---|
| Run `--plan` on the live production configs as they are NOW (mangonel 4x T4 / mortar 9070 XT / Paul P40 / the Mac M2 Max) | The four fixtures in `tests/fixtures/mem_planner/` now carry the live figures, each cited in its header; mangonel's live config copied read-only to `tests/fixtures/mem_planner/mangonel-config.json` ("the manager placed mangonel's"); the other three described from the plan's numbers |
| Fits / over-allocated (flagged) / cannot run per config | mangonel/mortar/Paul **fit**; the Mac **over-allocated (flagged)** (2.22 GiB past the 26.84 GB footprint cap; weights + minimum working set 4.31 GiB fit inside it, so loaded/warned/flagged, not refused); none cannot-run (REPORT-p2-planner-production.md section 4) |
| The numbers per pool | Every pool in bytes and GiB per config, pinned by the table test (same section) |
| The planner's figure vs the engine's load line where known (Paul: 17.02 vs 14.82 GiB) | The planner's figure is now **17.02 GiB exactly** - 3 x 524288 x 11616, the engine's reservation shape; the Mac's note reproduced to the digit (24.60 GB / 26.84 GB - the note is window.cpp:1907-1910's load line); Paul's 2.20 GiB residual recorded as reserved-vs-backed (kv_ctx_guarantee.hpp:30-31, 49-50) with the verbatim-line ask (sections 5, 7) |
| Fix the planner where it disagrees with the engine, with a test | Done - the K/V pool now counts the engine's load-time reservation: `(G + kv_slot_slack)` slots x `(max_context + kv_cell_slack)` cells x bytes/token (the engine carves the main session beside the batch slots - generate.cpp:6977, window.cpp:1892 - and rounds the context to MAXC_ - window.cpp:762); both keys default 0, the CTX-3 guarantee count, so every pre-existing verdict stands; the test pins Paul's shape to 17.02 GiB, the Metal rounding to 524416 cells, and the fixtures' reservation shapes (section 2 below) |

## 2. The fix and its evidence

The old pool counted `G x context x bytes` (Paul: 10.31 GiB). The engine reserves the whole-context K/V for
every session slot it carves at load - the Mac's own note is the load line's output: "3 x 524416 cells =
24.6 GB ... footprint cap 26.8 GB" - and the plan's Paul figure decomposes into the same shape: 17.02 GiB =
(G + 1) slots x context x (10 QSA layers + the MTP drafter's layer) x 1056 B. The fix (`src/mem/planner.hpp`:
`kv_slot_slack`/`kv_cell_slack`, the formula, `kv_slots`/`kv_cells` in the result/table/JSON) moved the
planner onto the engine's side of that gap; the remaining Paul residual (17.02 reservation vs 14.82 backed at
load) is the reserved-vs-backed distinction the guarantee header names, recorded with an ask, not a bug.

## 3. Commits

| Commit | What |
|---|---|
| `6a54e4d650` | the fix + unit checks + parser keys (192 checks OK) |
| `76989e423e` | the four live fixtures + the read-only mangonel config copy + the table test's pins (197 checks OK) |
| `9ef95b3b18` | REPORT-p2-planner-production.md (force-added past the shared info/exclude's REPORT-*.md, the house way) |
| this commit | this report |

## 4. Verification

- Baseline before the fix: `mem_planner_test` 183 checks OK; `mem-plan` 0/0/0/1 (saved `scratch/baseline-*.plan.txt`).
- After: `mem_planner_test` **197 checks OK** direct + `ctest -R mem_planner_test` 1/1; `mem-plan` on the four
  live fixtures 0/0/0/1 (saved `scratch/production-*.plan.txt`); `g++ -std=c++20 -Wall -Wextra -Werror
  -Isrc -fsyntax-only` over the header (through a TU), the CLI and the test: clean.
- Build: `cmake -B scratch/build-p2prod -G Ninja -DMAYA_BUILD_TESTS=ON -DMAYA_NATIVE_EXPERTS=OFF` rc 0;
  `ninja mem_plan mem_planner_test` rc 0. No other test module run (the plan names none).
- The engine side was read for citations only (window.cpp, generate.cpp, kv_ctx_guarantee.hpp);
  `serve/qfn_engine.py` and its generators untouched.

## 5. Owed to the manager

The six GPU items (REPORT-p2-planner-production.md section 7): the live configs through `mem-plan` per host
(mangonel's config now in-tree), P2 item 2's overhead measurement, P3's load-time use + the flag, R26's G3,
Paul's engine load line verbatim (to close the 2.20 GiB residual), and the Mac's/mortar's/Paul's live configs
confirmed in their JSONs. The ten assumptions/open questions are recorded in the production report's section 8
(Paul's 700 MiB reserve default, the 31 GiB reading, the drafter set, the CUDA cell slack 0, the Mac's
15636 B/cell band, and the rest).

(End of REPORT-p2-planner-report.md)