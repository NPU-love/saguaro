# REPORT-p0-review-lint - 1.4 migration P0 item 5: review conformance lint

Plan: PLAN-p0-review-lint.md (ref/PLAN-migration.md P0 item 5; SPEC-saguaro.md VER-6; risk R24). Role: coder,
unattended. All four plan items carried; one commit per step. CPU only throughout: no GPU, no engine, no
nvidia-smi of any kind (not even the stub - nothing here touches a card or a CUDA/HIP binary).

## 1. What changed

| Commit | Files | What |
|---|---|---|
| 21a53df255 | tools/review_lint.py (new, 124 lines) | the lint (plan items 1+2) |
| a2ba6c43c6 | tools/test_review_lint.py (new, 198 lines) | the CPU tests (plan item 3) |
| 3f3affb855 | docs/REVIEW-LINT.md (new, 41 lines) | the supervisor-call doc (plan item 4, docs half) |
| (this) | REPORT-p0-review-lint.md | the report (plan item 4, report half) |

### tools/review_lint.py

`python tools/review_lint.py [REVIEW-RESULT.md]` - path argument defaults to REVIEW-RESULT.md in the working
directory. Prints exactly one line: `OK` (rc 0) or `FAIL: <reason>` (rc 1). Exit codes 0/1 only, including a
missing file (rc 1, "not found"). `lint(text)` is the importable check, returning None or the one-line reason.

The three failures, checked in the plan's order, first one wins:

1. **No "Plan conformance" table** - no heading matching `plan conformance` (any `#`-level, case-insensitive,
   hyphen or space) with a markdown table (header row + `---` separator row) under it before the next heading;
   a heading with a header-only table also fails ("table has no item rows" - an empty table lists none of the
   PLAN's numbered items, so VER-6b is unmet either way).
2. **MERGE or MERGE-WITH-NITS with a missing/deferred row** - the verdict is the first line matching
   `VERDICT: <word>` or a bare `<word>` (MERGE-WITH-NITS matched before MERGE, case-insensitive); if it is
   MERGE/MERGE-WITH-NITS, any conformance row (data rows only) whose cells contain the whole words `missing` or
   `deferred` fails, the reason naming the row's line number. FIX-FIRST with a missing row passes - the legal
   pairing per VER-6.
3. **No "rules checked" line** - no line matching `rules checked` (hyphen or space, case-insensitive) anywhere.

Design notes / decisions taken unattended:

- The verdict is found file-wide (first matching line), so a review may state the verdict before or after the
  table. A review with **no verdict line at all** is not failed by the lint - the plan names exactly three
  failure modes and an absent verdict triggers none of them; open question 1 below flags it for the manager.
- Row matching is per-row across all cells (the plan says "any row says missing/deferred"); a prose word inside
  a done row's note would trip it - accepted, the plan's wording is row-level and a conformance table's cells
  are statuses.
- The table must sit under the heading (the template's shape, plans/REVIEW-TEMPLATE.md as SPEC VER-6 names it);
  a bare table elsewhere in the file does not count as the conformance table.

### tools/test_review_lint.py

9 unittest cases, the plan's four samples first - pass, missing table, MERGE with a missing row, missing rules
line - plus the edges: MERGE-WITH-NITS with a deferred row (fails), FIX-FIRST with a missing row (passes),
empty conformance table (fails), the CLI's one-line output and 0/1 exit codes over all samples, and the missing
file. Samples are real files written under scratch/ (gitignored, mkdtemp under ROOT/scratch, removed in
tearDownClass) so the CLI runs read files as the supervisor's call does. One sample initially self-sabotaged -
its prose contained the phrase "rules-checked", which the regex correctly matched; fixed by rewording the
sample (the regex was right, the test data was not).

### docs/REVIEW-LINT.md

What the lint fails on in VER-6's terms, the one-line output and exit codes, and the supervisor contract:
sup/ calls `python tools/review_lint.py path/to/REVIEW-RESULT.md` on every review it queues, before the verdict
reaches the manager - rc 0 lets it stand, rc 1 puts the one-line reason in sup/events.log and sends the review
back for the conformance pass. The wiring into sup/ itself is the manager's (sup/ is not in this repo; the plan
says so - "the manager wires it into sup/").

## 2. Tests run and results

One module, run once at the end (and twice during development), the plan's named test module only:

```
/opt/llm/saguaro/.venv/bin/python tools/test_review_lint.py   -> Ran 9 tests, OK (9/9)
/opt/llm/saguaro/.venv/bin/python -m unittest tools.test_review_lint -> Ran 9 tests, OK
```

Manual CLI checks (scratch/review_lint/, kept, gitignored): pass sample `OK` rc 0; no-table, MERGE+missing-row,
no-rules-line and missing-file all `FAIL: ...` rc 1, one line each. The repo's own REVIEW-RESULT.md (the
pre-template int-1310e review) fails the lint with `no "Plan conformance" table` - expected: the lint governs
reviews from here on, and the template's pieces are what future reviews must carry.

No other test modules were run (the plan names none). No build, no compile, nothing GPU.

## 3. GPU tests owed to the manager

None. The lint and its tests are pure Python text processing; no CUDA/HIP binary, no engine, no card, no
nvidia-smi was touched or needed.

## 4. Open questions

1. **A review with no verdict line passes the lint** (if it carries a conformance table and a rules line). The
   plan names exactly three failure modes and I stayed inside them; if the manager wants "no verdict" failed
   too, it is a four-line addition to lint() plus two test cases.
2. **The repo's existing REVIEW-RESULT.md (int-1310e, MERGE) fails the lint** - it predates the template's
   conformance table. Nothing here edits it (the lint is forward-going); flagging so no one re-lints history
   expecting rc 0.
3. **The sup/ wiring is the manager's** - docs/REVIEW-LINT.md states the contract (command, rc, one-line
   reason); the actual queue hook is outside this worktree and was not touched.
4. plans/REVIEW-TEMPLATE.md itself is not in this repo (SPEC VER-6 names it; sup/-adjacent, like sup/), so the
   lint's heading/table matching follows SPEC's wording ("Plan conformance", "rules checked") rather than a
   template file I could diff against.

## 5. Hygiene

Three new files, one commit each on named paths (plus this report, force-added past the shared info/exclude
that names REPORT-*.md, the house way); no existing file edited; git status clean after the commits; no
secrets; the only absolute path anywhere is the sanctioned venv python in the test-run record above; scratch/
stays out (gitignored); PLAN-p0-review-lint.md stays untracked past the shared exclude, as its siblings do.
No GPU, no engine, no nvidia-smi; no sub-agents; no questions asked; relative paths only (the venv python the
one absolute path); no cd, no git stash, no git add -A; no attribution lines.