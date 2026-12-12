# REVIEW-RESULT - loop-guard-hesitation (read-only review of 5e3df4a14f..HEAD)

VERDICT: MERGE-WITH-NITS

Reviewed `git diff 5e3df4a14f8b8631b72e6be5b3d7d430d3127e5f..HEAD` (five commits: 2583aa1072 the score,
97e04109ff the wiring, 5527b036cd the tests, 1c262b8253 the docs, d6fc776ebb the REPORT) against
PLAN-loop-guard-hesitation.md and REPORT-loop-guard-hesitation.md. The port is faithful to the source it
discloses (scratch/pr674.diff, untracked and git-ignored, the house pattern - verified line by line against
the PR diff below), the feature-off path is unchanged, the close runs the existing path with the sampling
never changing, and the tests really exercise the change (both named modules re-run here, green). One
MEDIUM (the off-switch's config path) and two NITs; nothing blocking. No code edited, nothing committed
but this file.

## MEDIUM-1 - the off-switch is not in SERVER_ENV: the config's "env" path silently leaves it on

- serve/loop_guard.py:344 reads SAGUARO_LOOP_GUARD_HESITATION from os.environ; serve/server.py:7920-7924
  builds the Hesitation behind hesitation_on().
- The config's "env" block reaches the server's own os.environ only through SERVER_ENV
  (serve/server.py:10901-10908, applied by apply_server_env serve/server.py:10911-10918 - "the rest go to
  the engine"). SAGUARO_LOOP_GUARD_HESITATION is not in it, so `"env": {"SAGUARO_LOOP_GUARD_HESITATION":
  "0"}` in a run config (or `--env`, which puts every setting there - the docstring at serve/server.py:10912,
  and docs/SETTINGS.md:56 tell the reader to pass settings that way) does NOT turn the score off: it is
  handed to the engine, which ignores it, and the on-by-default score keeps running. The sibling switch is
  in SERVER_ENV (serve/server.py:10904) and works from the config; the new row sits directly beside its in
  the same table (docs/SETTINGS.md:274-275).
- Mitigations: the real process environment does work (pinned end to end at serve/test_loop_guard.py:753-763);
  the report's open question 8 discloses "env-only ... not a run-config or request key like SAGUARO_LOOP_GUARD's";
  and SAGUARO_LOOP_GUARD_COLLAPSE_MAX (serve/loop_guard.py:730) has the same pre-existing gap, so the tree
  tolerates it once. But this is the kill switch of a feature that is ON by default and closes thinking, and
  the report's "env-only" covers a config KEY, not the config "env" route this switch's own table row implies.
- Fix (one line, for the coder - the brief keeps me read-only): add "SAGUARO_LOOP_GUARD_HESITATION" to
  SERVER_ENV (serve/server.py:10901-10908). No test pins the list's contents, so nothing breaks.

## NIT-1 - the score watches only the guard's first thinking phase (inherited shape, undisclosed)

- LoopGuard.in_think is True only at construction (serve/loop_guard.py:195) and is never set back to True
  (the only writes are the False at :209, :228, :237); ToolSafeGuard.push feeds the buffer only while
  in_think (serve/loop_guard.py:401). A stub loop in a LATER thinking phase of the same answer (the server's
  own continuations re-open thinking - serve/server.py:8084, 8123) is therefore never scored, while upstream
  re-tests `parser.state == "reasoning"` at every check (scratch/pr674.diff:140-146) and would catch it.
- The exact detector has the same inherited shape (those tokens count as "answer" loops,
  serve/loop_guard.py:213-218 - which fire sooner, not later), so this is not a regression; but the report
  does not disclose it, and a one-line comment beside serve/loop_guard.py:401 would.

## NIT-2 (disclosed - report open question 6) - the whole thinking is rescanned every 128 tokens

- Hesitation.push rescans the request's full thinking text at every check (serve/loop_guard.py:331-338):
  O(n^2/128) character work and O(max_new) memory per request. At this tree's sizes (an 8K-16K-token
  thinking: ~128 scans of a few thousand lines) it is negligible - the report's own bound and the
  bounded-window follow-up note stand. No action.

## NIT-3 (disclosed - report open question 3) - the CHANGELOG line sits under 1.3.6

- CHANGELOG.md:24 is under "### Saguaro 1.3.6 (2026-12-11)"; the plan's title says 1.3.8. The report says
  the release number is the manager's to move (the int-136f precedent). Fine as it stands.

## Verified clean (the brief's checklist)

- Port fidelity: hesitation_score (serve/loop_guard.py:274-315) is the PR's reasoning_hesitation_score
  (scratch/pr674.diff:287-332) verbatim - the 16-line window and fence walk, the short-prose rule (56
  characters, 9 words, a letter, indented/fenced code and the three regexes at :269-271 vs :281-284),
  HES_SHORT_MIN 15 = their window_lines - 1, both fraction branches and their constants (0.75/0.42,
  0.50/0.35), the 0.65 threshold and the 128 cadence (LOOP_WRAP_CHECK_EVERY). The fire test
  `score >= threshold` (serve/loop_guard.py:403) matches theirs (scratch/pr674.diff:152-153). Note (INFO,
  upstream's own shape, not a port defect): both branches always return past the threshold when reached
  (the first returns >= 0.75; the second returns round(1 - distinct, 3) >= 0.65 exactly when distinct <=
  0.35), so against HES_THRESHOLD the score is effectively binary - upstream behaves the same.
- Feature OFF unchanged: with SAGUARO_LOOP_GUARD_HESITATION=0 the server builds no Hesitation
  (serve/server.py:7922-7923) and every new branch is skipped by its `self.hesitation is not None` /
  `act.hesitation` guard (serve/loop_guard.py:401, 230, 422); the guard off entirely builds none as ever.
  The _follow refactor computes the same token text once per token in the same order (serve/loop_guard.py:378-397
  vs the old in-_follow `self.piece(t) or ""`); Action's new field defaults False (serve/loop_guard.py:110)
  and no code unpacks an Action as a 6-tuple or constructs one with six positional args besides
  serve/loop_guard.py:219 (the tool-call `_replace` at :416 carries the field). describe()'s non-hesitation
  wording is untouched (:113-119).
- The close path: drop=0 drops nothing (serve/server.py:7532); think_end is appended and can never be None
  (in_think requires it, serve/loop_guard.py:195, :401); resume skips the penalty window for a hesitation
  (serve/loop_guard.py:230) so guard.sampling hands back the request's own dict at once (until stays 0);
  _resumed_sampling strips the budget keys because think_end is in produced (serve/server.py:7133-7137);
  at most one close per request (in_think never re-arms); the held tail is not lost - sent only moves
  forward, so the client still gets every token once (serve/server.py:7464-7466). hits["thinking"] + 1
  before the close (serve/loop_guard.py:404) changes no later kind selection (the answer's first loop is a
  PENALTY either way, :218).
- Locks/threads/stdout: no new lock, no nested acquire, no new thread - the Hesitation is per request,
  built inside the attempt loop (serve/server.py:7920-7924); the window line is one print(..., flush=True)
  (serve/server.py:7304-7305) and the status_lock counts are the pre-existing shape.
- Generated files: serve/qfn_engine.py untouched (the diff is seven files, none of them a generated one).
  env_switches.py needs no regeneration for a serve-side env read - the generator scans only the engine
  trees (tools/gen_env_switch_table.py:23, TREES = ("src", "engines")) - and the docs row is carried
  (tools/test_settings_doc.py re-run here: 5 OK).
- Tests really exercise the change: serve.test_loop_guard re-run here - 84 tests, OK (the report's 84; the
  11 new ones cover the ported vectors both ways, the plan's false-fire NORMAL set, the cadence and reset,
  the off-switch, the guard closing a stub thinking with the sampling never changing, the tool-call
  exclusion, and at the server level the close at token 256 with the model's own end token, the answer
  following, the second call's sampling identical to the first's, the counts and the "hesitation" line, the
  off-switch letting the same thinking run to the cap, and stubs in the ANSWER closing nothing).
  INFO: two NORMAL cases ("short lines that all differ", "an answer to the user") pass in part because
  upstream's own regexes class those lines as non-prose (the colon; no letters) - the varied-short-prose
  property itself is pinned by test_varied_short_lines_score_nothing (serve/test_loop_guard.py:307-311), so
  there is no coverage hole, only a second label on one vector.
- py_compile clean on serve/loop_guard.py, serve/server.py, serve/test_loop_guard.py (re-run here).
- Paths and secrets: the diff touches only in-repo files; no absolute paths, no secrets; the plan's
  /data/llm source path was not read (the report says the source came from this repo's git history); the
  one network operation (the gh pr diff fetch) is disclosed and its copy sits git-ignored in scratch/.
- The report's claims check out: 84 + 5 green re-run here, the file list exact, serve/qfn_engine.py
  untouched, and "nothing needs a card" holds - it is serve-side Python over the token ids the server
  already reads, over the close path every engine runs.

## GPU tests left to the manager (none run here - no CUDA/HIP binary, no engine, no nvidia-smi)

None required. The report's two optional smokes stand as the manager's list:
1. A real-model thinking smoke with the guard on (any of GLM / Qwen4 / DeepSeek): no "hesitation" line on
   normal thinking - the off-card false-fire set says it will not; a real model's lines are the confirmation.
2. A stub-loop repro on a small quant (the #674 report's 8K-16K-token hesitation case): the thinking closes
   with the model's own end-of-thinking token, the answer follows, and the second engine call's sampling is
   identical to the first's (no repetition_penalty).

If MEDIUM-1 is fixed first, add: the config's "env" block route - `"env":
{"SAGUARO_LOOP_GUARD_HESITATION": "0"}` in a run config must keep the same stub thinking running to the cap
(the serve/test_loop_guard.py:753-763 test's shape, driven through apply_server_env instead of the process
environment).