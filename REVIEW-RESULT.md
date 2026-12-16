# REVIEW-RESULT.md - p0-agent-gaps (review of HEAD 6cb2ee255e, eighteenth cycle)

**Verdict: FIX-FIRST** - on the one ground unchanged across eighteen cycles: plan item 3's production run and
numbers are still deferred by the coder (REPORT-p0-agent-gaps.md:3-7, :91-99 - "Not run here, and why", "the run
is the manager's", no numbers; §3 :101-130 carries the exact commands and the tool prints the numbers plus the
proposed `recent_s` when it runs; the latest fix pass FIX-REPORT.md:14-48 explicitly keeps the deferral), and the
binding rule (REVIEW-BRIEF.md:11) - a required item missing or "deferred" by the coder is FIX-FIRST, whatever the
reason given - admits no other verdict. The deferral is structurally real (a plan-vs-run-rules conflict only the
manager can resolve) and routes to the manager in one step (FIX-FIRST-1 below). **No new finding at any severity
this pass; no correctness bug; the code and tests are clean.** The carried non-blocking INFO items are listed for
the record.

Reviewed: `git diff 03991d8aa7260178d0bd328d8dad13b285ba5427..HEAD` (HEAD `6cb2ee255e`; 43 commits; 6 files,
+1300/-42: `tools/measure/agent_gaps.py` + `tools/measure/__init__.py` new (511+1), `tools/test_agent_gaps.py`
new (372+/0-), `REPORT-p0-agent-gaps.md` new (197), and the per-task `FIX-REPORT.md`/`REVIEW-RESULT.md` working
files per the house pattern - the base FIX-REPORT.md was the previous task's, overwritten as the pattern has it).
Since the last review commit (`b6ce487d9b`, seventeenth cycle) there is exactly one commit, `6cb2ee255e`: a
FIX-REPORT.md rewrite - verified with `git diff --name-status b6ce487d9b..HEAD` = `M FIX-REPORT.md` only, so the
tool and the test module are byte-identical to the last review's state. Every leg was re-verified live in this
pass, not trusted from the messages.

## Findings by severity

### FIX-FIRST-1 (carried, unchanged) - plan item 3's production run + numbers: deferred by the coder; the manager disposes it in one step

- **What the plan requires** (PLAN-p0-agent-gaps.md:5): "Run it read-only on mangonel's log (this host, the path
  above) and write REPORT-p0-agent-gaps.md with the numbers; also give the exact command for the manager to run
  on mortar's log. The rounded p90 is the proposed recent_s."
- **What the coder delivered**: the report and the exact commands (REPORT §3, :101-130, re-read ready: step 0
  settles whether `turn_log` is on, commands 1-4 cover the mangonel .log, the mangonel records + client log,
  mortar, and the pooled one-window run D-027 wants), but no run and no numbers - REPORT:3-7 and :91-99 keep the
  deferral, and the latest fix pass (FIX-REPORT.md:14-48) explicitly keeps it ("NOT CHANGED HERE, the deferral
  stands").
- **Why the deferral is structurally real** (every leg re-verified live in-worktree this pass):
  - the plan's log path is `/opt/llm/saguaro/saguaro-qwen4-35b-a3b-ud-q4_k_xl.log` (PLAN-p0-agent-gaps.md:3),
    outside the worktree; both the coder's and this review's run rules forbid reading outside it (refused AND
    run-ending; the sanctioned venv python is the one absolute path) - a plan-vs-rules conflict only the manager
    can resolve;
  - no copy exists in the worktree or git history (this pass: `git log --all --diff-filter=A --name-only --
    '*.log'` adds only bench/results and similar console/test artifacts; `-- '*turns*.jsonl*'` is empty over all
    history; the on-disk find only serve/testdata/load-*.log, the card_tests console logs and this task's
    gitignored scratch/ synthetics);
  - caveat (a): even with access, the .log would refuse rc 2 - `grep -n logctx.begin serve/server.py` is empty
    at HEAD (the only logctx refs: the import :86, `key_print` :10743, `stamp` :12141) and `git log
    --first-parent -S logctx.begin -- serve/server.py` is empty, so this build writes no `[req ... conv ...]`
    tags; both real fixtures were re-run live through the tool this pass and were refused rc 2 with accurate
    turn-records guidance (serve/fixtures/mangonel-p124q-refusals.txt: "2 done line(s), none carrying a
    conversation identity"; serve/fixtures/qwen4-batch-reads-20261205.txt: "0 done line(s)"; stderr names the
    missing `logctx.begin()` wiring and points at `<stem>-turns.jsonl`) - never a guessed pairing;
  - caveat (b): the numbers can only come from `<stem>-turns.jsonl`, which needs `"turn_log": true` (serve/
    turn_record.py's `turns_file_path` :121-133; `RING = 1000` at :17), else enable-and-wait 14+ days or the
    1000-turn `GET /metrics/turns` ring - REPORT §3 step 0 settles which.
- **House precedent**: e43bc40392 (REPORT-rc1-soak-paul.md, re-read this pass via git) records the identical
  conflict and routing - "The production soak run is the manager's: the plan names the log at /opt/llm/... and
  the run rules keep this run inside the worktree (no /opt/llm)".
- **No waiver was invented**: no PLAN-UPDATE/RCA exists on disk or tracked (`git ls-files | grep -i
  'PLAN-UPDATE\|RCA'` empty; none on disk either) - correct per the binding rule, which forbids the coder
  waiving a required item. The plan cites ./ref/PLAN-migration.md P0 item 6 as its upstream; that file is an
  untracked reference, names no PLAN-UPDATE/RCA, and its extra ask (the DECISIONS entry) is beyond this plan's
  four items.
- **Disposition (the manager's, one step)**: run REPORT §3's commands on mangonel and mortar, or accept the
  e43bc40392 precedent explicitly. Nothing further is owed coder-side.

### New findings this pass - none

The tool and test module are byte-identical to the seventeenth cycle's state (above), and this cycle's re-
verification found no correctness bug, no nit, no weakened assertion. The two earlier INFO fixes that landed
code-wise (617f4d1497's logctx-attribution precision in the docstring/REPORT, 29b9acfa6c's `[:24]` truncation in
`kind_from_ua`) are in place and re-verified below.

### Carried INFO items - no action owed, reasons re-checked and standing

- **INFO-1** (`META_KV_RE` agent_gaps.py:90 can split a value at a later `key=` inside it): benign - only
  `user-agent` is consumed (agent_gaps.py:199) and the writer truncates every value to 64 chars (`str(v)[:64]`
  in `conv_meta_text`, serve/server.py:3877-3879; the key set matches `CLIENT_META_HEADERS` :3845-3848, re-read
  this pass).
- **INFO-2** (log-mode arrivals carry +/- 0.5 s per gap and measure engine-take-to-end, not arrival-to-end):
  a property of the done line's `{el:.0f} s` (serve/server.py:8625, re-read), disclosed (agent_gaps.py:17-21,
  REPORT:71-77); the `my_started` reassignment chain is real (re-read: `el = now - my_started` :8618,
  `my_started = self.status["started"]` :8069, `started=time.time()` set where the engine took the request
  :8048-8049, after the queue wait); record mode - the numbers-bearing path - carries no rounding (`time`/`end`
  are unix seconds rounded 3 dp, turn_record.py:57-59) and `time` is the true arrival (`arrived =
  stat.queued_at`, server.py:5651, re-read).
- **INFO-3** (log mode untested against a real tagged log): none exists in tree or history (the tagged era was
  never released); the mode refuses rather than guesses (agent_gaps.py:404-410, verified live on both fixtures
  this pass).
- **INFO-4** (`kind_from_ua`'s deviations from `logctx.client_kind`): the `+hermes` and Mozilla->`web-ui`
  deviations are the plan's ask (client_kind knows no Hermes; the log carries no Referer, so the
  strata-web/llama-swap-ui/browser split is not told - logctx.py:196-208 re-read); the fallback truncation now
  matches logctx.py:207's `[:24]` exactly (agent_gaps.py:135, fixed at 29b9acfa6c, pinned by
  test_agent_gaps.py:141).
- **INFO-5** (the log's conv tag is a prompt-history key, not a conversation id): hence `--client-log` pairs
  positionally with .jsonl inputs only (agent_gaps.py:446-451, :504-506) - sound and disclosed
  (agent_gaps.py:40-43).
- **INFO-6** (the FIX-REPORT.md overwrite each cycle): followed - the house per-task pattern; old content
  recoverable in git.

## Plan conformance (binding, REVIEW-BRIEF.md:9-12)

No PLAN-UPDATE or RCA exists for this task (none tracked, none on disk - re-verified this pass), so the binding
items are the plan's four. PLAN-p0-agent-gaps.md:

1. **The tool** (PLAN:3 - pair each reply end with the same conversation's next request, matching by the log's
   slot/session/history identity, reading serve/qfn_engine.py and server.py to find the identifier logged):
   **DONE** (8c131eba69), with one disclosed, evidence-backed adjustment: the plan's own "read the server to
   find the logged identity" lands on no conversation identity on this build's done lines - serve/server.py
   never calls `logctx.begin()` (verified: grep empty, first-parent pickaxe empty, no release tag carries it,
   both real fixtures untagged) - so the tool pairs by the identity the server does log (the turn records'
   `conversation`, the same int id the `conv N:` line prints: `_conv_ids = itertools.count(1)` server.py:4176 ->
   `Conversation(next(self._conv_ids), ...)` :6017 -> the record's `conversation=conv.id` :5667-5669 vs
   `NEWCONV_RE`'s `int()` at agent_gaps.py:196) and refuses rc 2 on an untagged log rather than guessing with
   reused slot numbers. Re-wiring `logctx.begin()` is a server change beyond this plan (REPORT §6 item 1).
   Pairing logic hand-traced this pass: log-mode arrival = next done's stamp minus its own duration
   (agent_gaps.py:254, per server.py:8618's `el`), record-mode gap = next record's `time` minus this `end`
   (agent_gaps.py:282), bench turns out (agent_gaps.py:216), conversation-less and negative gaps counted and
   skipped (:246-248, :256-258, :273-275, :283-285), `--finish` narrows both modes (:244, :270).
2. **The report shape** (PLAN:4 - p50/p90/p99 and n per model family and per client kind where the log shows it,
   over the last 14+ days): **DONE** (8c131eba69, extended by 59feef6f1c: several inputs pool - D-027 wants
   mangonel + mortar in ONE window; `--days` default 14 per input; kinds from the log's User-Agents via
   `--client-log`, else the routes; `--json` carries each input's raw gaps for exact cross-host pooling).
   The percentile is soak_report.py's rule byte-identically (agent_gaps.py:294-305 vs soak_report.py:289-299,
   re-read side by side; pinned equal by test_agent_gaps.py:154-157); `propose_recent_s` rounds the pooled p90
   UP to 30 s (agent_gaps.py:321-326; 89->90, 90->90, 90.1->120 pinned test:159-164).
3. **The mangonel run + the report's numbers + the manager's mortar command** (PLAN:5): the report and the exact
   commands **DONE** (e3e8b733b4, REPORT §3 :101-130, re-read ready; the rounded p90 IS the proposed recent_s -
   the tool computes it), but the run and the numbers **MISSING/deferred by the coder** -> FIX-FIRST-1 above,
   routed to the manager per the binding rule.
4. **CPU tests with a synthetic log** (PLAN:6): **DONE** (bc66820c23, 59feef6f1c: 24 tests; re-run in this
   review: `TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest tools.test_agent_gaps` - Ran 24, OK
   (0.046 s), CPU only, one module, one at a time). No test changed from "answered" to "refused/fails" and no
   assertion weakened - the module is entirely new in the diff (372+/0-) and untouched since.

## Other checks (all clean)

- **Feature-OFF behaviour unchanged**: the diff is purely additive - `git diff --stat 03991d8aa..HEAD --
  serve/ engines/` is empty; serve/qfn_engine.py (the generated file) untouched, its source+generator rule never
  engaged; nothing outside `tools/measure/` and `tools/test_agent_gaps.py` imports the tool (grep over tools/,
  serve/, engines/ this pass) - no existing path is reachable by the change.
- **Locks/threads/stdout**: single-threaded CLI, no locks, no threads, no engine, no server; stdout report /
  stderr refusals, sequential, no interleaving surface; the tool opens only argv-given paths `"r"`
  (agent_gaps.py:175, :207), never writes.
- **Tests really exercise the change**: the 24 tests pin the done-line pairing against server.py:8625's print
  shape (incl. the expert-cache suffix and `cancel=True/False` -> `== "True"` at agent_gaps.py:189), the
  new-conversation line against server.py:6022, the client-kind rules against logctx.py:196-208, and the
  percentile against soak_report.py's; refusal paths (untagged log, tag-without-conv, empty records) asserted at
  rc 2. `py_compile`-clean imports; `--help` rc 0 (earlier passes; the module is unchanged since).
- **No paths outside the repo, no secrets**: grep over the new files and the REPORT for key/secret/token/password
  patterns empty (the only hits are the word "tokens" in log-shape docs); the only absolute paths are the plan's
  own production-log path (PLAN + REPORT's manager commands) and the sanctioned venv python; the one
  config-shaped string in the tests (test_agent_gaps.py:82) is fabricated and never opened.
- **Hygiene**: `git diff --check` over the range clean; 43 commits named-path, no attribution lines (grep over
  the range's messages for Co-Authored/Claude-Session/Assisted-by: 0); PLAN/REVIEW-BRIEF untracked past the
  shared info/exclude, REPORT/FIX-REPORT/REVIEW-RESULT tracked past it (the house way), scratch/ gitignored
  (.gitignore:22).
- **Review lint**: tools/review_lint.py and plans/arch-next/SPEC-saguaro.md are not on this branch (verified
  absent this pass; ref/SPEC-saguaro.md exists only as an untracked reference copy), so the lint could not be run
  here; this review is written to satisfy its shape - verdict line first, findings by severity with file:line,
  the plan-conformance table with every item marked, the Rules checked line.

Rules checked: none touched.

## GPU tests left to the manager

**None.** REPORT §5 stands: this task is a CPU-only, read-only log/records tool - no engine build, no card run,
no nvidia-smi load, nothing owed on any card. The one deferred run is FIX-FIRST-1's production measurement - a
CPU read of a file outside the worktree, the manager's, exact commands in REPORT §3.

REVIEW-RESULT.md the only file written and committed; no code edited, nothing else staged; no GPU, no engine, no
nvidia-smi; no sub-agents; no questions asked; relative paths only (the sanctioned venv python the one absolute
path); scratch/ for temp files; no cd .., no git stash, no git add -A; no attribution lines.