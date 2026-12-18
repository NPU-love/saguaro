# REPORT-vision-smoke-shape-tie - the release gate's vision "shape" check flips on a near-tie (test fix)

## Summary

- **Base:** `saguaro/q1-int-p3d` at `16db01c3af`. **One fix commit:** `d126311786` (the check + its unit
  test, the rc3-fixes bundling precedent), **plus this report** (committed per the run brief - see the
  disclosure below).
- **The fix, as the plan says, is the check, not the model.** `tools/qwen4/vision_smoke.py`'s `check_shape`
  asked one two-fact question ("What shape is in this picture, and what colour is it? Answer in a few
  words.") at temperature 0 and passed only if the single greedy answer carried BOTH "red" and "circle". On
  mortar (HIP, 1.4 beta, CB2 12-18) a fresh load answered 'circle' - the colour dropped - in 2 of 3 loads,
  while 10 of 10 answers inside one load and every earlier gate (6/6) said 'circle red'; the picture's
  tokens were unchanged (1510 every run) and the "describe" check on the same picture says "a solid red
  circle" every time. The engine is not bit-repeatable across loads (expert placement), so the two-word
  greedy answer sits on a near-tie between stopping after 'circle' and adding ' red'.
- **New check:** the two facts are asked in **separate one-fact asks** ("What colour is in this picture?
  Answer with the colour only." / "What shape is in this picture? Answer with the shape only."), each on the
  same red-circle picture - a one-fact answer has no second fact to drop, so the near-tie has nothing to
  flip. Each answer is parsed **strictly** on its own fact by the new `shape_answer_ok(colour, shape)`
  (case-insensitive substring per fact, as before): a wrong colour ("blue") or a wrong shape ("square")
  still fails, and a dropped fact still fails. The PASS/FAIL line now carries both answers
  (`colour 'red'; shape 'circle'`), so a future flip shows which fact dropped.
- **Effect on the item:** the "shape" item now makes two chat requests instead of one (its wall time grows
  by one short answer; every other item unchanged). No other item, no other tool, no engine or server
  file touched (`serve/qfn_engine.py` and `engines/qfn/serve/server.py` untouched - no generator run owed).

## Files changed (commit `d126311786`)

- `tools/qwen4/vision_smoke.py` (+17/-5): `check_shape` rewritten as the two one-fact asks + the parsing
  helper `shape_answer_ok`; the module docstring's shape row updated to match. No other function touched.
- `tools/qwen4/test_vision_smoke_shape.py` (new, 74 lines): the unit test the plan names - the parsing
  (`shape_answer_ok`: both facts pass bare or in a sentence; a dropped fact fails - including the observed
  'circle'-for-the-colour case; a wrong fact fails) and the two-ask wiring (`check_shape` against a canned
  `chat`: exactly two calls, each carrying the picture as `image_url` + a one-fact text question - the first
  about colour, the second about shape; a dropped colour or a wrong shape still fails the item).

## Tests run and results (CPU only, one module at a time)

- `tools/qwen4/test_vision_smoke_shape.py` - the plan-named unit test, run per the module docstring:
  `CUDA_VISIBLE_DEVICES= TMPDIR=$PWD/scratch /opt/llm/saguaro/.venv/bin/python -m unittest
  tools.qwen4.test_vision_smoke_shape -v` from the repo root: **6 tests, OK, rc 0** (0.76 s; log
  `scratch/test_vision_smoke_shape.log`). The import of `tools.qwen4.vision_smoke` by the test also proves
  the edited module parses and imports clean.
- **Not run (not plan-named):** the rest of the tools suite, `tools/qwen4/test_vision_smoke_saves.py`
  (untouched by this change - it pins `save_trouble`, which this commit does not edit), ctest, serve, and
  any GPU/engine target. No GPU, engine or `nvidia-smi` was run anywhere in this worktree.

## GPU work owed to the manager

- The real verification of the new check needs the card: run the vision smoke on mortar
  (`tools/qwen4/vision_smoke.py --config ... [--saves]`, as the release gate's steps do) and confirm the
  shape item passes - ideally across **3+ fresh loads**, since the observed failure was load-dependent
  (2 of 3 loads before the fix). The unit test pins the parsing and the wiring; only the card pins the
  model's one-fact answers.

## Open questions for the manager

1. **The report's tracking.** The plan's last line says "REPORT-vision-smoke-shape-tie.md untracked"; the
   run brief says to commit it. The brief was followed (the int-p3a/b/c tracked-report precedent, and the
   int-p3d review's N1 - the brief overrides the plan's "untracked"). The name sits on the shared exclude
   (line 1821), so the report is committed with `git add -f`, the house way. If the manager wants it
   untracked after all, drop it from the index.
2. **The same near-tie can bite other short greedy answers.** The digits ("42") and follow-up ("50") items
   are one-number answers with the same cross-load placement wobble in principle, though they have never
   flipped (6/6 gates, 10/10 in-load). Out of scope per the plan (fix the check, not the model); flagged
   only for awareness - no action taken.
3. **The wiring test pins keywords, not exact wording.** It pins that the first ask is about colour and the
   second about shape (and both carry the picture); a future rewording that keeps those words passes.
   Deliberate - the fix is the one-fact split, not the phrasing.

## Process notes

- Relative paths only (the one `/opt/llm/saguaro/.venv/bin/python` is the documented venv python); no
  `cd`, no `git stash`, no `pkill -f`/`pgrep -f`; worktree-contained throughout; scratch files and the
  test log under `scratch/` (gitignored). No sub-agents; no questions asked; no Co-Authored-By /
  Claude-Session / Assisted-by lines. `git add` by named path only (never `-A`), except the report's
  `-f` (the shared exclude, the house way for the reports).