# REPORT-p0-agent-gaps.md - 1.4 migration P0 item 6: measure real agent gaps (D-027; PLAN-p0-agent-gaps.md)

The plan's four items: (1) the tool, (2) its report shape, (3) the mangonel run + the manager's mortar command,
(4) CPU tests with a synthetic log.  Items 1, 2 and 4 are done and committed; item 3's run is the manager's -
the production log is outside the worktree and the run rules keep this run inside it (the same finding the
rc1-soak and ckpt-reuse runs recorded: e43bc40392's REPORT-rc1-soak-paul.md, and
tools/qwen4/test_ckpt_reuse_bench.py's docstring).  Section 3 carries the exact commands.

## 1. What changed, and the commits

| Commit | Files | What |
|---|---|---|
| 8c131eba69 | tools/measure/agent_gaps.py, tools/measure/__init__.py (new) | the tool: plan items 1-2 |
| bc66820c23 | tools/test_agent_gaps.py (new) | the CPU tests: plan item 4 (22 then) |
| 59feef6f1c | tools/measure/agent_gaps.py, tools/test_agent_gaps.py | several inputs pool (D-027 wants mangonel + mortar in ONE window); tests 24 |

Nothing else changed: no serve/ file, no engine file, no docs file, no GPU code.  serve/qfn_engine.py was not
touched (the generated-file rule was never engaged - no server code changed).  PLAN-p0-agent-gaps.md stays
untracked (the house pattern); this report is force-added past the shared info/exclude that names REPORT-*.md.

## 2. What the tool measures, and what reading the code found (plan items 1-2)

`tools/measure/agent_gaps.py` measures the gap D-027's `recent_s` must cover: from a reply's end to the SAME
conversation's next request, p50 / p90 / p99 and n per model family and per client kind, over a --days window
(default 14, each input over its own last N days), and proposes `recent_s` as the POOLED p90 rounded UP to
30 s.  Read-only over every file given; no request sent, nothing restarted.  Several files may be given
(mangonel's and mortar's): each is measured, the gaps pool for the final tables.  `--json` carries each
input's raw gaps ([end, gap, family, kind]) so two hosts' runs can be pooled exactly.  Percentiles are
tools/soak_report.py's rule (linear interpolation, pinned equal in the test).

The pairing identity - the plan's "the log's slot/session/history identity" - is where reading
serve/qfn_engine.py and serve/server.py lands:

- **The server log's done lines carry no conversation identity in the current build.**  The reply end is the
  `[saguaro] done: N tokens in T s (R tok/s) (finish, cancel=X)` line (serve/server.py:8625's print;
  tools/soak_report.py's DONE_RE reads the same shape), and the plan's pairing key would be the request tag
  `[req <id> conv <key> slot <n>] ` (serve/logctx.py's tags(), the docstring's example shape).  But
  serve/server.py never calls `logctx.begin()` - the wiring was added at 9ee849e940 (2026-10-22) on a dev
  line and never landed on this branch's first-parent lineage (the 0fd9d1a05c merge of 2026-10-24 still
  carries it in its own tree, at its server.py:5656, but is off that lineage:
  `git log --first-parent -S logctx.begin -- serve/server.py` is empty), so HEAD has no call to it; no
  release tag v1.3.2-rc2 .. v1.3.9 carries it either; and the two real
  production excerpts in the tree show untagged lines: serve/fixtures/mangonel-p124q-refusals.txt
  (2026-11-28: `2026-11-28 06:18:11.408 [saguaro] done: 0 tokens in 5 s ...`, no tag) and
  serve/fixtures/qwen4-batch-reads-20261205.txt (engine lines only).  The slot numbers the engine lines carry
  (`saguaro batch: slot N admitted ...`) are not conversation identities - slots are reused across
  conversations - and the session files are binary (engines/qfn/src/core/session_log.cpp) with no identity
  printed per request.  So on a log the tool finds no tagged done line it refuses (rc 2) naming the turn
  records - it never guesses a pairing.
- **The turn records carry the identity.**  serve/turn_record.py (schema 1): with `"turn_log": true` the
  server appends one JSON line per answered turn to `<the engine log's stem>-turns.jsonl` beside it
  (serve/turn_record.py's turns_file_path; docs/USING.md "Per-turn records"; docs/SETTINGS.md:2645).  The
  fields this needs: `conversation` (the Monitor's conversation id - the same number the log's
  `[saguaro] conv N: new conversation from ...` line prints, serve/server.py:6022), `time` (arrival), `end`,
  `model`, `api` (openai / anthropic / web), `slot`, `request`, `source`.  The gap is the next record of the
  same conversation's `time` minus this record's `end` - the server's own clocks, no subtraction of a rounded
  duration.  Bench turns (source "bench") are left out; a conversation-less record and a negative gap are
  counted and skipped.
- **Client kind "where the log shows it"**: the records' `api` route gives web-ui (the app's page) /
  api/openai / api/anthropic.  The opencode / Hermes / claude-code split needs the User-Agent: the log's
  once-per-NEW-conversation line (`[saguaro] conv N: new conversation from <api>: user-agent=...`,
  SAGUARO_LOG_CLIENT_META=1, serve/server.py:6022 + client_identity/conv_meta_text at :3849-3881) names it.
  `--client-log` (repeatable, the i-th pairing with the i-th .jsonl - a conversation id names one server's
  conversations only) joins them by conversation id; the kind rule is logctx.client_kind's (serve/logctx.py:196)
  plus Hermes, and a browser (Mozilla) as web-ui (the log carries no Referer, so the page's route is not told).
  Conversations the log never named fall back to their route.
- **Model family**: the record's `model` / a log's stem, first "-"-token lower-cased (qwen4-35b-a3b-... ->
  qwen4, deepseek-v41-flash -> deepseek); `--family` overrides.  One log is one model unless a
  `model switch:` line intervenes - the tool does not split on it (open question 4).

In log mode (tagged logs, if a deployment ever writes them) the next request's arrival is read as the next done
line's stamp minus its own duration - whole seconds, so +/- 0.5 s per gap - but that duration measures
engine-take-to-end, not arrival-to-end: T is `el = now - my_started` (serve/server.py:8618) and my_started is
reassigned at :8069 to status["started"], set at :8048-8049 where the ENGINE took the request, after any queue
wait (:8054-8056).  So the log-mode arrival is the engine-take time - late by the queue wait for a queued
request (the turn record's `time` is the true arrival, `stat.queued_at`, :5651/:5667); record mode carries no
such shift and no rounding.

Example output (a smoke run over a synthetic tagged log; the real runs print the same shape):

```
agent gaps - a reply's end to the same conversation's next request
source: server log scratch/agent-gaps/saguaro-qwen4-synthetic.log
data: 2026-12-01 00:00:00 - 2026-12-01 01:00:00 (the data spans 0.0 days)
window: --days 14, the last 14 ending at the newest gap (2026-12-01 00:00:05)
gaps: n=1 over 2 conversation(s), unpairable=1
...
proposed recent_s: 120 s (the p90 95.0 s rounded up to 30 s)
```

## 3. The mangonel run and the manager's commands (plan item 3)

**Not run here, and why**: the plan names /opt/llm/saguaro/saguaro-qwen4-35b-a3b-ud-q4_k_xl.log; the run
rules for this task keep it inside the worktree (no /opt/llm - such a command is refused and ends the run),
and the log is in neither the worktree nor its git history (searched: no production *.log under the tree or
in any commit; the only real excerpts are the two fixtures above).  The house precedent for exactly this is
e43bc40392 (REPORT-rc1-soak-paul.md): the run is the manager's, the report carries the exact commands.  So
this report has no numbers; the tool prints the numbers AND the proposed recent_s when it runs.  The rounded
p90 is the proposed recent_s (the tool computes it: the pooled p90 rounded up to 30 s).

From a checkout that carries tools/measure (this branch or a merged tree), on mangonel:

```sh
# 0. which source exists (turn records only exist with "turn_log" on):
ls -la /opt/llm/saguaro/saguaro-qwen4-35b-a3b-ud-q4_k_xl.log*
grep -o '"turn_log"[^,}]*' /opt/llm/saguaro/configs/*.json

# 1. the log itself (expected to refuse rc 2 - the current build writes no request tags; it says so):
/opt/llm/saguaro/.venv/bin/python tools/measure/agent_gaps.py \
    /opt/llm/saguaro/saguaro-qwen4-35b-a3b-ud-q4_k_xl.log --days 14

# 2. the turn records - the source that carries the conversation ids (the run that yields numbers):
/opt/llm/saguaro/.venv/bin/python tools/measure/agent_gaps.py \
    /opt/llm/saguaro/saguaro-qwen4-35b-a3b-ud-q4_k_xl-turns.jsonl \
    --client-log /opt/llm/saguaro/saguaro-qwen4-35b-a3b-ud-q4_k_xl.log --days 14
#    (--client-log is optional: it adds the opencode / Hermes / claude-code split from the User-Agents, and
#    only for conversations the log named - SAGUARO_LOG_CLIENT_META=1 was on.  Without it the kinds are the
#    routes: web-ui / api/openai / api/anthropic.)

# 3. mortar - the same shape with mortar's own install (the repo records no mortar log path; the convention
#    is /opt/llm/saguaro*/saguaro-<config>.log, the records file its stem + "-turns.jsonl"):
/opt/llm/saguaro/.venv/bin/python tools/measure/agent_gaps.py \
    <mortar>/saguaro-<config>-turns.jsonl --client-log <mortar>/saguaro-<config>.log --days 14

# 4. the ONE window D-027 wants (mangonel + mortar pooled) - both records files in one command, the client
#    logs paired by position; or run --json on each host and merge the "gaps" arrays:
/opt/llm/saguaro/.venv/bin/python tools/measure/agent_gaps.py \
    <mangonel>-turns.jsonl <mortar>-turns.jsonl \
    --client-log <mangonel>.log --client-log <mortar>.log --days 14
```

If `"turn_log"` is off on a host, its gaps are not measurable from what it keeps: the options are to turn it
on (records accumulate; run the tool 14+ days later) or to poll `GET /metrics/turns` (the ring keeps the last
1000 turns, docs/USING.md) - the manager's call.  `GET /metrics`' own request history (the fixture
serve/fixtures/metrics-mangonel.json's shape) carries no conversation id, so it cannot pair.

## 4. Tests run, and their results (plan item 4)

One module, one at a time, CPU only, temp files under scratch/ via TMPDIR:

| Run | Result |
|---|---|
| `TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest tools.test_agent_gaps` (after 8c131eba69 + bc66820c23) | 22 OK |
| same, after 59feef6f1c (the final state of the tree) | **24 OK** (0.04 s) |

The module's 24 tests over synthetic logs and turn records built in the test: the shapes (both stamp forms
and the unstamped line, family_of, kind_from_ua / kind_from_api incl. Hermes and the browser, the meta
pairs' values-with-spaces, the percentile pinned equal to tools/soak_report.py's, propose_recent_s rounding
up); log mode (the tagged fixture's 6 done lines pair by conv tag into the pinned gaps 4 / 80 / 195 s with
each arrival off the next line's own duration, the --finish filter, the untagged log - the real excerpt's
shape - and the tag-without-conv-key log both refused rc 2 naming the turn records, the rendered table,
--json); turns mode (the 11 records pair by conversation into the pinned gaps with the bench turn and the
conversation-less record out and the negative gap skipped, the client kinds joining the User-Agents -
opencode / hermes / web-ui - with the unnamed conversation falling back to its route, the family from the
model field, the --finish filter, the empty file refused, the .jsonl positional reading as the records, the
--days window); pooling (two records files pool into the pinned family counts and the pooled p90 floor, a
refused input beside a good one goes on with rc 0).

Also run (not test modules): `py_compile` clean on the tool; `--help` rc 0; smoke runs over
scratch/agent-gaps/ (a synthetic tagged log: rc 0; a synthetic turns file + client log: rc 0 with the
per-family / per-client tables and the pooled proposal; the two real fixtures serve/fixtures/
mangonel-p124q-refusals.txt and qwen4-batch-reads-20261205.txt: both refused rc 2 with the turn-records
guidance - the tool never guesses a pairing it cannot make).

## 5. GPU tests left to the manager

**None.**  This task is a CPU-only, read-only log/record tool: no engine build, no card run, no nvidia-smi
load, nothing owed on any card.  The one deferred run is the production measurement of section 3 - a CPU
read of a file outside the worktree, which the run rules keep the manager's.

## 6. Open questions

1. **The plan's premise needed one adjustment**: the production log's done lines carry no conversation
   identity in the current build (section 2's evidence), so ".log pairing" works only on a tagged log - and
   no release ever wrote the tags (the wiring lived on the dev branch 2026-10-22..24 only).  The turn records
   are the identity-carrying source; whether to re-wire `logctx.begin()` into serve/server.py (reviving the
   `[req conv slot]` tags on every line) is a server change beyond this plan - Ken's / the manager's call.
2. **Is `"turn_log"` on on mangonel and mortar?**  The configs are outside the worktree; the commands in
   section 3 step 0 settle it.  If off: enable + wait 14 days, or poll GET /metrics/turns (1000-turn ring).
3. **The rounding and the per-family question are D-027's, not the tool's**: the tool proposes the pooled
   p90 rounded UP to 30 s (a give-way window errs long, never short); the step and the direction are
   reviewable, and "per family only if measured" (D-027) stays the manager's - the tool reports the
   per-family numbers either way.
4. **One log, one model**: a `model switch:` line mid-log (SAGUARO_LOAD_BY_NAME) would mix families in one
   file; the tool does not split on it (the family column would then be per-input's --family or the stem).
   Neither host's config is known to switch mid-window; if it happens, run the tool per period.
5. **mortar's log path and model family are not recorded anywhere in the repo** (searched: bench/card-1310,
   bench/card-138 and tools/release_gate.py name mangonel's and Paul's P40's, not mortar's); section 3's
   command 3 carries the convention and a placeholder.
6. **Gap semantics kept whole**: gaps spanning an engine restart count (the conversation really waited);
   error- and cancel-ended turns' next requests count by default (`--finish stop,length` narrows to answered
   turns - a run may want both readings); log-mode arrivals carry the +/- 0.5 s whole-second rounding of the
   done line's duration, record mode is exact.
7. **The tool's log mode is untested against a real tagged log** - none exists in the tree or history (the
   tagged era was never released); the mode is tested against the shapes logctx.py's docstring and
   tools/test_soak_report.py's fixture pin, and it refuses (rather than guesses) on the real untagged
   excerpts.