VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT - contributing-cleanup (CONTRIBUTING.md rewrite)

Read-only review of `git diff 16db01c3afc789de9333b71beee67760b140a1d2..HEAD` (2 commits, 2 files:
CONTRIBUTING.md rewritten 69 -> 58 lines in `3534cd450c`; REPORT-contributing-cleanup.md in
`3993dd36a6`) against PLAN-contributing-cleanup.md and REPORT-contributing-cleanup.md. This file
replaces the previous REVIEW-RESULT.md (the int-p3d review committed at the base).

## Findings by severity

No correctness bugs. Docs-only change: no code paths, no feature OFF/ON surface, no locks, no
threads, no stdout interleaving, no generated file (serve/qfn_engine.py untouched - `git diff
--stat` over the range shows only CONTRIBUTING.md and the report), no test changed (the plan names
none; nothing weakened).

- **N1 (nit, report accuracy)** - REPORT-contributing-cleanup.md:61 and :78 claim the step-4 script
  result is "36 PASS, 0 FAIL". The actual count is **35 PASS**: both the coder's saved output
  (scratch/check_contributing.out, 35 `^PASS` lines, `FAILURES: 0`) and my re-run of
  `scratch/check_contributing.py` show 35. The check itself is green and the report's substance
  stands; the count is off by one. Cosmetic.
- **INFO (open question 2 of the report, verified)** - CONTRIBUTING.md:47 says "compute capability
  6.0 (Pascal) and newer" while docs/SETUP.md:11's main row reads "compute capability 7.0 or newer"
  with Pascal as a per-model subset. The plan's step 1 says "CUDA sm_60+", and docs/SETUP.md:106 and
  :162 do say "compute capability 6.0 and newer" for the relevant builds, so the text follows the
  plan and points at the SETUP.md table for per-model detail (CONTRIBUTING.md:47-48). Defensible as
  written; the manager may prefer 7.0+ wording - a one-line change either way.
- **INFO** - The checks list (CONTRIBUTING.md:34-43) names tests.yml only; windows.yml also runs
  checks but only on pushes to main / saguaro/dev (windows.yml:24-25), not on PRs, and the plan's
  step 1 names tests.yml alone. Accurate as written.

## Verification performed (all CPU-only, no GPU, no engine, no test binaries)

- Step 4 re-run: `/opt/llm/saguaro/.venv/bin/python scratch/check_contributing.py` -> **35 PASS, 0
  FAIL, rc 0**. It confirms every repo path the text names (docs/TESTING.md, docs/SETTINGS.md,
  docs/SETUP.md + the `#what-you-need` anchor, docs/AMD_SAGUARO.md, docs/METAL.md, docs/WINDOWS.md,
  .github/workflows/tests.yml, tools/check_hip_compat.py, tools/hip_syntax_check.py, LICENSE,
  CHANGELOG.md, VERSION, saguaro.sh, START-SAGUARO.bat, .github/ISSUE_TEMPLATE/test-report.md), the
  template URL shape (identical to docs/TESTING.md:8 and :89), both branches (main,
  remotes/saguaro/release/1.3.x), the saguaro.py flags/artifacts (`--report`, `--bench`,
  saguaro-report.txt, the saguaro-<model>.json family), and that tests.yml names every check the
  text lists.
- The `.log` claim (CONTRIBUTING.md:15-16) checked at source: saguaro.py:6550 sets the config's log
  to `<config>.log`, i.e. the `.log` next to `saguaro-<model>.json` - as the text says.
- The checks list vs .github/workflows/tests.yml verified by reading the workflow: the push/PR jobs
  are `python` (spec trace :40, AMD name mapping :42, Pascal-tier guards :46, raw-alloc lint :50,
  the three docs-vs-code checks :53/:56/:59, the C++ CPU tests :61-104, server tests :105,
  installer and tools tests :117) and `cpu-ctest` (:126, CMake CPU build + ctest with the GPU
  hidden). Every item in CONTRIBUTING.md:36-40 maps to a real step; `qfn-hip-compile` is
  workflow_dispatch-only (tests.yml:162-163), correctly not listed. The report's note that the old
  three-item list was stale is right: tests.yml:2 and :122 and windows.yml:20 lean on the
  before-merge GPU promise, which CONTRIBUTING.md:42-43 still makes.
- Step 2 cleanliness: `grep -inE "maya|strata|upstream|polystrata|basalt|T8a|T8b|rc[0-9]|D-0"
  CONTRIBUTING.md` -> no matches. `grep -icE "ken|speak|author" CONTRIBUTING.md` -> 0 (no people's
  names, no rc labels, per the plan's style line). ref/UPSTREAM-SOURCES.md was not copied into the
  repo (ref/ is untracked; the diff touches nothing else). No LICENSE file created or edited.
- Step 5: `grep -rn CONTRIBUTING tools/ serve/ tests/` -> 0 matches; the only references are the
  three workflow comments above, which stay accurate against the new text - no update needed.
- Line count: 58 (`wc -l`), under the plan's ~60. Length/structure: all seven of the plan's step-1
  sections present (speed report :5-11, bug :13-16, PR :18-30, checks :32-43, platforms :45-52,
  style pointers inside the PR section :20/:26, licence :54-57).
- Commits: two, named-path adds, plain messages, no Co-Authored-By / Claude-Session / Assisted-by /
  Signed-off trailers over the range (grep over `%B` -> no matches). Working tree clean before this
  review.
- No paths outside the repo: the only URL in the text is the project's own issue-template link,
  matching the `saguaro` remote and docs/TESTING.md's existing link. No secrets in the diff.

## Plan conformance

| # | PLAN item | Status |
|---|-----------|--------|
| 1 | Sections: speed report (template link kept), bug, PR, checks run (verified against .github/workflows/), platforms (CUDA sm_60+, AMD HIP first class, Metal), style pointers (minimal comments, one change per PR, tests with the change), MIT/no-CLA licence | done (3534cd450c); verified section by section above |
| 2 | Delete the "Upstream (Project Maya) intake" section and every Maya/Strata/upstream mention; no LICENSE work here; ref/UPSTREAM-SOURCES.md not copied in | done (3534cd450c); grep clean, diff touches no LICENSE file, ref/ untracked |
| 3 | Mention the 1.3.x / 1.4 lines: 1.3.x takes bug-fix PRs (release/1.3.x), new work targets main | done (CONTRIBUTING.md:20-21); branch remotes/saguaro/release/1.3.x confirmed to exist |
| 4 | Check every path, command and file the text names exists (scripted check in scratch/); fix or drop | done; scratch/check_contributing.py re-run by this review: 35 PASS, 0 FAIL, rc 0 (nothing needed fixing; the report's "36" is a miscount - N1) |
| 5 | If any test pins CONTRIBUTING.md text (grep tools/ serve/ tests/), update it in the same commit | done; 0 matches, so no update was required and no commit for this step is expected |

No required item is unkept and nothing was passed over; the report's three open questions are
recorded above (INFO x2) and are decisions for the manager, not plan gaps.

Rules checked: none touched (plans/arch-next/SPEC-saguaro.md is absent from this worktree; the change
is documentation-only and no SPEC rule's behaviour surface is touched).

## GPU work owed to the manager

None. The change is documentation-only: no build, no engine, no card. The pre-merge GPU gates
(tests.yml's comments, windows.yml) are unchanged by this commit and remain the standing practice
the text describes.

## Process note

REVIEW-RESULT.md is the only file written and committed (named-path add, plain message, no
attribution lines). No code edited, no GPU/engine/nvidia-smi, relative paths only, worktree
contained, no cd/cd .., no git stash, no pkill -f/pgrep -f, no sub-agents, no questions asked.
tools/review_lint.py: OK.