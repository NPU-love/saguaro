# REVIEW-RESULT.md - p0-agent-gaps (review of HEAD df1e7b1c94)

**Verdict: FIX-FIRST** - on the one ground that has not changed across seventeen cycles: plan item 3's production
run and numbers are still deferred by the coder (REPORT-p0-agent-gaps.md:3-7, :91-99 - "Not run here, and why",
"the run is the manager's", no numbers; §3 carries the exact commands and the tool prints the numbers plus the
proposed `recent_s` when it runs), and the binding rule (REVIEW-BRIEF.md:11) - a required item missing or
"deferred" by the coder is FIX-FIRST, whatever the reason given - admits no other verdict. The deferral is
structurally real (a plan-vs-run-rules conflict only the manager can resolve) and routes to the manager in one
step (FIX-FIRST-1 below). **No new finding at any severity this pass; no correctness bug; the code and tests are
clean.** The carried non-blocking INFO items are listed for the record.

Reviewed: `git diff 03991d8aa7260178d0bd328d8dad13b285ba5427..HEAD` (HEAD `df1e7b1c94`; 41 commits; 6 files,
+1294/-42: `tools/measure/agent_gaps.py` + `tools/measure/__init__.py` new (511+1), `tools/test_agent_gaps.py`
new (372+/0-), `REPORT-p0-agent-gaps.md` new (197), and the per-task `FIX-REPORT.md`/`REVIEW-RESULT.md` working
files per the house pattern - the base FIX-REPORT.md was the previous task's, overwritten as the pattern has it).
Since the last review commit (`e03244ef48`, sixteenth cycle) there is exactly one commit, `df1e7b1c94`: a
FIX-REPORT.md rewrite, no code and no test touched - verified with `git diff --name-status e03244ef48..HEAD` =
`M FIX-REPORT.md` only, and `git diff --stat e03244ef48..HEAD -- tools/ REPORT-p0-agent-gaps.md` empty: the tool
and the test module are byte-identical to the last review's pass. This review re-verified the code, the tests and
every structural leg directly rather than on trust.

## Findings by severity

### FIX-FIRST-1 (carried, unchanged) - plan item 3's production run + numbers: deferred by the coder; the manager disposes it in one step

- **What the plan requires** (PLAN-p0-agent-gaps.md:5): "Run it read-only on mangonel's log (this host, the path
  above) and write REPORT-p0-agent-gaps.md with the numbers; also give the exact command for the manager to run
  on mortar's log. The rounded p90 is the proposed recent_s."
- **What the coder delivered**: the report and the exact commands (REPORT §3, :101-130, re-read ready: step 0
  settles whether `turn_log` is on, commands 1-4 cover the mangonel .log, the mangonel records + client log,
  mortar, and the pooled one-window run D-027 wants), but no run and no numbers - REPORT:3-7 and :91-99 keep the
  deferral, and the latest fix pass (FIX-REPORT.md:14-50) explicitly keeps it ("NOT CHANGED HERE, the deferral
  stands").
- **Why the deferral is structurally real** (every leg re-verified live in-worktree this pass):
  - the plan's log path is `/opt/llm/saguaro/saguaro-qwen4-35b-a3b-ud-q4_k_xl.log` (PLAN-p0-agent-gaps.md:3),
    outside the worktree; both the coder's and this review's run rules forbid reading outside it (refused AND
    run-ending; the sanctioned venv python is the one absolute path) - a plan-vs-rules conflict only the manager
    can resolve;
  - no copy exists in the worktree or git history (this pass: `git log --all --diff-filter=A --name-only --
    '*.log'` adds only bench/results and similar console/test artifacts; `-- '*turns*.jsonl*'` is empty over all
    history);
  - caveat (a): even with access, the .log would refuse rc 2 - `grep -c logctx.begin serve/server.py` is 0 at
    HEAD and `git log --first-parent -S logctx.begin -- serve/server.py` is empty, so this build writes no
    `[req ... conv ...]` tags (HEAD's only logctx refs: import :86, `key_print` :10743, `stamp` :12141); both
    real fixtures re-run live through the tool this pass and were refused rc 2 with accurate turn-records
    guidance (serve/fixtures/mangonel-p124q-refusals.txt: "2 done line(s), none carrying a conversation
    identity"; serve/fixtures/qwen4-batch-reads-20261205.txt: "0 done line(s)"; stderr names the missing
    `logctx.begin()` wiring and points at `<stem>-turns.jsonl`) - never a guessed pairing;
  - caveat (b): the numbers can only come from `<stem>-turns.jsonl`, which needs `"turn_log": true` (serve/
    turn_record.py's `turns_file_path` :121-133; `RING = 1000` at :17), else enable-and-wait 14+ days or the
    1000-turn `GET /metrics/turns` ring - REPORT §3 step 0 settles which.
- **House precedent**: e43bc40392 (REPORT-rc1-soak-paul.md, re-read this pass via git) records the identical
  conflict and routing - "The production soak run is the manager's: the plan names the log at /opt/llm/... and
  the run rules keep this run inside the worktree (no /opt/llm)".
- **No waiver was invented**: no PLAN-UPDATE/RCA exists on disk or tracked (`git ls-files | grep -i
  'PLAN-UPDATE\|RCA'` empty; none on disk either) - correct per the binding rule, which forbids the coder
  waiving a required item. The plan cites ./ref/PLAN-migration.md P0 item 6 (ref/PLAN-migration.md:112-115) as
  its upstream; that file is an untracked reference, names no PLAN-UPDATE/RCA, and its extra ask (the DECISIONS
  entry) is beyond this plan's four items.
- **Disposition (the manager's, one step)**: run REPORT §3's commands on mangonel and mortar, or accept the
  e43bc40392 precedent explicitly. Nothing further is owed coder-side.

### New findings this pass

**None at any severity.** The one commit since the last review is a FIX-REPORT.md rewrite; the tool and test
module are byte-identical to the state the sixteenth-cycle review hand-traced, and this pass re-verified the
pairing code, the server-side shapes and the test run directly (see "Checks" below).

### Carried INFO items (no-action; reasons re-checked and standing)

- **INFO-1** `META_KV_RE` (tools/measure/agent_gaps.py:90) is pathological on adversarial input (a value
  containing `key=` could split wrong) - benign: only `user-agent` is consumed (:199), and the writer truncates
  each value to 64 chars (serve/server.py:3877-3879, re-read this pass: `def conv_meta_text` :3877,
  `str(v)[:64]` :3879; the key set matches `CLIENT_META_HEADERS` :3845-3847).
- **INFO-2** log-mode arrivals carry +/- 0.5 s (the done line's duration is whole seconds, `{el:.0f} s`,
  serve/server.py:8625) and measure engine-take-to-end, not arrival-to-end (`el = now - my_started` :8618,
  `my_started` reassigned at the engine-take :8069 to `status["started"]` set :8048-8049, after any queue wait -
  all re-read this pass) - disclosed at agent_gaps.py:17-21 and REPORT:71-77; record mode is exact (the
  server's own clocks, `time` = `stat.queued_at` server.py:5651, rounded 3 dp at turn_record.py:57-59) and is
  the numbers-bearing path.
- **INFO-3** log mode is untested against a real tagged log - none exists in tree or history (the tagged era was
  never released); the mode refuses rather than guesses (agent_gaps.py:404-410), verified live on both fixtures.
- **INFO-4** `kind_from_ua` (agent_gaps.py:120-135) deviates from `logctx.client_kind` (serve/logctx.py:196-208)
  by adding `hermes` and mapping Mozilla to `web-ui` instead of the referer-split kinds - both are the plan's
  ask (the log carries no Referer, REPORT:59-66) and deliberate; the uniform `[:24]` truncation matches
  logctx.py:207 and is a no-op on the real curl/python/wget/go-http tokens; pinned at test_agent_gaps.py:135-146.
- **INFO-5** the log's conv tag is a prompt-content key, not a conversation id (serve/logctx.py:149-159
  `conv_key`, re-read) - hence `--client-log` pairs positionally with .jsonl inputs only (agent_gaps.py:446-451,
  :504-506); sound, disclosed at agent_gaps.py:40-43.
- **INFO-6** the FIX-REPORT.md / REVIEW-RESULT.md overwrite is the house per-cycle pattern (the base FIX-REPORT
  is the previous task's); this pass follows it.

## Plan conformance (binding)

No PLAN-UPDATE or RCA exists (verified: none on disk, none tracked), so the binding items are the plan's four:

| # | Item (PLAN-p0-agent-gaps.md) | Status |
|---|---|---|
| 1 | Tool pairs each reply end with the same conversation's next request, by the log's slot/session/history identity (PLAN:3) | **DONE** (8c131eba69), with the disclosed adjustment re-verified: the plan's own "read serve/qfn_engine.py and server.py to find the identifier logged" lands on no identity on this build's done lines (no `logctx.begin()` call - grep 0, first-parent -S empty), so the tool pairs by the turn records' `conversation` - the same int id on both sides (serve/server.py:4176 `_conv_ids = itertools.count(1)` -> :3930 `Conversation.id` -> :5667-5669 `conversation=getattr(conv, "id", None)` vs :6022's conv line, and NEWCONV_RE's `int()` at agent_gaps.py:196) - and refuses rc 2 rather than guess with reused slots. Pairing code hand-traced this pass: log-mode arrival = next done's stamp minus its own duration (agent_gaps.py:254) per server.py:8618's `el`; record-mode gap = next record's `time` minus this `end` (:282) per turn_record schema 1 FIELDS (:20-24) with `time` the true arrival (`stat.queued_at`, server.py:5651); bench turns out (:216); conversation-less counted and skipped (:273-275); negatives counted and skipped (:256-258, :283-285); `--finish` narrows both modes (:244, :270). All pinned by tests. |
| 2 | p50/p90/p99 + n per model family and per client kind over the last 14+ days (PLAN:4) | **DONE** (8c131eba69 + 59feef6f1c): percentile body byte-identical to tools/soak_report.py:289-299 (re-read side by side this pass; pinned equal by test_agent_gaps.py:154-157); `--days` default 14 per input; pooling across inputs; `--json` raw gaps for cross-run pooling; `propose_recent_s` rounds the pooled p90 UP to 30 s (89->90, 90->90, 90.1->120 pinned, test:159-164). |
| 3 | Run on mangonel's log, REPORT with numbers, exact mortar command (PLAN:5) | Report + exact commands **DONE** (REPORT §3, e3e8b733b4), but the run + numbers **MISSING / deferred by the coder** - **FIX-FIRST-1** above. |
| 4 | CPU tests with a synthetic log (PLAN:6) | **DONE** (bc66820c23 + 59feef6f1c): 24 tests re-run in this review - `TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest tools.test_agent_gaps` - Ran 24, OK (0.044 s), CPU only, one module, one at a time. No test changed from "answered" to "refused/fails" and no weakened assertion (REVIEW-BRIEF.md:12): the module is entirely new in the diff (372+/0-) and untouched since. |

## Checks (the brief's list, each verified this pass)

- **Correctness**: no bug found. Done-line regex byte-identical to soak_report.py:67-68 and matching the server's
  print (server.py:8625-8626, incl. the expert-cache suffix and `cancel=True/False` -> `== "True"` at
  agent_gaps.py:189); TAG_RE matches logctx.tags()'s shape (logctx.py:64-75, conv/slot optional); STAMP_RE
  matches logctx's stamp (ms optional, agent_gaps.py:72); NEWCONV_RE matches server.py:6022's print; window
  anchors on the newest gap's end (:428-429); per-input `--days` then pool; `--client-log` count validated
  against the .jsonl count (:504-506).
- **Feature OFF unchanged**: the diff is purely additive - new files under tools/ only; `git diff --stat
  03991d8..HEAD -- serve/ engines/` empty; nothing outside tools/ imports agent_gaps (grep over the tree: the
  tool and its test only) - byte-identical paths by construction.
- **Locks / threads / stdout interleaving**: single-threaded read-only CLI; no threading, no locks; opens only
  argv-given paths `"r"` (agent_gaps.py:175, :207), never writes; stdout report / stderr refusals, sequential,
  no interleaving surface.
- **Generated file**: serve/qfn_engine.py untouched (serve/ + engines/ diff empty); the generator rule was never
  engaged - no server code changed.
- **Tests exercise the change**: yes - 24 tests over synthetic logs/records built in the module pin the shapes,
  the pinned gaps (4/80/195 log-mode; 7/32/90/95 records-mode), the kind/family rules, the window, the pooling,
  the refusals and the rounding; re-run green this pass.
- **Paths / secrets**: the tool opens only argv paths; the only absolute-looking strings in the added code are a
  docstring example (agent_gaps.py:13) and a fabricated test config string (test_agent_gaps.py:82), neither
  opened; secrets grep over the new files and the REPORT empty.
- **Hygiene**: `git diff --check` clean over the range; `py_compile` clean on all three tool files; `--help` rc
  0; 41 commits named-path, no attribution lines (grep over the range's messages: 0); PLAN/REVIEW-BRIEF untracked
  past the shared exclude, REPORT/FIX-REPORT/REVIEW-RESULT tracked past it (the house way), scratch/ gitignored.
- **Review lint**: tools/review_lint.py and plans/arch-next/SPEC-saguaro.md are not on this branch (verified
  absent this pass; ref/SPEC-saguaro.md exists only as an untracked reference copy), so the lint could not be
  run; this review is written to satisfy its shape - verdict line first, findings by severity with file:line,
  the plan-conformance table with every item marked, the Rules checked line.

Rules checked: none touched

## GPU tests left to the manager

**None.** REPORT §5 stands: this task is a CPU-only, read-only log/record tool - no engine build, no card run,
nothing owed on any card. The one deferred run is FIX-FIRST-1's - the production measurement of REPORT §3, a CPU
read of a file outside the worktree, the manager's, exact commands in REPORT §3.

---

REVIEW-RESULT.md the only file written and committed; no code edited, nothing else staged; no GPU, no engine, no
nvidia-smi; no sub-agents; no questions asked; relative paths only (the sanctioned venv python the one absolute
path); scratch/ for temp files; no cd .., no git stash, no git add -A; no attribution lines.