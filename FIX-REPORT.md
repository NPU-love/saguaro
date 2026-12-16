# FIX-REPORT.md - p0-agent-gaps: the review's findings, mapped to what changed or why not

Input: REVIEW-RESULT.md (verdict FIX-FIRST, HEAD 124ea09d2b) over `git diff
03991d8aa7260178d0bd328d8dad13b285ba5427..HEAD`; the only commit since the prior review (e5755e0feb) is
124ea09d2b, a FIX-REPORT.md rewrite - no code and no test touched - and the only commit since the review's base
is 3e4ccc3fab, the review's own REVIEW-RESULT.md commit. This pass ran unattended inside the worktree. The
review found one FIX-FIRST (the carried, structurally manager-resolvable FIX-FIRST-1) and one new minor INFO
(INFO-5, log-mode prose); the other INFO items are each explicitly "no action owed". This pass fixed INFO-5
(commit 0e41a2d3bd: the log-mode arrival prose tightened in the tool's docstring and REPORT §2, exact line
cites, prose only) and re-verified FIX-FIRST-1's every leg in-worktree; FIX-FIRST-1 itself is not changeable
coder-side (the run rules forbid its required read - refused AND run-ending - and the review scoped the
disposition to the manager: "nothing further is owed coder-side"). Tests: the plan's named module re-run after
the edit (`TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest tools.test_agent_gaps`, Ran 24, OK,
0.044 s, CPU only, one module). No GPU, no engine build, no nvidia-smi; nothing read, listed or written outside
the worktree (the forbidden-path rule is absolute - refused AND run-ending - so the one finding that needs an
out-of-worktree read is documented, not worked around).

## FIX-FIRST-1 - plan item 3's production run and numbers: NOT CHANGED HERE, the deferral stands, the manager disposes it in one step

Why not: every leg of the deferral was re-verified in this pass (several live, not just from the review's
text), every leg holds, and the fix is structurally impossible from inside the worktree. The review itself
scoped the disposition to the manager ("A direct plan-vs-rules conflict only the manager can resolve"; "The
disposition is the manager's in one step"; "Nothing further is owed coder-side"):

- The plan (PLAN-p0-agent-gaps.md item 3) names /opt/llm/saguaro/saguaro-qwen4-35b-a3b-ud-q4_k_xl.log. This
  task's run rules forbid reading, listing or writing any path outside the worktree (no /opt/llm - such a
  command is refused AND ends the run); the only sanctioned absolute path is the venv interpreter. The plan and
  the rules conflict directly; running the plan's step would end this run with the finding still open.
- No copy of the production log exists in the worktree or its git history - re-verified here, not just trusted:
  `git log --all --diff-filter=A --name-only -- "*.log"` (run this pass) adds only bench/results/*,
  docs/bench-results/*, ref/card-*.log, two top-level CARD-*.log, serve/testdata/load-*.log and the
  tools/card_tests testdata console logs - nothing named saguaro-qwen4-35b-a3b-ud-q4_k_xl.log or any production
  server log. A tree-wide `**/*turns*.jsonl*` glob (this pass) finds no turn-records file either. There is
  nothing to run against in-tree.
- Caveat (a) re-checked live at HEAD: `logctx.begin` does not occur in serve/server.py (the only tree hit is
  serve/test_qfn_logctx.py, logctx's own unit test) and `git log --first-parent -S logctx.begin --
  serve/server.py` is empty - the wiring (9ee849e940) never landed on this branch's first-parent lineage, so
  the current build writes no `[req conv slot]` tags and the .log itself would refuse rc 2 even with access;
  the numbers could only come from `<stem>-turns.jsonl`. Both real fixtures re-counted this pass and untagged
  (serve/fixtures/mangonel-p124q-refusals.txt: 2 done lines, 0 conv-tagged; serve/fixtures/qwen4-batch-reads-
  20261205.txt: 0 done lines), and the tool refuses each rc 2 with the turn-records guidance rather than
  guessing a pairing (agent_gaps.py:402-408).
- Caveat (b) re-read: serve/turn_record.py:17 (`RING = 1000`, the GET /metrics/turns ring) and turns_file_path
  (only `"turn_log": true` yields `<the engine log's stem>-turns.jsonl` beside it) - if turn_log is off on a
  host, the options are enable-and-wait 14+ days or the 1000-turn ring; REPORT §3 step 0 settles it.
- No substitute was invented, deliberately: the plan wants p50/p90/p99 over the last 14+ days of production
  traffic. Printing numbers from the fixtures or from synthetics as "the run's numbers" would be false, and the
  review credits that no substitute was invented.
- No PLAN-UPDATE or RCA file was created either (verified this pass: none on disk - both globs empty - and none
  tracked, `git ls-files` count 0): unilaterally waiving or restating a required plan item is exactly what the
  binding conformance rule forbids, and the review scoped the disposition to the manager.
- House precedent - the same conflict, the same handling (re-read this pass, unchanged): e43bc40392
  (REPORT-rc1-soak-paul.md: the same /opt/llm log, "the production soak run is the manager's") and
  tools/qwen4/test_ckpt_reuse_bench.py:2-6's docstring (the plan names the production log, but the run rules
  keep this run inside the worktree and the log is in neither the worktree nor its git history).
- What the manager does (REPORT-p0-agent-gaps.md §3 carries the exact commands, re-read ready this pass):
  step 0 settles whether `"turn_log"` is on; commands 1-4 cover the mangonel .log (expected rc 2 refusal), the
  mangonel turn records with the client log (the run that yields numbers), mortar, and the pooled one-window
  run D-027 wants. The tool prints the numbers AND the proposed recent_s (the pooled p90 rounded up to 30 s,
  agent_gaps.py:319-324) when it runs.

The coder-side deliverables (tool, report, exact commands) were complete and verified before this pass and
again confirmed ready here (tests green after the INFO-5 edit, `--help` rc 0, py_compile clean); this pass
added nothing that could substitute for the run without violating the run rules, so the finding routes to the
manager exactly as the review scoped it.

## INFO-5 (new this pass, minor, log-mode prose) - FIXED, commit 0e41a2d3bd

What changed: the review's point verified in serve/server.py first - `my_started` is initialised at :7997
(arrival) but reassigned at :8069 to `self.status["started"]`, which :8048-8049 sets to `time.time()` where the
ENGINE takes the request, after any queue wait (the :8054-8056 comment), so the done line's T (`el = now -
my_started`, :8618) is engine-take-to-end, not arrival-to-end. Two prose spots carried the old claim and both
were tightened with the exact line cites:

- tools/measure/agent_gaps.py's module docstring (the server-log paragraph): the arrival is now described as
  read off the stamp minus T, but T is engine-take-to-end (my_started reassigned at :8069), so a queued
  request's log-mode arrival reads late by its queue wait.
- REPORT-p0-agent-gaps.md §2's log-mode paragraph: same correction, plus the contrast that the turn record's
  `time` is the true arrival (`stat.queued_at`, server.py:5651/:5667) - record mode carries no such shift and
  no rounding.

Prose only: the tool's log-mode arithmetic is untouched (arrival = next done's stamp minus its own duration,
agent_gaps.py:252-253), no test changed, and log mode stays a refused-on-this-build path (caveat (a) above).
The plan's named module re-run after the edit: 24 OK.

## The review's other INFO items - no action owed, nothing changed

Each is explicitly "no action owed" in the review; reasons re-checked here and standing:

- INFO-1 (META_KV_RE splits a value at any later `key=`): the review holds it pathological - only `user-agent`
  is consumed, and conv_meta_text truncates values to 64 chars (serve/server.py:3877-3879); no cheap fix
  disambiguates a client-controlled key vocabulary. Not changed - no cheap fix exists.
- INFO-2 (log-mode arrivals carry +/- 0.5 s: the done line's duration is whole seconds, `{el:.0f} s`,
  server.py:8625): disclosed and accepted; the tool's DONE_RE comment (agent_gaps.py:76-78) states it. Not
  changed - a formatting property of the log line, not fixable in the reader. (Distinct from INFO-5, now also
  disclosed in the tightened prose.)
- INFO-3 (log mode untested against a real tagged log): none exists in tree or history (re-verified this pass
  via the history sweep above - the tagged era was never released); the mode is tested against the shapes
  logctx.py's docstring and tools/test_soak_report.py's fixture pin, and refuses rather than guesses on the
  real untagged excerpts (disclosed at REPORT §6 item 7). Not addressable in-worktree.
- INFO-4 (kind_from_ua deviates from serve/logctx.py's client_kind by design: adds `hermes`, collapses
  `mozilla` to one `web-ui` kind because the log carries no Referer): disclosed and deliberate (the plan asks
  for "opencode / Hermes / web UI by user agent"); the uniform `[:24]` truncation matches logctx.py:207 and is
  a no-op on the curl/python/wget/go-http tokens. Not changed - the deviation is the point.
- INFO-6 (FIX-REPORT.md is overwritten each cycle): the review calls it the house per-task pattern, "no action
  owed". This file's overwrite follows it; the prior content stays recoverable in git history.

## Tests run in this pass

One module, one at a time, CPU only, temp files under scratch/ via TMPDIR:

| Run | Result |
|---|---|
| `TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest tools.test_agent_gaps` (after 0e41a2d3bd) | **Ran 24, OK** (0.044 s) |

Plus py_compile clean on tools/measure/agent_gaps.py and `--help` rc 0 after the edit. The in-worktree
re-verifications behind FIX-FIRST-1 (the `git log --all --diff-filter=A --name-only -- "*.log"` history sweep,
the `**/*turns*.jsonl*` glob, the server.py logctx.begin grep and the first-parent pickaxe, the fixture
re-counts, the turn_record.py re-read, the PLAN-UPDATE/RCA absence check, the precedent re-reads) are checks,
not tests. No test changed and none was weakened (the edit was docstring/prose only).

## GPU tests left to the manager

**None.** This task remains a CPU-only, read-only log/record tool: no engine build, no card run, no nvidia-smi
load, nothing owed on any card - REPORT §5 stands verbatim. The one deferred run is FIX-FIRST-1's production
measurement: a CPU read of files outside the worktree (the mangonel/mortar logs and turn records), the
manager's, with the exact commands in REPORT-p0-agent-gaps.md §3.

## Commits in this pass

| Commit | Files | What |
|---|---|---|
| 0e41a2d3bd | tools/measure/agent_gaps.py, REPORT-p0-agent-gaps.md | INFO-5: the log-mode arrival prose tightened in both spots (T is engine-take-to-end, my_started reassigned at server.py:8069; the record's `time` is the true arrival) - prose only, 24 tests re-run OK |
| (this) | FIX-REPORT.md | the finding -> what changed or why not map for the eighth-cycle review |

No other commit: FIX-FIRST-1 owed none coder-side (the manager's deferred production run, structurally
impossible in-worktree as re-verified above), and the remaining INFO items are each explicitly no-action.

House compliance: named-path commits (no git add -A), no git stash, no sub-agents, no questions asked, relative
paths only (the sanctioned venv python the one absolute path), scratch/ for temp files, no attribution lines,
nothing outside the worktree touched.