VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT.md - p0-review-lint review (local agent)

Rules checked: VER-6 (the spec rule this change itself implements - checked against ref/SPEC-saguaro.md:293),
R10 (tests weakened to pass - checked: no existing test touched, all nine cases are new), R24 (the risk this
lint closes - checked: the tool's detection gaps below are noted under that risk).

Read-only review of `git diff 03991d8aa7260178d0bd328d8dad13b285ba5427..HEAD` (HEAD cd5876d33b) against
PLAN-p0-review-lint.md and REPORT-p0-review-lint.md. The diff is three new files plus the report:
tools/review_lint.py (124 lines, 21a53df255), tools/test_review_lint.py (198 lines, a2ba6c43c6),
docs/REVIEW-LINT.md (41 lines, 3f3affb855), REPORT-p0-review-lint.md (cd5876d33b) - 469 insertions, no
existing file edited, one commit per plan step, tree clean.

## Plan conformance

| Item | Status |
|------|--------|
| 1. tools/review_lint.py fails on: no "Plan conformance" table; a conformance row carrying either of the plan's two failure words under a MERGE/MERGE-WITH-NITS verdict (the plan text is at PLAN-p0-review-lint.md:3); no "rules checked" line | done (21a53df255) - all three checked in the plan's order; each verified by hand and by the test module (tools/review_lint.py:87-107) |
| 2. one-line failing reason, exit codes 0/1 | done (21a53df255) - "OK"/"FAIL: <reason>", one line each, rc 0/1 incl. a file that is not there (tools/review_lint.py:110-120) |
| 3. CPU tests with the plan's four sample files | done (a2ba6c43c6) - re-run independently: tools/test_review_lint.py 9/9 OK, also under -m unittest; the plan's four samples are the first four cases (tools/test_review_lint.py:138-173) |
| 4. docs/ how the supervisor calls it; REPORT-p0-review-lint.md | done (3f3affb855 docs/REVIEW-LINT.md, cd5876d33b report) - the command, rc contract and one-line reason are documented (docs/REVIEW-LINT.md:26-37); the sup/ wiring is the manager's per the plan's own wording |

No PLAN-UPDATE or RCA is named by the plan as binding (it names ref/PLAN-migration.md P0 item 5,
ref/PLAN-migration.md:110-111, whose wording - fail a review without the table, or with MERGE while a row says
missing/deferred - the local plan restates exactly, plus the rules-checked line from VER-6a). Nothing missing or
deferred. No test changed from "answered" to "refused/fails" and no assertion weakened - R10 clean.

## Findings by severity

### MEDIUM-1 - a verdict line with any prefix is not seen, so a MERGE review with a missing row passes (false pass)

tools/review_lint.py:30 - the VERDICT regex anchors `^\s*` then allows only whitespace and an optional
`verdict[:\s-]*` label before the word. A verdict written as a blockquote or bullet - `> VERDICT: MERGE`,
`- MERGE`, `**MERGE**` - does not match, find_verdict returns None, and the row check is skipped entirely.
Verified by hand: a file with `> VERDICT: MERGE`, a conformance table whose row 1 says "missing" and a rules
line lints `OK` rc 0. This is the false-pass direction of exactly the bug the lint exists for (R24): sup/ would
queue the review on rc 0. The template (plans/REVIEW-TEMPLATE.md, outside this repo) and the brief's own
"verdict line first" format use bare or labelled un-prefixed lines, so real reviews following the template are
covered - but the guard has a one-character-class hole: allowing leading `-`, `*`, `>` and `**` in the regex
(coupled with a test case for each) closes it. Not FIX-FIRST per the brief: every plan item is done and this
is an edge of the implementation, not a skipped item; the manager should fold the fix into the sup/ wiring step
so the tool is tight before anything starts trusting its rc 0.

### LOW-1 - a prose line starting with "Merge ..." is misread as the verdict (false fail)

tools/review_lint.py:30,52-58 - find_verdict takes the first line anywhere in the file that starts with the
word. A FIX-FIRST review containing a prose line like "Merge fidelity re-verified against the batch." before
its real verdict line is read as verdict MERGE. Verified by hand: such a file with a missing row fails
`verdict MERGE but the Plan conformance row at line 13 says "missing"` although its actual verdict is
FIX-FIRST. False-fail direction (the review is bounced back, never wrongly merged), same regex as MEDIUM-1;
preferring the first line that *is* a verdict (labelled or the file's first non-blank line) or requiring the
label when the word is not the line's first token would fix both directions.

### LOW-2 - "rules checked" matches anywhere, including prose that negates it

tools/review_lint.py:36,104 - RULES_CHECKED matches the phrase on any line anywhere, so a review whose only
mention is "the review never named the rules-checked line" would pass check 3. The plan says "there is no
'rules checked' line" without defining where, and the template presumably puts it near the top; noted only
because the coder's own test sample (tools/test_review_lint.py:100) shows the phrase appearing in prose.

### LOW-3 - the row scan trips on the words "missing"/"deferred" anywhere in any cell

tools/review_lint.py:35,99-102 - a done row whose note happens to contain the word (e.g. "done - the missing
item was fixed") fails a MERGE review. Live reproduction during this very review: the first draft of this
file's own conformance table quoted the plan's two failure words inside an item description and a "done" note,
and the lint failed this review on its own row until the wording was changed to describe them instead - the
false-fail class is real, not hypothetical. The coder disclosed the design decision (REPORT
lines 40-42); the plan's wording is row-level, so this is within it, but a status-column-only match would
remove the false-fail class. Same family as LOW-1: all three are regex-scope nits, all fail-safe or
fail-closed as noted.

### INFO-1 - a review with no recognisable verdict passes the lint

Disclosed as the coder's open question 1 (REPORT lines 87-90). The plan names exactly three failure modes and
the coder stayed inside them - correct call against the binding plan. Noted because it compounds MEDIUM-1:
with both, a review whose verdict line is prefixed *and* whose rows say missing passes silently. If the
manager wants "no verdict" failed, it is the coder's four-line addition plus tests, and it belongs with the
MEDIUM-1 fix.

### INFO-2 - read_text() has no explicit encoding

tools/review_lint.py:115 relies on the locale's preferred encoding. Verified harmless on the sanctioned
interpreter (Python 3.13.5, UTF-8 even under LC_ALL=C - PEP 538 coercion) and errors="replace" means no
crash either way; `encoding="utf-8"` would make it interpreter-independent. Trivial.

## Brief checks

- Correctness: the three plan failure modes are implemented and fire in the plan's order, first wins
  (tools/review_lint.py:91-105); the verdict/row reason names the row's line number; FIX-FIRST with a missing
  row passes, the legal pairing per VER-6 (tested, tools/test_review_lint.py:165-167). No correctness bug in
  the shipped behaviour for template-shaped reviews; the detection gaps are MEDIUM-1/LOW-1 above.
- Feature OFF: nothing existing is touched - the diff adds four new files only, no import hook, no behaviour
  change to any existing path. Byte-identical requirement vacuously met.
- Locks / threads / stdout: single-threaded CLI, no locks, exactly one print on either path
  (tools/review_lint.py:113-119), no interleaving surface.
- Generated files: serve/qfn_engine.py and everything under serve/, engines/ untouched (diff stat: the four
  new files only).
- Tests really exercise the change: yes - nine cases, the lint driven both through lint() and the real CLI
  over real files under scratch/ (gitignored, verified via git check-ignore), asserting the exact reasons,
  one-line output and 0/1 exit codes. Re-run here: 9/9 OK direct and under `python -m unittest
  tools.test_review_lint`, matching the report's record. The repo's own pre-template REVIEW-RESULT.md fails
  the lint (`no "Plan conformance" table`, rc 1) as the report says - expected, and this review's own file
  carries the two pieces, so it passes the lint going forward.
- Paths and secrets: no path outside the repo in the new files; the only absolute path anywhere in the diff
  is the sanctioned venv python in the report's test record; no secrets.
- Tests changed to refused/fails or weakened assertions: none (R10).

## GPU tests owed to the manager

None. The lint and its tests are pure Python text processing; no CUDA/HIP binary, no engine, no card, no
nvidia-smi was touched by the change or needed to verify it (this review ran only the plan's named test
module and read-only lint invocations, all CPU).

## Verdict rationale

All four plan items done, each in its own commit on named paths; the plan's four failure/edge cases are
tested and pass under an independent re-run; no plan item missing or deferred, no weakened test - so no
FIX-FIRST trigger. MEDIUM-1 (the prefixed-verdict false pass) is a real hole in a tool whose whole purpose is
catching exactly that miss, but it sits outside every template-shaped review and outside the plan's letter;
MERGE-WITH-NITS, with MEDIUM-1 and the LOW-1 regex fix to ride with the manager's sup/ wiring step.