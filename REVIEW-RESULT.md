# REVIEW-RESULT.md - p0-agent-gaps (seventh-cycle review)

**Verdict: FIX-FIRST** - on the one unchanged ground (seventh cycle): plan item 3's production run and numbers are
still deferred by the coder (REPORT-p0-agent-gaps.md:3-7, :89-95 - "Not run here, and why", "the run is the
manager's"), and the binding rule - a required item missing or "deferred" by the coder is FIX-FIRST, whatever
the reason given - admits no other verdict. No new finding at any severity since the last review; the deferral
is structurally real and routes to the manager in one step (FIX-FIRST-1 below).

Reviewed: `git diff 03991d8aa7260178d0bd328d8dad13b285ba5427..HEAD` (HEAD 70834285d7; 6 files, +1301/-42:
tools/measure/agent_gaps.py + tools/measure/__init__.py + tools/test_agent_gaps.py new, REPORT-p0-agent-gaps.md,
and the per-task FIX-REPORT.md / REVIEW-RESULT.md working files per the house pattern) against
PLAN-p0-agent-gaps.md and REPORT-p0-agent-gaps.md. Since the last review (79eee1138a) there is exactly one
commit, 70834285d7: a FIX-REPORT.md rewrite, no code and no test touched - re-verified here (`git diff
--name-status 79eee1138a..HEAD` shows FIX-REPORT.md only; `git diff 79eee1138a..HEAD -- tools/ serve/ engines/`
is empty; the tool and the test module are byte-identical to what the last review passed). Every leg below was
re-verified in-worktree this pass, not just trusted from the prior cycles.

## FIX-FIRST-1 (carried, seventh cycle): plan item 3's production run + numbers - deferred by the coder

PLAN-p0-agent-gaps.md:5 requires "Run it read-only on mangonel's log (this host, the path above) and write
REPORT-p0-agent-gaps.md with the numbers". The report carries the exact commands (REPORT:99-126: step 0 settles
`turn_log`; commands 1-4 cover the mangonel .log, the mangonel records + client log, mortar, and the pooled
one-window run D-027 wants) but no numbers, and the run is explicitly deferred (REPORT:3-7, :89-95). Every leg
of the deferral holds on re-verification:

- The plan names /opt/llm/saguaro/saguaro-qwen4-35b-a3b-ud-q4_k_xl.log (PLAN:5); this task's run rules forbid
  any path outside the worktree (refused AND run-ending; the sanctioned venv python is the one absolute path).
  A direct plan-vs-rules conflict only the manager can resolve. This reviewer is under the same rules and could
  not run the plan's step either.
- No copy of that log exists in the worktree or its git history (re-verified: tree-wide *.log listing shows
  only serve/testdata/load-*.log; `git log --all --diff-filter=A --name-only -- "*.log"` adds only bench/
  results and docs/bench-results engine/bench logs plus those testdata paths - nothing named
  saguaro-qwen4-35b-a3b-ud-q4_k_xl.log or any production server log).
- Caveat (a) holds - even with access the .log would refuse rc 2: `grep -c logctx.begin serve/server.py` is 0 at
  HEAD and `git log --first-parent -S logctx.begin -- serve/server.py` is empty (the wiring, 9ee849e940, never
  landed on this branch's first-parent lineage), so the current build writes no `[req conv slot]` tags. Both
  real fixtures were re-run live through the tool this pass and both refused rc 2 with accurate turn-records
  guidance: serve/fixtures/mangonel-p124q-refusals.txt (15 lines, 2 untagged done lines) and
  serve/fixtures/qwen4-batch-reads-20261205.txt (134 lines, 0 done lines); the stderr guidance names the
  missing logctx.begin() wiring and points at <stem>-turns.jsonl / docs/USING.md "Per-turn records" - correct.
- Caveat (b) holds - the numbers can only come from `<stem>-turns.jsonl`, which needs `"turn_log": true`
  (turn_record.py's turns_file_path; RING = 1000 at :17), else enable-and-wait 14+ days or the 1000-turn
  `GET /metrics/turns` ring. REPORT §3 step 0 settles which.
- The fix is the manager's in one step: run REPORT §3's commands on mangonel and mortar (the tool prints the
  numbers and the proposed recent_s when it runs - the rounding is the tool's, agent_gaps.py:319's
  propose_recent_s), or accept the e43bc40392 (REPORT-rc1-soak-paul.md) / tools/qwen4/test_ckpt_reuse_bench.py
  precedent explicitly. Nothing further is owed coder-side: no substitute was invented (the in-tree excerpts
  cannot carry a 14-day p90, re-counted above) and no PLAN-UPDATE/RCA was created (verified none on disk, none
  tracked) - correct per the binding rule, which forbids waiving a required item unilaterally.

## Plan conformance (binding)

No PLAN-UPDATE or RCA exists for the task (verified: none on disk, none tracked by git), so the binding items
are the plan's four:

| # | Plan item | Status |
|---|---|---|
| 1 | tools/measure/agent_gaps.py pairing reply-end to same-conversation next request | DONE (8c131eba69) with a disclosed, evidence-backed adjustment: the plan's own "read serve/qfn_engine.py and server.py to find the identifier logged" lands on no conversation identity on the done lines in this build (server.py's done print carries no tag - serve/server.py never calls logctx.begin(), serve/logctx.py's tags() waits on it; both real fixtures untagged, re-run live this pass), so the tool pairs by the identity the server does log - the turn records' `conversation`, the same id server.py's conv line prints - and refuses rc 2 rather than guess with reused slot numbers. The pairing code itself is correct (log mode: arrival = next done's stamp minus its own duration, per server.py's `el = now - my_started`; records mode: gap = next record's `time` minus this `end`, per turn_record.py schema 1; bench turns out, negatives counted and skipped - all pinned by tests; files byte-identical to the prior cycles' hand-trace) |
| 2 | p50/p90/p99 + n per model family and per client kind, over 14+ days | DONE (8c131eba69, extended 59feef6f1c): percentile is tools/soak_report.py:289-299's rule verbatim (re-read identical this pass - same sort/linear-interpolation code at agent_gaps.py:292; pinned equal by test); --days default 14 per input; multi-input pooling; --json raw gaps for cross-host pooling; propose_recent_s rounds the POOLED p90 up to 30 s (89->90, 90->90, 90.1->120 pinned); client kinds from the User-Agents via --client-log or the route fallback |
| 3 | Run read-only on mangonel's log; REPORT with the numbers; exact manager command for mortar's log | report + exact commands DONE (e3e8b733b4, REPORT §3 re-read ready); **the run + numbers MISSING/deferred by the coder - FIX-FIRST-1** |
| 4 | CPU tests with a synthetic log | DONE (bc66820c23, 59feef6f1c): 24 tests re-run in this review - `TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest tools.test_agent_gaps` - Ran 24, OK (0.043 s), CPU only, one module. No test changed from "answered" to "refused/fails", no weakened assertion - the test file is entirely new in the diff (372+/0-), and no test file changed since the last review |

## Findings

### FIX-FIRST
- FIX-FIRST-1 above (the only one; carried unchanged through cycles 1-6).

### New findings this cycle
- None. The one commit since the last review touches no code and no test; the tool and test module are
  byte-identical to the last review's pass. The prior cycle's cosmetic nit stays fixed (952a30be16,
  agent_gaps.py:21-24 uniformly indented, whitespace-only).

### Carried INFO (no action owed; reasons re-checked, all stand)
- INFO-1 META_KV_RE splits a value at any later `key=`: pathological at worst - only `user-agent` is consumed,
  and conv_meta_text truncates values to 64 chars (serve/server.py). No cheap fix disambiguates a
  client-controlled key vocabulary.
- INFO-2 Log-mode arrival carries +/- 0.5 s: the done line's duration is whole seconds, disclosed at
  REPORT:71-73; record mode is exact.
- INFO-3 Log mode is untested against a real tagged log because none exists in tree or history (the tagged era
  was never released; re-verified via the glob/history sweeps above); the mode refuses rather than guesses
  (REPORT §6 item 7, disclosed; both fixtures re-run live this pass, rc 2).
- INFO-4 The base FIX-REPORT.md is overwritten each cycle: the house per-task pattern (old content recoverable
  in git history).

## Correctness / behaviour checks performed (all pass)

- Diff scope: `git diff --numstat 03991d8..HEAD -- serve/ engines/` is empty - serve/, engines/ and the
  generated serve/qfn_engine.py untouched (the generated-file rule never engaged; no source+generator question).
- Feature-OFF unchanged by construction: the diff is purely additive over tools/ + report files; nothing
  outside tools/ imports agent_gaps. No server, engine, or runtime path changed.
- The done-line regex is byte-identical to tools/soak_report.py's DONE_RE and matches serve/server.py's done
  print shape; TAG_RE matches logctx.tags()'s emitted shape; the conv tag is the history key and the tool never
  joins it to the records' conversation ids across sources.
- kind_from_ua's [:24] truncation matches logctx.client_kind's final fallback; the deviations (+hermes,
  Mozilla->web-ui since the log carries no Referer) are disclosed and deliberate.
- The positional --client-log pairing is sound (the i-th client log with the i-th .jsonl, count-validated).
- Percentile identical to soak_report.py:289-299 (re-read this pass); propose_recent_s rounds up; the window is
  per input back from that input's newest gap end, pooling after windowing; rc 2 only when nothing measured; a
  refused input beside a good one goes on with rc 0 (tested).
- Locks/threads/stdout: single-threaded read-only CLI - no locks (no nested-acquire question), no threads, no
  engine, no server; stdout report / stderr refusals are sequential, no interleaving surface. The tool opens
  argv-given paths read-only, never writes.
- Tests really exercise the change: 24 tests over synthetic logs/records built in the test, pinning the shapes,
  both pairing modes, the refusals, the window, the percentile, the rounding and the pooling; re-run green here.
- Hygiene: `git diff --check` clean; py_compile clean on all three new files; `--help` rc 0; no secrets; no
  absolute paths beyond the plan's own production-log path (docstring example, REPORT §3's manager commands)
  and the sanctioned venv python; commits named-path, no attribution lines (grep over the range's 19 commit
  messages: 0); PLAN stays untracked past the shared exclude, REPORT/FIX-REPORT/REVIEW-RESULT tracked past it
  (the house way); scratch/ gitignored (tests' temp files stay out of the tree).

## Review lint

tools/review_lint.py and plans/arch-next/SPEC-saguaro.md are not on this branch (verified absent this pass), so
the lint could not be run here; this review is written to satisfy its shape - verdict line first, findings by
severity, the plan-conformance table with every item marked, and the Rules checked line below.

Rules checked: none touched.

## GPU

GPU owed to the manager: NONE - REPORT §5 stands (CPU-only, read-only log/record tool: no engine build, no card
run, no nvidia-smi load). The one deferred run is FIX-FIRST-1's production measurement: a CPU read of files
outside the worktree, the manager's, exact commands in REPORT §3.

---

REVIEW-RESULT.md the only file written and committed; no code edited, nothing else staged; no GPU, no engine,
no nvidia-smi; no sub-agents; no questions asked; relative paths only (the sanctioned venv python the one
absolute path); scratch/ for temp files; no git stash, no git add -A; no attribution lines.