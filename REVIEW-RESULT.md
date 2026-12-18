# REVIEW-RESULT - p11-server-split-c (serve/families/ out of serve/server.py)

VERDICT: MERGE-WITH-NITS

Reviewed `git diff 0befbe9e0d7daaf3f13a1dc551460d29534b091e..HEAD` (6 commits, 340182bf92..6bc6048e27) against
PLAN-p11-server-split-c.md and REPORT-p11-server-split-c.md, with ref/ARCH-16-server-split.md's families row.
The PLAN names no PLAN-UPDATE or RCA; ARCH-16's "each move is a move-only commit with the serve suite green"
is covered by conformance rows 6 and 8 below.

The change is what the plan asked for and nothing more: nine of ARCH-16's ten families-row methods moved out of
serve/server.py into serve/families/ (init + qwen4 + qwen), `prepare` stays (an active branch edits it - the
plan's stay-put rule), the Service methods are one-line delegators, the cleanup is a separate commit, and the
golden pin proves the output is byte-identical across the moves. I re-verified every load-bearing claim
independently (runs below); the only findings are nits.

## Plan conformance

| # | Item the PLAN (and the ARCH-16 row it points at) requires | Status |
|---|---|---|
| 1 | Step 0 first: list which of the moved methods the active branches change (`git diff int-p5b...saguaro/q1-<b> -- serve/server.py` for the six named branches) | done - REPORT's step-0 table; reviewer recomputed it independently (scratch/review-step0.py, AST extents against each branch's own merge-base blob): only the p3 lineage (p3-pause-engine, p3-mem-thread-pregrow, int-p3c) edits a moved method, 3 hunks in `prepare` each; p5-conv-identity, p11-server-split-a, p11-server-split-b edit none |
| 2 | "one an active branch edits stays put (say which)" | done - `prepare` stays in serve/server.py, named in the REPORT; the three p3 hunks verified inside prepare's extent (merge-base blob 6877-7143: the `last_picture_wh` reset, the `_vision_encode_image` call, the MEM-13 overrun check) |
| 3 | "Output must stay byte-identical: add a test that renders every family's chat template for a fixed set of conversations (with tools, images, thinking on/off) and compares to today's output" | done - 340182bf92: serve/test_families.py + serve/fixtures/families_golden.json, 9 families x 10 conversations x the 9 moved methods, results and exception type+message compared byte for byte; fixture counts match the REPORT (756 ok, 27 deliberate errors); reviewer ran the pin at the pre-move tree (340182bf92, OK) and at HEAD (OK) - pre-move output == fixture == post-move output |
| 4 | serve/families/: one file per family where family-specific, __init__.py for the shared parts (ARCH-16's families row) | done - serve/families/__init__.py (21b2a3cba0: render_ids, chat_prompt, tokenize, detokenize, count_tokens, collapse, opens_thinking), serve/families/qwen4.py (e5c16adc38: qwen4_ids), serve/families/qwen.py (d412e7da4b: closed_as_rendered); reviewer diffed all nine bodies against the pre-move serve/server.py (scratch/review-verbatim.py): verbatim apart from the mechanical `def <name>(self,` -> `def <fn>(svc,`, dedent and `self.` -> `svc.`, plus count_tokens' one disclosed lazy `from serve.server import ENGINE_VISION` line (serve/families/__init__.py:91) - the only addition, and it breaks the import cycle the right way |
| 5 | "thin delegators on Service" | done - nine one-line delegators (serve/server.py:4535, 4538, 7226, 7229, 7232, 7235, 7417, 7491, 7494), signatures kept, no docstring, each a single `return families.*/qwen.*/qwen4.*` with a source comment; the moved bodies call each other through the Service (svc._qwen4_ids, svc.chat_prompt, svc.render_ids) so the existing test patches hold - verified: serve/test_qwen4_segments.py:115 patches `Service._qwen4_ids` at class level, serve/test_loop_guard.py:916/1051 patch `svc.render_ids` on the instance, serve/test_qwen4_frontend.py:220/224 cover the two `_closed_as_rendered` shapes, all inside the green runs |
| 6 | "one move-only commit per family file" (ARCH-16: "each move is a move-only commit") | done - each family file has its own commit, each also carrying its delegator(s) (the move's other side): 21b2a3cba0 (__init__.py + 7 delegators), e5c16adc38 (qwen4.py + its delegator + the submodule import), d412e7da4b (qwen.py + its delegator + the import line); per-commit file lists match the REPORT; each commit's tree is importable on its own (commit 2 has no submodule import yet, commit 3 adds only `qwen4`, commit 4 widens it to `qwen, qwen4`) |
| 7 | "cleanup separate" | done - 7afcf6daba drops exactly the two dead frontend imports (mark_literals, unmark_literals); reviewer verified no reader remains in serve/server.py (only the comment at serve/server.py:4401 still names frontend.mark_literals, which serve/families/ now calls) |
| 8 | "serve suite green after each commit" | done - the coder gated the base tree, the commit-3 tree and the final tree (scratch/serve-suite-*.log; the two errors throughout are the documented `p.wait(15)` timeout pair, test_load_crash.RealCrash + test_starting.RealStart, identical to the baseline and to int-p5b's review). The per-commit states the coder did not gate alone - the REPORT's O2 - the reviewer closed: full suite on the commit-2 tree (21b2a3cba0) Ran 2287 OK skipped=24 with no errors (scratch/review-serve-suite-commit2.log), full suite on the commit-4 tree (d412e7da4b) Ran 2287 OK skipped=24 with no errors (scratch/review-serve-suite-commit4.log), full suite on HEAD Ran 2287 errors=2 skipped=24, the same two timeout flakes (scratch/review-serve-suite-head.log) |
| 9 | "REPORT-p11-server-split-c.md untracked" (PLAN) vs the run instruction that the report be committed | done - committed as 6bc6048e27 with `git add -f` past the shared info/exclude, the deviation disclosed as the REPORT's O1 and the house pattern (parts A and B before it); REVIEW-RESULT.md itself is not excluded and is committed normally |

No required item is absent, and no test was changed from answered to refused/failed or weakened - the diff
touches no existing test (serve/test_families.py is the only test change, and it is new).

## Findings

### Nits

- **N1 - serve/families/__init__.py:128 has no trailing newline at EOF** (the file ends `...endswith("<think>")`
  with no `\n`; the sibling modules serve/families/qwen.py:43 and serve/families/qwen4.py:26 do end with one,
  and serve/server.py does). Cosmetic only - every test and lint run clean with it - but it is the one byte in
  the diff that is not part of a verbatim move (the base body it ends with does carry its newline).
- **N2 - the REPORT's step-0 hunk counts are context-width specific** (48/48/48/17/10 vs a `-U0` recount of
  56/56/56/36/14). The method-level conclusion is identical under both counts (only `prepare`, 3 hunks, in the
  p3 lineage), so nothing turns on it; the REPORT could have named the diff context it counted with.
- **N3 - the REPORT cites files that do not exist in this worktree**: serve/auth.py:64 (part B's PRIORITY_NAMES
  pattern) and part A's serve/vision/elastic import - both live on the parallel parts A/B branches, not yet
  merged here, so the citations are unverifiable from this tree. The pattern itself is sound and empirically
  working: serve/server.py imports cleanly in all 2287-test runs, and the lazy ENGINE_VISION read at
  serve/families/__init__.py:91 is the only cross-module reference back into server.py.

### Observations (not findings)

- The baseline suite run overlapped the coder's in-progress edits (the REPORT's own disclosure); its result
  matches the documented flake pair and int-p5b's review counts regardless, and every post-move gate matches
  it (same two errors, same skipped count, +1 test = the pin).
- serve/qfn_engine.py: 0-line diff (verified). engines/qfn/serve/ and tools/saguaro/extract_qfn_engine.py are
  absent from this tree, so the generated-file extract rule never engages, as at int-p5b.
- Locks: `status_lock` (serve/server.py:4298, a non-reentrant `threading.Lock`) is acquired exactly once by the
  moved `collapse` (serve/families/__init__.py:120), verbatim from the base, and its only caller `prepare`
  (serve/server.py:6974) holds no lock there - no nested acquire, no change in behaviour. No new threads; the
  moved prints keep their `flush=True` stdout ordering verbatim, so line interleaving is unchanged.
- No paths outside the repo and no secrets in the new files (the fixture's picture URLs are the synthetic
  example.test ones; no /data, /tmp, /opt, /home strings in serve/families/ or serve/test_families.py).
- Feature-OFF behaviour: the branch has no feature flag - it is a pure move, and the pin plus the suite runs
  show the behaviour is unchanged on every path.
- Commit messages: no Co-Authored-By / Claude-Session / Assisted-by trailers on any of the six commits
  (verified); named-path adds only, no `git add -A`.

## GPU tests owed to the manager

**None from this diff.** The change is CPU-only Python (template rendering, tokenizing, request shaping): no
engine source, no C++, no generated file, and no new test that needs a card. The pre-existing int-p5b GPU
debts ride unchanged. The reviewer ran everything CPU-only (CUDA_VISIBLE_DEVICES empty, TMPDIR=scratch, the
venv python), one module at a time.

## Reviewer verification (what was run, CPU-only)

- `python -m unittest serve.test_families` at HEAD: OK (0.9 s) and at the pre-move tree 340182bf92: OK - the
  fixture is a genuine pin (recorded from the pre-move code, still equal after the moves).
- Full serve suite (`python -m unittest discover -s serve -p "test_*.py" -t .`) on HEAD: Ran 2287, errors=2
  (the documented RealCrash/RealStart timeout pair, identical to the baseline), skipped=24
  (scratch/review-serve-suite-head.log).
- Full serve suite on the commit-2 tree (21b2a3cba0) and the commit-4 tree (d412e7da4b), via temporary
  checkouts, each restored to HEAD afterwards: Ran 2287, OK, skipped=24, no errors
  (scratch/review-serve-suite-commit2.log, scratch/review-serve-suite-commit4.log) - closes the REPORT's O2.
- tools/lint/err_lint.py: clean. tools/lint/layering.py: rc 0; the one `kernels -> families` edge is the
  pre-existing C++ include edge (tools/lint/layering.py:49,63-67 map src/<family>/ to the families layer, not
  serve/families/), as the REPORT says.
- scratch/review-step0.py (the step-0 recount) and scratch/review-verbatim.py (the nine-body verbatim proof)
  are in scratch/ for the manager.

Rules checked: none touched