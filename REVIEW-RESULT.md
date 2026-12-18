# REVIEW-RESULT.md - vision-smoke-shape-tie local agent review

MERGE-WITH-NITS

Read-only review of `git diff 16db01c3afc789de9333b71beee67760b140a1d2..HEAD` (2 commits, 3 files +168/-5: the fix
`d126311786` - `tools/qwen4/vision_smoke.py` +17/-5 and the new `tools/qwen4/test_vision_smoke_shape.py` 74 lines -
and the report `d2a5075ea2`) against PLAN-vision-smoke-shape-tie.md and REPORT-vision-smoke-shape-tie.md, every
claim re-verified first-hand, CPU only.

## Verdict

**MERGE-WITH-NITS.** The fix is the check, not the model, exactly as the plan says: the two facts are asked in
separate one-fact asks (`tools/qwen4/vision_smoke.py:124-134`) and parsed strictly per fact by the new
`shape_answer_ok` (`:118-121`), so the near-tie between stopping after 'circle' and adding ' red' has no second
fact left to drop; a wrong colour or a wrong shape still fails, pinned by the new unit test. Two low nits (the
report's tracking, a cost note that understates the second ask), no correctness finding, no required plan item
unkept.

## What was verified

- **Diff scope.** Exactly 3 files: `REPORT-vision-smoke-shape-tie.md` (the report), `tools/qwen4/vision_smoke.py`
  (the docstring's shape row `:8`, the new `shape_answer_ok` `:118-121`, the rewritten `check_shape` `:124-134`),
  and the new `tools/qwen4/test_vision_smoke_shape.py`. The fix commit's stat (+17/-5 on vision_smoke.py, 74-line
  new test) matches the report's claim; no other function or file in the module touched (diff hunks only).
- **Base.** `16db01c3af` is the int-p3d review tip, the plan's "Base: int-p3d", and an ancestor of HEAD
  (`git merge-base --is-ancestor` rc 0).
- **Generated-file rule.** `serve/qfn_engine.py` and `engines/qfn/serve/server.py` are 0-line in the range (not
  in the diff) - the extract route is not owed; the report says the same.
- **Feature OFF / other items unchanged.** The tool has no feature flag; the only behaviour change is the shape
  item. `check_digits`, `check_describe`, `check_followup`, `check_text`, `check_disk`, the picture/request
  helpers and `main` are byte-identical (diff hunks are only the three above).
- **Locks / threads / stdout.** No new lock, no thread, no new print: `check_shape` prints nothing; the item's
  PASS/FAIL line is `main`'s existing one, `flush=True` (`tools/qwen4/vision_smoke.py:351`). The two asks are
  sequential HTTP requests; no interleaving surface.
- **Tests exercise the change.** The test module calls the real `shape_answer_ok` (parsing: both facts pass bare
  or in a sentence, a dropped fact fails - including the observed 'circle'-for-the-colour case - a wrong fact
  fails, `tools/qwen4/test_vision_smoke_shape.py:21-36`) and the real `check_shape` with only the HTTP boundary
  mocked (`:43-52`): exactly two calls, each carrying the picture as `image_url` + a one-fact text question, the
  first about colour and the second about shape (`:54-61`); a dropped colour or a wrong shape still fails the item
  (`:63-70`). No existing test touched or weakened: `test_vision_smoke_saves.py` and everything else is 0-line in
  the range; the test file is new, so nothing went from answered to refused.
- **Re-run here (the plan-named unit test, CPU only, one module, at HEAD).**
  `CUDA_VISIBLE_DEVICES= TMPDIR=$PWD/scratch /opt/llm/saguaro/.venv/bin/python -m unittest
  tools.qwen4.test_vision_smoke_shape -v` -> **Ran 6 tests, OK, rc 0** (0.8 s; log
  `scratch/review_test_vision_smoke_shape.log`), matching the report's 6 OK / 0.76 s. The import of
  `tools.qwen4.vision_smoke` also proves the edited module parses and imports clean. No other module run (the
  plan names no suite); no GPU, engine or `nvidia-smi` anywhere.
- **No out-of-repo path, no secret, no attribution trailer.** The diff carries only repo-relative content; the
  two commits' messages were grepped for Co-Authored-By / Claude-Session / Assisted-by: only the process-note
  sentences that name them as avoided (no trailer).
- **Report claims spot-checked.** The diagnosis (one two-fact greedy answer on a cross-load near-tie) matches
  the base code at `16db01c3af:118-122`; the new PASS/FAIL line carries both answers (`vision_smoke.py:134`);
  the report's three open questions are all disclosed in the report itself.

## Findings (by severity)

### N1 (low) - the report is tracked against the plan's "untracked" clause; disclosed, manager's call

The plan's last line says "REPORT-vision-smoke-shape-tie.md untracked"; the coder committed it (`d2a5075ea2`,
past the shared exclude), disclosing the override and its precedents at `REPORT:58-62`. The same plan-vs-brief
conflict was adjudicated twice on this line without FIX-FIRST: int-p3d review N1 (this worktree's own base,
`16db01c3af`: "the run brief overrode the plan's 'untracked' ... the manager's call, nit") and int-1312a's review
("ruled NOT FIX-FIRST ... nothing missing or deferred ... untracking belongs to the rc final commit"). Nothing is
unkept - the report exists, is accurate, and the deviation is disclosed - so this is a nit, not a FIX-FIRST
trigger; if the manager wants the plan's wording, one `git rm --cached` at the rc final commit.

### N2 (low) - the cost note understates the second ask's prefill

`REPORT:23-24` says the shape item's "wall time grows by one short answer"; in fact the item now sends the picture
twice (`tools/qwen4/vision_smoke.py:128-133`: two independent single-turn requests, each carrying the full
image), so the second ask adds a second image prefill - whether the identical image prefix is reused across the
two asks is a card-side question (prefix reuse), unverifiable CPU-only. The note is incomplete, not wrong about
pass/fail behaviour; the report's GPU section already asks the manager to run the item on the card, where the
timing will show.

### INFO - substring semantics inherited, strictness kept

`shape_answer_ok`'s per-fact case-insensitive substring match (`tools/qwen4/vision_smoke.py:121`) inherits the
old check's substring semantics (a hypothetical "not red" answer would pass); the base check used the same
`"red" in low` test on the combined answer, so this is not a regression, and the plan's strictness requirement
(a wrong colour or shape still fails) is met and pinned (`test_vision_smoke_shape.py:33-36`, `:68-70`).

### INFO - the report's open question 2 stands as flagged

The digits ("42") and follow-up ("50") one-number answers share the cross-load wobble in principle; out of scope
per the plan (fix the check, not the model), flagged for awareness only, no action taken - consistent with the
report.

## Plan conformance

The PLAN carries no numbered items and names no PLAN-UPDATE / RCA as binding; its four requirements, listed:

| # | PLAN requirement | Status |
|---|---|---|
| 1 | Fix the check, not the model: ask the two facts so the answer must carry both (the plan's options: "Answer as: <colour> <shape>", two questions in one turn, or colour and shape in separate asks) | done - `d126311786`; separate one-fact asks chosen, `tools/qwen4/vision_smoke.py:124-134` |
| 2 | Keep it strict (a wrong colour or shape still fails) | done - `shape_answer_ok` `tools/qwen4/vision_smoke.py:118-121`, pinned by `tools/qwen4/test_vision_smoke_shape.py:28-36`, `:63-70` |
| 3 | Unit test the new check's parsing | done - `tools/qwen4/test_vision_smoke_shape.py` (`d126311786`); re-run by me at HEAD: 6 tests OK rc 0 (`scratch/review_test_vision_smoke_shape.log`) |
| 4 | REPORT-vision-smoke-shape-tie.md untracked | done with the disclosed deviation - committed at `d2a5075ea2` per the run brief (`REPORT:58-62`); adjudicated nit per N1 above, the manager's call |

No required item was skipped or passed over by the coder, and no test changed from answered to refused, so no
FIX-FIRST trigger.

## Rules checked

Rules checked: none touched - `plans/arch-next/SPEC-saguaro.md` is absent from this worktree (no `plans/` dir);
the diff is a release-gate test tool's Python only (no engine, server, config, protocol, env or wire surface), and
the brief's checks (generated-file route, locks/threads/stdout, feature-OFF byte-identity of the other items,
tests-exercise-the-change, no-test-weakened, plan conformance) were all performed above.

## GPU work owed to the manager (listed, none run here)

- The real verification of the new check needs the card: run the release gate's vision smoke on mortar
  (`tools/qwen4/vision_smoke.py --config ... [--saves]`, as the gate's steps do) and confirm the shape item
  passes - ideally across **3+ fresh loads**, since the observed failure was load-dependent (2 of 3 loads before
  the fix). The unit test pins the parsing and the two-ask wiring; only the card pins the model's one-fact
  answers. (The report's list; I ran no GPU code.)

## Process notes

REVIEW-RESULT.md is the only file written and committed (named-path add, never `git add -A`); no code edited; no
GPU, engine or `nvidia-smi` run (`CUDA_VISIBLE_DEVICES=` on the one test run); no path outside the worktree (the
one absolute path: `/opt/llm/saguaro/.venv/bin/python`, the documented venv python); the plan-named test module
run once, alone, log under `scratch/`; relative paths only; no `cd`, no `cd ..`, no `git stash`, no
`pkill -f`/`pgrep -f`; no sub-agents; no questions asked; no Co-Authored-By / Claude-Session / Assisted-by lines;
`tools/review_lint.py` run on this file: OK.