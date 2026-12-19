VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT - attr-lint (job A8 of the Maya attribution plan)

Read-only review of `git diff 16db01c3afc789de9333b71beee67760b140a1d2..HEAD` (4 commits, 2 files, +343/-0: the lint
module tools/test_attribution.py at d51084311 + 5a99304b5, the report REPORT-attr-lint.md at 4c06fcf8a + 6d69e2926)
against PLAN-attr-lint.md and REPORT-attr-lint.md, and the refs they name as binding (ref/PLAN-maya-attribution.md's
job table A8 row and ref/DECISIONS-ken-maya-attribution.md Q1-Q13). Base verified: d51084311's parent is 16db01c3af
(int-p3d). The diff is purely additive - two new files, nothing else touched, every existing path byte-identical.
Load-bearing claims re-verified at the source, not taken on the report's word.

## Verdict

MERGE-WITH-NITS. Every item the plan requires is done with a commit (table below); no test changed from answered to
refused and no assertion weakened (both files are pure additions; no existing test touched). The job's own module
re-runs green (8 tests OK, 9.6 s, rc 0 - my run, matching the report's figures to the digit) and the tools suite -
the suite the module joins by discovery - re-runs green at this HEAD on the documented pre-existing set (3196 tests,
3157 ok, 33 skipped, 6 failed; the 6 are exactly the documented set, list below). The nits are cosmetic. The two
disclosed judgment calls (the task-paper allowlist row, the peasant-pattern breadth) are sound readings of Q12 and of
the job table's own `peasantsmith/...` allowlist entry; both are disclosed in the report and routed to the manager as
open questions 2-3 - accepted here, pending Ken's confirmation.

## What was checked, and how

**Correctness.** The scan logic (tools/test_attribution.py:96-118) reads each tracked file's bytes, skips binaries by
the documented NUL-in-first-8-KB rule (re-counted myself: 3106 tracked, 351 skipped - matches the report), and flags
per (line, pattern) pair. The four patterns (:33-38) are byte regexes, case-insensitive: `project maya` (deliberately
not matching the hyphenated compat names - `project-maya` paths/PR refs are on-disk names, not credits),
`peasant[\s_-]*smith` with the repo-id exemption (a match followed by `/` is exempt - the HF download data;
tools/test_attribution.py:81-82), `mw00` (no exemption - the GitHub links are exactly what A1/A4 strip),
`buymeacoffee`. The CHANGELOG exemption keys on the first `### Saguaro ` header (tools/test_attribution.py:42,
110-113): verified the header is at CHANGELOG.md:22, the guarded intro carries the 4 reported pairs at CHANGELOG.md:9
and :19-20, and the lone `buymeacoffee` line (CHANGELOG.md:4441) sits in the carried upstream history - exempt, hence
the reported buymeacoffee count of 0. The precedence in `released_from = data.count(b"\n", 0, m.start()) + 1 if m
else None` parses as intended. The per-match exemption is set-based, so a line mixing a repo id with owner prose still
flags the prose (pinned at tools/test_attribution.py:167-169). No correctness bug found.

**Feature OFF unchanged.** The lint is a new guard; ENFORCE=False (tools/test_attribution.py:31) means the tree test
prints and passes, `--check` exits 0 (both verified). Nothing imports the module; the diff touches no code any suite
or path exercises beyond joining the tools suite by discovery, where its 8 tests pass. Byte-identical paths: the diff
is two new files, additive.

**Locks / threads / stdout.** No locks, no threads, no async; single-threaded sequential `print` under unittest - no
interleaving surface. (Checked per the brief; nothing to flag.)

**Generated file.** serve/qfn_engine.py is not in the diff (git diff --name-status: only the 2 added files); no
generator run owed.

**Tests exercise the change.** Yes: the 8 unit tests drive `flagged()` directly - credits caught (all four patterns,
including the owner prose "peasantsmith's" and the URL form), quant ids and compat names NOT caught (the Q2 pin,
tools/test_attribution.py:144-151), every allowlist entry, task papers root-level-only with subdirectory papers still
flagged, repo-id exemption vs owner prose, CHANGELOG released-sections-only, the ENFORCE pin (:176-177), and the real
tree scan, which in warn-only mode asserts the allowlist invariant (nothing reported sits on an allowlisted path).
The scan end-to-end on the real tree reproduces the report's 174 violations / 54 files / 113+29+32+0 per pattern.

**Counts and report claims - all re-verified.** scratch/attr_counts.out's decomposition sums both ways (368 raw =
174+81+49+10+6+19+29; per-pattern 113+29+32+0 = 174) and matches my live `--check` run exactly. Spot checks: the
81 repo-id exemptions include LICENSE.ernie55:4's provenance line (repo-id form, verified); the owner prose the broad
pattern catches exists (saguaro.py:3165, tools/maya_quant/quantize.py's sibling tools/maya_quants.py:199 - both in
the reported list); tools/test_repo_tidy.py:2's docstring ("upstream Project Maya's own reference code") is indeed
reported (open question 4); LICENSES/ does not exist yet (the allowlist entry is forward-looking, as the report says);
ref/ and scratch/ are untracked and ignored, so the lint does not scan the papers (the report's claim).

**Paths / secrets.** The lint reads only git-tracked repo-relative paths under ROOT (derived from `__file__`, no
absolute paths baked in); no secrets or tokens anywhere in the diff (the `mw00`/`buymeacoffee` strings are the guard's
own vocabulary, self-allowlisted at tools/test_attribution.py:40).

**Commit hygiene.** All 4 commits: plain descriptive messages, no Co-Authored-By / Claude-Session / Assisted-by
trailers (grepped over every commit body), exactly one named path each, chain linear on the base, branch
saguaro/q1-attr-lint has no upstream (consistent with no push).

## Findings

Nits (cosmetic, no action owed to merge):

- N1 tools/test_attribution.py has no trailing newline at EOF ("\ No newline at end of file" in the diff) - matches
  the tree's existing pattern (prior reviews counted 826 tracked files likewise); house precedent treats this as a
  nit, not a defect.
- N2 tracked_files() (tools/test_attribution.py:87-94) catches rc != 0 (non-checkout -> SkipTest, the house pattern
  from tools/test_rename_upstream.py:36-38) but not FileNotFoundError - on a host with no git binary the tree test
  would error instead of skip. Edge case only; the documented non-checkout path works.
- N3 the allowlist globs use fnmatch, whose `*` crosses `/` - e.g. "docs/release-notes-*.md" would also allow a
  hypothetical docs/release-notes-x/y.md. No such path exists; a hardening note at most.

Observations (routed to the manager, not defects of this job):

- O1 the two disclosed judgment calls, both accepted: (a) the task-paper allowlist row (tools/test_attribution.py:62-67)
  goes beyond the job table's literal list, but Q12 (binding, Ken 12-18) puts task papers outside the repo's future
  (never edited, excluded from the 1.4.0 import) and the ref plan's (e) already classes them "not in scope" - and the
  enforce flip's count could not reach zero while the records quote the patterns they record; (b) the
  `peasant[\s_-]*smith` breadth vs the job table's literal spaced form - required for the job table's own
  `peasantsmith/...` exemption to mean anything, verified to flag nothing beyond the name family. Both are the
  report's open questions 2-3; Ken confirms or narrows (the narrow form is one regex).
- O2 ctest/serve were not run by the coder (disclosed) nor by me: the diff adds no code they exercise (a new Python
  test module nothing imports, plus a report). The tools suite - the one suite this change joins - I ran at this HEAD:
  3196 tests in 806.3 s, 3157 ok, 33 skipped, 6 failed, rc 1 by design on the known set; the 6 are exactly the
  documented pre-existing set (test_glm_oracle + test_shards importers ERROR, test_rename_upstream x2, test_api_doc
  test_no_unmapped_route_families, test_repo_tidy test_no_task_files_tracked) and the setup_ling ZFS-mtime flake did
  not fire. The 8 new tests pass inside the suite. test_repo_tidy's list now names REPORT-attr-lint.md - the
  documented pre-existing category, shifting one name per report commit exactly as REPORT-int-p3d.md anticipated.
- O3 tools/test_repo_tidy.py:2 keeps warning until the manager decides (allowlist row vs A4 comment pass) - the
  report's open question 4; disclosed, and the one reported file that is not A1-A4 work.
- O4 at the P7 enforce flip, ENFORCE and the test_warn_only_until_P7 pin must change in the same commit (open
  question 1), and if A5 ever removes the released sections the CHANGELOG exemption key moves with the first
  `### Saguaro ` header (open question 5) - both worth the manager's glance when those jobs land.

## Plan conformance

| # | item (source) | status |
|---|---|---|
| 1 | Base int-p3d 16db01c3af (PLAN-attr-lint.md:3) | done (d51084311's parent is 16db01c3af; 4-commit chain verified linear) |
| 2 | Job A8 per the ref job table: file set tools/test_attribution.py (PLAN:3-4) | done (d51084311 + 5a99304b5; the diff adds the module and the plan's own required report, nothing else) |
| 3 | The job table's "collides with" list untouched (A8 row: none) | done (2-file diff; no other file touched) |
| 4 | Scope for NOW only: warn-only, fails at P7's end (PLAN:11; ref job table "warn with A1; enforce after A4") | done (ENFORCE=False at tools/test_attribution.py:31, pinned by test_warn_only_until_P7:176-177; --check rc 0 verified by me) |
| 5 | Q2: quant ids Maya-L/M/S/XS/S24/S-v2 stay as ids, only owner prose trips (PLAN:9) | done (no pattern matches the ids; pinned negative at tools/test_attribution.py:144-151; owner prose at saguaro.py:3165 and tools/maya_quants.py:199 flagged) |
| 6 | MIT minimum: LICENSES/THIRD-PARTY allowlisted; no copyright/permission text altered, no authorship claimed (PLAN:6-7) | done (allowlist entry forward-looking - LICENSES/ absent until A1, verified; the diff alters no content anywhere) |
| 7 | LICENSE, LICENSES/, NOTICE.md (A1), CONTRIBUTING.md, other A-jobs' files untouched (PLAN:8) | done (diff = the module + the report only) |
| 8 | Allowlist per the plan, incl. LICENSES/THIRD-PARTY and the quant ids (PLAN:11) | done (all six job-table entries - THIRD-PARTY, repo-id form, CHANGELOG released sections, release-notes-*, docs/design/, rename tools + their test - plus the self and the Q12 task-paper rows; quant ids need no entry since no pattern matches them, pinned) |
| 9 | Ken's answers Q1-Q13 applied where they bind A8 (PLAN:5) | done (Q1/(e) released history exempt; Q2 ids; Q4 repo ids as download data; Q12 task papers - the disclosed row, open question 3; Q3/Q5-Q11/Q13 bind A1-A11's own jobs, not the lint) |
| 10 | Scripted where mechanical, with --check (PLAN:12) | done (--check mode verified: rc 0 + the 174/54 summary; the job table pins the file as the test module, which carries the --check entry the script wording asks for) |
| 11 | CPU suites the plan names stay green at their documented pre-existing set (PLAN:12) | done (reviewer re-ran the tools suite at this HEAD: 3196 tests, 6 failed = the documented set, the 8 new tests green inside it; ctest/serve exercise no code the diff touches - see O2) |
| 12 | REPORT-attr-lint.md: counts before/after, what was left and why (PLAN:13) | done (4c06fcf8a + 6d69e2926; counts re-verified against scratch/attr_counts.out and my live run - 368 raw, 174 reported / 54 files, 113/29/32/0 per pattern; the "what was left" list matches the reported per-file list) |
| 13 | Commit messages plain, no attribution lines, named paths only, no push (PLAN:10) | done (4 commits, one named path each; trailer grep clean; branch has no upstream) |

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md is absent from this worktree; the job adds a lint test
module and a report - no runtime/engine/spec surface, no spec.lock change). tools/review_lint.py on this file: OK.

## Tests run (by me, CPU only, one at a time, on the setup's venv python)

- `python -m unittest tools.test_attribution -v` - 8 tests OK (9.6 s), rc 0; the tree scan prints 174 violations /
  54 files warn-only - matches REPORT-attr-lint.md:98-102 exactly.
- `python tools/test_attribution.py --check` - rc 0, same summary - matches REPORT-attr-lint.md:103.
- `python tools/run_tests.py` (TMPDIR under scratch/) - the tools suite: 3196 tests in 806.3 s, 3157 ok, 33 skipped,
  6 failed (the documented pre-existing set; O2), rc 1 by design on the known set.
- Not run: ctest/serve (no code the diff touches; see O2), no GPU anything.

## GPU work owed to the manager

None. The job changes no engine code and runs nothing on a card (REPORT-attr-lint.md:111 agrees). The manager's
integration-time items are the non-GPU ones in O2-O4: the tools-suite re-run at integration (already green here), the
enforce flip at P7's end, and the two disclosed judgment calls for Ken.

## Process

Worktree-contained: relative paths only (the one absolute path is the documented venv python); no GPU/CUDA/HIP/engine/
nvidia-smi; temp files and suite logs under scratch/ (scratch/tmp/, scratch/attr_counts.out read); the test modules
named by the plan run one at a time; no cd / cd .., no git stash, no pkill -f/pgrep -f; no sub-agents; no questions
asked; no code edited - REVIEW-RESULT.md the only file written, committed on its named path per the house pattern
(replacing the int-p3d review's copy); no git add -A; no Co-Authored-By / Claude-Session / Assisted-by lines.