# REPORT-gate-longctx - the release gate's long-ctx step (PLAN-gate-longctx, the 12-15 RCA's item D)

The plan: add a step to tools/release_gate.py (every host, the host's production config): (1) one conversation
grown in agent-style turns to 200K tokens, (2) one to the configured --max-context or the engine's printed
guaranteed context, (3) restart and restore each from --session-dir and continue one turn, (4) two long (>=128K)
conversations at once. Any refusal (EngineOutOfVram/Ram, "no free memory", "could not hold"), truncation or
finish=length below max_tokens FAILS the gate. Grow contexts with cheap synthetic filler + a needle checked in
the last turn. Off-card: unit tests of the step's pass/fail parsing against recorded log lines (the Paul 12-15
lines in ref/ must FAIL it). This report: what changed, the tests run and their results, the expected wall time
per host, the GPU tests owed to the manager, and the open questions.

Run unattended, no GPU touched (no CUDA/HIP binary, no engine, no server, no nvidia-smi load): the step's first
real runs are the manager's, listed below. Relative paths only; scratch/ (the commit-message files, the dry-run
config) stays out of the tree.

## 1. What changed (three commits, on saguaro/q1-gate-longctx)

### 5900524104 - gate-longctx step 1: the step and its pass/fail parsing (tools/release_gate.py, docs/RELEASE-CHECKS.md)

- **The `long-ctx` step** on every host, after `long-answer` (steps_for, steps_for_win): a model step -
  MODEL_STEPS carries it, so the prod-clear (the claim, the in-flight wait, the per-host production stop, the
  always-restore trap, the VRAM check) wraps it, and Paul's box's agents are held around it (the hold pairs now
  8, not 7). The win VM's copy SKIPs while nvidia-smi does not answer (the card gate, before any work), like
  the other model steps there.
- **The step's script** runs `tools/qwen4/long_ctx_check.py --config "$CFG" --root "$BETA" --port <the gate's
  port> --long-tokens <a.longctx_tokens> --timeout <a.longctx_timeout>` on the install's own run config - the
  host's production config in the beta install, the same `_config_pick` the served-smoke / monitor / page /
  long-answer steps use.
- **The parsing is pure and the gate's own**, like the soak's (the module's comment cites the RCA's recorded
  lines): `LONGCTX_REFUSAL_RE` / `longctx_refusal_lines` - the plan's refusal words (EngineOutOfVram /
  EngineOutOfRam - serve/qfn_engine.py's exceptions; "no free memory" - qfn_engine.py:389's no-VRAM end;
  "could not hold" - generate.cpp:28836's admission-failure line), the engine's refusal reasons ("no RAM is
  left" / "no VRAM is left" - generate.cpp:18178's err texts, qfn_engine.py's RAM_SHORT / VRAM_SHORT), the
  slot budget's line (the RCA's, generate.cpp:18178), and BADM with a memory-refusal marker (`BADM <slot> 0
  ram` / `... 0 solo` - generate.cpp:29078's rule: a memory refusal always says solo or ram; a bare BADM 0 is
  the request ending as the engine said and is not one). `longctx_answer_verdict` - the 1.3.4 bug's shape
  (test_batch_admit_fallback.py: "a budget refusal ending the request with its one token and finish length,
  which the client read as max tokens"): finish=length below max_tokens fails; the budget's own end (length at
  the cap) is honest; any other end than stop/length is not finished. `longctx_needle_verdict` - the needle
  checked in the last turn (the plan): gone -> truncation's detector fires; finish=length on the needle turn
  truncates it; the disguise outranks the needle. `LONGCTX_RESTORE_RE` / `longctx_restore_lines` - the
  post-restart turn's own evidence (the engine's ctx_source=disk/ram at generate.cpp:26034, sess_event=restored,
  the cache's line, the server's read-back lines - qfn_engine.py:870, vision_smoke's check_disk anchors); a
  turn with none re-read the prompt from 0 and fails (the RCA's failure lives in the restore path).
- **Knobs**: `--longctx-tokens` (default 200000 - the plan's 200K) and `--longctx-timeout` (default 3600 s -
  a 200K prompt's prefill is minutes on the slow hosts, and the pair runs two at once). The module docstring's
  step list, the model-steps sentence and the dry-run's printout carry the step.
- **docs/RELEASE-CHECKS.md**: the step as item 7 (the load/soak items renumbered 8/9), the prod-clear list, and
  the 12-15 RCA added to the incidents the gate would have caught.

### 94309d257d - gate-longctx step 2: the tool (tools/qwen4/long_ctx_check.py)

The install's own server.py on the gate's own port, the config copied with only its port, log and saved-
conversation folder moved (served_smoke's rule; api_key popped, SAGUARO_NO_BROWSER) - the same lifecycle the
long-answer / vision-smoke tools use, plus one restart (the restore item). The four items, in the plan's order:

1. **grow-200k** - one conversation grown in agent-style turns to `--long-tokens` (clamped to the host's
   context when it is smaller, with a NOTE): the vault code `ZULU-7-4412` planted in the first turn,
   tool-result-shaped synthetic filler per turn (ckpt_reuse_bench's corpus - SYSTEM_LINES / tool_message /
   filler, deterministic from `--seed`, the cheap filler the plan names), every answer appended exactly as
   answered (the reuse-critical rule), ~8K tokens per turn (`--turn-tokens`). The prompt's own token count
   comes from the server's `usage.prompt_tokens` (exact, not estimated), so the loop stops with the needle
   turn's prompt under the goal and the answer's budget inside it - no ContextOverflow by construction. Every
   growth turn's end goes through `longctx_answer_verdict` (the 1.3.4 disguise), the last turn through
   `longctx_needle_verdict`.
2. **grow-ctx** - one conversation grown to the configured `--max-context` (read from the config's args) or
   the guaranteed context the engine prints at load (`GUARANTEED_RE`, "guaranteed context ... N", last line
   wins - the RCA's correction B's line; the engine side, paul-kv-giveway-164k, has not landed in this tree,
   so until it does the configured --max-context is the target and a box that cannot hold what it configures
   fails here, which is the point).
3. **restore** - each conversation's turn save waited for before the restart (the serve path's write-behind -
   `wait_saved`: the sess_event=turn_saved/wrote line or the engine's "turn save (...)" line, ckpt_reuse_bench's
   TURN_SAVE_RE, with the >= expected-256 rule so an earlier turn's smaller save never matches; per
   conversation, right after its needle turn, so the wait's window stays that conversation's alone), the
   server restarted, each grown conversation continued one turn from `--session-dir`: the needle recalled AND
   the restore's own lines in the log since the restart (`longctx_restore_lines` - a turn with none re-read
   from 0 and fails: the RCA's failure lives in the restore path).
4. **pair** - two long conversations (>= `--pair-tokens`, the plan's 128K) grown and answered at once, one
   thread each (ThreadPoolExecutor): both needles recalled, no refusal between them.

Then the refusals: `longctx_refusal_lines` over the engine log (the config's log - the engine's stderr) and
the server's own output over the whole run (a refusal the server retried and answered is still a refusal -
the 12-07 rule: a refusal while a cache can yield is a bug), plus every failed request's error body (its
HTTPError text, scanned the same way). Exit 0 only when every item passes. The parsing is release_gate's own
(imported the way the soak step's scripts import it - the install is a checkout of this tree, so gate and
hosts read the verdict one way).

### 89f3adb636 - gate-longctx step 3: the tests (tools/test_release_gate.py)

- **LongCtxParsing** - the plan's off-card pin, over recorded lines: the Paul 12-15 lines verbatim from
  ref/RCA-paul-164k-20261215.md (the slot budget's "has no room for 164374 cells in slot 0", "BADM 0 0 solo:
  the solo session still holds it", "the GPU had no free memory for this request ... try it again") each FAIL
  `longctx_refusal_lines`; the engine's own lines (generate.cpp:18178's three err texts, :28836's
  could-not-hold, `BADM 0 0 ram`) fail it too; a plain end does not (a bare `BADM 0 0` / `BADM 3 1`, the
  ctx_source line, a turn save, a start, and the resident-budget's "has no room for any tier" line -
  generate.cpp:7747 - stay clean); `longctx_answer_verdict` pins the 1.3.4 shape; `longctx_needle_verdict`
  pins the needle (gone -> truncation; finish=length on the needle turn; the disguise first);
  `longctx_restore_lines` pins the restore evidence (ctx_source=gpu is the live session, not a restore).
- **LongCtxStep** - the generated scripts: the tool on the install's own config (--config / --root / --port,
  --long-tokens 200000 and --timeout 3600 from the knobs, both knobs reaching the script), the step after
  long-answer and in MODEL_STEPS, the win step's SKIP before any work.
- The existing pins updated with the step: STEP_NAMES / WIN_STEP_NAMES, knobs()'s longctx_tokens /
  longctx_timeout, the prod-clear and in-flight lists, Paul's hold pairs (8 model steps) and the tool loop
  (long_ctx_check.py), the win card-gate list.

## 2. Tests run and their results (all CPU-only)

- `/opt/llm/saguaro/.venv/bin/python -m unittest tools.test_release_gate -v` - **144 tests OK** (the 9 new:
  6 LongCtxParsing + 3 LongCtxStep; the 135 prior unchanged). Run once, after step 3, per the plan's
  "run ONLY the test modules the plan names, one at a time". The generated Linux scripts are bash -n clean
  (the module's own SyntaxOfTheGeneratedScripts test, which now covers the long-ctx step on every host).
- `python3 -m py_compile tools/release_gate.py tools/qwen4/long_ctx_check.py` - clean.
- `python3 tools/release_gate.py mangonel v1.3.10-rc1 --dry-run` - the long-ctx step prints after long-answer,
  wrapped in the prod-clear (the claim, the in-flight wait, the VRAM check), the tool's command line as above.
- `tools/qwen4/long_ctx_check.py --config scratch/gate-longctx-cfg.json --dry-run` - the plan prints (items,
  the needle, the verdicts); the config copy moves --session-dir and the log as the rule says.
- The tool imported from a foreign cwd (importlib): the sys.path setup resolves ckpt_reuse_bench and
  release_gate; `read_max_context` / `guaranteed_context` checked on hand-made inputs.

No GPU, no engine, no server, no nvidia-smi: the tool starts a server only when a host runs it.

## 3. Expected wall time per host

The step is prefill-bound: with the engine's prefix reuse the net new prefill per conversation is ~its size,
the growth turns' decode is negligible (~25 x 48 tokens), and the restore turns read the session files from
disk (seconds to a minute). Rates from docs/BENCHMARKS.md's Qwen4-35B-A3B UD-Q4_K_XL rows (long-context
sustained figures estimated where the row measures 2K/8K prompts - flagged):

| Host | Card / model | Prefill (row) | Used | grow-200k | grow-ctx at 1M (256K on the Mac's row) | restore | pair (2x128K) | Total |
|---|---|---|---|---|---|---|---|---|
| mangonel | 4x T4 (the 2x T4 1M-ctx row, #6) | 1020 / 1423 tok/s | ~1000 | ~4 min | ~17-20 min | ~5 min | ~5-8 min | **~30-50 min** |
| mortar | RX 9070 XT 16 GB (1M-ctx, int8 K/V row) | 2273 / 4438 tok/s | ~2000 | ~2-3 min | ~8-11 min | ~4 min | ~3-5 min | **~20-30 min** |
| paul | 1x P40 24 GB (the 1-GPU UD-Q4_K_XL 1M-ctx row) | 857 / 990 tok/s | ~500 (sustained est.; the 2x P40 Q8_0 row read a 548K prompt at 637 tok/s) | ~7-9 min | ~33-40 min | ~6-8 min | ~9-14 min | **~55-80 min** |
| mac | M2 Max 32 GB (UD-IQ3_XXS 256K row) | 619 / 635 tok/s | ~600 | ~6-8 min | ~7-10 min (at 256K) | ~5 min | ~8-12 min | **~30-45 min** |
| win | no GPU passthrough | - | - | - | - | - | - | SKIP (the card gate) |

grow-ctx scales linearly with the target: the configured --max-context (or the engine's printed guaranteed
context, once correction B lands - Paul's 24 GB box's scaled value would shrink its column accordingly). The
totals assume the BENCHMARKS rows' 1M / 256K configs; the hosts' actual production values are open question 2.
Two failure-shape notes: pre-correction-A-C, Paul's box fails the step at the first refusal (the RCA's lines -
the growth turns fail fast at admission, minutes in, not hours), which is the gate doing its job; and a box
whose configured context it cannot hold fails at load or at the first admission, never silently.

## 4. GPU owed to the manager (none run here)

1. **The step's first real run on every host** (mangonel, mortar, paul, mac) - the full step via
   `tools/release_gate.py <host> <ref>` (prod-clear around it), or the tool directly on the host
   (`tools/qwen4/long_ctx_check.py --config <the install's config> --work <a scratch folder>`). Expected:
   PASS on the 1.3.10 hotfix (corrections A-C landed); on Paul's box pre-A-C a FAIL carrying the RCA's lines.
2. **The guaranteed-context line** once paul-kv-giveway-164k (correction B) lands: check the engine's printed
   line against `GUARANTEED_RE` and that grow-ctx picks it up (the recorded line then goes into
   LongCtxParsing - open question 1).
3. **The pair item on the 1-slot host** (Paul's `SAGUARO_ELASTIC_SLOTS=1` + `_GIVE=1`): two 128K conversations
   at once - the RCA's contention scenario; confirm both complete post-fix (the slot hand-over, correction A).
4. **A full rc gate run with the step on all four hosts** (the 1.3.10 hotfix's gate - the RCA's shipping line).
5. **The wall-time figures**: measure the first run per host and correct section 3 (the sustained-prefill
   estimates are the soft part).

## 5. Open questions

1. **The guaranteed-context line's wording.** Correction B (paul-kv-giveway-164k) has not landed in this tree,
   so `GUARANTEED_RE` ("guaranteed context" followed by the number, last line wins) is the loosest honest
   parse of a line that does not exist yet. When B lands, pin the engine's real line here and in
   LongCtxParsing; until then the configured --max-context is the target.
2. **The hosts' production --max-context values.** Section 3 assumes the BENCHMARKS rows' 1M / 256K configs;
   the four hosts' actual configured (and, post-B, guaranteed) values decide grow-ctx's wall time and whether
   the 200K / 128K items clamp (the tool clamps with a NOTE).
3. **The pair's placement.** The pair runs on the same server instance after the restore (the plan's 3-then-4
   order), so A and B's restored contexts still count against the budget during it - harsher, and closer to
   the RCA's double-charge scenario than a fresh server would be. If the manager wants the pair on a fresh
   server instead, it moves before the restart (a one-line move in long_ctx_check.py).
4. **The needle is verbatim.** The model must repeat `ZULU-7-4412` exactly (temperature 0, a one-line
   question, the filler never contains it). If a host's model paraphrases, the step fails on the needle line -
   the first run's answer text is in the work folder (the tool prints the char count; the failure names the
   reason), and a per-model needle word may be owed.
5. **The save-wait's figures** (>= expected-256 tokens, the write-behind's ~120 s, --save-timeout 300) are
   pinned against the parsers' shapes (the recorded lines in LongCtxParsing) but not against a live server's
   save timing - the first host run is the measurement (open question in section 4's item 5's company).
6. **CHANGELOG**: no entry added - the gate step is an internal QA tool and the soak step's commit
   (2bb3d3de64) set the precedent; the 1.3.10 hotfix's entry is the integration's (carrying A-C from
   paul-kv-giveway-164k). Flagged in case the manager wants one.