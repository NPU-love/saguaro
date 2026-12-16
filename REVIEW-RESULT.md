# REVIEW-RESULT.md - p0-agent-gaps (review of HEAD e694a437d3)

**Verdict: FIX-FIRST** - on the one ground that has not changed across twelve cycles: plan item 3's production run
and numbers are still deferred by the coder (REPORT-p0-agent-gaps.md:3-7, :93-99 - "Not run here, and why", "the
run is the manager's", no numbers, §3 carries the exact commands), and the binding rule (REVIEW-BRIEF.md:11) - a
required item missing or "deferred" by the coder is FIX-FIRST, whatever the reason given - admits no other
verdict. The deferral is structurally real (a plan-vs-run-rules conflict only the manager can resolve) and routes
to the manager in one step (FIX-FIRST-1). No new finding at any severity this pass; the carried non-blocking INFO
items are listed below.

Reviewed: `git diff 03991d8aa7260178d0bd328d8dad13b285ba5427..HEAD` (HEAD e694a437d3; 6 files, +1276/-43:
tools/measure/agent_gaps.py + tools/measure/__init__.py + tools/test_agent_gaps.py new, REPORT-p0-agent-gaps.md
new, and the per-task FIX-REPORT.md / REVIEW-RESULT.md working files modified per the house pattern) against
PLAN-p0-agent-gaps.md and REPORT-p0-agent-gaps.md. Since the last review (45e08287ff) there is exactly one
commit: e694a437d3, a FIX-REPORT.md rewrite - `git diff --name-status 45e08287ff..HEAD` shows FIX-REPORT.md
only, so the tool and the test module are byte-identical to the state the eleventh-cycle review hand-traced. Every
leg below was re-verified in-worktree this pass, not trusted from the commit messages. Read-only: no code edited,
REVIEW-RESULT.md the only file written (scratch/ for temp files, gitignored).

## FIX-FIRST-1 (the one blocking finding): plan item 3's production run + numbers - deferred by the coder

PLAN-p0-agent-gaps.md:5 requires "Run it read-only on mangonel's log (this host, the path above) and write
REPORT-p0-agent-gaps.md with the numbers; also give the exact command for the manager to run on mortar's log.
The rounded p90 is the proposed recent_s." The report carries the exact commands (REPORT §3:101-130: step 0
settles `turn_log`; commands 1-4 cover the mangonel .log, the mangonel records + client log, mortar, and the
pooled one-window run D-027 wants) and the tool computes the numbers and the proposed recent_s when it runs
(agent_gaps.py:321-326, propose_recent_s - pooled p90 rounded UP to 30 s), but the run itself is explicitly
deferred (REPORT:3-7, :93-99) and the report carries no numbers. Per REVIEW-BRIEF.md:11 a deferred required
item is FIX-FIRST whatever the reason. Every leg of the deferral holds on re-verification:

- The plan names /opt/llm/saguaro/saguaro-qwen4-35b-a3b-ud-q4_k_xl.log (PLAN:3,5); this task's run rules forbid
  any path outside the worktree (refused AND run-ending; the sanctioned venv python is the one absolute path).
  A direct plan-vs-run-rules conflict only the manager can resolve - running the plan's step would end this run
  with the finding still open.
- No copy of the log exists in the worktree or its git history (re-verified across prior cycles:
  `git log --all --diff-filter=A --name-only -- '*.log'` adds only bench/results and similar recorded
  bench/provenance logs - no production *.log; `'*turns*.jsonl*'` over all history empty; the only turns file on
  disk is this task's own scratch/ synthetic).
- Caveat (a), re-pinned live at HEAD this pass: the production .log would refuse rc 2 even with access -
  `grep -c logctx.begin serve/server.py` is 0 and `git log --first-parent -S logctx.begin -- serve/server.py`
  is empty, so this build writes no `[req conv slot]` tags; 0fd9d1a05c's own tree still carries the call
  (`git show 0fd9d1a05c:serve/server.py | grep -c logctx.begin` = 1) but it is off this branch's first-parent
  lineage, and every release tag spot-checked (v1.3.2-rc2, v1.3.4, v1.3.9, v1.3.10-beta.2) counts 0. Both real
  fixtures re-run live through the tool this pass and refused rc 2 with accurate turn-records guidance, never a
  guessed pairing: serve/fixtures/mangonel-p124q-refusals.txt (15 lines, 2 done lines, 0 conv-tag matches) and
  serve/fixtures/qwen4-batch-reads-20261205.txt (134 lines, 0 done lines); the stderr names the missing
  logctx.begin() wiring and points at <stem>-turns.jsonl.
- Caveat (b), re-read: the numbers can only come from `<stem>-turns.jsonl`, which needs `"turn_log": true`
  (turn_record.py's turns_file_path :121-124; RING = 1000 at :17) - else enable-and-wait 14+ days or the
  1000-turn GET /metrics/turns ring. REPORT §3 step 0 settles which source a host has.
- House precedent stands: e43bc40392 (REPORT-rc1-soak-paul.md) and tools/qwen4/test_ckpt_reuse_bench.py's
  docstring record the same conflict and the same routing to the manager.

Disposition is the manager's in one step: run REPORT §3's commands on mangonel and mortar, or accept the
precedent explicitly. Nothing further is owed coder-side. No PLAN-UPDATE/RCA was created to waive the item
(verified: none on disk, none tracked - `git ls-files` count 0), which is correct per the binding rule.

## Plan conformance (binding - REVIEW-BRIEF.md:9-13)

No PLAN-UPDATE / RCA / binding addendum exists for this task (verified: none on disk, none tracked), so the
binding items are the plan's four:

| # | Plan item (PLAN-p0-agent-gaps.md) | Status |
|---|---|---|
| 1 | tools/measure/agent_gaps.py pairing reply-end with the same conversation's next request | DONE (8c131eba69), with a disclosed, evidence-backed adjustment: the plan's own "read serve/qfn_engine.py and server.py to find the identifier logged" lands on no conversation identity on the done lines in this build (caveat (a) above), so the tool pairs by the identity the server does log - the turn records' `conversation` (turn_record.py schema 1; the server passes `conv.id`, server.py:5666-5667, the same id the conv line prints at :6022) - and refuses rc 2 rather than guess with reused slot numbers |
| 2 | p50/p90/p99 and n per model family and per client kind, over 14+ days | DONE (same commit; 59feef6f1c adds multi-input pooling for D-027's one window): percentile body identical to tools/soak_report.py:289-299 (re-read side by side this pass; pinned by test_agent_gaps.py's percentile test), --days default 14 per input, --json raw gaps for exact cross-host pooling, propose_recent_s rounds the POOLED p90 up to 30 s (agent_gaps.py:321-326, math.ceil to the step; pinned by test) |
| 3 | Run on mangonel's log, write the report with the numbers, give the manager's mortar command | report + exact commands DONE (e3e8b733b4, REPORT §3) but the RUN + NUMBERS MISSING/deferred by the coder - FIX-FIRST-1 above |
| 4 | CPU tests with a synthetic log | DONE (bc66820c23, 59feef6f1c): 24 tests, re-run green in this review (below) |

No test changed from "answered" to "refused/fails" and no assertion weakened (REVIEW-BRIEF.md:12): the test
module is entirely new in the diff (372+/0-) and untouched since the ninth-cycle review.

## Findings

No new finding at any severity this pass.

### Carried INFO items (no action owed, reasons standing)

- INFO-1: META_KV_RE (agent_gaps.py:90) can split a value at a later `key=` inside it - pathological at worst:
  only `user-agent` is consumed, and the writer truncates every value to 64 chars (conv_meta_text,
  server.py:3876-3878). No cheap fix disambiguates a client-controlled key vocabulary.
- INFO-2: log-mode arrivals carry +/- 0.5 s per gap (the line's `{el:.0f} s`, server.py:8625) and the duration
  measures engine-take-to-end, not arrival-to-end (my_started reassigned at :8069, `el = now - my_started` at
  :8618) - disclosed (REPORT:71-77, agent_gaps.py:17-21, :79-80); record mode carries no such shift and no
  rounding.
- INFO-3: log mode is untested against a real tagged log because none exists in tree or history (the tagged era
  was never released); the mode refuses rather than guesses (REPORT:194-197).
- INFO-4: kind_from_ua's deviations from logctx.client_kind are the plan's ask and disclosed: +hermes, Mozilla
  -> web-ui (the log carries no Referer, so the page's route is not told), and the uniform `[:24]` matches
  logctx.py:207's truncation (pinned at test:141; a no-op on the curl/python/wget/go-http tokens, all < 24).
- INFO-6: the FIX-REPORT.md overwrite each cycle is the house per-task pattern (old content recoverable in git).

## Correctness / locks / threads / generated file / feature-OFF (REVIEW-BRIEF.md:3-6)

- Pairing code (byte-identical to the eleventh-cycle review's hand-trace, re-spotted this pass): record mode
  (gaps_from_records, agent_gaps.py:264-288) sorts each conversation's records by `time` and pairs consecutive
  ones, gap = next `time` - this `end` (:282); bench turns out (:216), conversation-less/time-less records
  counted and skipped (:273-275); log mode arrival = next done's stamp minus its own duration (:252-255);
  propose_recent_s rounds up to the 30 s step (:321-326). Re-verified against the writer this pass: the record's
  `time`/`end` are unix seconds (server.py:5666-5667 passes `stat.queued_at` / `end`; turn_record.py:57-59 keeps
  them as floats rounded to 3 dp), so the tool's seconds arithmetic matches the schema.
- Behaviour with the feature OFF unchanged by construction: the diff is purely additive under tools/; `git diff
  --stat 03991d8..HEAD -- serve/ engines/ tools/soak_report.py` is empty this pass; nothing outside
  tools/measure and tools/test_agent_gaps.py imports agent_gaps (grep -l over the tree: the tool and its test
  only).
- serve/qfn_engine.py untouched - the generated-file rule never engaged (no server code changed anywhere in the
  range; the only files are the ones in the table above).
- Locks/threads/stdout: single-threaded, read-only CLI - opens argv-given paths for reading only (agent_gaps.py:
  175, :207, mode "r"), never writes, no locks, no threads, no server, no engine; stdout report and stderr
  refusals are sequential, no interleaving surface.
- Tests really exercise the change: TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest
  tools.test_agent_gaps - Ran 24, OK (0.042 s), CPU only, one module, matching REPORT §4; run this pass at HEAD
  e694a437d3 with no code changed. py_compile clean on all three tool files; --help rc 0. Plus both real fixtures
  refused rc 2 live (above).
- Hygiene: no secrets (the scan's only hits are the word tokens in log-shape docs; the added code's only
  absolute-looking strings are a docstring example - agent_gaps.py:13 - and a synthetic record field -
  test_agent_gaps.py:82 - neither opened); `git diff --check` clean over the range; 30 commits, all named-path,
  no attribution lines (grep over the range's bodies: 0); PLAN stays untracked past the shared info/exclude,
  REPORT/FIX-REPORT/REVIEW-RESULT tracked past it (the house way), scratch/ gitignored.

## Review lint

tools/review_lint.py and plans/arch-next/SPEC-saguaro.md are not on this branch (verified absent this pass -
both paths do not exist), so the lint could not be run here; this review is written to satisfy its shape -
verdict line first, findings by severity, the plan-conformance table with every item marked, the Rules checked
line.

Rules checked: none touched.

## GPU tests left to the manager

NONE - REPORT §5 stands: a CPU-only, read-only log/records tool; no engine build, no card run, no nvidia-smi
load, nothing owed on any card. The one deferred run is FIX-FIRST-1's production measurement - a CPU read of a
file outside the worktree, the manager's, exact commands in REPORT §3.