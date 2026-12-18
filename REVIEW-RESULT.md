VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT - attr-docs (job A2 of the Maya attribution plan)

Read-only review of `git diff 16db01c3afc789de9333b71beee67760b140a1d2..HEAD` (19 files, +229/-297:
five content commits e01d866e3a, 51fd5a47ac, 2380e4fe59, e4674bd0ee, c2e9c12d3f + report commit
a90a0be230) against PLAN-attr-docs.md, REPORT-attr-docs.md, ref/PLAN-maya-attribution.md's A2 row and
ref/DECISIONS-ken-maya-attribution.md (Q1-Q13). Every checkable claim re-verified first-hand; the
coder's suite logs (scratch/tools_suite.log, scratch/serve_suite.log) checked against the documented
baseline. Working tree clean at review time. Verdict MERGE-WITH-NITS: no correctness bug - the change
is docs-only (docs/*.md, the six bench/results/MAYA-*.md, one deleted doc, the card draft, the seed
README, the report); no code, no generated file, no test touched; behaviour cannot change; the credit
prose is out of the job's file set and every remaining Maya line there is an id, a build name, a metric
name, the pinned log name or another job's quoted comment, as the report classifies. The nits are
disclosure gaps in the report, not tree defects.

## What was verified (first-hand)

1. **Diff scope and commit hygiene.** `git diff --stat` = exactly the 18 paths REPORT-attr-docs.md:51-54
   lists plus the report; per-commit `--name-status` shows named-path commits only (no stray file, never
   `git add -A`); no Co-Authored-By / Claude-Session / Assisted-by trailers over the range (grep rc 1);
   the branch has no upstream and no remote ref (nothing pushed). docs/BENCHMARKS.md + docs/DGX_SPARK.md
   appear in two commits each (job 1 prose, job 3 dead-row sentence) - disclosed, consistent.
2. **Generated files / code.** `git diff --quiet 16db01c3..HEAD -- serve/qfn_engine.py` rc 0 (untouched);
   no code file of any kind in the diff, so the generated-file rule, the feature-OFF byte-identity rule,
   the locks/threads/stdout rules are all vacuously satisfied - nothing to nest, nothing to interleave.
3. **Credit prose gone from the job's file set.** `git grep -i -E 'project maya|peasant smith|
   buymeacoffee|\bmw00\b'` and `git grep -P "Maya's|by Maya|maya\.py|peasantsmith(?!/)"` over docs/*.md
   minus the excluded/A2b/history sets, the six bench MAYA pages, MODEL_CARD.md, the seed README and the
   issue template: **zero hits** - the report's claim (REPORT-attr-docs.md:68-70) holds. Every remaining
   in-scope Maya line eyeballed and classified: MAYA_*/maya targets/include\/maya paths/maya:: (AMD_RDNA4,
   METAL, AMD_EXPERT_KERNELS, GLM5-FLASH, HY4_PP, EXL3_*, ds4-skip-unpicked - A9/A11), quant ids (GLM_MMQ_CORRECTNESS:27,
   S3-9070:12, MI50_VALIDATION, the bench pages), `maya:` metrics (RESPONSES.md:272, ds4-draft-timing - A10),
   the `STRATA_`/`MAYA_` env-key sentence (RESPONSES.md:246 - A9/A10), maya-setup.log (TESTING.md:55 - A3),
   the verbatim code-comment quote (S3-9070-CPU-LANE.md:16 - A4). Matches Q2/Q5/Q13 and the A3/A4/A9/A10/A11
   ownership the plan's job table assigns.
4. **Counts.** Per-file before->after spot-checked exactly against the report's table (REPORT-attr-docs.md:71-76):
   BENCHMARKS 118->9, MI50_VALIDATION 39->32, LING 13->11, MAYA-S 9->7, DGX_SPARK 7->6, MODEL_CARD 7->5,
   seed README 4->3, AMD_UPSTREAM 3->2, UPSTREAM 20->0 (`git grep -c -i -E 'maya|peasant|mw00'` at base and HEAD).
5. **Q6 (docs/UPSTREAM.md).** Deleted: 88 lines at base, the intake guide naming mw00/project-maya (git show).
   No in-scope file linked it at base (git grep at 16db01c3af). HIP_PEER_PREFILL.md:48's two LostVector/project-maya
   URLs are now plain "upstream PR #15 / #35 / #38"; no upstream-repo URL remains anywhere in the job's file set
   (the remaining project-maya/mw00 hits repo-wide are all in A1's files - README/NOTICE/FUNDING/CHANGELOG -
   the excluded docs, A2b's list, code comments for A4, or user-data paths that must keep reading
   ~/.config/project-maya - saguaro.py:6835-6836, src/core/expert_source.cpp:1375-1376; all disclosed).
   Strata-before-Maya: no in-scope line names both projects (git grep rc 1); AMD_UPSTREAM.md:3 names Strata
   only, v1.0.4's sha 70e0746 kept (Q5). The report's link list has one gap - finding N1.
6. **Q7 (BENCHMARKS).** The whole "Reported by users" section went; every deleted row's Release column is a
   v1.0.x/v1.1.x Maya release (or "before v1.0.30/v1.1.17" with an old-tracker issue) - the section's own
   line said as much. "Measured on Saguaro" keeps every row (docs/BENCHMARKS.md:24-53; the community rows
   there are Saguaro 1.2.x/1.3.x, :34-42); the new intro (:5-7) describes only what remains. **Branch-contact
   check re-run first-hand**: all ten named colliding branches (saguaro/q1-docs-speeds-refresh, q1-int-1312c,
   q1-int-14d, q1-int-p8a, q1-p11-server-split-e/-f, q1-p4-unit-7, q1-int-p11b, q1-int-p6c,
   q1-doc-p6-settings-guide) plus q1-gh-speed-reports show **0** commits touching docs/BENCHMARKS.md not
   already in HEAD; a full sweep of all 1575 local branches shows the only ones carrying unmerged
   BENCHMARKS commits are the dead dev-era set the report names (batch129*, mp5-metal-yarn, p126b-readme,
   u92*, test/p125-card*). The binding clause's "check - then handle now" reading is sound.
7. **Link integrity after the deletions.** No file links the deleted section or its anchors (`git grep
   'reported-by-users'` rc 1); the #how-fast-is-it and #measured-on-saguaro anchors survive (page title +
   kept section), so the two excluded docs citing deleted rows (docs/SETUP.md:11 #212/#214/#479/#504,
   docs/DGX_SPARK_BUILD.md:97,104 the 16.5 tok/s row) still resolve - disclosed as open question 3
   (REPORT-attr-docs.md:153-158) for their owners (docs-speeds-refresh / A2b). DGX_SPARK.md:186-187's
   rewritten sentence states the earlier measurement without the dead link (numbers kept; see N3).
8. **The stale-command fix.** MI50_VALIDATION.md:162-163's `python maya.py` commands are now
   `./saguaro.sh --backend hip --config ... --bench/--report` - the launcher form matches the repo's
   usage (AMD_SAGUARO/DGX_SPARK); the file is saguaro.py since the rename. Accurate.
9. **LING.md:118's "from Hugging Face"** is factual: tools/ling/download.json:14-23's vision entry
   downloads Ling-3.2-air-mmproj-BF16.gguf from a HF repo (vision/ folder at a pinned revision) by size +
   sha256; the repo id stays in the data file (Q2/Q4 - download.json is data, and Q2's per-model
   replacement list is A3's owed report, disclosed at REPORT-attr-docs.md:100-104).
10. **The card and the seed README.** MODEL_CARD.md loses `quantized_by: peasantsmith` and the
    `project-maya` tag (Q4); license/base_model/quant id/tool paths kept. data/hy4-hot-seed/README.txt
    keeps v1.1.75 and the Maya-XS/M/S/L data-file ids, drops the owner name (Q2/Q5).
11. **The untouched ISSUE_TEMPLATE is right, not skipped.** .github/ISSUE_TEMPLATE/test-report.md:26's one
    Maya hit is `maya-setup.log`, pinned by tools/test_docs_testing.py:39,52 (run alone here: 4 tests OK)
    and owned by A3 per the plan's own A3 row ("maya-setup.log -> saguaro-setup.log (+ docs that name it)"
    and the inventory's d-table). Touching it in A2 would have broken a pin for a rename that is not A2's.
12. **Tests.** The coder's logs cover the final content state (content commits 12:51-13:02; tools log
    finished 13:21, serve log 13:43, report commit 13:52 - the only later addition is the report itself).
    tools: Ran 3188 in 706.4s, 5F+2E+33S - the documented pre-existing set exactly (the int-p3d record at
    16db01c3af names the same seven: glm_oracle+shards importers, rename_upstream x2, api_doc, repo_tidy,
    setup_ling). Verified in the log: the two rename_upstream failures flag only stale STRATA names in
    files this job never touched (docs/design/arch14/D-handshake.md, include/maya/*, runtime/*,
    engines/qfn/tests/prefill/*, tools/card_tests/*, tools/host_mem.py, docs/SETTINGS.md, ...) and
    case-sensitive "UPSTREAM" appears 0 times in the log; test_rename_upstream.py:191 uses the
    docs/UPSTREAM.md path as a plain string (skip-list assertion, no existence check), and
    tools/saguaro/rename_rules.py:388-389's entries are strings - the deletion breaks nothing there, as
    claimed. repo_tidy: the suite log shows the seven pre-existing names; re-run here on HEAD it flags
    exactly those seven plus REPORT-attr-docs.md (scratch/review-attr-docs/repo_tidy_alone.log) - the
    disclosed Q12 shift, open question 9 verified. serve: Ran 2138 in 1023.3s, OK (skipped=24), zero
    FAIL/ERROR lines - the documented baseline exactly. The two importers' errors are the documented
    ref/-absent modules (tools/test_glm_oracle.py:29 `from glm import Glm5Next` - ref/ exists in this
    worktree but holds only the two attribution papers, no glm.py; same category as the base record).
    ctest not run: no build tree exists in this worktree (ls build* -> nothing) and the diff has zero
    code delta; the plan's own A1 precedent ("no build needed (no code change)", ref/PLAN-maya-attribution.md:318)
    applies - disclosed at REPORT-attr-docs.md:110-112. Accepted.
13. **No secrets, no outside-repo paths.** The full diff scanned for key/token/password/private-key/
    Bearer patterns: none. Added lines carry no absolute host paths (the only `/opt` string in context is
    MI50's pre-existing /opt/rocm line; the report's own /opt/llm/saguaro/.venv/bin/python mention is the
    documented venv python). No paths outside the repo were read or written by the job (the exclude file
    was consulted only through git check-ignore, which prints its rules - same as the house record).

## Findings

**N1 (LOW, disclosure - to the manager).** REPORT-attr-docs.md:148-152 (open question 2) lists where links
to the deleted docs/UPSTREAM.md remain, but the list is incomplete: **src/ds4/ds4_gguf.cu:1355** ("taken
OPT-IN (docs/UPSTREAM.md section 6...)") and **tools/card_tests/ds4_w4a8_kl.sh:8** ("docs/UPSTREAM.md
section 6...") also cite it. Both are comments in files A2 correctly did not touch (src/ is A4/P7's set;
card_tests is A4's tools half), so nothing in the tree is wrong - but the manager's handoff should carry
these two with the ROADMAP-*/DIVERGENCE/legacy-names/rename-tools entries. (For completeness:
docs/triage/TRIAGE-upstream-prs-20261124.md:4,210 cites `ref/UPSTREAM.md`, a different path that was never
in the repo - triage history, out of scope.)

**N2 (INFO, report inaccuracy - pre-existing, unrelated to the diff).** REPORT-attr-docs.md:131-132 claims
the setup_ling sha256 failure is "the documented ZFS-mtime flake; re-run alone ... : OK (scratch, 1 test,
rc 0)". That does not reproduce on this pool: the test fails **deterministically** in isolation here -
5/5 runs (whole file and single-test; scratch/review-attr-docs/setup_ling_sha256_alone.log). The failure
itself is the documented pre-existing set (the int-p3d record names the same test) and cannot come from
this diff (saguaro.py and tools/ are untouched). Mechanism, for the record: sha256_checked's VERIFIED
cache (saguaro.py:5272-5279) skips re-hashing when (size, mtime_ns) are unchanged; on ZFS the mtime_ns
can fail to advance between two same-size writes, so a corrupted same-size file passes the check
(tools/test_setup_ling.py:303-311 expects the SystemExit). What the records call a flake is deterministic
here - a pre-existing soundness gap in the verified-cache key, out of A2's scope (A3/A10 territory), but
the manager should know it is no longer intermittent on this pool.

**N3 (INFO, editorial).** docs/DGX_SPARK.md:186-187: the rewritten sentence keeps the numbers (16.5 /
~730 tok/s) but drops the community reporter's credit (@ericoh88) along with the deleted v1.1.15 row. The
MIT floor is about Maya/Strata, not community credits; whoever re-points that measurement (A2b /
docs-speeds-refresh, per open question 3) may want to restore the attribution.

**N4 (INFO, report inaccuracy - no impact).** REPORT-attr-docs.md:48-49 says the report was "committed
with -f: REPORT-attr-docs.md is on the shared exclude". `git check-ignore` now shows the file is **not**
ignored (the exclude lists PLAN-attr-docs.md and ref/ only, as the report also says), so the -f was at
worst unnecessary. The report is tracked either way, and the only consequence - repo_tidy's list growing
to eight names - is disclosed (open question 9) and verified live.

**INFO (scripted clause).** PLAN-attr-docs.md:12-13 asks for "scripted where mechanical (a
tools/saguaro/rename_*.py-style script with --check)". The coder's position (REPORT-attr-docs.md:56-60):
the edits are prose judgment calls, not a rule-table rename (those jobs are A6/A9/A11), and the mechanical
part - the verification sweep - exists as scratch/attr_docs_check.py with --check/--counts (untracked
scratch, per house convention). The conditional is met as disclosed; the manager may waive the clause or
ask for the sweep script to be committed. No tree impact either way.

## Plan conformance

| # | Required item (source) | Status |
|---|---|---|
| 1 | Base int-p3d; job A2 exactly per ref/PLAN-maya-attribution.md's job table - its NOW file set, its collides-with list untouched (done: e01d866e3a, 51fd5a47ac, 2380e4fe59, e4674bd0ee, c2e9c12d3f; the diff is exactly the A2 NOW set - verified path by path) |
| 2 | Ken's answers Q1-Q13 applied where they bind A2 - Q2 ids stay/owner prose goes, Q4 bits+size not owner, Q5 version+sha kept, Q6 UPSTREAM.md gone + no upstream URLs in scope, Q7 BENCHMARKS rows gone, Q12 task papers untouched, Q13 big renames not done here (done - all re-verified; Q1/Q3/Q8-Q11 are other jobs') |
| 3 | MIT minimum within A2: LICENSE, LICENSES/, NOTICE.md, CONTRIBUTING.md untouched, no copyright or permission text altered, no authorship claimed, Strata before Maya wherever both are named (done - no in-scope line names both; the LICENSES/THIRD-PARTY half is A1's, disclosed as open question 1) |
| 4 | Do not touch LICENSE, LICENSES/, NOTICE.md, CONTRIBUTING.md or another A-job's files (done - 18 paths + report; excluded docs, A2b list, history sets and all A-job files verified untouched) |
| 5 | Quant ids Maya-L/M/S/XS/S24/S-v2 stay as ids; only owner prose stripped; quants described by bits/size (done - grep sweep: 0 credit-prose patterns, ids kept everywhere incl. the bench pages, MI50, MODEL_CARD, seed README) |
| 6 | Commit messages plain, no attribution lines, named paths only, no push (done - six commits verified: name-status clean, trailer grep rc 1, no upstream/remote ref) |
| 7 | Docs only, the NOW file set; A2b's files wait for int-14e + int-1312c + int-p6c (done - SETTINGS/FEATURES/TUNING/USING/WINDOWS/RELEASE-CHECKS untouched) |
| 8 | Q6: delete docs/UPSTREAM.md and drop links to it (done - file deleted, no in-scope link existed; every remaining link sits in another job's file; the report's handoff list omits two code-comment citations - N1) |
| 9 | Q7: delete BENCHMARKS rows measured on Maya releases, with the branch-contact check the binding asked for (done - whole section gone, every deleted row a Maya release; the check re-run first-hand over all named branches + a full 1575-branch sweep; handling-now reading of the binding clause sound) |
| 10 | Scripted where mechanical, with --check (done as disclosed - prose is not a mechanical rename; the --check/--counts sweep exists and was used; untracked scratch - INFO above, manager's call) |
| 11 | The CPU suites the plan names stay green at their documented pre-existing set (done - tools 3188/3148/33/5F+2E and serve 2138 OK/24S both verified against the logs and the base record; ctest inapplicable: no build tree, zero code delta, the plan's A1 precedent; the setup_ling alone-re-run claim does not reproduce - N2, pre-existing and unrelated to the diff) |
| 12 | REPORT-attr-docs.md: counts before/after, what was left and why (done - counts spot-checked exactly per file; the kept-line classification eyeballed and confirmed) |
| 13 | One review per job (ref plan's "Each job" clause) (done - this document) |

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md absent from this worktree - there is no
plans/ directory at all; the change is docs-only and no SPEC rule governs it. The binding sources actually
applied are PLAN-attr-docs.md, ref/PLAN-maya-attribution.md's A2 row + per-job clause, and
ref/DECISIONS-ken-maya-attribution.md Q2/Q4/Q5/Q6/Q7/Q12/Q13, each listed above).

## GPU work owed to the manager

**None.** A2 changes no code (docs + one deleted doc + two text/data files + the card draft); nothing was
built, no engine ran, no card work is needed or owed (the plan's order section: "No card time: no job
changes engine behaviour"; the report discloses the same at REPORT-attr-docs.md:137-139). This review ran
CPU-only too: two single-module tools runs (test_repo_tidy, test_setup_ling's sha256 test) plus log
verification; logs under scratch/review-attr-docs/; no GPU, no engine, no nvidia-smi, nothing built.

## Review process

REVIEW-RESULT.md the only file written and committed (named-path add, never `git add -A`); no code edited;
read-only review of the range plus the two single-module test runs above (one at a time,
CUDA_VISIBLE_DEVICES= and TMPDIR=$PWD/scratch, the documented /opt/llm/saguaro/.venv/bin/python); relative
paths only; worktree-contained (the shared exclude consulted only through git check-ignore); no cd, no
git stash, no pkill -f/pgrep -f; no sub-agents; no questions asked; no Co-Authored-By / Claude-Session /
Assisted-by lines; tools/review_lint.py run on this file before committing.