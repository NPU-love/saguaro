# REVIEW-RESULT.md - p0-agent-gaps: twenty-third-cycle review

MERGE

Read-only review of `git diff 03991d8aa7260178d0bd328d8dad13b285ba5427..HEAD` (HEAD 5931d492e5, 54 commits,
6 files +1277/-42: tools/measure/agent_gaps.py + tools/measure/__init__.py new, tools/test_agent_gaps.py new,
REPORT-p0-agent-gaps.md new, and the per-task FIX-REPORT/REVIEW-RESULT working files - the base's two are the
previous task's, overwritten as the house pattern has it) against PLAN-p0-agent-gaps.md,
PLAN-UPDATE-1-p0-agent-gaps.md, REPORT-p0-agent-gaps.md and FIX-REPORT.md. No code edited; REVIEW-RESULT.md the
only file written and committed.

The one commit since the last review (1df1991f33) is 5931d492e5: a FIX-REPORT.md rewrite, no code and no test
touched (diff scope re-verified: the same six files). The ground the 22nd cycle FIX-FIRST-ed has changed, and
this cycle re-verified every leg of it in-worktree: the manager's PLAN-UPDATE-1-p0-agent-gaps.md is now on disk
(today, 12-16, untracked per the house PLAN-*.md shared exclude - the same standing as PLAN-p0-agent-gaps.md
and REVIEW-BRIEF.md themselves). It records the manager's own run of item 3 on mangonel's production log (65,551
done lines): the tool refuses correctly - no line carries a conversation identity, no turn-records file exists
(turn_log off in production) - so the numbers cannot exist yet, and item 3 for THIS task is redefined as the
tool + its exact commands + its refusal on today's logs, all present, with D-027's recent_s to be set later from
the real run. Every in-tree verifiable fact in it holds (below); the rest (the production log's size, turn_log
off in production) are manager-side facts about paths outside the worktree, consistent with everything here.

## Findings by severity

### Blocking findings: none

No correctness bug found. The code was hand-traced this cycle, not trusted from the reports:

- Pairing, record mode: gap = the next record of the same `conversation`'s `time` minus this record's `end`
  (tools/measure/agent_gaps.py:280), the server's own clocks; bench turns out at :214; conversation-less /
  field-less records counted and skipped at :271-273; negative gaps counted and skipped at :281-283; `--finish`
  narrows the turn set at :268. Matches serve/turn_record.py's schema 1 (FIELDS :20-24: `conversation`, `time`,
  `end`, `model`, `api`, `finish`, `source`).
- Pairing, log mode: arrival = the next done line's stamp minus its own duration (:252-253); the conv tag is
  logctx's history key (serve/logctx.py conv_key :149), so the tool correctly refuses to join it with the
  client-log conversation ids and pairs `--client-log` positionally with the .jsonl inputs only
  (agent_gaps.py:444-447, validated :500-502).
- Refusal instead of guessing: a log with no tagged done line exits 2 naming the turn records
  (agent_gaps.py:402-408); pinned by test_agent_gaps.py:200-212 (untagged + tag-without-conv-key).
- The 22nd cycle's fix (2128e677f7) re-verified: `LogFacts` (agent_gaps.py:162-168) carries no write-only
  `tagged_lines` counter and the unreachable note is gone; the tags-without-conv-key case is still refused by
  the `if not tagged` return at :402. No behaviour change.
- Numbers: `percentile` (agent_gaps.py:292-303) is tools/soak_report.py:289-299's rule compared side by side
  and pinned equal by test_agent_gaps.py:154-157; `DONE_RE` (agent_gaps.py:81-82) is byte-identical to
  soak_report.py:67-68 and matches server.py:8625-8626's print incl. the expert-cache suffix and
  cancel=True/False; `propose_recent_s` rounds the POOLED p90 UP to 30 s (agent_gaps.py:319-324; 89->90,
  90->90, 90.1->120 pinned test:159-164). The plan's "the rounded p90 is the proposed recent_s" is met, with
  the round-up step/direction disclosed as D-027's call (REPORT open question 3).
- Window and pooling: each input is measured over its own last `--days` back from the newest gap's end
  (agent_gaps.py:424-427), the gaps pool afterwards (:457-461), `--json` carries each input's raw gaps for
  exact cross-host pooling; a refused input beside a good one goes on with rc 0, rc 2 only when nothing was
  measured (:455-456) - pinned test:326-338.

### Carried INFO items - re-checked this cycle, no-action stands

- INFO-2 `META_KV_RE` (agent_gaps.py:90) can split a value at a later `key=` inside it: pathological at worst -
  only `user-agent` is consumed (:197), the writer truncates values to 64 chars, no cheap fix disambiguates a
  client-controlled key vocabulary.
- INFO-3 log-mode arrivals carry +/- 0.5 s and are engine-take, late by a queue wait: a property of the done
  line's whole-second `{el:.0f} s`; disclosed (agent_gaps.py:17-20, :79-80; REPORT:71-77) and the cites
  re-verified live this cycle (server.py:8618 `el = now - my_started`, my_started reassigned :8069 to
  status["started"], set :8048-8049 where the engine took the request; the record's `time` is the true arrival
  `stat.queued_at`, :5651). The numbers-bearing path (record mode) is exact.
- INFO-4 log mode untested against a real tagged log: none exists in tree or history; the mode refuses rather
  than guesses (both real fixtures refused rc 2 live this cycle, below).
- INFO-5 `kind_from_ua`'s deviations from `logctx.client_kind` (agent_gaps.py:120-135 vs serve/logctx.py:196-208:
  +hermes, Mozilla -> one web-ui kind since the log carries no Referer, uniform `[:24]`): all disclosed, the
  opencode / Hermes / web-UI split is the plan's ask (PLAN:4), the truncation a no-op on the curl/python/wget/
  go-http tokens (all < 24 chars).
- INFO-6 the log's conv tag is a prompt-history hash, not the conversation id: sound - see the pairing trace
  above; the note renders in log mode (agent_gaps.py:412-416).
- INFO-7 FIX-REPORT.md / REVIEW-RESULT.md overwritten each cycle: the house per-task pattern, followed, old
  content recoverable in git.

### New observation this cycle (non-blocking, no action owed)

`gaps_from_records` float()-converts `time` / `end` (agent_gaps.py:280) without a type check, so a hand-built
record carrying a non-numeric `time` would traceback rather than refuse cleanly. Unreachable from real data:
turn_record.py writes numbers or null, and null is skipped at :271-273. Noted for the record only.

## Plan conformance (binding)

The plan names no PLAN-UPDATE or RCA; PLAN-UPDATE-1-p0-agent-gaps.md (manager, 12-16, on disk, untracked per
the house PLAN-*.md exclude - the same standing the plan itself has) is a binding update to it, and its facts
were re-verified in-worktree this cycle, not trusted: (a) the tool's refusal on untagged logs is structurally
forced - `grep -c logctx.begin serve/server.py` is rc 1 at HEAD, so today's build writes no `[req conv slot]`
tags; (b) no production *.log and no *-turns.jsonl exists in the tree or history (`git log --all
--diff-filter=A --name-only -- '*.log' '*-turns.jsonl'` adds only bench/results and docs/bench-results console
logs); (c) both real fixtures re-run live through the tool this cycle refused rc 2 with accurate guidance and
counts re-checked by grep - mangonel-p124q-refusals.txt "2 done line(s), none carrying a conversation identity"
(2 re-counted), qwen4-batch-reads-20261205.txt "0 done line(s)" (0 re-counted); outputs scratch/rv24-*.

Under plan + update, every item is done:

| # | Required item | Status |
|---|---|---|
| 1 | tools/measure/agent_gaps.py: pair each reply end with the same conversation's next request, matching by the logged identity (PLAN:3) | DONE (8c131eba69 + fix passes 617f4d1497, 29b9acfa6c, 952a30be16, 2128e677f7). The disclosed adjustment stands and the manager's run confirms it: the plan's own "read serve/qfn_engine.py and server.py to find the identifier logged" lands on no identity on this build's done lines (no logctx.begin() in server.py, rc 1; both fixtures untagged), so the tool pairs by the identity the server does log - the turn records' `conversation`, the same id server.py:6022's conv line prints - and refuses rc 2 rather than guess with reused slots. Pairing code hand-traced (above). |
| 2 | p50/p90/p99 and n per model family and per client kind (opencode / Hermes / web UI by user agent or route), 14+ days (PLAN:4) | DONE (8c131eba69 + 59feef6f1c): `--days` default 14 per input, per-family / per-kind tables, multi-host pooling, `--json` raw gaps; the client-kind split is the plan's ask (kind_from_ua + kind_from_api, agent_gaps.py:120-141; test_agent_gaps.py:135-146, :263-275). |
| 3 | Run read-only on mangonel's log, REPORT with the numbers, the manager's mortar command; rounded p90 = proposed recent_s (PLAN:5) | DONE per PLAN-UPDATE-1: the run was executed by the manager on mangonel's production log - the tool refuses correctly (no identity on any line; turn_log off in production), so the numbers cannot exist yet and wait for a tagged build (SPEC OBS-5) or turn_log on, both recorded as later manager steps. The coder-side deliverables are all present: the tool (8c131eba69), the exact mangonel/mortar/pooled commands (e3e8b733b4, REPORT section 3, CLI-verified: --help rc 0, flags match argparse agent_gaps.py:484-502), and the refusal on today's logs (re-verified live this cycle on both real fixtures). The coder never waived the item: the log is under /opt/llm which the run rules forbid (the same rules binding this review), no copy exists in tree or history, and the 22nd cycle scoped the disposition to the manager ("Nothing further is owed coder-side") - the manager took exactly that step. |
| 4 | CPU tests with a synthetic log (PLAN:6) | DONE (bc66820c23, 59feef6f1c): 24 tests over synthetic logs and turn records built in the test; the module is entirely new in the diff (372+/0-): no test changed from "answered" to "refused/fails", no weakened assertion. Re-run in this review: `TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest tools.test_agent_gaps` - Ran 24, OK (0.043 s), CPU only, one module, one at a time. |

The binding rule (REVIEW-BRIEF.md:11 - a required item missing or "deferred" by the coder is FIX-FIRST) is not
engaged: no item is missing under plan + update, and item 3's run is no longer a coder deferral - it is the
manager's executed result, recorded in a binding plan update whose every in-tree verifiable leg was re-verified
here. A FIX-FIRST would demand of the coder what the prior review itself scoped away ("Nothing further is owed
coder-side") and what the manager has already done: an unresolvable loop, and not what the rule (Ken 12-15,
against a reviewer passing a fix that skipped its plan's items) exists to catch - nothing was skipped or
waived coder-side; the infeasible leg was routed up and resolved.

## Checks run in this review (all in-worktree, CPU only)

- Diff scope: 6 files, +1277/-42 (git diff --name-status); serve/, engines/ and serve/qfn_engine.py untouched -
  the generated-file rule was never engaged (no server or engine code changed; tools/saguaro/extract_qfn_engine.py
  not needed).
- Feature OFF: nothing outside the tool and its test imports agent_gaps (grep over serve/, engines/, tools/ -
  rc 1); the diff is purely additive to code, so every existing path is byte-identical by construction.
- `git diff --check` clean; `py_compile` clean on all three tool files; `--help` rc 0; secret-pattern scan over
  the new files clean (the only absolute paths are the plan's own production-log path in docstrings / the
  report's manager commands, a fabricated test config string test_agent_gaps.py:82, and the sanctioned venv
  python - none opened by the tool; its only open() calls are the argv-given path reads, agent_gaps.py:174,
  :205, never writes).
- Fixtures re-run live through the tool (read-only over repo files): both refused rc 2 with the turn-records
  guidance (counts above; scratch/rv24-*).
- Locks / threads / stdout: single-threaded read-only CLI - no locks (no nested-acquire surface), no threads,
  sequential stdout report / stderr refusals, no interleaving surface; no engine, no server, no GPU.
- Commits: 54 in range, all titled p0-agent-gaps, named-path, 0 attribution lines (grep over the range's
  messages: 0). PLAN / REVIEW-BRIEF / PLAN-UPDATE-1 untracked past the shared exclude; REPORT / FIX-REPORT /
  REVIEW-RESULT tracked past it (the house way); scratch/ gitignored.
- Review lint: tools/review_lint.py and plans/arch-next/SPEC-saguaro.md are not on this branch (verified
  absent; ref/SPEC-saguaro.md exists only as an untracked reference copy - OBS-5 at :207 is the future
  dependency PLAN-UPDATE-1 names, not a rule this diff touches), so the lint could not be run here; this review
  is written to satisfy its shape - verdict line first, findings by severity with file:line, the plan-conformance
  table with every item marked, the Rules checked line.

Rules checked: none touched

GPU owed to the manager: NONE - REPORT section 5 stands (CPU-only read-only tool, no engine build, no card run,
no nvidia-smi load, nothing owed on any card). The production measurement is now the manager's executed result
(PLAN-UPDATE-1); the remaining steps are recorded, not owed here: a production build that logs the
request/conversation identity (SPEC OBS-5, 1.4) or `"turn_log": true` in production, then REPORT section 3's
commands 2/4 yield the numbers and the proposed recent_s (the pooled p90 rounded up to 30 s).

Hygiene: REVIEW-RESULT.md the only file written and committed; no code edited, nothing else staged; no GPU, no
engine, no nvidia-smi; no sub-agents; no questions asked; relative paths only (the sanctioned venv python the
one absolute path); scratch/ for temp files (scratch/rv24-*); no cd, no git stash, no git add -A; no attribution
lines.