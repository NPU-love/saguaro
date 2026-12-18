# REPORT-rel-1311-checks.md - 1.3.11: the tools suite made green (the checks int-1311e called pre-existing)

Base `24db349ea2` (int-1311e's tip, rc2). VERSION stays `1.3.11-rc1` - the release owner's final commit owns it and the
task-file untracking. Four commits, one per plan step that changes a file; the v1.3.10 comparison (step 1) changed no
file, so it carries no commit of its own. Every run CPU-only: no GPU, no engine, no `nvidia-smi`, nothing configured
with CUDA/HIP. The plan's four items and the final tools-suite run are all done; the suite's only remaining red is
`test_no_task_files_tracked`, which the plan itself says stays red until the release commit.

## 1. The v1.3.10 comparison the plan asked for (step 1)

Each failing tools test was run, alone, in a `git worktree` of the tag `v1.3.10` (`d252157ace`, checked out under
`scratch/v1310`, removed after). Answers:

| test | on v1.3.10 | on this base before the fixes |
|---|---|---|
| test_api_doc `test_no_unmapped_route_families` | **FAILS** the same way (`POST /slots/*`, serve/server.py:10431 there) | FAIL (server.py:10511) |
| test_rename_upstream (the 3 RealTree tests) | **FAIL** - `rename_upstream --check` already said 13 file(s) would change there | FAIL (17 files + the MAYA_GLM_SPLIT collision) |
| test_repo_tidy `test_no_task_files_tracked` | passes (the task files did not exist yet) | FAIL (5 tracked task files) |
| test_glm_oracle | **ERRORS** the same way (`No module named 'glm'` - ref/ absent at the tag) | ERROR |
| test_shards | **ERRORS** the same way (`No module named 'load'`) | ERROR |

So: the `/slots/` doc gap and the rename residue are **not** rc2 regressions - both fail identically at v1.3.10 - and
the two ref/ tests failed without ref/ at v1.3.10 too, which is the condition the plan set for making them skip.
`ref/` was tracked once (ref/glm.py and ref/load.py come from the Inkling-2 reference-forward-pass commits) and was
removed from the tree at `afbbc11d3b` (rel-1310-rc1, "remove agent working files"); it is optional in a checkout.

## 2. What changed, per plan step

### Step 2 - `POST /slots/{id}` documented (commit f1d47e85fb)

- `docs/USING.md`: one row after `GET /slots` - what it does (llama.cpp's disk-session API, the server half of Strata
  PR #9483: `?action=save|restore` + `{"filename": NAME}` write or read back the conversation the engine holds under
  `--slot-save-path`), its auth (the key, like every POST here), its answers (the 501s without the flag / on an engine
  without session files / with `--batch`, the 503s while a request runs or the engine ended, the 200's
  `n_saved`/`n_restored`, bytes and timing) - read off the handler `serve/server.py`'s `_slot_file` (server.py:10704).
- `tools/test_api_doc.py`: `PREFIX_ROUTES[("POST", "/slots/")] = "/slots/{id}"` (id `0` or `auto`). The route is
  client-facing, not internal, so it gets both the row and the map entry (the test requires both directions).
- `tools.test_api_doc`: 4/4 OK.

### Step 3 - the rename residue (commit fd14155ddf, tools/saguaro/rename_rules.py only)

**Which merged branches brought old names back: none.** 13 of the 17 flagged files already fail at the v1.3.10 tag
(section 1's worktree: 13 files would change there). The 4 newer ones came in with the rc merges, and each is a test
that pins the QFN engine's real sources: `serve/test_qfn_vram_finish.py`'s docstring line (`81818c2481`,
grow-or-wait-1311 step 4), `tools/test_dense_f32_thresholds.py` (`ad8b6a8513`), `tools/test_grow_or_wait.py`
(`81818c2481`), `tools/test_spec_pipe_rollback.py` (`0315897e5d`).

**Why the fix is the exception list and not the tool's rewrite.** The tool's own `--diff` would rename `STRATA_DP4A`
-> `MAYA_DP4A`, `include/strata/` -> `include/maya/`, `strata::` -> `maya::` in those 17 files - but every flagged
text names the QFN engine's real strata side, which `INTERNAL_SKIP_PATHS` keeps by design: the engine's macros
(`STRATA_DP4A` in engines/qfn/include/strata/kernels/dp4a.hpp:40-42, `STRATA_F16_DEVICE` in
engines/qfn/src/prefill/moe_f16_kq.cu:65, the tuning magics in hipblaslt_tuning.hpp:53), its paths and symbols
(`strata::core::...`, `strata::geo::...`, `strata::kernels::...`), or quotes an upstream/PR name in a record (the PR's
`STRATA_Q8_V70` in bench/card-138/ports.py's audit note, Strata #3476's `STRATA_ROUTE_WIN` in docs/SETTINGS.md - the
same credit-quote reason as the existing `STRATA_QWEN4_DRAFT_HEAD2` entry). Applying the rewrite would make the texts
false AND break the tests that pin the engine's real sources - serve/test_paul_kv_180k.py:245 reads
`engines/qfn/include/strata/core/kv_ctx_guarantee.hpp` directly, and tools' three pinners read
`engines/qfn/include/strata/...` the same way - a behaviour change the plan forbids. The rule table's own established
remedy for exactly this situation (the INT-136 and INT-136C blocks: "The exception list, not a reword - the way every
entry above does it") is what step 3 follows: 17 new `EXC_TEXT` entries in `tools/saguaro/rename_rules.py`, each
narrow (the specific macro/path/namespace forms the tool flags), kept and reported by `--check`. **No file the tools
flag was rewritten** - the diff is the rule table alone, so no behaviour changes anywhere.

**The MAYA_GLM_SPLIT collision, resolved by reading both names' readers.** `SAGUARO_GLM_SPLIT` is the live setting:
the engine reads it (`getenv("SAGUARO_GLM_SPLIT")`, src/core/glm_model.cu:2322), `serve/env_switches.py:841` lists
it, `saguaro.py:6081` sets it, docs/SETTINGS.md:71 documents it. Nothing reads `MAYA_GLM_SPLIT`: its only in-tree
mentions outside skipped paths (bench/results/, REPORT-*/PLAN-*, ref/) are `serve/test_legacy_env_warn.py:110,116` -
the migrate_env_names fixture, which quotes the old name **on purpose** (the migration renames `DS4_*` only; the key
shows an old-prefix key that is NOT renamed, and the test asserts it comes out unchanged). So the old name is not a
live alias to keep; the fixture's copy is masked with one `EXC_TEXT` entry and the collision line is gone from all
three tools' output.

Result: `rename_upstream.py --check`, `rename_env.py --check`, `rename_internal_maya.py --check` all rc 0
("CHECK OK"), no collisions line; `tools.test_rename_upstream` 37/37 OK.

### Step 4 - the task files: listed, not deleted (no commit - nothing changed)

`git ls-files` matches exactly these tracked agent task files (the test's own pattern); the release commit removes
them, per the plan:

1. `FIX-REPORT.md`
2. `REPORT-int-1311c.md`
3. `REPORT-int-1311d.md`
4. `REPORT-int-1311e.md`
5. `REVIEW-RESULT.md`

(`PLAN-rel-1311-checks.md` matches the pattern too but is untracked; this report will be the sixth tracked one once
committed - see open question 1.)

### Step 5 - test_glm_oracle / test_shards skip without ref/ (commit d6815a5b26)

Both failed without ref/ on v1.3.10 too (section 1), so per the plan they now skip with a clear reason instead of
erroring at import:

- `tools/test_glm_oracle.py`: the `from glm import Glm5Next` import is guarded on `ref/glm.py` existing and
  `GlmOracleTest` carries `unittest.skipUnless` naming it. The condition is the module the test actually needs, not
  the directory: here `ref/` exists (it carries this plan's reference report) but has no `glm.py`, and a bare
  directory check would still error.
- `tools/test_shards.py`: `import strata_pack` (which pulls `tools/canonical_xcheck.py`'s `from load import
  _dequant_flat`, ref/load.py) is guarded on `ref/load.py`, and only `PackVerifyHash` skips - the four `ShardCheck`
  tests need neither ref/ nor a model and still run.

Results: `tools.test_glm_oracle` 8 tests OK (skipped=8, each naming ref/glm.py); `tools.test_shards` 7 tests OK
(skipped=3, the 4 ShardCheck ok).

## 3. The final tools-suite run (step 6)

`python -m unittest discover -s tools -p "test_*.py"` (the suite's own recipe), log `scratch/tools_suite_final.txt`:

**Ran 3021 tests in 685.4 s - FAILED (failures=1, skipped=44).**

The one failure is `test_repo_tidy.RepoTidy.test_no_task_files_tracked` (section 2 step 4's five files) - the known
red the plan says stays until the release commit. Compared with int-1311e's run (3008 tests, failures=5, errors=2,
skipped=33): the 5 failures + 2 errors are all resolved; the test count rose by exactly the 15 tests the two ref/
modules now contribute (8 + 7, replacing their 2 import-error entries) and the skips by exactly the 11 the skipUnless
conditions produce (8 + 3). The `FAIL:` text at scratch/tools_suite_final.txt:126 is a passing test's own printed
fixture (a card-tool verdict simulation), not a failure - the summary's failures=1 confirms.

Tests run, one at a time, all CPU (the plan's modules):

| module | result |
|---|---|
| tools.test_api_doc | 4/4 OK (after step 2) |
| tools.test_rename_upstream | 37/37 OK (after step 3) |
| tools.test_repo_tidy | 1 failure - the known test_no_task_files_tracked (step 4: listed, not fixed) |
| tools.test_glm_oracle | OK (skipped=8) (after step 5) |
| tools.test_shards | OK (skipped=3, 4 ok) (after step 5) |
| the tools suite (discover) | 3021 tests, failures=1 (the known one), skipped=44 |

The three rename tools were also run read-only (`--check`) to verify step 3: all rc 0.

## 4. Files changed

| commit | files |
|---|---|
| f1d47e85fb (step 2) | docs/USING.md, tools/test_api_doc.py |
| fd14155ddf (step 3) | tools/saguaro/rename_rules.py |
| d6815a5b26 (step 5) | tools/test_glm_oracle.py, tools/test_shards.py |
| (this report) | REPORT-rel-1311-checks.md |

`serve/qfn_engine.py` was not touched (the generator rule is moot here anyway: `tools/saguaro/extract_qfn_engine.py`
and `engines/qfn/serve/` are absent from this tree). No GPU code, no engine, no build file changed. The v1.3.10
worktree (`scratch/v1310`) was removed after step 1; `scratch/` stays gitignored.

## 5. GPU work left to the manager

This run changed no GPU code and ran no GPU test, so nothing is added to the manager's list; int-1311e's list
(REPORT-int-1311e.md section 6 - the CUDA 12.x engine build, the hip-hide-igpu AMD-box check, the AMD/HIP build,
sm61_expert_grp_parity, PR #19/#20/#21's card checks, SAGUARO_TSUM's P40 A/B, issue #27's end-to-end, the GPU ctest
registrations, the full card-box ctest) stands as it is.

## 6. Open questions

1. **This report is committed, so `test_no_task_files_tracked` will flag it** (the sixth tracked task file) until the
   release commit untracks them - the disclosed deviation int-1311b/c/d/e took on the manager's acceptance. The plan
   line "REPORT-rel-1311-checks.md untracked" reads against the run instruction "write ./REPORT-rel-1311-checks.md
   ... and commit it"; the run instruction and the house pattern were followed. If the manager wants it untracked
   instead, `git rm --cached REPORT-rel-1311-checks.md` is the whole remedy.
2. **The 17 rename residues stay as kept-and-reported exception entries**, per the tool's own rule for texts that
   quote the QFN engine's real strata side. The rule table's own comment says "the stale ones wait for a product
   pass": if a product pass ever renames the QFN engine's own strata side, these 17 entries and the engine's
   `include/strata/` tree move together - that is beyond this plan's scope.
3. **`ref/` presence on verification boxes**: the two ref/ tests now skip cleanly when it is absent, but they only
   exercise anything when the optional Project Maya reference tree (ref/glm.py, ref/load.py) is checked out. If the
   manager wants oracle coverage on the verification boxes, ref/ has to be provided there; otherwise the skips are
   the intended steady state.

## 7. Rules

No GPU, no engine, no `nvidia-smi`; nothing configured with CUDA/HIP. Only the plan's test modules ran (the five
named modules one at a time, then the tools suite once), plus the three rename tools read-only (`--check`). No file
outside the worktree was read, listed or written (the one absolute path is the permitted
`/opt/llm/saguaro/.venv/bin/python`); relative paths only. No `cd`, no `git stash`, no `pkill -f` / `pgrep -f`;
scratch under `scratch/`; no sub-agents; no questions asked; no `Co-Authored-By`, `Claude-Session` or
`Assisted-by` lines in any commit; `git add` by named path only, never `-A` (this report force-added by named path
past the shared info/exclude line, the house pattern).