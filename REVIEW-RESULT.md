# REVIEW-RESULT.md - rel-1311-checks review, range 24db349ea2..HEAD (HEAD 2fe95945ad)

**Verdict: MERGE-WITH-NITS**

Reviewed `git diff 24db349ea2f18308e008473f9fbf87a7c1083399..HEAD` (4 commits: f1d47e85fb, fd14155ddf, d6815a5b26,
2fe95945ad) against PLAN-rel-1311-checks.md and REPORT-rel-1311-checks.md. Read-only review: no code edited, no
commit made by me except this file. All runs CPU-only; no GPU binary, no engine, no `nvidia-smi`.

## Plan conformance (every numbered item of PLAN-rel-1311-checks.md)

| # | plan item | status |
|---|---|---|
| 0 | For each failing tools test, show whether it also fails on v1.3.10 (tag worktree, that test alone); answer in the report | **done** - report section 1's table; the v1.3.10 worktree (`scratch/v1310`) is removed (absent from `git worktree list`), but its evidence checks out: `git show v1.3.10:serve/server.py` has the same unmapped `startswith("/slots/")` at line 10431 (report's claim), `scratch/v1310_changed.txt` lists exactly the 13 files the report says predate the tag, tag `v1.3.10` = d252157ace, and `afbbc11d3b` ("remove agent working files") is the ref/ removal the report names. No file changed by this step, so no commit - the report says so. |
| 1 | `POST /slots/*` gets its docs/USING.md row (what, auth, body, answer - read off the handler) or a PREFIX_ROUTES entry | **done** (f1d47e85fb) - both: the row (docs/USING.md:170) and the map entry (tools/test_api_doc.py:44). The row's content verified against the handler `serve/server.py:10704-10782`: `?action=save\|restore` + `{"filename": NAME}`, the 501s without `--slot-save-path` / without `session_file` / with `--batch` (server.py:10728-10739), the 503s while a request runs (10755-10757) or with the engine ended, "the next request restarts it" (10759-10764), and the 200's `n_saved`/`n_restored`/bytes/timing (10767-10770). All accurate. |
| 2 | test_rename_upstream (3 tests): find which merged branches brought old names back; rename with the tool's own rules (settings layer included); resolve the MAYA_GLM_SPLIT collision by reading both names' readers; no behaviour change | **done** (fd14155ddf) - see the deviation note below; the "which branches" question is answered and I verified it: the 3 named commits (ad8b6a8513, 81818c2481, 0315897e5d) are NOT ancestors of `v1.3.10` and each touches exactly one of the 4 newer flagged files. The collision resolution checks out: the engine reads `SAGUARO_GLM_SPLIT` (src/core/glm_model.cu:2322 `getenv`), `serve/env_switches.py:841` lists it, and the only in-tree non-skipped mention of `MAYA_GLM_SPLIT` is serve/test_legacy_env_warn.py:110,116 - a fixture that asserts the old key comes out of `migrate_env_names` UNCHANGED (the test's own `assertEqual` on the migrated env pins it), so masking it with EXC_TEXT keeps the test honest. |
| 3 | test_no_task_files_tracked: list the task files, do NOT delete them; the release commit removes them | **done** - report section 2 step 4 lists them (no commit, nothing changed - correct per the plan). I re-ran tools.test_repo_tidy: the one failure is that test, now listing 6 files (the 5 listed plus the committed REPORT-rel-1311-checks.md itself). The plan itself says this test "stays red until the release commit", so the red is expected, and the report discloses the sixth file (open question 1) with the one-line remedy. |
| 4 | test_glm_oracle / test_shards: if they also fail without ref/ on v1.3.10, make them skip with a clear reason via unittest.skipUnless | **done** (d6815a5b26) - the v1.3.10 condition was established in item 0, and the skips are implemented exactly as the plan says. The guard conditions are the module files the tests actually import (tools/test_glm_oracle.py:32-34 for ref/glm.py, tools/test_shards.py:26-28 for ref/load.py), not the directory - justified and correct here: ref/ exists in this checkout but carries only REPORT-int-1311e.md. No assertion weakened: test_glm_oracle previously ERRORED at import (`No module named 'glm'`), now 8 tests skip naming ref/glm.py; test_shards' 4 ShardCheck tests still run and pass, only PackVerifyHash (whose only `strata_pack` use is line 109) skips. |
| 5 | Run the tools suite at the end; REPORT-rel-1311-checks.md untracked | **suite run done and reproduced** - I re-ran `python -m unittest discover -s tools -p "test_*.py"`: Ran 3021 tests, FAILED (failures=1, skipped=44) - the single failure is test_no_task_files_tracked, matching the report exactly (log scratch/review/tools_suite_review.txt). The `FAIL:` line at :126 is indeed a passing test's printed fixture, as the report says. Baseline comparison verified against ref/REPORT-int-1311e.md:46 (3008 tests, failures=5, errors=2, skipped=33). The "untracked" half of the item conflicts with the run instruction ("...carry it out ... until its report is committed"); the coder followed the run instruction and disclosed the conflict with the remedy (`git rm --cached`) - noted for the manager below, not a blocker. |

**Deviation note (item 2), assessed and accepted:** the plan said "rename them with the tool's own rules", but the
coder added 17 EXC_TEXT entries instead of renaming. I verified the reason holds: the plan's own overriding constraint
is "no behaviour change", and a rewrite would violate it twice over - (a) the flagged texts quote the QFN engine's
REAL strata side, which the tree keeps by design (serve/test_paul_kv_180k.py:245 reads
`engines/qfn/include/strata/core/kv_ctx_guarantee.hpp` directly; renaming would break that and the tools' three
pinners), and (b) they quote upstream/PR names in records (bench/card-138/ports.py:224's `STRATA_Q8_V70`,
docs/SETTINGS.md:2452's Strata #3476 `STRATA_ROUTE_WIN`), which a rewrite would make false. The exception list is
the rule table's own established remedy and is what `--check` reports; the 17 entries are narrow (specific
macro/path/namespace forms per file). This is an item carried out under its binding constraint, not a skipped or
deferred item, so it is not FIX-FIRST territory; the disclosure is complete (report section 2 step 3, open
question 2).

## Verification I ran (the plan's modules, one at a time, CPU-only; logs under scratch/review/)

| module | my result |
|---|---|
| tools.test_api_doc | 4/4 OK - exercises the change (the new docs row and PREFIX_ROUTES entry are what tests 2-4 match) |
| tools.test_rename_upstream | 37/37 OK - the RealTree checks run the tool over the real tree, so they exercise the 17 new EXC_TEXT entries |
| tools.test_repo_tidy | 1 failure - the known test_no_task_files_tracked (6 files now; plan says it stays red until the release commit) |
| tools.test_glm_oracle | OK (skipped=8, each naming ref/glm.py) |
| tools.test_shards | OK (skipped=3, the 4 ShardCheck ok) |
| tools suite (discover) | 3021 tests, failures=1 (the known one), skipped=44 - matches the report |

## Findings

**Blocking: none.**

**Medium: none.**

**Nits (no action required to merge):**

1. docs/USING.md:170 - grammar: "the next request restarts **a** ended engine" should be "an ended engine".
2. tools/saguaro/rename_rules.py:344-353 (comment) and REPORT-rel-1311-checks.md section 2 step 3 - imprecise
   mechanism: the comment says the QFN engine's texts are kept "by INTERNAL_SKIP_PATHS", but
   INTERNAL_SKIP_PATHS (rename_rules.py:421) only stops the *internal* family before engines/qfn/; the settings and
   prefix families still sweep engines/qfn (the table's own comment at rename_rules.py:418-420 says so), and
   `engines/qfn/tests/prefill/tuning_header_arch_family_test.cpp` is in fact flagged (scratch/v1310_changed.txt).
   The EXC_TEXT entries are what mask those texts, not INTERNAL_SKIP_PATHS. Outcome unaffected (all three tools'
   `--check` rc 0, tests green), but the comment could mislead a future reader about which layer does the work.

**For the manager (disclosed, not findings against the coder):**

- REPORT-rel-1311-checks.md is committed, so it is the sixth tracked task file for test_no_task_files_tracked until
  the release commit untracks them all (report open question 1; remedy `git rm --cached REPORT-rel-1311-checks.md`
  if the plan's "untracked" line is to be honoured instead).
- GPU work: this change touches no GPU code and ran no GPU test, so nothing is added to the manager's list;
  int-1311e's list (REPORT-int-1311e.md section 6) stands unchanged.

## Brief's check list

- **Correctness bugs:** none found. The docs row matches the handler; the EXC_TEXT regexes are narrow and their
  claims spot-verified (ports.py:224, SETTINGS.md:2452, glm_model.cu:2322, test_legacy_env_warn.py:110-116,
  test_paul_kv_180k.py:245); the skip guards import exactly the modules the tests need.
- **Behaviour with the feature OFF unchanged:** the diff touches no runtime path at all - one docs row, one test
  map entry, rename-tool rule-table entries, and two test-file import guards. Every runtime module is byte-identical;
  the OFF path cannot change.
- **Locks / threads / stdout interleaving:** nothing concurrent changed (the /slots handler's FIFO use at
  serve/server.py:10755 is pre-existing and untouched). N/A.
- **Generated file:** serve/qfn_engine.py is not in the diff. Note for the record: this tree has no
  engines/qfn/serve/ and no tools/saguaro/extract_qfn_engine.py (verified), which the report discloses; moot since
  the generated file was not touched.
- **Tests really exercise the change:** yes - see the run table; test_api_doc fails without either half of item 1,
  test_rename_upstream's RealTree runs the tool over the tree the entries protect, and the skip paths were exercised
  (skips with reasons; ShardCheck still running).
- **No test changed from answered to refused/fails, no weakened assertion:** correct - the only test edits are the
  added PREFIX_ROUTES entry and import guards + skipUnless on classes that previously ERRORED at import (the plan's
  own required remedy); no assertion was altered or removed.
- **Paths outside the repo / secrets:** none in the diff, the report, or the commits (only in-tree paths; no keys).
- **Commit hygiene:** four commits, one per file-changing plan step, each naming only its own files; no
  Co-Authored-By / Claude-Session / Assisted-by trailers (checked with `git log --format` trailers); working tree
  clean.

Rules checked: none touched (this diff changes no SPEC rule - docs, test-rule table and test skip guards only; note
plans/arch-next/SPEC-saguaro.md and tools/review_lint.py are not present in this tree).