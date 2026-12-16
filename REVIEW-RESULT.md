# REVIEW-RESULT.md - p0-agent-gaps: twenty-second-cycle review

FIX-FIRST

Read-only review of `git diff 03991d8aa7260178d0bd328d8dad13b285ba5427..HEAD` (HEAD f7431debe3, 52 commits,
6 files +1299/-42: tools/measure/agent_gaps.py + tools/measure/__init__.py new, tools/test_agent_gaps.py new,
REPORT-p0-agent-gaps.md new, and the per-task FIX-REPORT/REVIEW-RESULT working files - the base's two are the
previous task's, overwritten as the house pattern has it) against PLAN-p0-agent-gaps.md,
REPORT-p0-agent-gaps.md and FIX-REPORT.md. No code edited; REVIEW-RESULT.md the only file written and committed.

Since the last review (640e45ef9e) the tree carries two commits, both verified here: 2128e677f7 removes the
unreachable note and the write-only `LogFacts.tagged_lines` counter from tools/measure/agent_gaps.py (pure
4-line deletion, no behaviour change - the tags-without-conv-key case is still refused rc 2 by the `if not
tagged` return and pinned by test_agent_gaps.py:208-212) and f7431debe3 rewrites FIX-REPORT.md (working file).
The plan's named module re-ran green at the current tree in this review (below).

## Findings by severity

### FIX-FIRST-1 (carried, the one unchanged ground) - plan item 3's production run + numbers: deferred by the coder

PLAN-p0-agent-gaps.md:5 requires "Run it read-only on mangonel's log (this host, the path above) and write
REPORT-p0-agent-gaps.md with the numbers". The report is written (REPORT section 3, e3e8b733b4) with the exact
mangonel/mortar/pooled commands, but the run and the numbers are explicitly deferred (REPORT:3-7 "this report
has no numbers; the tool prints the numbers ... when it runs"; REPORT:91-99 "Not run here"; FIX-REPORT
"NOT CHANGED HERE, the deferral stands"). The binding rule (REVIEW-BRIEF.md:11) - a required item missing or
"deferred" by the coder is FIX-FIRST, never MERGE / MERGE-WITH-NITS, whatever the reason given - admits no
other verdict, and no PLAN-UPDATE / RCA waiving the item exists (verified: none on disk, none tracked).

The deferral is structurally real, every leg re-verified in-worktree this pass, not trusted from the messages:

1. The plan's log is /opt/llm/saguaro/saguaro-qwen4-35b-a3b-ud-q4_k_xl.log (PLAN:3), outside the worktree;
   this run's rules forbid reading, listing or writing any path outside it (refused AND run-ending; the
   sanctioned venv python the one absolute path). A plan-vs-rules conflict only the manager can resolve.
2. No copy exists in the worktree or git history (the prior cycles' find + `git log --all --diff-filter=A --
   '*.log'` scans stand; the only real excerpts in the tree are the two fixtures below).
3. Caveat (a), re-pinned live this pass: serve/server.py carries no `logctx.begin()` at HEAD (grep rc 1), so
   the production build writes no `[req conv slot]` tags and even with access the .log would refuse rc 2;
   both real fixtures are untagged and both were re-run live through the tool here and refused rc 2 with
   accurate guidance - mangonel-p124q-refusals.txt: "2 done line(s), none carrying a conversation identity"
   (2 done lines re-counted), qwen4-batch-reads-20261205.txt: "0 done line(s)" (0 re-counted); outputs in
   scratch/rv23-f1.*, scratch/rv23-f2.*. The tool never guesses a pairing.
4. Caveat (b): the numbers can only come from `<stem>-turns.jsonl`, which needs `"turn_log": true`
   (serve/turn_record.py's turns_file_path :121, RING=1000 :17), else enable-and-wait 14+ days or the
   1000-turn `GET /metrics/turns` ring. REPORT section 3 step 0 settles which; commands 1-4 are exact and
   CLI-verified (--help rc 0, flags match argparse agent_gaps.py:484-502).

Disposition is the manager's in one step: run REPORT section 3's commands on mangonel and mortar, or accept
the e43bc40392 (REPORT-rc1-soak-paul.md) precedent explicitly. Nothing further is owed coder-side; no
substitute (fixture or synthetic numbers as the run's) would be true.

### New findings this cycle: none

No correctness bug found. The prior cycle's one new finding (INFO-1, the unreachable note) is fixed by
2128e677f7 and verified fixed in the diff. Carried INFO items re-checked and no-action confirmed:

- INFO-2 `META_KV_RE` (agent_gaps.py:90) can split a value at a later `key=` inside it: pathological at
  worst - only `user-agent` is consumed (agent_gaps.py:197), the writer truncates values to 64 chars, and no
  cheap fix disambiguates a client-controlled key vocabulary. No action.
- INFO-3 log-mode arrivals carry +/- 0.5 s and are engine-take, late by a queue wait: a property of the
  done line's whole-second `{el:.0f} s`; disclosed (agent_gaps.py:17-20, :79-80; REPORT:71-77) and the
  cites re-verified live (server.py:8618 `el = now - my_started`, my_started reassigned :8069, status
  ["started"] set :8048-8049 where the engine took the request; the record's `time` is the true arrival
  `stat.queued_at`, server.py:5651). The numbers-bearing path (record mode) is exact. No action.
- INFO-4 log mode untested against a real tagged log: none exists in tree or history; the mode refuses
  rather than guesses (agent_gaps.py:402-408; both fixtures refused rc 2 live this pass). No action.
- INFO-5 `kind_from_ua`'s deviations from `logctx.client_kind` (agent_gaps.py:120-135 vs serve/logctx.py:196-208:
  +hermes, Mozilla -> one web-ui kind since the log carries no Referer, uniform `[:24]`): all disclosed, and
  the opencode / Hermes / web-UI split is the plan's ask (PLAN:4); the uniform truncation is a no-op on the
  curl/python/wget/go-http tokens (all < 24 chars). No action.
- INFO-6 the log's conv tag is a prompt-history hash, not the conversation id (logctx.py conv_key): sound -
  the tool refuses to join it with the client-log ids and pairs `--client-log` positionally with the .jsonl
  inputs only (agent_gaps.py:444-447, validated :500-502). No action.
- INFO-7 FIX-REPORT.md / REVIEW-RESULT.md overwritten each cycle: the house per-task pattern, followed, old
  content recoverable in git. No action.

## Plan conformance (binding)

No PLAN-UPDATE / RCA exists on disk or tracked, and the plan names none, so the binding items are the plan's
four:

| # | Required item | Status |
|---|---|---|
| 1 | tools/measure/agent_gaps.py pairing reply-end to next request by the log's identity (PLAN:3) | DONE (8c131eba69 + fix passes; 2128e677f7's deletion is no-behaviour-change). The disclosed adjustment stands and was re-verified: the plan's "read serve/qfn_engine.py and server.py to find the identifier logged" lands on no identity on this build's done lines (server.py never calls logctx.begin(), grep rc 1; both fixtures untagged), so the tool pairs by the identity the server does log - the turn records' `conversation` (the same id server.py:6022's conv line prints; FIELDS turn_record.py:20) - and refuses rc 2 rather than guess with reused slots. Pairing code hand-traced: record gap = next `time` minus this `end` (agent_gaps.py:280), log arrival = next done's stamp minus its own duration (:252-253), bench turns out (:214), conversation-less counted and skipped (:271-273), negative gaps counted and skipped (:254-256, :281-283), `--finish` narrows both modes (:242, :268). |
| 2 | p50/p90/p99 and n per model family and per client kind, 14+ days (PLAN:4) | DONE (8c131eba69 + 59feef6f1c): `--days` default 14 per input, per-family / per-kind tables, multi-host pooling, `--json` raw gaps; percentile byte-identical to tools/soak_report.py:289-299 (compared side by side, pinned equal by test:154-157); done-line regex byte-identical to soak_report.py:67-68 and matching server.py:8625-8626's print incl. the expert-cache suffix and cancel=True/False (agent_gaps.py:81-82); `propose_recent_s` rounds the pooled p90 UP to 30 s (89->90, 90->90, 90.1->120 pinned test:159-164). |
| 3 | Run on mangonel's log + REPORT with the numbers + the manager's mortar command (PLAN:5) | Report + exact commands DONE (e3e8b733b4, REPORT section 3); the run and the numbers MISSING - deferred by the coder. FIX-FIRST-1 above; the manager disposes in one step. |
| 4 | CPU tests with a synthetic log (PLAN:6) | DONE (bc66820c23, 59feef6f1c): 24 tests over synthetic logs and turn records built in the test. The module is entirely new in the diff (372+/0-): no test changed from "answered" to "refused/fails", no weakened assertion. Re-run in this review: `TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest tools.test_agent_gaps` - Ran 24, OK (0.043 s), CPU only, one module, one at a time. |

## Checks run in this review (all in-worktree, CPU only)

- Diff scope: 6 files, +1299/-42; serve/, engines/ and serve/qfn_engine.py untouched - the generated-file
  rule was never engaged (no server or engine code changed; tools/saguaro/extract_qfn_engine.py not needed).
- Feature OFF: nothing outside tools/ imports agent_gaps (grep over serve/, engines/, tools/ - only the tool
  and its test); the diff is purely additive to code, so every existing path is byte-identical by
  construction.
- `git diff --check` clean; `py_compile` clean on all three tool files; `--help` rc 0; secret-pattern scan
  over the new files clean (the only absolute paths are the plan's own production-log path in docstrings /
  the report's manager commands, a fabricated test config string test_agent_gaps.py:82, and the sanctioned
  venv python - none opened by the tool).
- Fixtures re-run live through the tool (read-only over repo files): both refused rc 2 with the
  turn-records guidance (counts above; scratch/rv23-*).
- Locks / threads / stdout: single-threaded read-only CLI - no locks (no nested-acquire surface), no
  threads, sequential stdout report / stderr refusals, no interleaving; the only open() calls are the
  argv-given path reads (agent_gaps.py:174, :205), never writes.
- Commits: 52 in range, named-path, 0 attribution lines (grep over the range's messages: 0). PLAN /
  REVIEW-BRIEF untracked past the shared exclude; REPORT / FIX-REPORT / REVIEW-RESULT tracked past it (the
  house way); scratch/ gitignored.
- Review lint: tools/review_lint.py and plans/arch-next/SPEC-saguaro.md are not on this branch (verified
  absent; ref/SPEC-saguaro.md exists only as an untracked reference copy), so the lint could not be run
  here; this review is written to satisfy its shape - verdict line first, findings by severity with
  file:line, the plan-conformance table with every item marked, the Rules checked line.

Rules checked: none touched

GPU owed to the manager: NONE - REPORT section 5 stands (CPU-only read-only tool, no engine build, no card
run, no nvidia-smi load, nothing owed on any card). The one deferred run is FIX-FIRST-1's production
measurement - a CPU read of a file outside the worktree, the manager's, exact commands in REPORT section 3.

Hygiene: REVIEW-RESULT.md the only file written and committed; no code edited, nothing else staged; no GPU,
no engine, no nvidia-smi; no sub-agents; no questions asked; relative paths only (the sanctioned venv python
the one absolute path); scratch/ for temp files (scratch/rv23-*); no cd, no git stash, no git add -A; no
attribution lines.