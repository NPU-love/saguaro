# REVIEW-RESULT.md - p0-agent-gaps (review of HEAD 124ea09d2b)

**Verdict: FIX-FIRST** - on the one ground that has not changed: plan item 3's production run and numbers are
still deferred by the coder (REPORT-p0-agent-gaps.md:3-7, :89-95 - "Not run here, and why", "the run is the
manager's"), and the binding rule (REVIEW-BRIEF.md:11) - a required item missing or "deferred" by the coder is
FIX-FIRST, whatever the reason given - admits no other verdict. The deferral is structurally real (it is a
plan-vs-run-rules conflict only the manager can resolve) and routes to the manager in one step (FIX-FIRST-1).
No new blocking finding at any severity this pass; one new minor INFO observation (INFO-5) and the carried
non-blocking INFO items are listed below.

Reviewed: `git diff 03991d8aa7260178d0bd328d8dad13b285ba5427..HEAD` (HEAD 124ea09d2b; 6 files, +1296/-42:
tools/measure/agent_gaps.py + tools/measure/__init__.py + tools/test_agent_gaps.py new, REPORT-p0-agent-gaps.md
new, and the per-task FIX-REPORT.md / REVIEW-RESULT.md working files modified per the house pattern) against
PLAN-p0-agent-gaps.md and REPORT-p0-agent-gaps.md. Since the last review (e5755e0feb) there is exactly one
commit, 124ea09d2b: a FIX-REPORT.md rewrite - `git diff --name-status e5755e0feb..HEAD` shows FIX-REPORT.md only,
and `git diff --stat e5755e0feb..HEAD -- tools/ serve/ engines/` is empty, so the tool and the test module are
byte-identical to what the prior cycles passed. Every leg below was re-verified in-worktree this pass, not
trusted from the commit messages. Read-only: no code edited, REVIEW-RESULT.md the only file written.

## FIX-FIRST-1 (the one blocking finding): plan item 3's production run + numbers - deferred by the coder

PLAN-p0-agent-gaps.md:5 requires "Run it read-only on mangonel's log (this host, the path above) and write
REPORT-p0-agent-gaps.md with the numbers". The report carries the exact commands (REPORT:99-126: step 0 settles
`turn_log`; commands 1-4 cover the mangonel .log, the mangonel records + client log, mortar, and the pooled
one-window run D-027 wants) but no numbers, and the run is explicitly deferred (REPORT:3-7, :89-95). Per
REVIEW-BRIEF.md:11 a deferred required item is FIX-FIRST whatever the reason. Every leg of the deferral holds on
re-verification:

- The plan names /opt/llm/saguaro/saguaro-qwen4-35b-a3b-ud-q4_k_xl.log (PLAN:5); this task's run rules forbid any
  path outside the worktree (refused AND run-ending; the sanctioned venv python is the one absolute path). A direct
  plan-vs-rules conflict only the manager can resolve. This reviewer is under the same rules and could not run the
  plan's step either.
- No copy of that log exists in the worktree or its git history (re-verified: tree-wide *.log listing shows only
  serve/testdata/load-*.log, the scratch/ synthetics and the tools/card_tests testdata console logs;
  `git log --all --diff-filter=A --name-only -- "*.log"` adds only bench/results, docs/bench-results, ref/card-*.log
  and top-level CARD-*.log - nothing named saguaro-qwen4-35b-a3b-ud-q4_k_xl.log or any production server log).
- Caveat (a) - even with access the .log would refuse rc 2: `grep -c logctx.begin serve/server.py` is 0 at HEAD and
  `git log --first-parent -S logctx.begin -- serve/server.py` is empty (the wiring, 9ee849e940, never landed on this
  branch's first-parent lineage), so the current build writes no `[req conv slot]` tags. Both real fixtures were
  re-counted and are untagged: serve/fixtures/mangonel-p124q-refusals.txt (15 lines, 2 done lines, 0 conv tags) and
  serve/fixtures/qwen4-batch-reads-20261205.txt (134 lines, 0 done lines) - the tool refuses them rc 2 with
  turn-records guidance rather than guessing a pairing (the refusal path is correct; agent_gaps.py:402-408).
- Caveat (b) - the numbers can only come from `<stem>-turns.jsonl`, which needs `"turn_log": true`
  (serve/turn_record.py:121 turns_file_path; RING=1000 at :17), else enable-and-wait 14+ days or the 1000-turn
  GET /metrics/turns ring. REPORT §3 step 0 settles which source a host has.

The disposition is the manager's in one step: run REPORT §3's commands on mangonel and mortar, or accept the
e43bc40392 / tools/qwen4/test_ckpt_reuse_bench.py precedent explicitly. Nothing further is owed coder-side; no
substitute was invented and no PLAN-UPDATE/RCA was created (verified: none on disk, none tracked -
`git ls-files` count 0), which is correct per the binding rule.

## Findings by severity

### Blocking
- FIX-FIRST-1 (above).

### Non-blocking (INFO)
- INFO-5 (new this pass, minor, log-mode prose only): REPORT:71-73 derives the log-mode arrival as "the next done
  line's stamp minus its own duration (the line's T is arrival-to-end: serve/server.py's `el = now - my_started`,
  with my_started at :7997)". Note serve/server.py:8069 reassigns `my_started = self.status["started"]`, and
  :8048-8049 sets `status["started"] = time.time()` at the point the engine takes the request - after any queue
  wait (see the :8054-8056 comment "a queue wait inside the turn ... where the ENGINE took it"). So the done
  line's T (`el = now - my_started`, :8618) appears to be engine-take-to-end, and log-mode "arrival = stamp - dur"
  would be the engine-take time rather than the true arrival (the turn record's `time`, which server.py:5651 sets
  to `stat.queued_at` and :5667 records), shifting log-mode gaps by the queue-wait amount for queued requests.
  This is log-mode only: the tool refuses production logs in log mode (no tags, caveat (a)) and the report already
  discloses log mode as untested against a real tagged log (REPORT:190-192); the primary turn-records mode is
  unaffected and exact (time = arrival, end = end, the server's own clocks). Not blocking; at most the log-mode
  prose could be tightened. Flagged for completeness; it does not change the verdict.
- INFO-1 (carried): META_KV_RE (agent_gaps.py:88) splits a value at any later `key=`, so a value containing that
  pattern would be truncated - pathological, and only `user-agent` is consumed, with values already truncated to
  64 chars by the writer (serve/server.py:3877-3879). No cheap fix disambiguates a client-controlled key
  vocabulary. No action owed.
- INFO-2 (carried): log-mode arrivals carry the +/- 0.5 s whole-second rounding of the done line's duration
  (`{el:.0f} s`, server.py:8625); disclosed at REPORT:71-73 and accepted. Record mode is exact (no duration
  subtraction). No action owed. (Related to but distinct from INFO-5.)
- INFO-3 (carried): log mode is untested against a real tagged log because none exists in the tree or history (the
  tagged era was never released); the mode is tested against the shapes logctx.py's docstring and
  tools/test_soak_report.py's fixture pin, and it refuses rather than guesses on the real untagged excerpts.
  Disclosed at REPORT:190-192. No action owed.
- INFO-4 (carried): kind_from_ua (agent_gaps.py:118-133) deviates from serve/logctx.py:196-207 client_kind by
  design and as disclosed: it adds `hermes` (client_kind knows no Hermes) and collapses `mozilla` to one `web-ui`
  kind instead of the referer-based strata-web / llama-swap-ui / browser split (the log carries no Referer, so the
  page's route is not told). The uniform `[:24]` truncation (agent_gaps.py:133) matches logctx.py:207 and is a
  no-op on the curl/python/wget/go-http tokens (all < 24 chars). No action owed.
- INFO-6 (carried): FIX-REPORT.md is overwritten each cycle (the house per-task pattern); prior content is
  recoverable from git history. No action owed.

## Plan conformance (binding)

No PLAN-UPDATE or RCA exists for this task (verified: none on disk, none tracked), so the binding items are the
plan's four (PLAN-p0-agent-gaps.md:3-6):

| # | Item (PLAN) | Status |
|---|---|---|
| 1 | tools/measure/agent_gaps.py: pair each reply end with the same conversation's next request, compute the gap (:3) | **DONE** (8c131eba69) - with a disclosed, evidence-backed adjustment: the plan's "match by the log's slot/session/history identity - read serve/qfn_engine.py and server.py to find the identifier logged" lands on no identity on the done lines in this build (server.py never calls logctx.begin(); grep 0 at HEAD, first-parent -S empty; both real fixtures untagged), so the tool pairs by the identity the server does log - the turn records' `conversation` (server.py:5651/:5667, the same id the log's `conv N:` line prints) - and refuses rc 2 rather than guess with reused slot numbers. The pairing code is correct: record-mode gap = next record's `time` minus this `end` (agent_gaps.py:280), log-mode arrival = next done's stamp minus its own duration (agent_gaps.py:252-253), bench turns out (agent_gaps.py:214), negatives counted and skipped (agent_gaps.py:254-255, :281-283) - all pinned by tests. See INFO-5 for a log-mode-prose nuance. |
| 2 | Report p50/p90/p99 and n per model family and per client kind, over the last 14+ days available (:4) | **DONE** (8c131eba69, 59feef6f1c) - percentiles are tools/soak_report.py's rule verbatim (agent_gaps.py:292-303 == soak_report.py:289-299, re-read identical, pinned by test_percentile_is_soak_reports_rule); --days default 14 per input (agent_gaps.py:494); multi-host pooling (agent_gaps.py:459-463); --json raw gaps for cross-host pooling (agent_gaps.py:437); propose_recent_s rounds the pooled p90 up to 30 s (agent_gaps.py:319-324, pinned 89->90 / 90->90 / 90.1->120). |
| 3 | Run it read-only on mangonel's log, write REPORT with the numbers; give the manager the exact command for mortar's log; the rounded p90 is the proposed recent_s (:5) | **report + exact commands DONE** (e3e8b733b4, REPORT §3 ready; the tool computes the proposed recent_s) **but the run + numbers are MISSING / deferred by the coder** - FIX-FIRST-1 above. |
| 4 | CPU tests with a synthetic log (:6) | **DONE** (bc66820c23, 59feef6f1c) - tools/test_agent_gaps.py, 24 CPU tests, re-run green in this review. |

Item 3's run + numbers being deferred is the single FIX-FIRST ground. No test changed from "answered" to
"refused/fails" and no assertion was weakened (REVIEW-BRIEF.md:12): the test module is entirely new in this diff
(372+/0-), so no prior test was altered.

## Checks performed (this pass, in-worktree)

- Correctness: primary turn-records path correct and exact (gap = next `time` - this `end`, server.py:5651/:5667
  arrival/end); log-mode pairing pinned by tests; percentile and propose_recent_s correct (round-up errs long,
  never short - the safe direction for a give-way window). No blocking correctness bug. INFO-5 is a log-mode-prose
  nuance on a refused, disclosed path.
- Feature OFF unchanged: `git diff --stat 03991d8..HEAD -- serve/ engines/` is empty; the only code files in the
  range are the three new tools/ files (all added); nothing outside tools/ imports agent_gaps
  (`grep -rn agent_gaps --include=*.py` hits only the tool and its test). Behaviour with the feature OFF is
  byte-identical by construction.
- Generated-file rule: serve/qfn_engine.py untouched (`git diff --name-only 03991d8..HEAD -- serve/qfn_engine.py`
  empty); no server/engine code changed, so the source+generator rule was never engaged.
- Tests really exercise the change: `TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest
  tools.test_agent_gaps` - Ran 24, OK (0.043 s), CPU only, one module (the plan's named module, run one at a
  time); the tests build synthetic logs/records and drive the tool's main(), matching REPORT §4.
- Locks / threads / stdout: the tool is a single-threaded, read-only CLI - no locks, no threads, no multiprocessing
  (full read of agent_gaps.py); it opens only argv-given paths and never writes; stdout report and stderr refusals
  are sequential, no interleaving surface.
- Paths / secrets: the tool opens only argv-given paths; the only absolute paths in the added code are a docstring
  example (agent_gaps.py:13) and a synthetic record field value (test_agent_gaps.py:82), neither opened by the
  tool. Secret scan over the diff's added lines: the only hit is the word "secrets" in docs prose - no secrets.
- Hygiene: `git diff --check` clean; `py_compile` clean on all three new files; `--help` rc 0; the done-line regex
  (agent_gaps.py:79-80) is byte-identical to soak_report.py:67-68 and matches server.py:8625-8626's print (the
  expert-cache suffix is correctly ignored, `cancel=True/False` -> `== "True"` at agent_gaps.py:187); no
  attribution lines in any commit message over the range (grep over the range's messages: 0); PLAN stays untracked
  past the shared exclude, REPORT/FIX-REPORT/REVIEW-RESULT tracked past it (the house way); scratch/ is gitignored
  and untracked.
- Review lint: tools/review_lint.py and plans/arch-next/SPEC-saguaro.md are not on this branch (verified absent),
  so the lint could not be run here; this review is written to satisfy its shape - verdict line first, findings by
  severity, the plan-conformance table with every item marked, and the Rules checked line.

## GPU tests left to the manager

**None.** REPORT §5 stands: this is a CPU-only, read-only log/records tool - no engine build, no card run, no
nvidia-smi load. The one deferred item is FIX-FIRST-1's production measurement, a CPU read of a file outside the
worktree (the manager's, exact commands in REPORT §3), not a GPU test. Nothing is owed on any card.

Rules checked: none touched.