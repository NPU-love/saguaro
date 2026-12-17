# REPORT-int-p6a.md - the P6 wave A integration's record (PLAN-int-p6a.md)

Base: `saguaro/q1-int-14b` = `8136ddd990`. The scripted merge ran first (its logs and verdicts in
`MERGE-STATUS.md`, untracked); the agent's part was the failures it left: three merge-induced
breakages fixed, five load flakes confirmed by alone re-runs, the pre-existing set listed not fixed.
Final tree, CPU-only: **serve 2065 OK (skipped=24)** - the int-14b base's own number - and **tools
3277 with exactly the documented pre-existing set** (5 failures + 2 errors + 33 skipped). No GPU, no
engine, no `nvidia-smi` anywhere; the P6 line carries no GPU code (verified: `engines/`, `src/`,
`include/`, `tests/`, `CMakeLists.txt`, `serve/qfn_engine.py`, `runtime/`, `bench/` all 0-line vs the
base), so int-14b's owed GPU items ride unchanged to this tree (section 8).

## 1. The merges (the plan's five, in the plan's order; nothing skipped)

| # | branch | tip | merge commit |
|---|--------|-----|--------------|
| 1 | `saguaro/q1-p6-settings-complete` | `a8e63bb182` | `ea9f955b54` |
| 2 | `saguaro/q1-p6-cfg7-completeness` | `567070bc99` | `5060036311` |
| 3 | `saguaro/q1-doc-settings-toml` | `7c0b1482bd` | `6f4847d61b` |
| 4 | `saguaro/q1-p6-tuning-tomls` | `bafa68be2f` | `72643e3f93` |
| 5 | `saguaro/q1-p6-calibrate-driver` | `6485dd0d92` | `f35f2fe5b5` |

`MERGE-STATUS.md` records all five as `merged` with no CONFLICT entry. NOT merged, per the plan:
`saguaro/q1-p6-names-classify` (`78ceac1f6f`, reviewed MERGE-WITH-NITS on its own tip) - its
behaviour-changing deletions wait for Ken (`DELETIONS-FOR-KEN.md`, not in this tree). The scripted
merge's agent-file handling also dropped the in-tree `REVIEW-RESULT.md` (see O1).

## 2. The scripted merge's checks (MERGE-STATUS.md, 2026-12-17 08:28 PST)

PASS: configure, build, ctest, no_include_source, layering, stdout_lint, check_hip_compat,
check_pre75, env-switch-table. FAIL: **serve-tests** (2065 ran: 1 failure + 2 errors + 24 skipped,
log `scratch/merge/serve-tests.log`) and **tools-tests** (3277 ran: 11 failures + 2 errors + 33
skipped, log `scratch/merge/tools-tests.log`). The tools logs' `FAIL: the on arm's mean KL ...` line
is the `ds4_w4a8_kl` card-test parsing's own simulated-verdict output (int-p3a documented the same
line), not a test failure. Every failure below was triaged against the base's documented sets
(REPORT-int-14b.md's pre-existing list, the int-14b/int-p3a review re-measurements).

## 3. The fixes (four commits, one per breakage; each verified before committing)

### 3.1 `780e7cab31` - serve's one failure: the deprecation note vs the health "line"

`serve.test_starting.RealStart.test_the_page_answers_while_the_slow_engine_loads` asserted /health's
`line` (the engine log's last line) still shows its `w20:` line; the merged tree's new one-line old-form
deprecation note (`serve/server.py:12737`, from p6-settings-complete) is tee'd into the config's log
by design ("in the log too"), and the wrapper starts with `--port` - an old form - so the note became
the log's last line. The branch's own review flagged exactly this ("the serve suite's unrun
output-assertion risk - the report's OQ5"); its plan named only the mapping/generator/validator
modules, so the serve suite was unrun on the branch.

Fix keeps both sides' intent: the note stays emitted and tee'd (its content and wiring are pinned by
`tools/test_settings_mapping.py`, 18 tests); the test keeps pinning what it pins - /health tracking the
engine log's line across the loading-to-service hand-over - by starting the child with
`SAGUARO_SERVER_LOG=0`, the existing mechanism that keeps the server's own lines on the terminal only.
No assertion changed. `test_load_crash`'s RealCrash asserts nothing off the log file (its `lines` come
off the `EngineStartFailed` it raises) and is untouched. Verified: `serve.test_starting` 24 OK alone.

### 3.2 `2de085eb9d` - the env ban's two new sites

`test_check_env_ban.TreeToday.test_the_tree_passes_today` failed on two new `SAGUARO_*` read sites,
both from the P6 branches:

- `tools/calibrate_driver/glm.py:259 SAGUARO_GLM_USAGE` - not a new read but the one
  p6-calibrate-driver moved: the same `usage_copy` code, byte-identical, left
  `tools/calibrate_glm.py:256` at the base (verified against `saguaro/q1-int-14b`), which the branch
  reduced to a wrapper. The lint's own rule covers it ("(file, name) pairs ... a read that moves is a
  read that gets reviewed (CFG-2)"); the fix is the documented `--write` regeneration, whose diff is
  exactly one pair changing file (the stale `tools/calibrate_glm.py` pair dropped, the
  `tools/calibrate_driver/glm.py` pair added), 3115 reads / 2262 pairs - the counts the int-14b review
  measured. It is a run config's "env" block read (the shape the lint documents), the config's own
  `SAGUARO_GLM_USAGE` the calibration honours as its baseline - not a new setting.
- `tools/test_cfg7_completeness.py:604 SAGUARO_PLANTED_READ` - fixture data, not a read: the
  planted-read test's own text ("it must fail on a planted unlisted read (show it)", the plan's
  demand) written as one literal, which the tree lint's line shapes see. Assembled apart now, the house
  pattern (`tools/test_check_env_ban.py`'s helpers build their shapes "the tokens apart" for exactly
  this); the runtime text is the same shape and the test still shows the gap.

Verified: `check_env_ban.py` rc 0, `tools.test_check_env_ban` 11 OK, `tools.test_cfg7_completeness`
15 OK - each alone.

### 3.3 `a1d073cd2d` - the tuning-table pin's one named exception

`test_gen_tuning_table.GeneratorTests.test_nothing_reads_the_header_yet` failed on
`tools/calibrate_driver/profile.py:56`, which names the generated header's path. Not a wiring of the
table: `profile.py`'s `current_tuning_abi` seam reads the header only for the `kTuningAbi` constant -
which the generator deliberately mints nothing of today (0 occurrences in the header and the
generator, verified) and which the branch's own `Abi` test pins answering "pending" until the kernel
registry lands (`tools/test_calibrate_driver.py:470`, including the seam's with-a-value and OSError
paths). No tuning value is read anywhere: the table's values stay unwired until P3 does it on purpose,
the pin's own words. The pin's allowed set grows by the one file 1.4 P6 named deliberately, with the
reason in the comment - the house shape for this pin (int-p3a's Q19 giveway-order allowlist widening
was the same mechanism, its own scheduled). Any other file naming the header - an engine, the future
resolver - still fails it. Verified: `tools.test_gen_tuning_table` 17 OK alone.

### 3.4 `c26f1f8a60` - the settings rename gate's one false positive

`test_rename_upstream.RealTree.test_env_check_does_not_see_the_test_module_fixture` failed:
`rename_env --check` found 1 renameable use - the quoted `"STRATA_FLAGS"` in
`tools/test_calibrate_driver.py:207`'s `patch.object`. Not a setting: the test extends the profile
module's `STRATA_FLAGS` constant (the map of the old strata tools' tuning flags - `--pcie-frac` and
friends - the calibration's rows are keyed on, `tools/calibrate_driver/profile.py:76`) to pin the
guardrail's rejection of a lossy field; the quoted attribute name in a key position reads as a dict
key to the settings decision pass (`string_is_name`), and the tool's rewrite would break the test
(patching a name the module does not carry). The bare identifier stays a word everywhere
(`profile.py`'s definition included); renaming the constant itself is the rename layer's call, not
this pass's. The exception list is the house mechanism for exactly this - the `67e58852df` entry for
the QFN dual-read test's quoted tuning magics: same tool, same heuristic, same pin red - so the file's
`STRATA_FLAGS` token joins it, brand split as the table does. Verified: `rename_env.py --check` CHECK
OK (0 renameable uses; the name reports as `[exception list, identifier]`, the precedent's shape),
`tools.test_rename_upstream` 37 tests with only the two pre-existing rename failures (section 5) -
which list one file fewer than the merge run's (28 vs 29): the entry, shared by all four rename
tools, also took the file off the internal tool's residue list.

## 4. The five load flakes (no code changed; alone re-runs pass)

The merge run's two suites carry five timing flakes - subprocess/thread races under the full-suite
load, none touched by the P6 diff. Each passes alone, and the four that belong to the two suites pass
in the final full re-runs (section 6):

- `serve.test_starting.RealStart.test_a_failed_load_stands_with_the_error_and_offers_the_last_config`
  and `serve.test_load_crash.RealCrash.test_a_direct_start_stands_with_the_crash_page` - the two
  real-start subprocess timeouts (`wait(15)` after SIGINT). int-140b2's report records the same pair
  from its own scripted merge, "re-run once each alone at this run's end and both ok". Alone:
  `serve.test_starting` 24 OK, `serve.test_load_crash` 18 OK; both also pass in the final serve re-run.
- `tools.test_p40_sweep_disk.SweepDiskTest.test_ctrl_c_trap_removes_every_session_folder` (rc 0 vs
  130, "NOT-REACHED") - alone: 13 OK; passes in the final tools re-run.
- `tools.test_setup_tui.Screen.test_ctrl_c_twice_stops_the_setup_and_the_running_command` and
  `test_maya_runs_on_the_screen_after_the_setup_and_ctrl_c_stops_it_as_without_it` - alone: 25 OK;
  pass in the final tools re-run. This module's timing-sensitivity is the documented house pattern
  (the `8d00f3e6f5` setup_dash determinism step, the `58bcaabaa3` "passes run on its own" note).

## 5. The pre-existing set (listed, not fixed - the plan's rule)

Each verified unchanged from the base (REPORT-int-14b.md's list, re-measured by the int-14b and
int-p3a reviews); none is a regression of this integration:

1. `test_glm_oracle` (ERROR) - `ModuleNotFoundError: No module named 'glm'`; `ref/glm.py` absent,
   `ref/` gitignored (environmental).
2. `test_shards` (ERROR) - `ModuleNotFoundError: No module named 'load'`; same cause.
3. `test_api_doc.test_no_unmapped_route_families` - `POST /slots/` unmapped (server.py:10447 on this
   tree; the line moves with every merge, the finding is the documented pre-existing one, commit
   `6b701805b0`'s own message).
4. `test_rename_upstream.test_check_passes_over_the_worktree` and
   `test_internal_tool_check_passes_over_the_worktree` - the rename tools flag 28 files on this tree
   (17 at base, 21 after int-14a, grown with later branches'; the merge run showed 29 - fix 3.4's
   exception entry took `tools/test_calibrate_driver.py` off both tools' lists, the four tools reading
   the one shared exception list). The exception-list fix for the rest is a design call left for the
   manager (REPORT-int-14b.md item 4: the tool's suggested change would break the pins that must
   match `engines/qfn/src/program/generate.cpp`'s real spelling).
5. `test_repo_tidy.test_no_task_files_tracked` - flags `REPORT-int-14b.md` + `docs/REVIEW-LINT.md`
   (the doc-vs-regex design call, REPORT-int-14b.md item 5). Committing this report grows the list by
   one - the house pattern (int-p3a's N1: "this run's own REPORT-int-p3a.md, the house pattern, count
   stale on HEAD").
6. The ZFS-mtime flaky pair - `test_model_step_checks_the_sha256` (this run, both the merge run and
   the re-run) / `test_files_in_place_are_checked_not_downloaded` (passes in both): `sha256_checked`
   remembers a verified file in a `(size, mtime_ns)` book; two same-size writes land in one mtime tick
   on ZFS, so the re-check is skipped. Flaky by timing, an environment artifact (passes on tmpfs);
   left for the manager as the base has it.

## 6. Final tree verification (CPU-only, one suite at a time, logs in `scratch/merge/`)

- **serve suite** (`python -m unittest discover -s serve -t .`, `CUDA_VISIBLE_DEVICES=` `TMPDIR=scratch/merge`):
  `Ran 2065 tests ... OK (skipped=24)`, rc 0 - the int-14b base's own count and verdict
  (`scratch/merge/serve-tests-rerun.log`).
- **tools suite** (`tools/run_tests.py`, same environment): `Ran 3277 tests ... FAILED (failures=5,
  errors=2, skipped=33)` - exactly the section 5 set, the two environment errors among them
  (`scratch/merge/tools-tests-rerun.log`; 3277 vs the base's 3135: the P6 branches' new test modules).
- Per-fix module runs before committing: `serve.test_starting` 24 OK, `serve.test_load_crash` 18 OK,
  `tools.test_check_env_ban` 11 OK, `tools.test_cfg7_completeness` 15 OK,
  `tools.test_gen_tuning_table` 17 OK, `tools.test_rename_upstream` 37 (only the two pre-existing),
  `tools.test_p40_sweep_disk` 13 OK, `tools.test_setup_tui` 25 OK; `check_env_ban.py` rc 0,
  `rename_env.py --check` CHECK OK. All alone, all mock-engine/CPU.

## 7. Files changed (the four fix commits; the report is the fifth)

- `serve/test_starting.py` (3.1) - `RealStart.start()` gains `SAGUARO_SERVER_LOG="0"` + comment.
- `tools/test_cfg7_completeness.py`, `config/env_reads_allow.txt` (3.2) - the plant assembled apart;
  the allowlist regenerated (one pair changed file).
- `tools/test_gen_tuning_table.py` (3.3) - the pin's allowed set + the reason.
- `tools/saguaro/rename_rules.py` (3.4) - one EXC_TEXT entry + the reason.
- `REPORT-int-p6a.md` - this report.

No shipped behaviour changed: every fix is a test file, a generated allowlist, or an exception-list
entry. `serve/qfn_engine.py` 0-line diff (never edited; this tree's generator route is absent by
design - `3b064de7d9` made `qfn_engine.py` the source). No test weakened: the three pin adjustments
(3.2's fixture split, 3.3's named exception, 3.4's exception entry) are the house mechanisms for
exactly these cases, each keeping the pin's meaning and disclosed here.

## 8. GPU work owed to the manager (none new; int-14b's items ride unchanged)

The P6 diff carries no GPU code (section header's verification: `engines/`, `src/`, `include/`,
`tests/`, `CMakeLists.txt`, `serve/qfn_engine.py`, `runtime/`, `bench/` all 0-line vs the base) -
nothing in this wave adds to the GPU debt. REPORT-int-14b.md's owed items (the full CUDA build and the
HIP gfx906 build on the merged tree, the route-allocs CPU test binaries under `TAB`/`--wrap`, the
on-card Ledger table, the reconcile run's exact sources, the engine's `settings_file_test` under its
ctest seat) stand as they were on `8136ddd990`; this tree's engine sources are byte-identical to
theirs, so those runs cover it unchanged. None run here: no GPU, no engine, no `nvidia-smi`.

## 9. Open questions / observations for the manager

1. **O1 - `REVIEW-RESULT.md` left the tree by the scripted merge.** Each of merges 1-3 replaced the
   file with the merged branch's own review record (`ea9f955b54`: p6-settings-complete's;
   `5060036311`: p6-cfg7's), and `6f4847d61b` dropped it (`git rm -f`, the house agent-file rule),
   taking the record with it. The int-14b review's own record survives only in history
   (`8136ddd990`); int-p3a kept its base's side byte-identical instead. Left as the script made it -
   restoring it would add a root `REVIEW-*.md` to repo_tidy's (already failing) list - but the manager
   may want the base's record back in the tree.
2. **O2 - the report is committed against the plan's "REPORT-int-p6a.md untracked" note.** The run
   brief says commit it; the house way is a force-add past the shared `info/exclude` (which names
   `REPORT-int-p6a.md`, line 1661), as `REPORT-int-14b.md` and int-p3a's are (the p11-os-prep run
   deviated the same way, disclosed and accepted by its review). Disclosed here per that precedent.
3. **O3 - `MERGE-STATUS.md` and `.merge-rc` left untracked** (the scripted merge's working files;
   int-p3a left them the same way).
4. **O4 - the p6-settings-complete review's F1 rides on:** the schema's enumeration does not cover
   the QFN engine's hand-set config keys (drafting/mtp, read at `serve/qfn_engine.py:4063/4076`) -
   dormant in this tree, but a real gap against the branch's completeness claim; its fix needs a
   schema decision.
5. **O5 - the `STRATA_FLAGS` constant itself** (old strata tools' flag map in
   `tools/calibrate_driver/profile.py`): whether the rename layer renames it is the manager's call;
   fix 3.4 keeps it, reported not rewritten.
6. **O6 - the five flakes (section 4) are timing races under load, not fixed here** (the house
   determinism steps for the TUI tests were their own scheduled work, `8d00f3e6f5`); they pass alone
   and in the final re-runs, and the two serve ones match int-140b2's documented pair.

## 10. Rules checked

- **No GPU** anywhere: no CUDA/HIP test binary, no engine build, no `nvidia-smi`; CPU-only runs
  (`CUDA_VISIBLE_DEVICES=` on the two suites), mock engines only.
- **Worktree containment:** every read/write inside the worktree; no path outside it (the one allowed
  absolute path: `/opt/llm/saguaro/.venv/bin/python`). No `cd`, no `cd ..`.
- **Relative paths only** for the repo; temp files and logs under `scratch/` (`scratch/merge/` for the
  suite re-runs, `TMPDIR=scratch[/merge]`), gitignored.
- **Committed after each step;** `git add` named paths only - never `git add -A`. No `Co-Authored-By`,
  `Claude-Session` or `Assisted-by` lines. No `git stash`, no `pkill -f`/`pgrep -f`.
- **`serve/qfn_engine.py` never edited** (0-line diff; the generator route is absent by design in this
  tree).
- **The plan's test modules one at a time** (the two suites' failing modules for triage, then the two
  suites themselves, each alone); no sub-agents; no questions asked (unattended).
- **No test weakened** to pass; the pre-existing set listed not fixed, per the plan.