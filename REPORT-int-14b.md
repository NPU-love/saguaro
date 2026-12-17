# REPORT-int-14b — 1.4 integration 2: P1 leftovers + the P2 branches onto int-14a

Branch `saguaro/q1-int-14b`, base `2b1823be41` (int-14a tip before `ec13d46d15`). Every step of
`PLAN-int-14b.md` is committed; the working tree is clean. CPU-only throughout — no GPU, no engine build,
no `nvidia-smi`. This file is force-added past the shared `info/exclude` that names `REPORT-*.md`
(line 1533), the house way.

## Summary

- **Merged: 10 branches** (one `--no-ff` merge each), in the plan's order. **Skipped: none.**
- **3 integration-fix commits** for what the merges broke on the CPU side; **no test was weakened.**
- **Step 3 (Q3)** done: the planner moved to `runtime/mem` as `saguaro::mem`, out of the test-only guard.
- **Final int-14a re-merge:** `Already up to date` — its tip `ec13d46d15` was already an ancestor (the
  early merge `3dfda1e77c` brought it in), so the end-of-plan re-merge is a no-op.
- **Final tree:** cmake configure rc 0, full CPU build rc 0, ctest **87/87**, serve **2065 OK**,
  tools **3135** with only the 7 pre-existing/environmental entries (below), `mem-plan` reproduces the
  planner report's verdicts **0/0/0/1**.

## Merged per branch (order, merge commit, review, conflicts, fix)

| # | branch | merge | review | conflicts → resolution | integration fix |
|---|--------|-------|--------|------------------------|-----------------|
| 1 | `q1-p1-one-cmake` | `465a52d875` | MERGE-WITH-NITS (`c737de9c94`, Q4) | `CMakeLists.txt`: ExternalProject blocks vs `add_subdirectory` → took the branch side (shared cache; `SAGUARO_TU_STAMPS` forwarding subsumed; dead ninja block kept, pinned by `tools/test_qfn_cmake.py`). `engines/qfn/CMakeLists.txt` (2 hunks): HEAD's BLD-1 `mmq_tab`/`mmq_tab_kq` generators vs the branch's `${CMAKE_CURRENT_BINARY_DIR}` output → kept **both** intents. `windows.yml`: HEAD's clang-cl step + two-configure-group (D-021) vs a comment-only update → kept HEAD's structure, comment updated to the sub-build reality. | `f52c09b905` — `read_beat_test`/`read_layers_test` never carried the `include` path `read_beat.hpp`'s new `#include` needs (pre-existing on int-14a from p1-stdout-swap `28a892aef8`; the swap verified `exit_save_test`/`stdout_swap_test`, which do carry `PRIVATE include`, not these two); exposed by this run's first full CPU build. House pattern, both build + pass. |
| 2 | `q1-int-14a` (early re-merge) | `3dfda1e77c` | — | none (six `serve/test_*` files untouched by every branch this plan merges) | — (brings `ec13d46d15`, the eight `std::printf` source-pin fixes) |
| 3 | `q1-p2a-settings-toml` | `a7b0c23511` | MERGE-WITH-NITS | none (8 files added) | `fc4cd5e426` — `config/env_reads_allow.txt` was generated at the branch base (`d252157ace`, 1.3.10), before int-14a's history; `check_env_ban.py --write` adds exactly the 5 pairs the lint itself found (2257→2262, none removed, no stale pair). |
| 4 | `q1-p2-tuning-gen` | `baaecbac5c` | MERGE-WITH-NITS | none (4 files added) | — |
| 5 | `q1-p2-ledger-lib` | `cdedff87db` | MERGE-WITH-NITS (re-review; F1/F2 fixed) | `CMakeLists.txt` auto-merged (runtime/mem Ledger + `mem_ledger_test` + Metal wiring) | — |
| 6 | `q1-p2-overheads` | `a40a76662b` | MERGE-WITH-NITS | `CMakeLists.txt` auto-merged (`load_overheads.hpp` + `mem_overheads_test`) | — |
| 7 | `q1-p2-planner` | `0be75a9ac5` | MERGE-WITH-NITS | `CMakeLists.txt`: both sides add at one anchor after `prefill_failure_test` — HEAD's `gpu::fake` block (p1-gpu-fake) vs the branch's `mem::Planner` block → kept **both**. | — |
| 8 | `q1-p2-reconcile` | `9741a3dda5` | MERGE-WITH-NITS | `CMakeLists.txt`: both add after `mem_ledger_test` — HEAD's overloads block vs the branch's reconcile block → kept **both**. `REVIEW-RESULT.md` modify/delete → deleted (house convention). | — |
| 9 | `q1-p2-route-allocs` | `9d223782dc` | MERGE-WITH-NITS (review pass 2; F1–F8 fixed) | `engines/qfn/CMakeLists.txt`: both add after `project()` — HEAD's `SAGUARO_QFN_IN_PARENT` cache block (one-cmake) vs the branch's `runtime/mem/include` `include_directories` (for `mem_route.hpp`) → kept **both**; the branch's F1 `strata_mmq_w4a4` include hunk auto-merged. `generate.cpp`, `mmq_nvfp4_w4a4.cu`, `ledger.hpp` auto-merged clean (disjoint hunks: stdout-swap vs mem_route). `FIX-REPORT.md` + `REVIEW-RESULT.md` modify/delete → deleted (house convention). | `c4eaed0521` — the two `gpu_fake_expert_cache_*` tests (top-level targets compiling `expert_cache.cpp`/`vmm.cpp`, which now include `mem_route.hpp` → the Ledger headers) did not inherit the branch's `engines/qfn/`-scoped include path; added `runtime/mem/include` to both. The only CPU build break the merge introduced. |
| 10 | `q1-p2-metrics-owner` | `6d9f732b23` | MERGE-WITH-NITS | `REVIEW-RESULT.md` modify/delete → deleted (house convention). `serve/server.py` (+28) auto-merged. | — |

The three conditional branches (`q1-p2-reconcile`, `q1-p2-route-allocs`, `q1-p2-metrics-owner`) were all
**reviewed and merged** — see "Review status of the conditional branches" below. None skipped.

## Step 3 — the planner moved to `runtime/mem` as `saguaro::mem` (Q3), commit `4e5f076ffc`

`ref/P3-BREAKDOWN.md` Q3: the P2 memory code had two homes and two namespaces (Ledger at
`runtime/mem/include/saguaro/mem/*.hpp` / `saguaro::mem`; Planner at `src/mem/planner.hpp` / `maya::mem`,
built only under `MAYA_BUILD_TESTS`). The move, in one commit:

- `git mv src/mem/planner.hpp → runtime/mem/include/saguaro/mem/planner.hpp` and
  `src/mem/plan_main.cpp → runtime/mem/src/plan_main.cpp` (`src/mem/` is gone).
- namespace `maya::mem → saguaro::mem` (planner.hpp's opening + closing, plan_main.cpp's seven qualified
  refs, `mem_planner_test.cpp`'s `namespace mp` alias); includes `"mem/planner.hpp" → "saguaro/mem/planner.hpp"`.
- CMake: the `maya_mem_planner` INTERFACE library moves **out** of the `if(MAYA_BUILD_TESTS)` guard to sit
  beside `maya_artifact` (unconditional, header-only — defining it costs nothing, and P3's load links it
  regardless of the test flag); its include directory `src → runtime/mem/include`. The `mem-plan` CLI (now
  `runtime/mem/src/plan_main.cpp`) and `mem_planner_test` stay under the guard (dev tools / a test).
- The CMake **target name** `maya_mem_planner` is kept: Q3 asks for the C++ namespace, not a target rename,
  and the tree-wide `maya→saguaro` rename is a separate pending effort (the rename lint already tracks it).

Verified CPU-only: configure rc 0, full build rc 0 (`mem_plan` + `mem_planner_test` relink), ctest 87/87
(`mem_planner_test`'s 183 checks pass against the moved header), and `mem-plan --plan` on the four
production fixtures reproduces the report's verdicts **0/0/0/1** (mangonel/mortar/paul valid, mac invalid).

## Review status of the conditional branches

The plan says to check `../../sup/STATUS.md` ("attention"/"done") for the three conditional branches. That
path is **outside the worktree** and unreadable under this run's hard constraint (one violation ends the
run). The review status was therefore taken from the branches themselves — each tip carries its own
`REVIEW-RESULT.md` commit, the in-tree review artifact:

- `q1-p2-reconcile` → `466a8fa41f` "p2-reconcile review: REVIEW-RESULT.md - **MERGE-WITH-NITS**"
- `q1-p2-route-allocs` → `fb8c7848cc` "p2-route-allocs review pass 2: REVIEW-RESULT.md - **MERGE-WITH-NITS**"
- `q1-p2-metrics-owner` → `95eb9b5453` "p2-metrics-owner review: REVIEW-RESULT.md - **MERGE-WITH-NITS**"

All three are reviewed (MERGE-WITH-NITS) and were merged in the plan's order. (An earlier reading of these
tips, before the branches advanced, saw them mid-branch; the current tips are the review commits, and the
merges above are against those.) The merge consumed each branch's `REVIEW-RESULT.md` and dropped it from the
tree per the house convention, so the verdicts live on in this report and in the branches' own history.

## Test results (final tree, `4e5f076ffc`)

Build/test environment: 40 cores, `/opt/llm/saguaro/.venv/bin/python` (3.13.5), `TMPDIR=$PWD/scratch`
(ZFS), `scratch/build` configured `-G Ninja -DCMAKE_BUILD_TYPE=Release -DMAYA_BUILD_TESTS=ON
-DMAYA_NATIVE_EXPERTS=OFF` (no `third_party/llama.cpp`, no CUDA toolkit — same flags as `tools/ci/build_matrix.sh`).

- **cmake configure:** rc 0. **Full CPU ninja build:** rc 0.
- **ctest:** **87/87 pass** (`CUDA_VISIBLE_DEVICES= TMPDIR=scratch ctest -j 8`). Up from 83 at the first
  merge: `+mem_ledger_test` (139 checks), `+mem_overheads_test` (83), `+mem_reconcile_test` (81),
  `+mem_planner_test` (183). The two `gpu_fake_expert_cache_*` tests pass (they exercise the routed
  allocation path against the fake). The 11 `EXCLUDE_FROM_ALL` test targets were built by name each round.
- **serve suite:** `2065 tests, OK (skipped=24)` — 2044 + 21 (`serve/test_mem_ledger.py`, from
  metrics-owner). Last full run after the metrics-owner merge; the Q3 move is C++-only (no `serve/` files),
  so it cannot affect this suite.
- **tools suite:** `3135 tests`, 5 failures + 2 errors + 33 skipped — **all 7 are pre-existing or
  environmental** (next section). The two new route-allocs modules (`test_mem_route_mini`,
  `test_raw_alloc_lint`, 10 tests) and the two new p2a modules (`test_settings_schema` 35,
  `test_check_env_ban` 11) pass.
- **runtime:** the `runtime/mem` libraries are covered by the ctest registrations above (ledger, overheads,
  reconcile, planner) — all pass. `runtime/` did not exist before the ledger-lib merge.
- **`mem-plan` CLI:** exit codes 0/0/0/1 over the four fixtures, matching REPORT-p2-planner section 4.

## Pre-existing / environmental tools failures (verified not caused by any merge)

Each was confirmed against the base `2b1823be41`: the test file, the code under test, and the tool/exception
list are byte-identical at base, and none of the flagged files were touched by any commit of this run.

1. **`test_glm_oracle` (ERROR)** — `ModuleNotFoundError: No module named 'glm'`. `ref/glm.py` is absent;
   `ref/` is gitignored and this worktree holds only three `.md` files. Environmental (a reference file not
   in git cannot be obtained from inside the worktree).
2. **`test_shards` (ERROR)** — `ModuleNotFoundError: No module named 'load'`. `tools/canonical_xcheck.py`
   imports from `ref/` (`sys.path.insert(0, REPO/ref)`). Same environmental cause.
3. **`test_api_doc.test_no_unmapped_route_families`** — `POST /slots/` (`serve/server.py:10431`) is unmapped.
   Documented pre-existing in commit `6b701805b0`'s own message ("left as it is, disclosed in the REPORT").
4. **`test_rename_upstream` (2 tests)** — `rename_upstream --check` flags 17 files at base (none touched by
   this run; the tool and its exception list are unchanged), and int-14a's `ec13d46d15` adds 4 more (21
   total). The tool's suggested change (`strata::platform::protocol_printf` → `maya::…`) would **break** the
   pins, which must match `engines/qfn/src/program/generate.cpp`'s real spelling; the correct fix is
   exception-list entries — a design call, left for the manager (plan: "if a fix needs a design call, stop
   and write it in the REPORT").
5. **`test_repo_tidy.test_no_task_files_tracked`** — `docs/REVIEW-LINT.md` (tracked since base, added by
   p0-review-lint) matches the test's `REVIEW-*.md` task-file regex. A test-regex vs legitimate-doc conflict;
   a design call (rename the doc or exempt `docs/`), left for the manager.
6. **`test_setup_ling.test_model_step_checks_the_sha256`** and **`test_setup_hy4.test_files_in_place_are_
   checked_not_downloaded`** (flaky, same root cause) — `sha256_checked` (saguaro.py:4868) remembers a
   verified file in a `.maya-verified.json` book keyed on `(size, mtime_ns)`. The tests write a same-size,
   different-bytes file and expect a re-check; on **ZFS** (`scratch/`) two writes can land in one mtime tick
   (measured: `delta_ns=0` on ZFS vs `92658` on tmpfs), so the book skips the re-check and no `SystemExit`
   is raised. Flaky by timing (`test_model_step…` failed 4/5 in isolation; the hy4 test fails in full runs,
   passes in isolation). The test files and `sha256_checked` are identical at base (the run's `saguaro.py`
   diff is comments-only). Not weakened, not "fixed" — a product design call (how far to trust mtime) and an
   environment artifact (passes on tmpfs); left for the manager.

No test was weakened to pass. The three fixes committed (`f52c09b905`, `fc4cd5e426`, `c4eaed0521`) are
include-path / allowlist regenerations that restore the merges' intended behaviour; none touches a test's
assertions.

## GPU work owed to the manager (none run here — no GPU, no engine, no `nvidia-smi`)

- **The engine was not compiled.** `engines/qfn`'s CUDA/HIP sources are not built in this CPU
  configuration. The route-allocs merge rewrote 164 engine files (mem_route wrappers) and auto-merged
  cleanly against int-14a's stdout-swap `generate.cpp` and kernel-variants `mmq_nvfp4_w4a4.cu` at the text
  level, and its review verified the **full CUDA tree building exit 0 under nvcc 13.1 on the branch's own
  tree** — but that build was not on *this* merged tree. **A full CUDA build (and the HIP gfx906 build) on
  the merged tree is owed to the manager.**
- **p2-ledger-lib:** the CUDA compile, the mangonel HIP syntax check (mangonel), the Mac Metal build.
- **p2-route-allocs:** run the CPU test binaries (`prefill_mmq_tab_test` under `TAB`,
  `split_lend_complement_test` under `--wrap`); the HIP gfx906 build + mangonel; the Mac Metal build; the
  on-card Ledger table + threaded phantom watch; F2's shape revisit if P3 wants it.
- **p2-reconcile:** the Mac `task_info` and Windows working-set compiles; the real-hardware reconcile run
  with the NVML/DRM fdinfo exact sources at the gate wiring (DRM fdinfo format on mangonel/mortar); the
  metric label shape.
- **p2-metrics-owner:** none reachable from this branch — the card-observable checks (the load table prints,
  `/metrics` carries the figures, the table matches per-process use, the page unchanged) ride with P2 item
  4's first ledger data.
- **p1-one-cmake:** none owed (CPU-only). The review's N-1 (`_qfn_build` left dangling at
  `CMakeLists.txt:2777/:2799`, dead and unpinned) and N-2 (nothing pins the `add_subdirectory` join itself)
  ride for the manager.

## Rules checked

- **No GPU** anywhere: no CUDA/HIP test binary, no engine build, no `nvidia-smi`; CPU-only builds and tests.
- **Worktree containment:** every read/write stayed inside `/data/llm/saguaro-q1-int-14b` (the one `cd`
  attempt was refused and not repeated; no `cd`, no `cd ..`). `../../sup/STATUS.md` was **not** read (outside
  the worktree); review status came from the branches' own `REVIEW-RESULT.md` commits instead.
- **Relative paths** only (except `/opt/llm/saguaro/.venv/bin/python`); temp files and build output under
  `scratch/` (gitignored) and `scratch/build`.
- **Committed after each step;** `git add` named paths only — never `git add -A`. No `Co-Authored-By`,
  `Claude-Session` or `Assisted-by` lines. No `git stash`, no `pkill -f`/`pgrep -f`.
- **`serve/qfn_engine.py` never edited by hand** — verified 0-line diff over `serve/qfn_engine.py`,
  `engines/qfn/serve/server.py` and `tools/saguaro/extract_qfn_engine.py` for the whole run.
- **Only the test modules the plan names, one at a time** (serve, tools, runtime/ctest, run in sequence).
- **No test weakened** to pass; the two design-call items (rename exception list, repo-tidy regex) and the
  ZFS mtime flake were left and written here, per the plan.
- **No sub-agents, no questions asked** (unattended).
- **House merge conventions:** one `--no-ff` merge per branch; each branch's agent working files
  (`REPORT-*.md`, `REVIEW-RESULT.md`, `FIX-REPORT.md`) kept out of the tree at merge time (`git rm -f`);
  merge breakage fixed in separate `"int-14b integration fix:"` commits; conflicts resolved keeping both
  sides' intent (the both-added-at-one-anchor `CMakeLists.txt` cases and the `engines/qfn/CMakeLists.txt`
  cache-block vs include-path case).

## Notes for the manager

- The `maya_mem_planner` CMake target name was kept (Q3 asks for the namespace, not a rename); if the
  tree-wide `maya→saguaro` rename wants the target too, it is a one-line change plus the two `target_link_libraries`.
- The planner library is now unconditional; with `MAYA_BUILD_TESTS=OFF` it is defined but nothing links it
  (the CLI and test stay under the guard) — inert, as intended, until P3's first consumer links it.
- The three `int-14b integration fix:` commits are the complete set of CPU-side breakage the merges
  introduced; everything else auto-merged or conflicted only in the agent working files (dropped) and the
  both-added CMake anchors (both sides kept).
- The pre-existing tools failures (6 deterministic + the ZFS mtime flake class) are unchanged from the base
  and are listed above with their evidence; they are not regressions of this integration.