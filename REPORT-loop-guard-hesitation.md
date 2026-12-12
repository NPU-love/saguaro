# REPORT - loop-guard-hesitation (1.3.8)

Plan: PLAN-loop-guard-hesitation.md - PolyStrata #674's idea (MIT credit), per the up-smp-1212 report section 2.3
(recovered from this repo's git history, `git show saguaro/q1-up-smp-1212:REPORT-up-smp-1212.md`; the plan's
/data/llm path was not read - off-limits). Four commits on the branch, one per part, plus this report.

## What changed

The loop guard caught exact loops only (one block of 8-2048 tokens repeated back to back). A model that is not
looping exactly can still be stuck: short prose lines again and again while it thinks ("Wait." / "Let me
check." / "OK." ... - 8K-16K+ tokens of it on the small quants we ship). The plan's port: extend the guard with
PolyStrata #674's short-prose-line hesitation score and fire the EXISTING close-thinking path, with its own
off-switch SAGUARO_LOOP_GUARD_HESITATION.

**Part 1 - `serve/loop_guard.py` (2583aa1072).**
- `hesitation_score(text)` - their heuristic, ported from the PR's public diff (fetched with `gh pr diff 674
  --repo simplexai-labs/PolyStrata`, the one network operation, disclosed; the diff sits untracked in
  scratch/pr674.diff): the last HES_WINDOW (16) non-empty lines (earlier lines only say whether a code fence is
  open), at least HES_SHORT_MIN (15) of them short prose (<= HES_SHORT_CHARS 56 characters, <= HES_SHORT_WORDS 9
  words, a letter in them; fenced and indented code, JSON, list and other structured lines skipped - their three
  regexes verbatim), and of those the repeated-line fraction and the distinct-word fraction give the score
  (>= 0.75 repeated with <= 0.42 distinct, or >= 0.50 with <= 0.35); past HES_THRESHOLD (0.65) it fires. Their own
  test vectors reproduce exactly (ACTION_STUBS 0.714, "Wait."x16 and OK/Wait/Hmm 1.0, every structured case 0.0,
  15+bullet 1.0, the varied-prose pair 0.0).
- `Hesitation` - the buffer and the cadence: fed the thinking's text a token at a time, it scores every
  HES_EVERY (128) tokens; `reset()` starts over.
- `hesitation_on(env)` - the off-switch: on unless SAGUARO_LOOP_GUARD_HESITATION says 0/off/false/no/none.
- `Action` gains `hesitation: bool = False` (default: every existing construction and reader unchanged); its
  `describe()` says "hesitation - short lines written again - in the thinking at token N: thinking closed".
- `LoopGuard.resume()` applies no penalty for a hesitation's close - PolyStrata #674 keeps the request's sampling,
  and so does this (the exact loops' penalty path is untouched).
- `ToolSafeGuard` takes `hesitation=` and fires the existing path: past the threshold, in the thinking and outside
  tool calls, it returns `Action(CLOSE_THINKING, 0, 0.0, 0, "thinking", at, True)` - nothing dropped. Its
  `_follow()` now takes the token's text (computed once per token instead of inside `_follow`), which is what the
  Hesitation is fed; `resume()` resets the buffer (dropped repeats are no longer what it holds).
- The plan says "extend LoopDetector"; LoopDetector is the token-id periodicity check and the score needs the
  token's TEXT, so the score lives beside it in the same module as its own class (the report's own wording -
  "extends the detector with their short-prose-line score" - is the summary; the PR's own shape is a text scorer
  too). Open question 1.

**Part 2 - `serve/server.py` (97e04109ff).** `Service.run`'s `attempts()` builds the request's ToolSafeGuard with
a `loop_guard.Hesitation()` when `loop_guard.hesitation_on()`, None otherwise. A hesitation's close then runs the
server's existing CLOSE_THINKING path unchanged (`_sliced`: drop 0, the model's own end-of-thinking token appended,
the engine resumed from prompt + what was kept, the request's own sampling back; `_loop_noted`'s server-window line
and the `thinking_closed` count carry it). No new counter: the close is a `thinking_closed`, and the window line
names the hesitation. Open question 4.

**Part 3 - `serve/test_loop_guard.py` (5527b036cd).** 11 new tests, the module 84 green:
- `Hesitation` (unit): their vectors (positive and the nine structured negatives plus the 15+bullet edge); the
  varied-short-lines pair; the cadence and reset; the off-switch; the guard closing a stub thinking through the
  existing path with the sampling never changing (resume leaves `until` at 0 - `sampling()` returns the request's
  own dict at once); a tool call's text is never hesitation.
- The plan's false-fire set ("real thinking samples, code, lists"): `NORMAL` - reasoning that varies its lines
  (long sentences with one "Hmm."), a plan as a numbered list, a plan as bullets, code in a fence, a JSON draft, a
  markdown table, twenty short lines that all differ, an answer to the user - every one scores 0.0. Plus the
  module's 73 pre-existing tests (the strict loops, the tool calls, the collapse, the server runs) all green with
  the score on by default.
- Server level: a stub thinking is closed at token 256 with the model's own end-of-thinking token, the answer
  follows (finish "stop"), two engine calls, the second's sampling identical to the first's, detected/
  thinking_closed 1, the Monitor's line says "hesitation"; SAGUARO_LOOP_GUARD_HESITATION=0 lets the same thinking
  run to the cap with nothing detected; stubs in the ANSWER close nothing.

**Part 4 - docs (1c262b8253).** `docs/SETTINGS.md`: the SAGUARO_LOOP_GUARD_HESITATION row beside
SAGUARO_LOOP_GUARD, the section's Hesitation bullet, the off line. `CHANGELOG.md`: one line under 1.3.6 in user
words (the house shape - int-136f's precedent; the plan's 1.3.8 number is the manager's to move, open question 3).
`NOTICE.md`: the PolyStrata credit after the Turing int8 idea-port paragraph (PR #674 open, MIT, ported from its
public diff).

**Default: on.** The plan's condition - "default on only if the unit tests show no false fires on normal thinking"
- is met: the new NORMAL set, the module's own thinking samples and all 73 pre-existing tests pass with it on.

## Files

- serve/loop_guard.py, serve/server.py, serve/test_loop_guard.py, docs/SETTINGS.md, CHANGELOG.md, NOTICE.md
- scratch/pr674.diff, scratch/report-1212.md (working copies, untracked, the house pattern)
- serve/qfn_engine.py untouched; no engine file touched (the generated-file rule not engaged)

## Tests run (CPU only, one at a time, off-card)

- `serve.test_loop_guard` - 84 tests, OK (run after part 3; the 73 pre-existing re-run after part 2 with the
  wiring on were also green before the new tests landed).
- `tools/test_settings_doc.py` - 5 tests, OK (the new env name is read by serve/ and carried by the docs row).
- `py_compile` clean on both changed Python sources.
- The PR's own validation vectors were reproduced as a pre-check of the port (listed under part 1).

## GPU tests left to the manager (none run here - no CUDA/HIP binary, no engine, no nvidia-smi)

Nothing in this change needs a card: it is serve-side Python over token ids the server already reads, and the
close path is the existing one every engine runs. Optional, if a window exists:
1. A real-model smoke with thinking on (any of GLM / Qwen4 / DeepSeek on a T4 or the 9070 XT): a long agent turn
   or a reasoning-heavy prompt with the guard on - the server window must show NO "hesitation" line on normal
   thinking (the off-card false-fire set says it will not; a real model's lines are the confirmation).
2. A stub-loop repro on a small quant (the #674 report's 8K-16K-token hesitation case, e.g. a Maya-XS-class quant
   on a T4): the thinking closes with the model's own end-of-thinking token, the answer follows, and the request's
   sampling never changed (no repetition_penalty in the second engine call).

## Open questions

1. "Extend LoopDetector" vs a sibling class: implemented as `hesitation_score` + `Hesitation` in
   serve/loop_guard.py (LoopDetector is token-id based; the score needs text - upstream's is a text scorer too).
   The wiring is in ToolSafeGuard, the only guard the server builds.
2. The plan's summary ("last 16 non-empty lines, 15+ short ... threshold 0.65") reads as one rule; the PR's diff
   shows both numbers are upstream's: 15 = window_lines - 1 (the minimum short-prose lines in the window) and 0.65
   the score threshold over the repeated-line / distinct-word fractions. The port follows the diff, which is the
   authority; the plan's wording is the survey's compression of it.
3. The CHANGELOG line sits under 1.3.6 (VERSION is 1.3.6; the plan's title says 1.3.8) - the release number is
   the manager's to move, per the int-136f precedent of leaving the line under the latest section.
4. A hesitation's close counts as `thinking_closed` (and `detected`) like any close - no separate monitor
   counter; the server-window line and the Monitor's hover text say "hesitation". A separate counter would be a
   one-line follow-up if the manager wants the split in /metrics.
5. Cadence shape: upstream checks every 128 OUTPUT tokens at a clean parser boundary and cuts the engine call
   there; ours checks every 128 THINKING tokens inside the guard's per-token push (the close runs at the next
   token boundary, which for the byte tokenizer and any real one is within a token or two of upstream's). The
   close path itself is identical.
6. `Hesitation` holds the whole thinking's text (upstream's scorer scans the whole reasoning for fence state);
   memory is bounded by the thinking budget / max_new (~4 bytes a token) and the rescan cost O(n^2/128) is
   negligible at our sizes. A bounded window with incremental fence state would be the optimization if a
   budget-less giant thinking ever shows up.
7. PolyStrata #674 is an OPEN upstream PR (their "wrap" mode also wraps on the passage-coverage score, which this
   tree's exact detector already covers in substance); re-diff if it merges rebased. The credit in NOTICE.md says
   so.
8. The off-switch is environment-only (SAGUARO_LOOP_GUARD_HESITATION), per the plan - not a run-config or
   request key like SAGUARO_LOOP_GUARD's. A config key would follow loop_guard_setting()'s shape if wanted.