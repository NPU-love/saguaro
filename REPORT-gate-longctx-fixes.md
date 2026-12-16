# REPORT-gate-longctx-fixes - two harness bugs in the long-ctx gate step (PLAN-gate-longctx-fixes; base saguaro/q1-rel-1310-rc1 = v1.3.10-rc1)

The plan: two harness bugs in `tools/qwen4/long_ctx_check.py`, both seen in the v1.3.10-rc1 gate
(`ref/mangonel.out`, `ref/mortar.out`): (1) grow-ctx overshoots the configured context - the last growth turn
sends 1048782 prompt tokens + 48 to a 1048576-token config and the server rightly refuses it; (2) the needle
turn's 256-token answer budget runs out on a thinking model (finish=length - mortar's pair, Paul's pair, the
Mac's grow-200k).  Fix both, CPU-test each on a fake server that counts tokens, and keep a finish=length on
the needle turn a FAIL.  This report: what changed (the plan's items 1-3 mapped to their commits), the
thinking-off choice and why, the tests run and their results, the GPU owed to the manager, the open questions,
and Rules checked.

Run unattended, no GPU touched (no CUDA/HIP test binaries, no engine, no server, no nvidia-smi load): the
step's first real runs on the cards are the manager's, listed in section 4.  Relative paths only (the
sanctioned venv python the one absolute path); scratch/ (the diagnostic scripts, gitignored) stays out of the
tree.

## 1. What changed (the plan's items 1-3 -> commits, on saguaro/q1-gate-longctx-fixes)

### Item 1 - the grow-ctx overshoot -> commit 13b91fc7e0 (tools/qwen4/long_ctx_check.py + the new tools/qwen4/test_long_ctx_check.py)

**The bug.**  `grow_conv` grew one conversation in agent-style turns.  Its old stop checked only whether the
post-answer prompt (`prompt_n`, the server's `usage.prompt_tokens`) was at or over the goal minus a fixed
reserve (`grow_tokens + needle_tokens + 512` = 816); when it was not, the loop appended a FULL `--turn-tokens`
(default 8192) filler and sent the next growth turn anyway.  So the next request's prompt - `prompt_n` + the
answer's tokens + a full ~8192-token filler - could jump past the goal.  At the rc1 gate, grow-ctx sent 1048782
prompt tokens + 48 to a 1048576-token config; the server refused it ("maximum context length is 1048576 tokens;
prompt (1048782 tokens) + max tokens (48) exceeds the context; requests are never truncated"), failing grow-ctx
and its restore item (ref/mangonel.out, ref/mortar.out).

**The fix.**  Every filler is now sized from the server's own `usage.prompt_tokens`, never appended blind.  A
new `final_filler_tokens(goal, prompt_n, used, a)` computes how many tokens the FINAL growth turn's filler may
take so every request that follows lands at or under the goal: the final growth turn itself (its answer budget
`grow_tokens`), the needle turn (`needle_tokens` plus the question, `NEEDLE_QUESTION_TOKENS`=64), and the
restore item's continuation of the needle turn (both again - the restore re-sends the question over the saved
history), less `FINAL_MARGIN`=512.  The loop appends a full `--turn-tokens` filler while a full turn's room
remains (`room >= turn_tokens`), otherwise a final filler of exactly `room` (when `room >= MIN_FINAL_FILLER`=256),
otherwise it grows no more and the needle turn runs on the history it has.  The old fixed `reserve` is gone.
The sizing reads the server's exact count each turn (`prompt_n` from `usage.prompt_tokens`, `used` from
`usage.completion_tokens`), so the filler estimate's error never accumulates across turns.

**The tests** (tools/qwen4/test_long_ctx_check.py, `TestGrowCtxSizing` - 5 tests).  A fake server (`FakeServer`)
counts tokens its own way (the corpus's ~1.33-tokens-per-word rule - `ckpt_reuse_bench.filler`'s - plus a
message's framing: the harness filler estimate's rival, not its own estimate), refuses a request whose
prompt + max_tokens exceeds its context the way the real server does (400, the same message shape), and records
every request it got.  The tests assert the step's invariant directly - NO request the harness sends exceeds
the context - and that the conversation still grows to near the context (the fix must not stop growth early).
They run at ctx=8192, turn_tokens=2048: at that size the OLD stop logic provably overshoots (it sends prompt
8550 + 48 > 8192 - verified by replaying the old logic against the fake server and by
scratch/find_old_overshoot.py), so these are real regression guards, not tests the old code happened to pass.
(At a 1024-token filler the old logic happens to stay under, so a test there would be weak - hence 2048.)

- `test_growth_never_exceeds_the_context` - no refusal, every recorded request's prompt+max_tokens <= ctx, and
  the needle turn's request footprint within one filler of the goal (growth did not stop early).
- `test_restore_continuation_never_exceeds_the_context` - the restore item's continuation (a `needle_turn` over
  the history that now ends with the needle question and its answer) fits too; this is why the sizing reserves
  TWO (needle + question) pairs.
- `test_a_thinking_model_eating_the_growth_budget_never_exceeds` - the gate hosts' shape: a growth turn's
  thinking eats its 48-token cap (finish=length, the usage says grow_tokens, the content stays empty); the
  sizing reads the usage, so it still never exceeds.
- `test_no_room_for_a_final_filler_still_never_exceeds` - a goal too small for even one sized final filler:
  the loop grows no more, the requests stay under the context, and the needle is still recalled.
- `test_final_filler_tokens_is_the_room_left_after_the_answer_budgets` - the sizing arithmetic, and the
  no-room (negative) case.

### Item 2 - the needle turn's budget on a thinking model -> commit bec51ea1fd (tools/qwen4/long_ctx_check.py + the test module's TestNeedleThinkingOff)

**The bug.**  The needle turn asks the model to report the planted vault code (`ZULU-7-4412`) verbatim in one
line under a `--needle-tokens` (256) answer cap, and requires finish=stop (`release_gate.longctx_needle_verdict`
fails any other end).  On a thinking model the model's thinking consumes the 256-token budget before the
one-line answer, so the turn ends finish=length and the step fails - at the rc1 gate on mortar's pair, Paul's
pair and the Mac's grow-200k (ref/mortar.out: "the needle turn: finish=length: the needle turn's answer was
truncated (the budget 256 ran out ...)").

**The choice** (the plan offers two - send with thinking off, or a budget large enough for thinking + one line,
"pick one and say why").  **Thinking off.**  The needle turn is now sent with
`chat_template_kwargs {"enable_thinking": false}`:

- The question asks for one line of verbatim recall, which needs no thinking; thinking only adds tokens that
  can exhaust the budget.
- A budget "large enough for thinking" is a guess: how much a model thinks before answering is not bounded by
  anything the harness can name.  The rc1 gate guessed 256 and lost; a more verbose thinker exhausts 2048 too.
  Thinking off removes the guess - the answer is one line, so 256 is honestly enough.
- The server supports exactly this field on the path the harness uses: `/v1/chat/completions` reads
  `chat_template_kwargs` in `serve/frontend.py`'s `openai_to_messages` (serve/frontend.py:733-735 -
  `enable_thinking` false -> the template kwarg `{"enable_thinking": False}`), and the Qwen4 template renders
  that as a closed think block (pinned at serve/test_qwen4_frontend.py:101).  The native `/api/chat` path's
  `"think": false` maps to the same thing (serve/model_api.py:150-151).
- It keeps the plan's hard requirement: with thinking off, a finish=length on the needle turn is a true
  truncation (or the 1.3.4 refusal in disguise), and `release_gate.longctx_needle_verdict` is UNCHANGED, so it
  still FAILS.  A bigger budget with thinking on would weaken finish=length as a truncation detector (a
  truncated thinking answer could still hit the larger budget and read as stop).
- It does not tighten item 1's sizing: keeping `needle_tokens`=256 keeps the sizing's `2*(needle+question)`
  reserve small; a bigger budget would eat the room to grow toward the max-context.

The growth turns keep the default (thinking on) - only the one-line recall probe closes it.  `serve/` is not
touched at all (the diff is tools/qwen4/ only), so `serve/qfn_engine.py`'s generated-file rule is never
engaged.

**The tests** (`TestNeedleThinkingOff` - 4 tests):

- `test_the_needle_turn_sends_thinking_off` - the recorded needle-turn request carries
  `chat_template_kwargs {"enable_thinking": False}`; the growth turns do not (thinking-off is the needle
  turn's alone).
- `test_the_field_the_needle_turn_sends_is_the_one_the_server_reads` - pins the harness<->server contract on
  the ACTUAL recorded request: fed through `serve/frontend.py`'s `openai_to_messages`, the needle turn's body
  maps to `{"enable_thinking": False}`.
- `test_a_finish_length_on_the_needle_turn_still_fails` - the plan's hard requirement, in both shapes: the
  budget ran out (finish=length, the tokens at the budget - the rc1 shape) and the 1.3.4 refusal in disguise
  (finish=length below the budget); each still returns a non-None verdict (FAIL).
- `test_the_needle_turn_still_recalls_with_thinking_off` - thinking off does not cost the recall: the planted
  fact is still answered (finish=stop, the needle in the text).

### Item 3 - the CPU tests for both + this report

The CPU tests for both bugs are the test module above, added alongside each fix (`TestGrowCtxSizing` for item
1 in 13b91fc7e0, `TestNeedleThinkingOff` for item 2 in bec51ea1fd): 9 tests, all CPU-only, one module run one
at a time.  This report is item 3's deliverable.  No GPU.

## 2. Tests run and their results (all CPU-only)

- `/opt/llm/saguaro/.venv/bin/python -m unittest tools.qwen4.test_long_ctx_check -v` - **9 tests OK**
  (`TestGrowCtxSizing` 5 + `TestNeedleThinkingOff` 4; the finish=length test carries two subTests).  Run once
  after each commit, one module, one at a time, per the run rule "run ONLY the test modules the plan names".
  The fake server is a localhost thread on port 0; nothing is written (`Logs` only stats two files that do not
  exist and reads (0, 0)); no engine, no GPU, no nvidia-smi.
- `python -m py_compile tools/qwen4/long_ctx_check.py tools/qwen4/test_long_ctx_check.py` - clean.
- `tools/test_release_gate.py` (which holds the gate's long-ctx pins) was NOT run - the plan does not name it,
  and inspection confirms the diff touches nothing it pins: its long-ctx pins (`LongCtxParsing` over
  `release_gate.py`'s pure parsers, `LongCtxStep` over the generated command line) cover `release_gate.py` and
  the step's script generation, neither changed here (`git diff --stat 6cc7533799..HEAD` is
  `tools/qwen4/long_ctx_check.py` + the new `tools/qwen4/test_long_ctx_check.py` only); the module's one
  `"enable_thinking": True` pin (tools/test_release_gate.py:1073) is the soak step's long-answer script,
  unrelated.  An internal change to `long_ctx_check.py`'s growth/needle logic does not reach those pins.

No GPU, no engine, no server, no nvidia-smi: the tool starts a server only when a host runs it; the tests' one
live process is the fake-server thread, stopped in cleanup.

## 3. What changed, by file

- `tools/qwen4/long_ctx_check.py` (+49/-10): `final_filler_tokens` + the `NEEDLE_QUESTION_TOKENS` /
  `FINAL_MARGIN` / `MIN_FINAL_FILLER` constants and `grow_conv`'s sizing (item 1); `needle_turn`'s
  `chat_template_kwargs {"enable_thinking": False}` (item 2).  `release_gate.py`'s verdicts are unchanged.
- `tools/qwen4/test_long_ctx_check.py` (new, 292 lines): the fake server that counts tokens and refuses an
  over-context request, and the 9 tests (5 for item 1, 4 for item 2).

## 4. GPU owed to the manager (none run here)

1. **The fixed step's first real runs on the hosts that failed at rc1**:
   - **mangonel + mortar grow-ctx** (the 1M-context overshoot): confirm grow-ctx now PASSes - no "maximum
     context length ... exceeds" refusal - and the conversation grows to near the configured/guaranteed
     context (the sizing lands the needle turn just under it, never above).
   - **mortar's pair, Paul's pair, the Mac's grow-200k needle turns**: confirm the needle turn now finishes
     with stop (thinking off) and recalls `ZULU-7-4412` verbatim - the rc1 finish=length failures gone.
2. **On a live Qwen4 server**, the needle turn's `chat_template_kwargs {"enable_thinking": false}` renders as
   a closed think block and the model still recalls the needle in one line (the CPU tests pin the request
   field, the `openai_to_messages` mapping and the finish=length FAIL; the live template render + recall is
   the manager's).  The growth turns (thinking on) are unaffected.
3. **The restore item's continuation turn on a live server** (thinking off): the needle recalled after the
   restart, the restore's own lines present (ctx_source=disk/ram, sess_event=restored, the read-back), and the
   continuation's request fits the context (item 1's sizing reserves for it).
4. **A full rc gate run with the step on all four hosts** (mangonel, mortar, paul, mac) - the 1.3.10 shipping
   gate.
5. **The sizing's margins against a real tokenizer**: `NEEDLE_QUESTION_TOKENS`=64 and `FINAL_MARGIN`=512 are
   estimates over the corpus's ~1.33-tokens-per-word filler rule; the first host run is the measurement
   (confirm no overshoot refusal and growth to near the configured context - open question 2).

## 5. Open questions

1. **A parallel branch refactors the same two files.**  `saguaro/q1-p0-gm-per-engine` (NOT in this branch's
   history - `git merge-base --is-ancestor` confirms its commits are absent) makes `long_ctx_check.py`
   engine-general, adds `tools/qwen4/prepare_long_session.py` and `--prepared-session`, and carries its own
   `tools/qwen4/test_long_ctx_check.py` (22 tests).  This fix is on the plan's v1.3.10-rc1 base; merging the
   two branches will conflict on both `long_ctx_check.py` and `test_long_ctx_check.py`, and reconciling them
   (e.g. re-applying these two fixes onto the engine-general tool) is the manager's call.  That branch was not
   touched and none of its changes were pulled in.
2. **The sizing's constants are estimates.**  `NEEDLE_QUESTION_TOKENS`=64 (the needle question's tokens) and
   `FINAL_MARGIN`=512 (the margin over the corpus's ~1.33-tokens-per-word filler rule) are pinned against the
   fake server's count, not a real engine's.  The first host run measures them (section 4 item 5); if a host's
   tokenizer counts the filler materially above 1.33/word, `FINAL_MARGIN` may need raising.
3. **Thinking off assumes verbatim recall needs no thinking.**  For `ZULU-7-4412` (unique, never generated by
   the filler) at temperature 0 this is sound, but the live recall is the manager's to confirm (section 4
   item 2); if a model fails to recall with thinking off, a per-model handling may be owed.
4. **CHANGELOG**: no entry added - the gate step is an internal QA tool, and the original gate-longctx step's
   report (b9542d495a) set the precedent of flagging the omission rather than adding an entry.  Flagged in case
   the manager wants one.

## 6. Rules checked

- **Rules checked: none touched.**  The diff is tools/qwen4/ only (`long_ctx_check.py` + the new test module);
  it references no SPEC id, and this branch carries no `plans/arch-next/SPEC-saguaro.md`, no
  `ref/SPEC-saguaro.md` and no `tools/review_lint.py` (all verified absent), so no SPEC rule applies and the
  review lint could not run here.
- **Run rules honoured**: no GPU (no CUDA/HIP test binaries, no engine, no nvidia-smi load - the only live
  process is the tests' localhost fake-server thread); stayed inside the worktree (nothing read, listed or
  written outside it - no /tmp, no /opt/llm beyond the sanctioned venv python for running Python, no other
  /data/llm folders); relative paths only (the sanctioned venv python the one absolute path); no `cd`, no
  `git stash`, no `pkill -f` / `pgrep -f`; scratch files only in ./scratch/ (gitignored); ran ONLY the test
  module the plan names (tools.qwen4.test_long_ctx_check), one at a time; `serve/qfn_engine.py` never edited by
  hand (never touched - the generated-file rule not engaged); committed after each numbered step (13b91fc7e0
  item 1, bec51ea1fd item 2, this report item 3), `git add` of the named paths only (never `git add -A`); no
  Co-Authored-By / Claude-Session / Assisted-by lines; no sub-agents; no questions asked (unattended - decided
  and carried on); the plan carried out step by step.