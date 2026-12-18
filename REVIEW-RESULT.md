VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT - attr-changelog-history (job A5: delete the carried upstream Maya changelog)

Read-only review of `git diff 16db01c3afc789de9333b71beee67760b140a1d2..HEAD` against PLAN-attr-changelog-history.md,
ref/PLAN-maya-attribution.md (job A5 row + §2e) and ref/DECISIONS-ken-maya-attribution.md (Q1). Two commits in range:
`1da662568f` (CHANGELOG.md, -2216/+0) and `58cc9a3c03` (REPORT-attr-changelog-history.md, +167). Docs-only: no code, no
build input, no GPU. The change is correct and conforms to every required plan item; the findings below are report-prose
nits and observations, none blocking.

## The change, verified (file:line)

- **The cut is exact.** CHANGELOG.md loses lines 2249-4464 of the base - the blank line before the carried-history
  heading, the `## [UNRELEASED]` heading (base :2250), the 86 upstream `## v*` sections, and the
  "Support Project Maya: buymeacoffee" link (base :4441) - to end of file. `git diff --numstat` = `0 2216 CHANGELOG.md`
  (zero insertions); single hunk `@@ -2246,2219 +2246,3 @@`.
- **The kept prefix is byte-identical.** `git show 16db01c3af:CHANGELOG.md | head -2248 | cmp - <(head -2248
  CHANGELOG.md)` passes; file is now 2248 lines (was 4464) ending with a trailing newline at CHANGELOG.md:2248. Q1 /
  the binding "leave our released Saguaro entries unchanged" holds - released entries 1.3.10 down to 1.2.1 and the
  intake records are untouched.
- **Counts match the report and the reference inventory.** maya lines 355 -> 99; buymeacoffee 1 -> 0; upstream
  `## v<digit>` headings 86 -> 0; `## [UNRELEASED]` 1 -> 0; deleted-range `maya|peasant|mw00|buymeacoffee` = 256 (the
  ref plan §2e figure). The 99 remaining Maya lines sit at CHANGELOG.md:9, :15-20 (the `## Saguaro` intro) and :22-2248
  (released entries + intake records).
- **Only CHANGELOG.md changed in the tree** (plus the required report). `serve/qfn_engine.py` and every engines/ file
  untouched - the generated-file route was not needed. No test file changed: nothing weakened, skipped or edited, so the
  "test changed from answered to refused" rule is not triggered.
- **Scripted with --check.** scratch/strip_carried_changelog.py finds the single `## [UNRELEASED]` heading, refuses if
  absent or non-unique (scratch/strip_carried_changelog.py:28-29), takes the preceding blank line (:31-32) and
  re-checks. I re-ran `--check`: rc 0, and it is idempotent.
- **CHANGELOG readers.** No file under tests/, src/, include/, runtime/, engines/, cmake/ or CMakeLists.txt reads
  CHANGELOG.md (grep empty - the report's claim holds). The two readers of the kept region pass; I re-ran both,
  CPU-only, TMPDIR under scratch/ (logs scratch/review-*.log):
  - `serve.test_update.Pieces.test_version_file_is_the_changelog_s_release` - reads the first `### Saguaro` heading,
    serve/test_update.py:117 -> CHANGELOG.md:22, kept: **OK**.
  - `tools.test_docs_new_engines` (7 tests) - incl. the speed figures it pins, which all sit in the kept region at
    CHANGELOG.md:139, :1029, :2174, :2178, :2229, :2235: **OK**.
  - tools/calibrate_ds4_tp.py:124 and tools/calibrate_mm3_prefill.py read only the first `n*6` chars (far inside the
    kept region); bench/hy4/make_prompts.py:15 appends the whole file but takes the first `n` tokens of docs+CHANGELOG
    (docs/*.md dominate) - neither is affected. None is a test; none named by the plan.
- **Suites.** The coder's full named-suite runs are in scratch/ and match the documented pre-existing set, which I
  spot-checked by name: serve 2138 tests / 0F / 0E / 24 skipped / rc 0 (scratch/serve-suite.log); tools 3188 tests,
  3148 ok / 33 skipped / 5F + 2E rc 1 = the documented set name for name - test_glm_oracle + test_shards (import
  errors, ref/ sources this worktree does not carry), test_rename_upstream x2, test_api_doc.test_no_unmapped_route_families,
  test_repo_tidy.test_no_task_files_tracked, test_setup_ling.test_model_step_checks_the_sha256 (scratch/tools-suite.log).
- **test_repo_tidy is pre-existing, not new.** It was already red at the base: 7 tracked task papers
  (REPORT-int-14b/p3a/p3b/p3c/p3d.md, REVIEW-RESULT.md, docs/REVIEW-LINT.md). This report's commit adds an eighth
  (REPORT-attr-changelog-history.md), the same category, disclosed at REPORT:143-145. Not a regression.
- **Commit hygiene.** Both messages are plain descriptions on named paths; no Co-Authored-By / Claude-Session /
  Assisted-by trailers (checked both commits); no push. No secrets in the diff (the only "token" hit is the phrase
  "token corpus"). The only absolute paths in the diff are the report's own compliance disclosure and the allowed venv
  python; no path outside the worktree is read or written.
- **Not applicable:** locks/threads/stdout interleaving and "feature OFF byte-identical paths" - there is no code path
  here; the docs-only analogue (kept content byte-identical) is verified above.

## Findings by severity

### High / medium

None. No correctness bug, no required plan item skipped, no test altered, no GPU work.

### Nits (report prose; the change itself is unaffected)

1. **REPORT-attr-changelog-history.md:13** says "The file now ends at the last bullet of `### Saguaro 1.2.1`". It does
   not: CHANGELOG.md ends at :2248 inside `### Two more engines: Hy4-Flash and Inkling 2 Mini (2026-11-21)`
   (CHANGELOG.md:2221). `### Saguaro 1.2.1` is at CHANGELOG.md:1900, and the intake-record sections :2151-:2248 come
   after it. The cut is correct; only this description is off.
2. **REPORT-attr-changelog-history.md:36-37** says the 99 remaining Maya lines "are all in the released Saguaro
   entries". Seven of them (CHANGELOG.md:9, :15-20) are in the `## Saguaro` intro, not a released entry. The report
   does treat the intro separately at :43-49, so this is a wording slip, not a missed item.

### Observations (no action required)

3. The strip script lives in scratch/ and is not committed (the job's file set is CHANGELOG.md alone). Binding item 7
   asks for "a tools/saguaro/rename_*.py-style script with --check"; the script is in that style with --check, and the
   CHANGELOG.md-only file set is what keeps it out of tools/saguaro/. Disclosed at REPORT:19-23. Reasonable; the manager
   can ask for it under tools/ if they want the tree to carry the generator.
4. The optional light pass over the released entries was not done, per the binding "Leave our released Saguaro entries
   unchanged (Q1)" (REPORT:146-148). Correct - it is optional and Q1 keeps the released entries; not a gap.
5. The dangling intro sentence at CHANGELOG.md:20 ("Everything below the next section is upstream Project Maya history")
   points at the deleted section until A1 lands. That is A1's file set and A5's collision rule forbade touching it; the
   report flags it as its open question 1 (REPORT:136-142). In the plan's order (A1 before A5) the intended merge order
   never shows the dangling state. Correctly left alone.

## Plan conformance

Every numbered item the PLAN (PLAN-attr-changelog-history.md) and the refs it names as binding (ref/PLAN-maya-attribution.md
job A5 + §2e; ref/DECISIONS-ken-maya-attribution.md Q1) require. No PLAN-UPDATE or RCA file is named; none exists in the tree.

| # | required item (source) | status |
|---|---|---|
| 1 | Do job A5 exactly as ref/PLAN-maya-attribution.md's job table - file set CHANGELOG.md :2250-end, "collides with: the top-of-file hunks only: no overlap", scope for NOW (PLAN:3-5; ref A5 row) | done (1da662568f) - only the CHANGELOG.md tail cut; top-of-file untouched |
| 2 | MIT minimum: never alter copyright lines or permission text; never claim authorship; Strata before Maya (PLAN binding) | done - LICENSE/permission text untouched; the change only removes naming |
| 3 | Do not touch LICENSE, LICENSES/, NOTICE.md (A1), CONTRIBUTING.md, or another A-job's files (PLAN binding) | done - only CHANGELOG.md + the A5 report changed |
| 4 | Quant ids Maya-L/M/S/XS/S24/S-v2 stay as ids (Q2): strip only owner prose (PLAN binding) | done - no quant id touched; released entries unchanged |
| 5 | Commit messages: plain description, no attribution lines; named paths only; no push (PLAN binding) | done (1da662568f, 58cc9a3c03) - checked, no trailers, named paths |
| 6 | Delete the carried upstream changelog from the carried-history heading to the end, incl. the buymeacoffee link; leave released Saguaro entries unchanged (Q1) (PLAN binding; ref §2e) | done (1da662568f) - 2,216 lines cut, kept prefix byte-identical |
| 7 | Scripted where mechanical, a tools/saguaro/rename_*.py-style script with --check (PLAN binding) | done - scratch/strip_carried_changelog.py with --check (rc 0, idempotent); kept out of tools/saguaro/ by the CHANGELOG.md-only file set, disclosed (see observation 3) |
| 8 | CPU suites the plan names stay green at their documented pre-existing set (PLAN binding; ref A1 item 7 names tools + serve) | done - serve 2138/0F/0E/24S rc 0; tools 3188 at the documented 5F+2E set; both CHANGELOG readers re-run OK by me |
| 9 | REPORT-attr-changelog-history.md: counts before/after, what was left and why (PLAN binding) | done (58cc9a3c03) |

Rules checked: none touched - docs-only CHANGELOG.md deletion; plans/arch-next/SPEC-saguaro.md is not present in this
worktree, and removing carried changelog lines exercises no code/build SPEC rule.

## GPU work owed to the manager

None from A5. It is a markdown deletion: no GPU test, no engine, no build input. The coder ran nothing that uses a GPU
(no CUDA/HIP binary, no engine, no nvidia-smi in either suite log). The standing int-p3d card list is unchanged by this
commit. ctest was not run and need not be: the diff has zero build-input delta, and the plan names only the serve and
tools suites for a no-build docs job (the report discloses this and carries int-p3d's 99/99).

## Reviewer notes

- I ran only the two CHANGELOG-reading test modules as targeted checks (serve.test_update.Pieces
  .test_version_file_is_the_changelog_s_release; tools.test_docs_new_engines), CPU-only with CUDA_VISIBLE_DEVICES= and
  TMPDIR under scratch/; logs in scratch/review-serve-update-changelog.log and scratch/review-test-docs-new-engines.log.
  The full named suites were run by the coder; I verified their logs match the documented pre-existing set and
  re-checked the failing names one by one.
- This review replaced the int-p3d REVIEW-RESULT.md that the base carried (the file is the current review's output).