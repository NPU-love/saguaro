# REPORT-int-p3a - P3 integration a: the reviewed wave A branches onto int-14b

## Summary

- **Merged: 8 branches** (the ones `MERGE-STATUS.md` lists as not merged), one `--no-ff` merge each, in its
  order. **Skipped: none.** Base `refs/heads/saguaro/q1-int-14b` = `8136ddd990`.
- **6 conflicts** across 4 merges, every one resolved by **keeping both sides' intent**; no test weakened.
- **1 integration-fix commit** (`3f74dfa9fb`): a `docs/SETTINGS.md` row for a setting the update-check merge
  made `saguaro.py` read. It is the branch's own gap, not the merge's.
- **Agent working files never merged** (the plan's clause): every branch's `REPORT-*.md`, `REVIEW-RESULT.md`
  and `FIX-REPORT.md` kept out of the tree (`git rm --cached`; they stay on disk untracked, past the shared
  `info/exclude` that names them). The only tracked agent files are the two the base already carries
  (`REPORT-int-14b.md`, `REVIEW-RESULT.md`).
- **Final tree, CPU-only:** cmake configure rc 0, full CPU build rc 0, **ctest 91/91**, **serve 2128 OK
  (skipped=24)**, **tools 3143 with only the pre-existing set** (5 failures + 2 errors + 33 skipped),
  mem-plan 0/0/0/1, `raw_alloc.py` rc 0, `check_env_ban.py` rc 0, tuning `--check` rc 0.
- **No GPU anywhere:** no CUDA/HIP test binary, no engine build, no `nvidia-smi`. The engine's GPU work is
  listed for the manager below.

## Merged per branch (order, merge commit, branch tip, review, conflicts)

| # | branch | merge | tip | review | conflicts and how resolved |
|---|--------|-------|-----|--------|----------------------------|
| 1 | `q1-p3-claims-lib` | `d784daa349` | `1fdd4d426c` | none in-tree | `CMakeLists.txt` (1 hunk): HEAD's `maya_mem_planner` INTERFACE block (int-14b's Q3 planner move) vs the branch's `saguaro_conv_claims` block, both added at the same anchor after `maya_artifact` → **kept both**, planner first. The branch's `claims_test` registration and the generator-pin change auto-merged. |
| 2 | `q1-p3-broker-lib` | `fc3250ad10` | `f94b63ba99` | MERGE-WITH-NITS | `CMakeLists.txt` (1 hunk): HEAD's `mem_overheads_test` + `mem_reconcile_test` vs the branch's `giveway_order_test` + `broker_test`, same anchor after `mem_ledger_test` → **kept both**. `REVIEW-RESULT.md` add/add, an agent file → kept HEAD's side. `ledger.hpp`, `types.hpp`, `ledger_test.cpp` auto-merged. |
| 3 | `q1-p3-displace-policy` | `3f2115dfae` | `2992be74be` | MERGE-WITH-NITS | `REVIEW-RESULT.md` add/add, an agent file → kept HEAD's side. `CMakeLists.txt` auto-merged (`displace_test` lands beside `give_back_policy_test`, disjoint from the runtime/mem blocks). |
| 4 | `q1-p3-engine-settings` | `e4f4d4c3f8` | `d7f7635910` | none in-tree | **none** - every file auto-merged (the engine-settings hunks are disjoint from the one-cmake / route-allocs / metrics-owner hunks int-14b left). |
| 5 | `q1-p3-line-protocol` | `62b27b2f55` | `eac946972d` | MERGE-WITH-NITS | `serve/server.py` (1 hunk, `Service.prom_rows`): HEAD's p2-metrics-owner ledger block (`saguaro_mem_bytes`) vs the branch's pause block, both appending to the same `out` → **kept both**, the shared `out = ...` join first, then the ledger block, then the pause block; each still gated on its own data, so both feature-OFF paths are unchanged. `REVIEW-RESULT.md` add/add, an agent file → kept HEAD's side. |
| 6 | `q1-p3-update-check` | `9d4629a595` | `ab62411924` | none in-tree | **none** - `saguaro.py`, `serve/server.py`, `serve/models.py` all auto-merged. |
| 7 | `q1-p3-vision-scale-server` | `1c3a552b72` | `9babb46ebf` | MERGE-WITH-NITS (2nd round) | `serve/server.py` (3 hunks, all "both sides changed the same lines"): (a) the `from serve import ...` line - HEAD added `mem_ledger`, the branch `vision_scale` → **both names in one import**; (b) `start_qfn`'s signature + docstring - HEAD added `config_path` (the "settings" block validated before the spawn), the branch `vmem_file` (the vision-memory.json for the planned loan) → **kept both parameters**, `(cfg, tok, config_path, vmem_file=None)`, and both docstring sentences, HEAD's `qfn_settings_args` staying above it; (c) the engine's argv - HEAD appended `settings_argv`, the branch `loan_args` → **kept both**: `engine_args(cfg) + effort_end + settings_argv + loan_args`. The one caller (main's batch branch) passes both. `REVIEW-RESULT.md` add/add → kept HEAD's side. |
| 8 | `q1-p3-unloaded-wait` | `9a85b44845` | `1600f3be45` | none in-tree | **none** - `serve/server.py`, `serve/responses.py`, `serve/response_schema.py`, `models/fake/saguaro_fake.py`, `docs/USING.md` all auto-merged (the wait hunks are disjoint from the metrics-owner / line-protocol / engine-settings / vision-scale hunks; `/metrics`'s ledger and pause blocks both still present, `start_qfn`'s merged signature untouched). |

Four branches carry no in-tree `REVIEW-RESULT.md` (claims-lib, engine-settings, update-check,
unloaded-wait); the other four are MERGE-WITH-NITS at their tips. `MERGE-STATUS.md` names no review gate, so
all eight were merged as listed.

## The integration fix (`3f74dfa9fb`)

`tools.test_settings_doc`'s `test_server_and_installer_reads_are_documented` failed on the merged tree:
`saguaro.py` reads `SAGUARO_UPDATE_FROM` (the ref the checkout was at before `--update` moved it, noted by
the pre-reexec parent for the run it re-execs, so a cancelled update can put the checkout back - CTX-8 /
D-033) and `docs/SETTINGS.md` had no row.

**The gap is the branch's, not the merge's:** `saguaro/q1-p3-update-check`'s `saguaro.py` carries the read
and its `docs/SETTINGS.md` has no row (verified against the branch's own blobs); its report ran only its own
module, not the full tools suite.

Fixed the way the test asks for - **a row, not an exemption**: the same shape as the neighbouring
`SAGUARO_UPDATE_REEXEC` row ("(set by the update) ... not a setting to set by hand"), since the variable is
an internal hand-off the updater sets and the re-exec'd run reads, never a setting a user sets. No test
weakened, no code changed. `tools.test_settings_doc`: 5 tests OK.

## Test results (final tree, `3f74dfa9fb`)

Environment: 40 cores, `/opt/llm/saguaro/.venv/bin/python` (3.13.5), `TMPDIR=$PWD/scratch` (ZFS),
`scratch/build` configured `-G Ninja -DCMAKE_BUILD_TYPE=Release -DMAYA_BUILD_TESTS=ON -DMAYA_NATIVE_EXPERTS=OFF`
(no `third_party/llama.cpp`, no CUDA toolkit - the same flags as `tools/ci/build_matrix.sh`).

- **cmake configure:** rc 0. **Full CPU ninja build:** rc 0 (189 targets).
- **ctest:** **91/91 pass, 100%** (`CUDA_VISIBLE_DEVICES= TMPDIR=$PWD/scratch ctest --test-dir scratch/build -j 8`).
  Up from 87 at int-14b: `+claims_test`, `+giveway_order_test`, `+broker_test`, `+displace_test`. The four
  p2 runtime modules (`mem_ledger_test` 150 checks, `mem_overheads_test`, `mem_reconcile_test`,
  `mem_planner_test` 183) and both `gpu_fake_expert_cache_*` tests still pass. The 11 `EXCLUDE_FROM_ALL`
  targets were built by name (the int-14b house way) - without that round they report "Not Run", not a failure.
  One trap worth recording: `TMPDIR=scratch` **relative** makes four tests abort with
  `filesystem error: temp_directory_path: No such file or directory [scratch]`, because ctest runs each test
  from the build directory. An absolute `TMPDIR=$PWD/scratch` is what the numbers above use.
- **serve suite:** `2128 tests, OK (skipped=24)` - 2065 at int-14b + 63 from the four new modules
  (`test_settings_load` 13, `test_line_pause` 9, `test_vision_scale_server` 31, `test_unloaded_wait` 10).
  Re-run after the docs fix: same 2128 OK.
- **tools suite:** `3143 tests`, 5 failures + 2 errors + 33 skipped - **all pre-existing or environmental**
  (next section). 3135 at int-14b + 8 (`tools.test_update_check`).
- **runtime:** the three new P3 libraries are covered by the ctest registrations above (claims, the give-way
  order, the broker, displace) - all pass.
- **`mem-plan` CLI:** exit codes **0/0/0/1** over the four fixtures (mangonel/mortar/paul valid, mac
  invalid), matching REPORT-int-14b / REPORT-p2-planner section 4.
- **`tools/lint/raw_alloc.py`:** rc 0. **`tools/check_env_ban.py`:** rc 0 (3115 reads, all in the allowlist,
  2262 pairs).
- **`tools/gen_tuning_table.py --check`:** rc 0 - the merged tree's generated tuning header still matches its
  generator, and `tools.test_gen_tuning_table` (the pin claims-lib widened for `runtime/{mem,conv,sched}`) is
  17 OK.
- **`engines/qfn`'s `settings_file_test`:** registered under the engine's `SAGUARO_BUILD_TESTS`, which only
  configures with a GPU toolkit, so it is **not** in this tree's ctest. Built and run standalone instead
  (`g++ -std=c++17 -Wall -Wextra -I engines/qfn/include -I src`, CPU-only, no GPU): **ok**, rc 0. The
  manager should run it under the engine's own ctest (below).

## Pre-existing / environmental tools failures (verified not caused by any merge)

The same set REPORT-int-14b records, and the same count (5 failures + 2 errors + 33 skipped):

1. **`test_glm_oracle` (ERROR)** - `ModuleNotFoundError: No module named 'glm'`. `ref/` is absent from this
   worktree (gitignored; not readable from inside it). Environmental.
2. **`test_shards` (ERROR)** - `ModuleNotFoundError: No module named 'load'`. Same cause:
   `tools/canonical_xcheck.py` imports from `ref/`.
3. **`test_rename_upstream` (2 tests)** - `rename_upstream --check` flags 7 files, **none of them touched by
   any commit of this run** (checked: the flagged paths against `git diff --name-only 8136ddd990..HEAD` is
   empty). The tool and its exception list are unchanged.
4. **`test_repo_tidy.test_no_task_files_tracked`** - now lists **three** files where int-14b's report recorded
   one: `docs/REVIEW-LINT.md` (the documented test-regex vs legitimate-doc conflict) plus `REPORT-int-14b.md`
   and `REVIEW-RESULT.md`, both **tracked at the base** `8136ddd990` (that run committed them force-added past
   the shared exclude, "the house way"). Pre-existing relative to this run's base; see open question 1.
5. **`test_api_doc.test_no_unmapped_route_families`** - `POST /slots/` (`serve/server.py:10903`) unmapped.
   Documented pre-existing in `6b701805b0`'s own message.
6. **`test_setup_ling.test_model_step_checks_the_sha256`** (and its `test_setup_hy4` twin) - the documented
   **ZFS-mtime flaky pair**: `sha256_checked` keys a verified file on `(size, mtime_ns)` and two writes can
   land in one mtime tick on ZFS. It failed in the second full tools run and not the first - the flakiness
   REPORT-int-14b measured, not a regression. (The hy4 twin passed both runs.)

No test was weakened to pass. The single commit added (`3f74dfa9fb`) is a documentation row that satisfies a
test; the one test file the merges *changed* is `tools/test_gen_tuning_table.py`, and that change is the
branch's own scheduled give-way (P3-BREAKDOWN Q19, committed by `8afa581778` with its own mutation check both
ways) - the scan widens to `runtime/` and allows exactly `runtime/{mem,conv,sched}`, everything else still
pinned. `runtime/mem/tests/ledger_test.cpp` is purely additive (no `-` lines).

## GPU work owed to the manager (none run here - no GPU, no engine, no `nvidia-smi`)

- **The engine was not compiled.** `engines/qfn`'s CUDA/HIP sources are not built in this CPU configure
  (`SAGUARO_QFN` is OFF and `add_subdirectory(engines/qfn)` sits under the CUDA/HIP branches). p3-engine-settings
  is the one merged branch that touches the engine's build: it adds the crossing include path
  (`${CMAKE_CURRENT_SOURCE_DIR}/../../src`, for `strata_fmt/sf_json.h`) to the `strata` target in **both**
  `engines/qfn/CMakeLists.txt` (CUDA/HIP) and `engines/qfn/metal/CMakeLists.txt` (Metal, via
  `${SAGUARO_ROOT}/../../src`), plus `--settings-file` in `generate.cpp` and the new
  `engines/qfn/include/strata/core/settings_file.hpp`. **Owed: the full CUDA + HIP gfx906 builds and the Mac
  Metal build of the merged tree**, and `settings_file_test` under the engine's own ctest.
  (`generate.cpp` cannot even be syntax-checked here: `mem_route.hpp` includes `<cuda_runtime.h>`.)
- **p3-unloaded-wait:** the card-side check needs a build whose engine answers `--plan --json` - i.e. after
  p3-plan-at-load lands the engine half. Here the fake (`models/fake/saguaro_fake.py --plan --json`) answers
  it and `serve.test_unloaded_wait` (10) passes against it.
- **p3-vision-scale-server:** the tower-scaling bound and the planned loan (`--vision-loan-mib`) on a real
  card; the CPU side (31 tests) passes.
- **p3-line-protocol:** none owed - the driver half is pure Python and CPU-tested (9 + the nine QE slot-line
  modules). The engine's BPAUSE/BRESUME printing is p3-pause-engine's.
- **p3-claims-lib / p3-broker-lib / p3-displace-policy:** none owed - header-only CPU libraries, no GPU code
  in any of their diffs (their own reports say the same).
- **p3-update-check:** none to merge - off-card by construction. The final check is with p3-plan-at-load's
  real binary.

## Rules checked

- **No GPU** anywhere: no CUDA/HIP test binary, no engine build, no `nvidia-smi`; CPU-only builds and tests.
- **Worktree containment:** every read and write stayed inside this worktree. No `/tmp`, no `/opt/llm` (except
  the venv python), no other `/data/llm` folder. `ref/` is absent here and was not sought outside.
- **Relative paths only** (except `/opt/llm/saguaro/.venv/bin/python`); temp files, build output and every log
  under `scratch/`.
- **Committed after each step;** `git add` named paths only - never `git add -A`. No `Co-Authored-By`,
  `Claude-Session` or `Assisted-by` lines.
- **`serve/qfn_engine.py` never edited by hand.** It changed only because the line-protocol branch changed it:
  the merged file is byte-identical to `saguaro/q1-p3-line-protocol`'s (`git diff` empty). Note this tree has
  no `engines/qfn/serve/server.py` and no `tools/saguaro/extract_qfn_engine.py` - `3b064de7d9` deleted
  Strata's dead server and made `serve/qfn_engine.py` the source - so there was nothing to regenerate.
- **Only the test modules the plan names, one at a time**, run in sequence (ctest, then serve, then tools).
  The per-module runs above are verification of single results, each on its own.
- **No test weakened** to pass; the one widened pin is the branch's own scheduled, mutation-checked give-way.
- **No sub-agents, no questions asked** (unattended).
- **House merge conventions:** one `--no-ff` merge per branch; each branch's agent working files kept out of
  the tree; conflicts resolved keeping both sides' intent.
- **No `git stash`, no `pkill -f` / `pgrep -f`, no `cd ..`.**

## Open questions for the manager

1. **`test_repo_tidy` now flags three files, not one.** `REPORT-int-14b.md` and `REVIEW-RESULT.md` are tracked
   at the base (int-14b committed them force-added past the shared exclude as the house way) and match the
   test's task-file regex. I left the base's tree as it was - dropping them is a change to the previous
   integration's deliberate commit, not a merge resolution. Say the word and they come out.
2. **`start_qfn`'s merged signature** is `(cfg, tok, config_path, vmem_file=None)` - two branches each added a
   parameter to the same function. Both are used and the one caller passes both; the parameter order is mine.
3. **`claims_test`'s CMake comment is now stale:** it says "the P2 ledger library (runtime/mem) is not on this
   base yet", and it is. Cosmetic; left as the branch wrote it rather than editing a merged comment.
4. **The generated tuning header's "nothing reads it yet" banner** is stale for `runtime/{conv,mem,sched}`
   (claims-lib's report flagged it). A generator one-liner, outside this plan's scope.
5. **The `SAGUARO_UPDATE_FROM` doc row's wording is mine** (modelled on `SAGUARO_UPDATE_REEXEC`). The
   update-check branch's author may want to reword it.
6. **`MERGE-STATUS.md` and `.merge-rc` are left untracked** in the worktree (scripted-merge artifacts, not
   product). Nothing else is dirty: `git status` is clean apart from those two.