# REVIEW-RESULT.md - int-14b review (read-only; this file is the only one written)

MERGE-WITH-NITS

Review of `git diff ec13d46d15155dadac13b73e718f3690a7d214e3..HEAD` (branch `saguaro/q1-int-14b`, HEAD
`edc1808e66`, 15 first-parent commits: 10 `--no-ff` merges, 3 `int-14b integration fix:` commits, the Q3 move
`4e5f076ffc`, the report `edc1808e66`) against `PLAN-int-14b.md` and `REPORT-int-14b.md`. Working tree clean.
All runs CPU-only: configure rc 0 (`scratch/build`, `-G Ninja -DCMAKE_BUILD_TYPE=Release -DMAYA_BUILD_TESTS=ON
-DMAYA_NATIVE_EXPERTS=OFF`, `SAGUARO_QFN=OFF`), build rc 0 (up to date, ninja), ctest 87/87, serve suite 2065 OK
(skipped=24), tools suite 3135 (4 failures + 2 errors + 33 skipped, all in the report's pre-existing set - see O1),
`mem-plan` 0/0/0/1 over the four fixtures, `tools/lint/raw_alloc.py` rc 0, `tools/gen_tuning_table.py --check`
rc 0, `tools/check_env_ban.py` rc 0 (3115 reads / 2262 pairs). No GPU: no CUDA/HIP target built, `CUDA_VISIBLE_DEVICES=`
for every test run, no engine binary touched.

## Verdict

**MERGE-WITH-NITS.** No correctness bug found in the merge work; no required plan item skipped; no test weakened;
feature-OFF paths unchanged; the generated file untouched; locks/threads/stdout clean; nothing outside the repo, no
secrets. The nits are a stale line citation in the report and a cosmetic leftover; the observations ride for the
manager (one of them the manager's own confirmation of the conditional branches' review status, and the tools-suite
failure-count delta that corroborates the report's flake analysis).

## Findings

### Blocking

None.

### Nits

- **N1 (report accuracy, cosmetic).** `REPORT-int-14b.md:106` cites the unmapped `POST /slots/` as
  `serve/server.py:10431`; on the final tree it is `serve/server.py:10446` (the metrics-owner merge's +28 lines in
  `serve/server.py` shifted it). The finding itself stands - verified pre-existing: the route is at
  `serve/server.py:10431` at base `ec13d46d15`, and the run's `serve/server.py` diff adds no route mapping.

### Observations (for the manager, not defects of this change)

- **O1 (tools-suite count, corroborates the report).** This review's full tools re-run: 3135 tests, **4** failures +
  2 errors + 33 skipped; the report's run had **5** failures. The deterministic set is identical in both
  (`test_api_doc.test_no_unmapped_route_families`, `test_rename_upstream.RealTree` x2,
  `test_repo_tidy.test_no_task_files_tracked`, plus the `test_glm_oracle`/`test_shards` loader errors - the two
  `ref/`-module environmental ones). The delta is exactly the ZFS-mtime flaky pair the report itself characterizes
  (`REPORT-int-14b.md:117-125`): `test_setup_ling.Steps.test_model_step_checks_the_sha256` FAILS in this review's
  isolation run (matching the report's "failed 4/5 in isolation"), and
  `test_setup_hy4.Steps.test_files_in_place_are_checked_not_downloaded` PASSES in this review's full run (matching
  "passes in isolation"). `saguaro.py`'s whole-run diff is docstring-only (verified), so `sha256_checked` is
  unchanged - the flake is pre-existing and environmental, as disclosed.
- **O2 (cosmetic).** An empty `src/mem/` directory remains in the worktree after `4e5f076ffc`'s `git mv` (untracked,
  zero references anywhere - `git ls-files src/mem` is empty; tree-wide grep finds no `maya::mem` or `src/mem`
  reference outside two comments that describe the move).
- **O3 (the plan's STATUS.md check, substituted - disclosed).** `PLAN-int-14b.md:7` says to check
  `../../sup/STATUS.md` for the three conditional branches' review status. That path is outside the worktree and
  unreadable under the run's hard containment constraint (as for this review); the coder took the status from the
  branches' own tips instead and disclosed it (`REPORT-int-14b.md:58-72`). This review verified the substitute's
  evidence: each conditional branch tip carries its own `REVIEW-RESULT.md` commit - `466a8fa41f` (reconcile,
  MERGE-WITH-NITS), `fb8c7848cc` (route-allocs pass 2, MERGE-WITH-NITS), `95eb9b5453` (metrics-owner,
  MERGE-WITH-NITS) - and each is an ancestor of the merge that took the branch (`git merge-base --is-ancestor`
  verified for all three), so the branches were reviewed before the merges. The plan's gate (merge only reviewed
  branches; skip and list the rest) is satisfied - nothing was skipped, nothing to list. The manager may still want
  to cross-check the three against `sup/STATUS.md` from outside the worktree.

## Verification detail (each item the brief names)

- **Correctness of the conflict resolutions.** The both-sides-kept CMake anchors are all present and coherent:
  `CMakeLists.txt:305-326` (ledger + overloads + reconcile test blocks beside each other),
  `CMakeLists.txt:2255-2283` (the `gpu::fake` expert-cache block above the planner's CLI + table test, one anchor,
  both kept), `CMakeLists.txt:281-288` (`maya_mem_planner` out of the guard, beside `maya_artifact`),
  `engines/qfn/CMakeLists.txt:26-41` (HEAD's `SAGUARO_QFN_IN_PARENT` block above the branch's
  `runtime/mem/include` include directory - both intents kept), `.github/workflows/windows.yml:116-123` (HEAD's
  clang-cl structure kept, comment-only update to the sub-build reality). The `p1-one-cmake` migration is intact at
  `CMakeLists.txt:2754-2899` (`add_subdirectory(engines/qfn ... EXCLUDE_FROM_ALL)` in both the CUDA and HIP
  branches, no `ExternalProject_Add` left).
- **Generated file.** `git diff --stat` over `serve/qfn_engine.py`, `engines/qfn/serve/server.py`,
  `tools/saguaro/extract_qfn_engine.py` for the whole range: empty (0-line diff), as the report claims. The run's
  one generated header, `include/saguaro/config/tuning_table_generated.hpp`, matches its generator
  (`tools/gen_tuning_table.py --check` rc 0) and its inertness is pinned by `tools/test_gen_tuning_table.py`
  (17 tests, green in this review's tools run).
- **Feature OFF unchanged.** `SAGUARO_QFN` defaults OFF and every one-cmake change sits inside the `SAGUARO_QFN`
  region. The ledger/overheads/reconcile/planner/settings/tuning pieces are observe-only (nothing in the engines
  links them; `tools/test_gen_tuning_table.py` fails the day anything reads the tuning header). The engine's routed
  allocations (`engines/qfn/include/strata/core/mem_route.hpp`) perform the exact raw calls and only record -
  verified by the branch's own review (F1-F8 fixed) and by the two `gpu_fake_expert_cache_*` tests, which exercise
  the routed path against the fake and pass here. The metrics-owner server side is gated:
  `serve/mem_ledger.py:53-58` (`section(None)` -> None), `:61-65` (`prom_rows(None)` -> []), and
  `serve/server.py`'s `if mem_rows:` guard means `/metrics` output is byte-identical when the engine reports no
  ledger (every pre-ledger build); the engine-info comprehension drops only a `"mem"` key older builds never carry.
- **Locks / threads / stdout.** `runtime/mem/include/saguaro/mem/ledger.hpp` is one `std::mutex` with the `_locked`
  bodies taken only by callers already holding it (`ledger.hpp:471` - the single-acquisition shape the branch's
  step-2 TSan fix established); no nested acquire of the non-reentrant mutex. `mem_route.hpp`'s `tracked_mu()`
  scopes are strictly limited and every Ledger call happens outside them (`mem_route.hpp:188-195`, `:209-222`,
  `:231-238`); the Ledger never calls back into the route, so no lock cycle. Per-owner atomics read lock-free
  (TSan-verified on the branch). No new direct stdout writes in production code - the runtime pieces format into
  buffers (`reconcile.hpp:106,113`; `load_overheads.hpp:134,139`); the one load-time print
  (`serve/mem_ledger.py:92-104`) is once-per-start and exception-guarded so a print can never end a load. The added
  `std::printf` lines in the diff are all test-harness result lines in the house style.
- **Tests really exercise the change.** ctest 87/87 in this review's run, including the four new runtime modules
  (`mem_ledger_test` 139, `mem_overheads_test` 83, `mem_reconcile_test` 81, `mem_planner_test` 183 checks - the last
  against the moved header, proving the Q3 move), both `gpu_fake_expert_cache_*` tests (the routed allocation path
  on CPU), and the two repaired `read_beat_test`/`read_layers_test` (the `f52c09b905` fix). The new tools modules
  (`test_mem_route_mini`, `test_raw_alloc_lint`, `test_settings_schema` 35, `test_check_env_ban` 11,
  `test_gen_tuning_table` 17) and `serve/test_mem_ledger.py` (21) are green. No test weakened: the only assertion
  changes in the whole diff are (a) the two ExternalProject-mechanism pins retired in `tools/test_qfn_cmake.py:29-32`
  - the reviewed F-1 retirement (`c737de9c94`), pins on strings that count 0 after the migration they ordered, with
  the remaining pins holding (this review re-ran the module's tree checks via the tools suite; `text.count` of both
  retired strings is 0 in `CMakeLists.txt`); (b) the route-allocs mechanical `cudaMalloc` -> `routed_cudaMalloc`
  rewrites in the engine test files, which keep every `CK`/`CHECK` assertion (sampled:
  `engines/qfn/tests/hip/handoff.cpp`, `engines/qfn/tests/cuda/pa_bench.cpp`,
  `engines/qfn/src/core/pin_budget_test.cpp`).
- **The three fix commits.** `f52c09b905`: the read-beat include-path break verified pre-existing at base
  `2b1823be41` (`read_beat.hpp` carries the `protocol_out.hpp` include there, the two targets carry no `include`
  path); the fix is the house pattern, both tests pass. `fc4cd5e426`: the five added allowlist pairs each match a
  real `SAGUARO_*` read in the tree (verified by grep), 2257 -> 2262 pairs, and `tools/check_env_ban.py` passes on
  the merged tree (3115 reads). `c4eaed0521`: adds `runtime/mem/include` to the two top-level `gpu_fake_expert_cache`
  targets only (`CMakeLists.txt:2256,2263`), the same path the engine gets; both pass.
- **No paths outside the repo, no secrets.** Scanned every added/modified file: the only absolute paths in the diff
  are in `REPORT-int-14b.md`'s own text (the run's venv python - the permitted one - and the worktree path). No
  credential-like content. No `scratch/` or agent working file in the tree (`REVIEW-RESULT.md`/`FIX-REPORT.md`
  dropped per the house convention; `REPORT-int-14b.md` tracked, the force-add past `info/exclude` the house way).
- **Commit hygiene.** All 10 merges are real `--no-ff` merges (two parents each, parents verified), in the plan's
  order; zero `Co-Authored-By`/`Claude-Session`/`Assisted-by` lines in the range; single author; named-path adds
  only (no stray file in any commit).

## Plan conformance

Every numbered item of `PLAN-int-14b.md` (no PLAN-UPDATE or RCA names other binding plans; the plan names
`ref/P3-BREAKDOWN.md` Q3 for step 3 - read in-tree, conformance checked against its text):

| # | plan item | status |
|---|-----------|--------|
| 1 | Merge `saguaro/q1-p1-one-cmake`, one `--no-ff`, conflicts resolved keeping both sides' intent | done - merge `465a52d875`; the three conflict resolutions verified above (`CMakeLists.txt`, `engines/qfn/CMakeLists.txt`, `windows.yml`) |
| 2 | Merge the P2 branches in order - settings-toml, tuning-gen, ledger-lib, overloads, planner - then any of reconcile / route-allocs / metrics-owner reviewed by then (check `../../sup/STATUS.md`), skip and list the rest | done - all eight merged in order, none skipped: `a7b0c23511`, `baaecbac5c`, `cdedff87db`, `a40a76662b`, `0be75a9ac5`, `9741a3dda5`, `9d223782dc`, `6d9f732b23`. The STATUS.md check was substituted by the branches' own `REVIEW-RESULT.md` commits (the path is outside the worktree; disclosed, `REPORT-int-14b.md:58-72`); all three verdicts MERGE-WITH-NITS and ancestors of their merges - verified, see O3 |
| 3 | Move the planner to `runtime/mem` as namespace `saguaro::mem` (Q3), one commit | done - `4e5f076ffc`: `git mv` of `planner.hpp` + `plan_main.cpp`, namespace + includes moved, `maya_mem_planner` out of the `MAYA_BUILD_TESTS` guard; matches Q3's text (`ref/P3-BREAKDOWN.md:26`) exactly; no stale reference tree-wide; `mem_planner_test` 183 checks pass against the moved header |
| 4 | After each merge: build (cmake, CPU targets) + the CPU test suites (serve + tools + runtime); breakage fixed in a separate `int-14b integration fix:` commit; never weaken a test; design calls written in the REPORT | done - the three fix commits (`f52c09b905`, `fc4cd5e426`, `c4eaed0521`), each named per the convention and each verified above; final tree re-verified by this review (configure rc 0, build rc 0, ctest 87/87, serve 2065 OK, tools 3135 with only the pre-existing set, `mem-plan` 0/0/0/1); no test weakened (above); the two design-call items (rename exception list, repo-tidy regex) and the ZFS-mtime flake are in the REPORT per the plan's rule (`REPORT-int-14b.md:108-125`) |
| 5 | `REPORT-int-14b.md`: merged/skipped per branch, conflicts and how resolved, test results, "Rules checked" | done - `edc1808e66`; all four elements present; the headline claims re-verified by this review (counts, verdicts, fix contents); the one stale line citation is N1 |
| 6 | Re-merge `saguaro/q1-int-14a` at the end ("its agent may still push fixes") | done (no-op, verified) - `ec13d46d15` is an ancestor of HEAD (`git merge-base --is-ancestor`), the local `saguaro/q1-int-14a` tip is `ec13d46d15`, so the end-of-plan re-merge is "Already up to date" as the report states; no commit needed |
| 7 | No GPU | observed - no CUDA/HIP target in the build (`SAGUARO_QFN=OFF`, no toolkit), `CUDA_VISIBLE_DEVICES=` on every test run, no engine binary executed |

No item is unmet, and no item was left by the coder as a design call that the plan required it to decide (the two
design-call items are pre-existing-failure disclosures the plan routes to the manager, not plan items of this
integration).

Rules checked: VER-6, R24 (the review-lint contract this file is written under); MEM-1, MEM-2, MEM-3, MEM-7, CFG-1,
CFG-2, CTX-3, OBS-3, OBS-4, BLD-1, BLD-2, BLD-3 as cited by the merged branches' own reviews and reports
(`plans/arch-next/SPEC-saguaro.md` is not in this worktree - `plans/` is absent - so the ids are taken from the
in-tree SPEC citations of the merged branches).

---

Review process: read-only apart from this file and `scratch/` logs; relative paths only (the one permitted
absolute path: `/opt/llm/saguaro/.venv/bin/python`); no `cd`, no `git stash`, no `pkill -f`/`pgrep -f`; no
sub-agents; no questions asked; test modules the plan names run one at a time (ctest, then serve, then tools);
nothing GPU touched; `git status` clean before and after.