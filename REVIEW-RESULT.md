# REVIEW-RESULT.md - int-p6a review (read-only; this file is the only one written)

VERDICT: MERGE-WITH-NITS

Review of `git diff 8136ddd99080d235aed6b12d7c31070089edbab7..HEAD` (44 commits: the five scripted merges of
the reviewed P6 branches, then four fix commits `780e7cab31`/`2de085eb9d`/`a1d073cd2d`/`c26f1f8a60`, then the
report `638d0956e5`; 44 files +11109/-1859) against PLAN-int-p6a.md and REPORT-int-p6a.md. Working tree clean
at review start (only `.merge-rc` and `MERGE-STATUS.md` untracked, the report's O3). All runs CPU-only, inside
the worktree, one at a time, `CUDA_VISIBLE_DEVICES=` and `TMPDIR=scratch/review`: the report's fix-relevant
modules re-run here (serve.test_starting 24 OK, tools.test_check_env_ban 11 OK, tools.test_cfg7_completeness
15 OK, tools.test_gen_tuning_table 17 OK, tools.test_rename_upstream 37 with only the two documented
pre-existing failures, tools.test_settings_mapping 18 OK, tools.test_api_doc 4 with the one documented
pre-existing failure), plus the two CLIs (`tools/check_env_ban.py` rc 0 - 3115 reads / 2262 pairs, the
report's counts; `tools/saguaro/rename_env.py --check` CHECK OK with `STRATA_FLAGS [exception list,
identifier]`, the precedent's shape). No GPU: no CUDA/HIP binary, no engine, no nvidia-smi; the P6 diff
carries no GPU code (verified: `engines/`, `src/`, `include/`, `tests/`, `CMakeLists.txt`, `runtime/`,
`bench/`, `serve/qfn_engine.py` all 0-line vs the base). No path outside the worktree read, listed or
written; outputs under `scratch/` only.

## Verdict

**MERGE-WITH-NITS.** Every plan item is carried (table below); the five merges are the plan's five at the
plan's tips, p6-names-classify is not merged, the only conflict was resolved by the house agent-file rule and
disclosed, the pre-existing set is listed not fixed, and no shipped behaviour changed: the whole diff's only
runtime code is the one-line old-form deprecation note (serve/server.py:12737-12738, saguaro.py:15560-15563),
additive and None when no old form is in use (pinned by tools/test_settings_mapping.py, 18 OK re-run here),
so feature-OFF paths are byte-identical. No test weakened: the three pin adjustments keep their pins' meaning
(verified individually below) and the test_starting fix changes no assertion. `serve/qfn_engine.py` 0-line
diff - the generated-file rule is honored by non-touch. One nit (the report header's "three merge-induced
breakages" vs its own four fixes) and the observations the report itself lists for the manager.

## Plan conformance

PLAN-int-p6a.md's items, each against its commit(s):

| # | Plan item | Status |
|---|-----------|--------|
| 1 | Merge `saguaro/q1-p6-settings-complete` (passed review, tip `a8e63bb182`) | done - `ea9f955b54`, parents `8136ddd990` + `a8e63bb182` verified |
| 2 | Merge `saguaro/q1-p6-cfg7-completeness` (tip `567070bc99`) | done - `5060036311`, parents verified |
| 3 | Merge `saguaro/q1-doc-settings-toml` (tip `7c0b1482bd`) | done - `6f4847d61b`, parents verified |
| 4 | Merge `saguaro/q1-p6-tuning-tomls` (tip `bafa68be2f`) | done - `72643e3f93`, parents verified |
| 5 | Merge `saguaro/q1-p6-calibrate-driver` (tip `6485dd0d92`) | done - `f35f2fe5b5`, parents verified |
| 6 | NOT merge `saguaro/q1-p6-names-classify` (deletions wait for Ken) | done - `78ceac1f6f` is not an ancestor of HEAD (`git merge-base --is-ancestor` says no) |
| 7 | Conflicts: keep both sides' intent; a check failing also on int-14b is listed, not fixed | done - the combined diffs (`git show --cc`) are empty for merges 1/2/4/5 (clean merges); the one both-sides conflict, `REVIEW-RESULT.md` in merge 3, was resolved by the house agent-file deletion rule and disclosed (report O1); the pre-existing set is listed in REPORT §5 and not fixed - I re-checked the two re-run logs (`scratch/merge/serve-tests-rerun.log`: Ran 2065 OK skipped=24; `scratch/merge/tools-tests-rerun.log`: Ran 3277, failures=5 + errors=2 + skipped=33) and their seven failure/error records are exactly the base's documented set (REPORT-int-14b.md items 1-6; `test_api_doc`'s `POST /slots/` at serve/server.py:10447 re-verified) |
| 8 | Agent's part: fix the merge-induced breakages the scripted merge left | done - four commits, one per breakage: `780e7cab31` (serve's page-answers vs the tee'd deprecation note - serve/test_starting.py:378-382 adds `SAGUARO_SERVER_LOG=0`, the existing terminal-only mechanism at serve/server.py:12727-12732; no assertion changed), `2de085eb9d` (env ban's two sites - config/env_reads_allow.txt:2225's one pair changed file, the moved read at tools/calibrate_driver/glm.py:259 verified byte-identical code; the plant at tools/test_cfg7_completeness.py:607 assembled apart, its assertion unchanged), `a1d073cd2d` (tuning pin's allowed set + one named file, tools/test_gen_tuning_table.py:216-224 - the seam reads no tuning value: `kTuningAbi` has 0 occurrences in the generator and the committed header, and tools/test_calibrate_driver.py's Abi test pins "pending"), `c26f1f8a60` (rename gate's false positive - tools/saguaro/rename_rules.py's EXC_TEXT entry, the `67e58852df` precedent verified in history) |
| 9 | Confirm the five load flakes by alone re-runs | done - the merge run's logs carry exactly the five (2 serve RealStart/RealCrash timeouts + p40's ctrl-C trap + the two setup_tui ones); each module passes (re-verified here for test_starting), and the final full re-run logs show them passing under load |
| 10 | `REPORT-int-p6a.md` untracked | done with a disclosed deviation - committed at `638d0956e5` (force-add past the shared info/exclude), disclosed as the report's O2 following the house precedent (REPORT-int-14b.md and int-p3a's are committed the same way) and the run brief's "until its report is committed"; the report exists, is complete, and maps every run to its commits |

No item is absent, and none the coder deferred: the pre-existing failures listed not fixed are the plan's own
rule (item 7), not a deferral of plan work.

Rules checked: CFG-1, CFG-2, CFG-5, CFG-6, D-001, D-005, D-024, D-027, VER-6, R24 (the rule ids the merged
branches' plans/reports cite; `plans/arch-next/SPEC-saguaro.md` and `ref/SPEC-saguaro.md` are absent from this
worktree, as the p6-tuning-tomls review recorded - the ids are taken from the in-tree plans and the merged
branches' own reviews).

## Findings (by severity)

None blocking. Nothing in the diff is a correctness bug, a weakened test, a behaviour change with the feature
off, a generated-file violation, a lock/thread/stdout hazard, an out-of-repo path or a secret.

Nits:

- N1 - REPORT-int-p6a.md's header (lines 4-5) says "three merge-induced breakages fixed" while its own section
  3 carries four fixes, one per breakage (3.1-3.4), and the merge run's logs confirm four (serve's
  page-answers FAIL, plus the tools run's `test_the_tree_passes_today`, `test_nothing_reads_the_header_yet`
  and `test_env_check_does_not_see_the_test_module_fixture` - the other merge-run failures are the five
  flakes and the pre-existing set). A wording slip in the report only; the substance is right.

Observations for the manager (the report's own O-list, verified and left as it stands):

- O1 - the scripted merge took `REVIEW-RESULT.md` out of the tree at merge 3 (`6f4847d61b`'s combined diff
  shows the deletion; merges 1-2 replaced it with the merged branches' own records). The int-14b review's
  record survives only in history (`8136ddd990`). Restoring it would add a root `REVIEW-*.md` to repo_tidy's
  already-failing list - the manager's call.
- O3 - `MERGE-STATUS.md` and `.merge-rc` left untracked (the scripted merge's working files; int-p3a's run
  left them the same way).
- O4 - the p6-settings-complete review's F1 rides on: `config/settings.toml`'s enumeration does not cover the
  QFN engine's hand-set config keys (the `drafting` read at serve/qfn_engine.py:4063 and the `mtp` handling
  at :4074-4077 - the report's cite ":4063/4076" lands inside those blocks); dormant in this tree, a real gap
  against the branch's completeness claim, fix needs a schema decision.
- GPU work owed to the manager (report §8, none new): the full CUDA build and the HIP gfx906 build on the
  merged tree, the route-allocs CPU test binaries under `TAB`/`--wrap`, the on-card Ledger table, the
  reconcile run's exact sources, and the engine's `settings_file_test` under its ctest seat - all unchanged
  from `8136ddd990` (this tree's engine sources are byte-identical to the base's). None run here.

## What I checked, beyond the plan's items

- **The merges are the reviewed tips.** Each merge's second parent is the branch tip the plan names, the
  branch content is intact in the result (the merge-vs-parent2 diffs touch only the dropped agent files -
  `REPORT-*.md`/`FIX-REPORT.md`/`REVIEW-RESULT.md` - plus the first-parent side's own files), and the
  combined diffs of merges 1/2/4/5 are empty: no evil merges, no silent conflict resolutions.
- **Feature OFF unchanged.** The diff's only runtime code is the deprecation note (serve/server.py:12737,
  saguaro.py:15560); `deprecation_note` returns None when no old form is in use, pinned by
  tools/test_settings_mapping.py (18 OK re-run here). The three real configs carry no old form (the
  p6-settings-complete and p6-cfg7 reviews verified; none of their `replaces` forms is present). No other
  runtime file moved: the fix commits touch one test file, one generated allowlist and one exception list.
- **Generated files.** `serve/qfn_engine.py` 0-line diff vs the base (the report's "the generator route is
  absent by design" verified: `3b064de7d9` made it the source). `config/env_reads_allow.txt` changed via the
  documented `--write` regeneration - the diff is exactly one pair changing file, and the CLI re-run here
  reports the same 3115/2262 counts. `docs/SETTINGS.md`'s generated section is pinned by
  tools/test_gen_settings_doc.py (run green on the branch reviews; unchanged since).
- **The four fixes keep their pins' meaning.** 3.1: the test still pins /health tracking the engine log's
  line (the assertion is untouched; only the server's own tee is suppressed - the note itself is pinned by
  test_settings_mapping). 3.2: the planted-read test still asserts the gap (`gaps == [("serve/server.py",
  "SAGUARO_PLANTED_READ")]`, tools/test_cfg7_completeness.py:609) - only the fixture literal is assembled
  apart, the house pattern. 3.3: the pin still fails on any file but the generator, this test, the header and
  the one named file - and the named file reads no tuning value (verified: `kTuningAbi` 0 occurrences in
  tools/gen_tuning_table.py and include/saguaro/config/tuning_table_generated.hpp; the Abi test pins
  "pending" with the with-a-value and OSError paths). 3.4: `rename_env --check` is CHECK OK with 0
  renameable uses and the entry reports `[exception list, identifier]`; the exception is the same mechanism
  and shape as the `67e58852df` precedent (verified in history).
- **Tests really exercise the change.** The re-run of the five fix-relevant modules is green (counts above);
  the tools re-run log's seven failure/error records match the base's documented set one for one, so nothing
  merge-induced remains unfixed and nothing pre-existing was fixed away.
- **Locks/threads/stdout.** No new lock, no thread, no handler change anywhere in the diff; the note is one
  `print(..., flush=True)` on the main thread under the existing StampedStdout/tee (serve/server.py:12724-
  12738), the branch review's stdout analysis stands.
- **Hygiene.** No paths outside the repo and no secrets in the diff (scanned); scratch/ is gitignored
  (.gitignore:22); every commit is single-author with no Co-Authored-By/Claude-Session/Assisted-by lines
  (grep over the range: 0).

## House-rule compliance of this review

REVIEW-RESULT.md the only file written and committed (force-added past the shared info/exclude that names it,
line 42, the house way); no code edited; no GPU, no engine, no nvidia-smi; no path outside the worktree read,
listed or written (the one allowed absolute path: /opt/llm/saguaro/.venv/bin/python); the report's named test
modules run one at a time; no sub-agents; no questions asked; relative paths only; no cd, no cd .., no git
stash, no pkill -f/pgrep -f, no git add -A; no attribution lines.