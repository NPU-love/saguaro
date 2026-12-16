# FIX-REPORT.md - p0-agent-gaps: the twenty-first-cycle review's findings mapped to what changed or why not

Input: REVIEW-RESULT.md (FIX-FIRST, twenty-first cycle, review of HEAD 0c812b5ec8, review commit 640e45ef9e).
The review's one new finding is INFO-1 (cosmetic, unreachable note - dead code); FIX-FIRST-1 is the carried
plan-item-3 deferral; INFO-2..7 are the carried no-action items. This pass's tree changes: (1) the INFO-1 fix
in tools/measure/agent_gaps.py (commit 2128e677f7, pure deletion, 4 lines), then (2) this rewrite of
FIX-REPORT.md (the house per-task pattern, INFO-7). Every leg below was re-verified live in-worktree this
pass, not trusted from the messages.

## FIX-FIRST-1 (carried) - plan item 3's production run + numbers: NOT CHANGED HERE; the deferral stands and routes to the manager

**Why not changed**: the run is structurally impossible inside this task's run rules, and the review itself
scopes the disposition to the manager ("Nothing further is owed coder-side"; "the disposition is the manager's
in one step"; "no substitute (fixture or synthetic numbers as the run's) would be true" - so inventing numbers
from the fixtures or synthetics is forbidden). Re-verified live this pass:

1. **The plan's log is outside the worktree**: PLAN-p0-agent-gaps.md:3 names
   `/opt/llm/saguaro/saguaro-qwen4-35b-a3b-ud-q4_k_xl.log`; this run's rules forbid reading, listing or
   writing any path outside the worktree (refused AND run-ending; the sanctioned venv python is the one
   absolute path, for running Python only). A plan-vs-rules conflict only the manager can resolve.
2. **No copy in the worktree or git history** (re-verified this pass): the on-tree find adds only
   serve/testdata/load-*.log (load-test artifacts), the tools/card_tests console logs, and this task's
   gitignored scratch/ synthetics (scratch/agent-gaps/*.log, scratch/agent-gaps/qwen4-turns.jsonl);
   `git log --all --diff-filter=A --name-only -- '*.log' '*.jsonl' '*turns*'` over ALL refs adds only
   bench/results, docs/bench-results and similar artifacts - no production log, no *-turns.jsonl ever.
3. **Caveat (a) stands as the review re-pinned it**: serve/server.py carries no `logctx.begin()` at HEAD, so
   this build writes no `[req conv slot]` tags and even with access the .log would refuse rc 2; both real
   fixtures are untagged. Re-run live through the tool after the INFO-1 fix this pass: both refused rc 2
   with guidance byte-identical to the review's re-verified state (mangonel-p124q-refusals.txt: "2 done
   line(s), none carrying a conversation identity"; qwen4-batch-reads-20261205.txt: "0 done line(s)";
   outputs in scratch/fix22-*).
4. **Caveat (b) stands**: the numbers can only come from `<stem>-turns.jsonl`, which needs `"turn_log": true`
   (serve/turn_record.py's `turns_file_path`), else enable-and-wait 14+ days or poll the 1000-turn
   `GET /metrics/turns` ring. REPORT-p0-agent-gaps.md section 3 step 0 settles which.

**No substitute invented**: fixture or synthetic numbers presented as the run's would be false. **No waiver
invented**: no PLAN-UPDATE/RCA created - the review re-verified none exists or is named, correct per the
binding rule. **House precedent**: e43bc40392 (REPORT-rc1-soak-paul.md) records the identical conflict and
routing ("The production soak run is the manager's").

**The manager's one step**: run REPORT-p0-agent-gaps.md section 3's exact commands on mangonel and mortar
(step 0 settles whether `turn_log` is on; commands 1-4: the mangonel .log, the mangonel turn records + client
log, mortar, and the pooled one-window run D-027 wants), or accept the e43bc40392 precedent explicitly. The
tool prints the numbers AND the proposed `recent_s` (the pooled p90 rounded up to 30 s) when it runs.

## INFO-1 (new this pass) - unreachable note: FIXED (commit 2128e677f7)

The review: agent_gaps.py:414-415's `if facts.tagged_lines and not tagged:` note can never fire - :404-410
already returns when `tagged` is empty, so at :414 `tagged` is guaranteed non-empty and `not tagged` is always
False; the tags-without-conv-key case the note was meant for is refused accurately by :404 (pinned rc 2 by the
NOCONV_LOG test, test_agent_gaps.py:208-212). Dead code, no behaviour change.

**What changed**: removed the unreachable branch (old :414-415) and, with it, the `LogFacts.tagged_lines`
counter that existed only to feed it - after the branch's removal the counter was write-only (no test or other
code reads it; grep over tools/, serve/, engines/ empty). Pure deletion, 4 lines, tools/measure/agent_gaps.py
only. Verified: `py_compile` clean; the plan's one named module re-run - `TMPDIR=scratch
/opt/llm/saguaro/.venv/bin/python -m unittest tools.test_agent_gaps` - Ran 24, OK (0.043 s), CPU only, one
module, one at a time; both real fixtures re-run live and refused rc 2 with byte-identical guidance (above);
`--help` rc 0. No test changed or weakened.

## INFO-2..7 (carried) - no action owed; reasons re-checked this pass

- **INFO-2** (`META_KV_RE` can split a value at a later `key=` inside it): the review itself concludes "No
  cheap fix disambiguates a client-controlled key vocabulary" - only `user-agent` is consumed
  (agent_gaps.py:197 post-fix), the writer truncates every value to 64 chars (serve/server.py conv_meta_text
  `str(v)[:64]`), and the key set matches `CLIENT_META_HEADERS`. Pathological at worst. Not changed.
- **INFO-3** (log-mode arrivals carry +/- 0.5 s and are engine-take, late by a queue wait): a property of the
  done line's whole-second `{el:.0f} s`; disclosed (agent_gaps.py:17-20, :79-80; REPORT:71-77). The
  numbers-bearing path (record mode) is exact - the record's `time` is the true arrival `stat.queued_at`.
  Not changed.
- **INFO-4** (log mode untested against a real tagged log): none exists in tree or history (re-verified this
  pass, above); the mode refuses rather than guesses (agent_gaps.py:402-408 post-fix; both fixtures refused
  rc 2 live this pass). Not changed.
- **INFO-5** (`kind_from_ua` deviations from `logctx.client_kind`: +hermes, Mozilla -> one web-ui kind,
  uniform `[:24]`): all disclosed, and the opencode / Hermes / web-UI split is the plan's ask. Not changed.
- **INFO-6** (the log's conv tag is a prompt-history hash, not the conversation id): sound - the tool
  correctly refuses to join it with the client-log ids and pairs `--client-log` positionally with the .jsonl
  inputs only (agent_gaps.py:444-447, validated :500-502 post-fix). Not changed.
- **INFO-7** (FIX-REPORT.md / REVIEW-RESULT.md overwritten each cycle): the house per-task pattern; followed -
  this file overwrites the previous cycle's per-task FIX-REPORT, old content recoverable in git.

## Plan conformance after this pass

1. **The tool** (PLAN:3): DONE (8c131eba69 + 0e41a2d3bd), unchanged but for the INFO-1 dead-code deletion
   (no behaviour change; 24 tests re-run OK). The disclosed adjustment stands: the plan's "read serve/qfn_engine.py
   and server.py to find the identifier logged" lands on no identity on this build's done lines (no
   `logctx.begin()` in serve/server.py), so the tool pairs by the identity the server does log - the turn
   records' `conversation` - and refuses rc 2 rather than guess with reused slots.
2. **The report shape** (PLAN:4): DONE (8c131eba69 + 59feef6f1c), unchanged - p50/p90/p99 and n per model
   family and per client kind, `--days` default 14 per input, pooling, `--json` raw gaps, `propose_recent_s`
   rounding the pooled p90 up to 30 s (pinned test:159-164).
3. **The mangonel run + numbers + the manager's mortar command** (PLAN:5): the report and the exact commands
   DONE (e3e8b733b4, REPORT section 3, re-read ready); the run and the numbers remain deferred to the manager
   - FIX-FIRST-1 above, re-verified live this pass.
4. **CPU tests with a synthetic log** (PLAN:6): DONE (24 tests), re-run this pass after the INFO-1 fix:
   `TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest tools.test_agent_gaps` - Ran 24, OK
   (0.043 s), CPU only, one module, one at a time. No test changed or weakened.

## GPU tests left to the manager

**None.** REPORT section 5 stands: this task is a CPU-only, read-only log/records tool - no engine build, no
card run, no nvidia-smi load, nothing owed on any card. The one deferred run is FIX-FIRST-1's production
measurement - a CPU read of a file outside the worktree, the manager's, exact commands in REPORT section 3.

## This pass's rules

Two commits, named paths: 2128e677f7 (tools/measure/agent_gaps.py - the INFO-1 fix) and this FIX-REPORT.md
rewrite; nothing else staged, no git add -A, no git stash. No GPU, no engine, no nvidia-smi, no CUDA/HIP
binaries. No sub-agents; no questions asked. Relative paths only (the sanctioned venv python the one absolute
path); scratch/ for temp files (scratch/fix22-*: the two fixture refusals' stderr/stdout); nothing read,
listed or written outside the worktree; no cd/cd ..; no attribution lines.