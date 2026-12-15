# REPORT-kl-qwen4-fix.md - tools/qfn/kl.py reaches READY and scores the planned tail on Qwen4; a per-prompt failure no longer costs the run

Plan: PLAN-kl-qwen4-fix.md (base kl-qwen4-set, HEAD 0232c3f0bb; the manager's three failed P40 runs in ./ref/run2.out,
the engine excerpt in ./ref/engine-agent-tools-excerpt.txt). Two code commits carry the fix, both tools/qfn/kl.py:
71ca1fb561 (the split pins - the plan's issue 1 and the split half of issue 2) and e30aac6ff9 (the per-prompt
resilience - the other half of issue 2); this report is the third, force-added past the shared info/exclude that names
REPORT-*.md, the house way. No GPU, no engine, no card time: every check here is CPU-only. No engine/serve/generated
code touched (serve/qfn_engine.py untouched, no regeneration owed); no CHANGELOG entry (a tool-only fix, the
bdb5b633a8 precedent); the frozen tools/qfn/kl-set-qwen4.json is UNTOUCHED (sha256 9006c31f...b9aa re-verified). No
sub-agents, no questions asked, relative paths only, no cd, no git stash, no git add -A; scratch files and command
output under scratch/ (gitignored, not committed).

## 1. What changed (tools/qfn/kl.py only)

### Issue 1 - the engine needs --batch 1 since 1.3.7 (commit 71ca1fb561)

The solo decode loop is gone: --serve answers in batch slots, and generate.cpp:6883-6887 refuses a serve run without
one ("--serve needs --batch 1 or more: the main context's solo decode loop is gone ... (the server passes --batch 1
by default)", return 2) - the engine exited before READY, so kl.py's wait_for(("READY",), 1800) got None and the run
died with "the engine did not get READY". The manager's local FIXED patch ("--batch", "1") is now the tool's:

- FIXED gains "--batch", "1" (appended after the config's args; the engine parses in order, generate.cpp:3593, so a
  later occurrence would win anyway - but see the next bullet).
- DROP_VALUE gains "--batch" and "--slots" (the engine's alias for the same option, generate.cpp:3594), so a config's
  own slot count is dropped and re-set by FIXED instead of fighting it - the same drop-and-pin pattern --adapt-every /
  --pcie-frac / --suffix-draft / --prompt-cache already follow.
- One slot is also what the harness always measured: the pre-1.3.7 runs decoded in the solo loop (one request at a
  time), and generate.cpp:14445-14450's note keeps the single-request window semantics (the SAGUARO_ROUTE_TAIL_SKIP
  default and the PCIe auto-share) at --batch <= 1 - both already pinned by FIXED_ENV / FIXED.

### Issue 2a - why agent-tools scored 1092 instead of the set's 1028 (commit 71ca1fb561)

The diagnosis, from the engine's own code (this tree, all line numbers verified):

- A fresh prompt is read in parts cut at {reread_to, root_at, message_at, turn_at, n - 1}
  (generate.cpp:27402); every part of at most --short-read tokens goes through the verify windows
  (windows_ok, generate.cpp:26209-26215; the part loop, 27715-27741), and SAGUARO_LOGPOS writes one row per token
  the windows read (generate.cpp:26388-26405 -> Verifier::window_logprobs, verify.cpp:4180; the row's first column
  is the absolute position pos0 + t). kl.py's run then checks the row count against the set's `scored`.
- turn_at = the LAST <|im_start|> (generate.cpp:27240-27244; turn_token defaults to 248045, generate.cpp:1048 - the
  Qwen4 set's im_start). The #458 tail-role adjustment (27247-27252) is inert here (--tail-role-token not passed,
  default -1). root_at: leading_run_end (SAGUARO_CACHE_ROOT_RUN on by default) names 421 for agent-tools - the second
  turn opens with a different role - which is below --prompt-cache-root's 2048 (generate.cpp:1045, 27272-27281), so
  root_at = -1, the same kl.py's cuts() models. Both agree; neither splits the prompt.
- message_at is the difference: ONLY when SAGUARO_CACHE_MESSAGE_BOUNDARY is on (the manager's P40 config env carries
  =1, ref/run2.out), generate.cpp:27286-27288 calls message_checkpoint_boundary(ids, resume, turn_at, turn_token)
  (engines/qfn/include/strata/program/message_boundary.hpp:9-18; min_prefix 8192, max_tail 1024), which scans back
  from turn_at - 1 for the previous <|im_start|> within 1024. The agent transcript's last COMPLETE message - the
  assistant <tool_call> turn agent_prompt's final call() writes - opens at 12494, exactly 64 tokens before
  turn_at = 12558 (the unclosed final "user\n<tool_response>\n" turn whose 1024-token tail is the scored one), and
  12494 >= 8192, so message_at = 12494.
- The extra cut windows the 64-token segment [12494, 12558) (64 <= --short-read 1038) and logs its positions too:
  64 + 1028 = 1092 rows, the set expects 1028 - every run stopped there (ref/run2.out, all three), and the old code
  aborted the whole run, writing no meta.json.
- Why only agent-tools: its final assistant turn is short (64 tokens); the five doc prompts' previous turn is
  8k-28k tokens, so no <|im_start|> sits within 1024 of their turn_at, message_at = -1, and they score their planned
  1030 (ref/run2.out confirms: prose-ops 1030, code-cpp 1030).

The fix - the scoring side, not the set: FIXED_ENV gains "SAGUARO_CACHE_MESSAGE_BOUNDARY": "0". FIXED_ENV is applied
after the config's env (cmd_run), so the pin holds whatever the config says; --env still overrides it. With it off the
engine adds no message_at cut, its split is exactly what cuts() models, and agent-tools scores the set's 1028.

Why not rebuild the set to expect 1092 instead (the plan's "fix the set OR the scoring"):

- the frozen set stays valid as committed (the manager's Paul runs used it; sha256 unchanged), and the plan's
  measurement is ONE planned tail per prompt - the 64 extra positions are the assistant tool-call turn, not the
  "next part of a file the agent already read" the transcript's tail is;
- the message-boundary checkpoint is a serve-side chat-cache placement, irrelevant to one-shot scoring; with it on,
  those 64 tokens are read through the windows instead of batched - a rounding-path difference the harness must not
  inherit from whatever env a config happens to carry (the same reason ROUTE_TAIL_SKIP and PREFILL_CPU_SHARE are
  pinned);
- expecting 1092 would ALSO require pinning the boundary to 1 (else the count is 1028 again) - no more deterministic
  than the =0 pin, and it would bake the extra segment into every future comparison.

cuts()'s docstring now records the pin (no code change in build/cuts/doc_prompt/agent_prompt - the build path and the
frozen set are untouched by this fix).

### Issue 2b - a per-prompt failure keeps the other prompts' results (commit e30aac6ff9)

- cmd_run's prompt loop: a prompt the engine answered badly (ERR / nonfinite) or whose scored count differs from the
  set is marked in meta.json - {"name", "error", "s"} - printed as FAILED, and the run GOES ON. Only a dead engine
  (p.poll() not None) or no answer at all (done None - it exited, or 1800 s of silence) still ends the run.
- fail() now writes meta.json first (with an "aborted" note) whenever prompts have scored, so an engine death
  mid-run keeps everything that finished instead of losing the whole run the old way.
- read_run skips a marked prompt ("error" in the entry): compare reads the rest; the failed prompt's rows stay in
  logpos.tsv unread, and the next prompt's line range accounts for them (verified: the prompt after a failed one
  slices its rows correctly past the orphans). A missing logpos.tsv no longer crashes read_run either.
- The run exits 1 when any prompt failed (a summary line names them): bench/card-138/run_batch.py's KL gate stops on
  rc != 0 and prints the output - loud - but the data is there for a manual compare. rc 0 still means every prompt
  scored its planned count.

## 2. CPU tests run and their results (no GPU; the plan names no test modules - none exist for kl.py)

Under the setup's .venv (/opt/llm/saguaro/.venv/bin/python; the system python3 lacks regex for the tokenizer path,
though nothing below needs it). Test doubles live in scratch/ (gitignored): fake_engine.py (a protocol-level stand-in
- READY, GEN 1 <ids> -> logpos rows + DONE, QUIT; knobs KLTEST_MODE ok|mismatch|die, KLTEST_MISMATCH_NAME,
KLTEST_DIE_AFTER), set-test.json (3 small prompts), cfg-test.json (a Qwen4-shaped config carrying --batch 2 and
SAGUARO_CACHE_MESSAGE_BOUNDARY=1 on purpose), split_model.py (a faithful Python port of the engine's split - the turn
scan, leading_run_end, message_checkpoint_boundary, the cuts loop with windows_ok - run over the FROZEN ids).

1. **syntax / parsers**: ast.parse over tools/qfn/kl.py - OK; the staged intermediate of commit 71ca1fb561 parses too;
   kl.py --help and build/run/compare --help all OK.
2. **dry-run against the frozen set** (no engine): the engine line carries --batch 1 (the config's --batch 2 dropped
   by DROP_VALUE), --prompt-cache 6, --short-read 1038 from the set; the env line carries
   SAGUARO_CACHE_MESSAGE_BOUNDARY=0 (the pin overriding the config's 1), SAGUARO_LOGPOS_EXTRA=248046 (the set's
   im_end), _TOPK=64. (The empty HIP_VISIBLE_DEVICES in the listing is carried from the parent os.environ -
   pre-existing, unrelated.)
3. **the split model over the frozen ids** (scratch/split_model.py) - the diagnosis and the fix, in numbers:
   with the boundary ON, agent-tools scores 1092 (message_at 12494, the extra 64-token segment windowed) - exactly
   Paul's failure - and the other five 1030, exactly ref/run2.out; with the boundary OFF (the pin), every prompt
   scores its set field: prose-ops 1030, code-cpp 1030, agent-tools 1028, yaml-config 1030, code-py 1030,
   prose-notes 1030. agent-tools' parts with the pin: [0, 12558) batched, [12558, 13586) windowed = 1028.
4. **the run path against a fake engine** (fake_engine.py, 3-prompt set):
   - clean (mode=ok) twice: both runs rc 0, meta.json complete (per-prompt first_line/end_line), and
     compare(run-a, run-b) PASS (KL 0, top-1 100%, confident top-1 100% - the fake top-2 gap is 1.0 nats);
   - mismatch on agent-tools (the LAST prompt - Paul's exact case): "FAILED: 73 positions scored, expected 9 ... the
     run goes on", rc 1, the summary line, meta.json complete with agent-tools marked; compare(run-a, run-m1) skips
     agent-tools and PASSes p1/p2;
   - mismatch on p2 (a MIDDLE prompt): marked, the run goes on, agent-tools - after it - still scores 9 rows at
     lines 76:85 (p2's 71 orphan rows correctly skipped by the range math); compare PASSes p1 + agent-tools;
   - engine death after p1 (mode=die): meta.json written with p1 ok + p2 marked + "aborted"; compare reads p1, PASS.
5. **the set is untouched**: sha256 tools/qfn/kl-set-qwen4.json = 9006c31f...b9aa (re-verified after the commits);
   the build path (cuts()/cmd_build/doc_prompt/agent_prompt) has no code change, so a rebuild at this commit would
   produce the same file (not re-run here: the Qwen4 pack tokenizer is not in the tree - the prior report §2's
   GGUF-head build is the way, and none is owed since the set is unchanged).

No other test modules: the plan names none (tools/test_rename_upstream.py's "tools/qfn/kl.py" is a path string in a
rename test, not a behaviour test; nothing exercises kl.py's run/compare).

## 3. The exact commands to rerun on Paul (the plan's ask)

The three failed runs (ref/run2.out) were the SAGUARO_SM61_EXPERT_GRP gate of REPORT-kl-qwen4-set.md §4 (the
run-grp0/run-grp1 dirs, SAGUARO_SM61_EXPERT_GRP=0/1). This fix unblocks them unchanged: NO engine rebuild (nothing
here touches the engine) and NO config edit (the tool appends --batch 1 and pins SAGUARO_CACHE_MESSAGE_BOUNDARY=0
over the config's env; the configs may keep both keys as they are). From a checkout at this commit:

```sh
# Paul, from the checkout's root. PY: the install's .venv python (compare needs numpy; run needs only stdlib).
PY=<install>/.venv/bin/python
CFG=<the Qwen4 test config, its "exe" the port-sm61-expert-grp-v2 build's saguaro-qfn>   # gpu [1], as §4
OUT=<a folder outside the install, e.g. /data/llm/kl-sm61-expert-grp-12-15>
mkdir -p "$OUT"

# the two configs, by hand (REPORT-kl-qwen4-set.md §4's copy; the off arm first):
$PY - "$CFG" "$OUT" <<'EOF'
import json, pathlib, sys
cfg = json.loads(pathlib.Path(sys.argv[1]).read_text())
cfg["gpu"] = [1]
env = dict(cfg.get("env") or {})
out = pathlib.Path(sys.argv[2])
for arm, v in (("off", "0"), ("on", "1")):
    c = dict(cfg, env=dict(env, SAGUARO_SM61_EXPERT_GRP=v))
    (out / f"cfg-{arm}.json").write_text(json.dumps(c, indent=1))
EOF

# the two runs. Expect per arm, in order: prose-ops 1030, code-cpp 1030, agent-tools 1028 (the fix - it was 1092),
# yaml-config 1030, code-py 1030, prose-notes 1030 scored; rc 0; a complete meta.json (six prompt entries, no
# "error"/"aborted" keys). A prompt that still fails is marked and the run goes on (rc 1, the rest comparable).
$PY tools/qfn/kl.py run --config "$OUT/cfg-off.json" --set tools/qfn/kl-set-qwen4.json --out "$OUT/base"
$PY tools/qfn/kl.py run --config "$OUT/cfg-on.json"  --set tools/qfn/kl-set-qwen4.json --out "$OUT/on"

# the table + the verdicts (the PASS rule prints with it; §4's rule is unchanged):
$PY tools/qfn/kl.py compare "$OUT/base" "$OUT/on" --json "$OUT/kl.json"
```

While they run / after: §4's on-arm start-up line check stands (the sm61-expert-grp kernel's line in the ON arm's
engine.log, absent in the OFF arm's). Re-runs reuse the turn checkpoints the first run saves (ref/run2.out's
"restored 20023/28023 tokens" lines): the restore path is unaffected by the pin - the turn checkpoint at turn_at is
still saved and restored, only the message-boundary checkpoint goes away, and a resumed read scores the same tail
part (resume = turn_at -> the [turn_at, n-1) part, 1028/1030 rows, exactly as a fresh read).

## 4. GPU tests owed to the manager

- §3's two kl.py runs + compare on Paul's P40 (gpu [1]) - the SAGUARO_SM61_EXPERT_GRP accuracy gate, now unblocked:
  the witness this fix owes is agent-tools scoring 1028 (not 1092) on both arms, rc 0, complete meta.json, and the
  compare table over all six prompts.
- Optional, only if the manager wants the old failure mode on the record: one run with
  `--env SAGUARO_CACHE_MESSAGE_BOUNDARY=1` (it overrides the pin) - agent-tools is then marked failed (1092 vs 1028),
  the run goes on, rc 1, meta.json complete with the mark, compare reads the other five. Not required by anything.
- The port branch's own owed list stands beside (REPORT-kl-qwen4-set.md §5: the sm_61 nvcc compile, the HIP compile,
  sm61_expert_grp_parity both arms, the full build, the REPORT §5 load matrix) - not duplicated here.

## 5. Open questions

1. **A run with no confident positions FAILs its verdict - pre-existing, seen only in synthetic data.** compare's
   summary computes top1_conf = conf_agree / max(conf, 1); when no scored position has a ref top-2 gap >= 0.5 nats
   (conf = 0), top1_conf = 0% and the verdict appends "confident top-1 0.00% < 99.5%" even for a bit-identical run
   (observed with the fake engine's first top-k draft, gap 0.1 nats; the real model's gaps clear 0.5 nats routinely,
   and the manager's runs never got that far). Out of this plan's scope - a one-line guard (skip the check when
   conf = 0, or count it as agreed) is the lead's call.
2. **The root scan can diverge from cuts() for a prompt this set does not have.** cuts() models the first-boundary
   root (the engine's SAGUARO_CACHE_ROOT_RUN=0 scan); the engine's default is the run-end scan (leading_run_end).
   For the six frozen prompts both give root_at = -1 (agent-tools' first boundary is 421 < 2048; the doc prompts have
   no boundary before turn_at). A future prompt with two or more leading same-role turns whose run-end sits at/above
   --prompt-cache-root would split differently - the run now MARKS such a prompt failed loudly rather than
   mis-scoring silently. Not pinned: the engine's production default is kept, and the failure is visible.
3. **Whether the manager ever wants the boundary ON in a KL run.** --env SAGUARO_CACHE_MESSAGE_BOUNDARY=1 overrides
   the pin, but then agent-tools scores 1092 and is marked failed - the harness's design is one planned tail per
   prompt (cuts()). If the lead ever wants the last assistant turn scored too, that is a set rebuild (scored 1092)
   plus a cuts() that models the boundary - a deliberate act, not a run-side flag.
4. **run does not pass --turn-token from the set.** The engine's default turn_token (248045, generate.cpp:1048) is
   the Qwen4 set's im_start - and the same id the server uses for every model (serve/qfn_engine.py:2928) - so both
   frozen sets split correctly today; a pack whose <|im_start|> is not 248045 would need `--arg=--turn-token <id>`
   (or the tool learning to pass it). Noted, not changed - out of this plan's scope.
5. **The conf=0 quirk and the root divergence are the two ways a future split can still bite**; both now fail
   loudly (a marked prompt, rc 1) instead of silently poisoning a comparison - the resilience half of issue 2 is what
   makes the pins safe to rely on.