# REPORT-int-140b2 — 1.4.0-beta.2 integration: int-14b + the beta.1 gate fixes

Run of PLAN-int-140b2.md. The scripted merge had already stopped at MERGE-STATUS.md (checks phase, not a
conflict); this run resolved that stop per the manager note: verified the three FAILs, waited for the
tools-tests rerun, re-ran the two timed-out serve tests, and wrote this report. **No code was changed in
this run** — every FAIL traced to a script bug (already fixed by the manager) or a documented
pre-existing/environmental test. No GPU touched.

## Merges, per branch (all `--no-ff`, one each, in the scripted order; agent files — REPORT/PLAN/REVIEW/
## FIX-REPORT, scratch/, ref/ — never merged)

base `refs/heads/saguaro/q1-int-14b` = `8136ddd990`; all four branches merged, each tip an ancestor of HEAD:

| # | branch | merge commit | conflicts |
|---|--------|--------------|-----------|
| 1 | `saguaro/q1-gate-longctx-config-path` | `7e19d88439` | none recorded |
| 2 | `saguaro/q1-update-ninja-migrate`     | `0932f7cb91` | none recorded |
| 3 | `saguaro/q1-p2-planner-report`        | `c211dfe93a` | none recorded |
| 4 | `saguaro/q1-p2-mac-gate`              | `91b81f5f67` | none recorded |

The scripted merge reported no conflicts on any branch (MERGE-STATUS.md lists only check results); the
working tree was clean at hand-off (only the untracked script artifacts `.merge-rc` and `MERGE-STATUS.md`,
left uncommitted). Nothing left to merge; no test was weakened.

## Checks (MERGE-STATUS.md's list; logs under scratch/merge/)

| check | result | notes |
|-------|--------|-------|
| configure | PASS | |
| build | PASS | CPU-only build |
| ctest | "FAIL" → explained | 11 tests `(Not Run)` — the GPU-gated ones, not built in a CPU-only build; a script bug, fixed per the manager note. The 87 built tests passed (`Total Test time 65.45 s`). **Not a merge problem; no code changed.** |
| serve-tests | "FAIL" → explained | 2065 tests, 2 errors, both `subprocess.TimeoutExpired` (15 s) in the real-start tests (`test_load_crash.RealCrash.test_a_direct_start_stands_with_the_crash_page`, `test_starting.RealStart.test_a_failed_load_stands_with_the_error_and_offers_the_last_config`) under 8 agents' load. **Re-run once each, alone, at this run's end: both `ok` (1.7 s, 2.2 s).** Load-induced flakes, not failures; 24 skipped as before. |
| tools-tests | "FAIL" → script bug, rerun done | The script ran `discover -s tools -t .` ("Start directory is not importable") — script bug, fixed; the manager's rerun `python -m unittest discover -s tools` (scratch/merge/tools-tests-rerun.log) finished: **3146 tests, 4 failures + 2 errors + 33 skipped**. All 6 are exactly the documented pre-existing/environmental set of REPORT-int-14b.md §"Pre-existing / environmental tools failures": `test_glm_oracle` ERROR (missing `ref/glm.py`), `test_shards` ERROR (missing `ref/` import), `test_api_doc.test_no_unmapped_route_families`, `test_rename_upstream` ×2 (`--check` flags pre-existing files; exception-list design call left for the manager), `test_repo_tidy.test_no_task_files_tracked` (`docs/REVIEW-LINT.md` + `REPORT-int-14b.md` — both tracked since base `8136ddd990`, verified; regex-vs-legitimate-doc design call). The ZFS-mtime flaky pair (`test_model_step…`, `test_setup_hy4…`) **passed in this rerun**. No new failure → nothing to fix per the manager note. |
| no_include_source | PASS | |
| layering | PASS | |
| stdout_lint | PASS | |
| check_hip_compat | PASS | |
| check_pre75 | PASS | |
| env-switch-table | PASS | |

Per the manager note (23:58 PST, in MERGE-STATUS.md): the three FAILs are not merge problems and no code
was changed for them; the tools rerun matched the pre-existing set, so the "fix only a real failure"
branch did not trigger. The two serve tests were re-run once more as instructed and pass.

## GPU tests owed to the manager (none run here — no GPU, no engine, no `nvidia-smi`)

- The 11 ctest tests that reported `(Not Run)` in the CPU-only build: `ds4_engram_reader_test`,
  `ds4_multi_attn_plan_test`, `ds4_prompt_mem_test`, `ds4_cpu_prepare_rows_test`, `ds4_cpu_prepare_stub_test`,
  `hipblaslt_table_list_test`, `env_report_test`, `env_switch_test`, `idle_gate_test`, `glm_live_pf_test`,
  `granule_arena_test` — need a GPU build/run on the cards.
- Carried over from REPORT-int-14b.md (unchanged by this run): the merged tree's full CUDA and HIP gfx906
  builds, and the p2-ledger-lib / p2-route-allocs / p2-reconcile card-side checks that report lists.

## Open questions (for the manager; all pre-existing design calls, none from this merge)

1. `test_rename_upstream`: the tool's suggested rename would break pins that must match
   `engines/qfn/src/program/generate.cpp`; the fix is exception-list entries (design call, per
   REPORT-int-14b.md item 4).
2. `test_repo_tidy.test_no_task_files_tracked`: `docs/REVIEW-LINT.md` (and now also `REPORT-int-14b.md`,
   tracked since base) match the task-file regex — rename the doc or exempt `docs/`/reports (design call).
3. `test_api_doc.test_no_unmapped_route_families`: `POST /slots/` unmapped (pre-existing, disclosed in
   `6b701805b0`).
4. The ZFS-mtime flakiness in `sha256_checked` (REPORT-int-14b.md item 6) — passes on tmpfs; a product
   design call on how far to trust mtime.

## Rules checked

- No GPU: no CUDA/HIP test binaries, no engine, no `nvidia-smi`; CPU-only tests only.
- Worktree containment: every path read/written inside the worktree; no `/tmp`, `/opt/llm` (except the
  allowed `.venv/bin/python`), no other `/data/llm` folders; relative paths only; no `cd`/`cd ..`; no
  `git stash`; no `pkill -f`/`pgrep -f`; scratch under `./scratch/`.
- Only the test modules the plan/manager note named, one at a time (the two serve tests, individually).
- `serve/qfn_engine.py` untouched (no code changed at all; the extract tool not needed).
- Commits: named-path `git add` only (never `-A`); this report force-added past the shared `info/exclude`
  that names `REPORT-*.md`, the house way (as `edc1808e66` did for REPORT-int-14b.md); no Co-Authored-By,
  Claude-Session or Assisted-by lines.
- No sub-agents; no questions asked; the run completed unattended to a committed report.
- Script artifacts `.merge-rc` and `MERGE-STATUS.md` left untracked (not plan-named commit targets).