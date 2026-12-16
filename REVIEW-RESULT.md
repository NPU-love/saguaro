# REVIEW-RESULT.md - p0-agent-gaps (review of HEAD 1922c3d7a7)

**Verdict: FIX-FIRST** - on the one ground that has not changed across fifteen cycles: plan item 3's production
run and numbers are still deferred by the coder (REPORT-p0-agent-gaps.md:3-7, :91-99 - "Not run here, and why",
"the run is the manager's", no numbers; §3 carries the exact commands and the tool prints the numbers plus the
proposed `recent_s` when it runs), and the binding rule (REVIEW-BRIEF.md:11) - a required item missing or
"deferred" by the coder is FIX-FIRST, whatever the reason given - admits no other verdict. The deferral is
structurally real (a plan-vs-run-rules conflict only the manager can resolve) and routes to the manager in one
step (FIX-FIRST-1 below). **No new finding at any severity this pass; no correctness bug; the code and tests are
clean.** The carried non-blocking INFO items are listed for the record.

Reviewed: `git diff 03991d8aa7260178d0bd328d8dad13b285ba5427..HEAD` (HEAD `1922c3d7a7`; 37 commits; 6 files,
+1350/-42: `tools/measure/agent_gaps.py` + `tools/measure/__init__.py` new (511+1), `tools/test_agent_gaps.py`
new (372+/0-), `REPORT-p0-agent-gaps.md` new (197), and the per-task `FIX-REPORT.md`/`REVIEW-RESULT.md` working
files per the house pattern). Since the last review commit (`7f4b6b6147`, fourteenth cycle) there is exactly one
commit, `1922c3d7a7`: a FIX-REPORT.md rewrite (48+/43-), no code and no test touched - verified with
`git diff --name-status 7f4b6b6147..HEAD` = `M FIX-REPORT.md` only; the tool and the test module are
byte-identical to the last review's pass. This review re-verified the code and tests directly rather than on
trust.

## Findings by severity

### FIX-FIRST-1 (carried, unchanged) - plan item 3's production run + numbers: deferred by the coder; the manager disposes it in one step

- **What the plan requires** (PLAN-p0-agent-gaps.md:5): "Run it read-only on mangonel's log (this host, the path
  above) and write REPORT-p0-agent-gaps.md with the numbers; also give the exact command for the manager to run
  on mortar's log. The rounded p90 is the proposed recent_s."
- **What the coder delivered**: the report and the exact commands (REPORT §3, re-read ready: step 0 settles
  whether `turn_log` is on, commands 1-4 cover the mangonel .log, the mangonel records + client log, mortar, and
  the pooled one-window run D-027 wants), but no run and no numbers - REPORT:3-7 and :91-99 keep the deferral,
  and this cycle's FIX-REPORT.md:14-47 explicitly re-states it ("NOT CHANGED HERE, the deferral stands").
- **Why the deferral is structurally real** - every leg re-verified live in-worktree this pass, not taken from
  the reports' text:
  - The plan's log path is under `/opt/llm` (PLAN:3); this task's run rules forbid every path outside the
    worktree (refused AND run-ending; the sanctioned venv python is the one absolute path). Running item 3 would
    end the run with the finding still open - the deferral is the only coder-side-legal option.
  - No copy of the log exists in the worktree or git history: `find . -name '*.log'` (excluding .git) finds only
    `serve/testdata/load-*.log`, `tools/card_tests/.../console.log` and the coder's `scratch/agent-gaps/`
    synthetics (scratch/ is gitignored, .gitignore:22); `git log --all --diff-filter=A --name-only -- '*.log'`
    adds only bench/results/*, docs/bench-results and similar artifacts - no production log.
  - Caveat (a), re-pinned at HEAD: the .log would refuse rc 2 even with access - `grep -c logctx.begin
    serve/server.py` is 0 and `git log --first-parent -S logctx.begin -- serve/server.py` is empty, so this
    build writes no `[req conv slot]` tags. Both real fixtures were re-run live through the tool this pass, each
    refused rc 2 with accurate turn-records guidance and never a guessed pairing:
    `serve/fixtures/mangonel-p124q-refusals.txt` (2 done lines, 0 conv-tagged) and
    `serve/fixtures/qwen4-batch-reads-20261205.txt` (0 done lines).
  - Caveat (b): the numbers can only come from `<stem>-turns.jsonl`, which needs `"turn_log": true`
    (serve/turn_record.py's `turns_file_path` :121-124; `RING = 1000` at :17) - else enable-and-wait 14+ days
    or poll the 1000-turn `GET /metrics/turns` ring. REPORT §3 step 0 settles which source a host has.
- **Disposition** (the manager's, one step): run REPORT §3's exact commands on mangonel and mortar, or accept
  the house precedent explicitly (`e43bc40392`'s REPORT-rc1-soak-paul.md and tools/qwen4/test_ckpt_reuse_bench.py
  record the identical conflict and handling). The tool prints the numbers AND the proposed `recent_s` (the
  pooled p90 rounded up to 30 s) when it runs. No substitute was invented (fixture or synthetic numbers as the
  run's would be false), and no PLAN-UPDATE/RCA was created to waive the item (verified: none on disk, none
  tracked) - correct per the binding rule.

### New findings this pass

None at any severity. The FIX-REPORT.md rewrite (`1922c3d7a7`) is a working-file prose change only; its factual
claims were spot-checked against the tree (logctx.begin count 0, first-parent pickaxe empty, no production log
in history, both fixtures refused rc 2 with the quoted stderr, no PLAN-UPDATE/RCA tracked, `conv_meta_text`'s
`str(v)[:64]` at serve/server.py:3877-3879, turn_record.py:17/:57-59/:121). All stand.

### INFO (carried, no action owed - reasons re-checked this pass)

- INFO-1: `META_KV_RE` (agent_gaps.py:90) can split a value at a later `key=` inside it - pathological at worst;
  only `user-agent` is consumed (:199) and the writer truncates every value to 64 chars (serve/server.py:3877-3879).
- INFO-2: log-mode arrivals carry +/- 0.5 s per gap (the done line's `{el:.0f} s`, serve/server.py:8625) -
  disclosed (REPORT:71-77, agent_gaps.py:17-21,:79-80); record mode, the numbers-bearing path, is exact (the
  record's `time`/`end` are unix seconds rounded 3 dp, turn_record.py:57-59).
- INFO-3: log mode is untested against a real tagged log - none exists in tree or history (the tagged era was
  never released); the mode refuses rather than guesses, which is the tested, safe behaviour
  (agent_gaps.py:404-410; test_untagged_log_is_refused_naming_the_turn_records).
- INFO-4: `kind_from_ua`'s deviations from logctx.client_kind (serve/logctx.py:196-207) are disclosed and
  deliberate: +hermes, Mozilla -> one web-ui kind (the log carries no Referer, so the page's route is not told);
  the uniform `[:24]` matches logctx.py:207's fallback and is a no-op on the curl/python/wget/go-http tokens.
- INFO-5: log-mode arrival is engine-take-to-end, not arrival-to-end (T is `el = now - my_started`,
  serve/server.py:8625 with my_started set where the engine took the request) - disclosed at REPORT:71-77 and
  agent_gaps.py:17-20; record mode carries no such shift.
- INFO-6: the FIX-REPORT.md overwrite each cycle is the house per-task pattern; old content recoverable in git.

## Plan conformance (binding - no PLAN-UPDATE/RCA exists, so the items are the plan's four)

| # | Item (PLAN-p0-agent-gaps.md) | Status |
|---|---|---|
| 1 | tools/measure/agent_gaps.py: pair each reply end with the same conversation's next request, matching by the log's slot/session/history identity (read serve/qfn_engine.py and server.py to find the identifier logged), compute the gap | **DONE** (`8c131eba69`), with a disclosed, evidence-backed adjustment: reading the server as the plan directs finds the current build logs NO conversation identity on the done lines (serve/server.py never calls `logctx.begin()` - count 0 at HEAD, first-parent pickaxe empty, no release tag carries it; both real fixtures untagged), so the tool pairs by the identity the server does log - the turn records' `conversation` (the same id the log's `conv N:` line prints, serve/server.py:6017-6022; int on both sides: `_conv_ids = itertools.count(1)` at :4176 -> Conversation.id at :3930 -> the record's `conversation` at :5669, vs NEWCONV_RE's `int(...)`) - and refuses rc 2 on an untagged log rather than guessing with reused slot numbers. The pairing code itself is correct: log-mode arrival = next done's stamp minus its own duration (agent_gaps.py:254), record-mode gap = next record's `time` minus this `end` (:282), bench turns out (:216), negatives counted and skipped (:256-258,:283-285), all pinned by tests. Re-wiring `logctx.begin()` is a server change beyond this plan (REPORT §6.1) |
| 2 | p50/p90/p99 and n per model family and per client kind where the log shows it, over the last 14+ days available | **DONE** (`8c131eba69`, `59feef6f1c`): `--days` default 14 per input (back from the newest gap's end in that input's data), pooling across inputs for the combined tables, `--json` raw gaps for cross-host pooling; the percentile is tools/soak_report.py:289-299's rule verbatim (re-read identical; pinned equal by test_percentile_is_soak_reports_rule); `propose_recent_s` rounds the pooled p90 UP to 30 s (:321-326, pinned 89->90 / 90->90 / 90.1->120) |
| 3 | Run it read-only on mangonel's log, write REPORT with the numbers; give the exact command for mortar; the rounded p90 is the proposed recent_s | Report + exact commands **DONE** (`e3e8b733b4`, REPORT §3 re-read ready); the run + numbers **MISSING/DEFERRED by the coder** - FIX-FIRST-1 above; the binding rule (REVIEW-BRIEF.md:11) admits no other verdict whatever the reason |
| 4 | CPU tests with a synthetic log | **DONE** (`bc66820c23`, `59feef6f1c`): 24 tests re-run in this review - `TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest tools.test_agent_gaps` - Ran 24, OK (0.042 s), CPU only, one module; no test changed from "answered" to "refused/fails" and no weakened assertion anywhere (the test file is entirely new in the diff, 372+/0-) |

## Other checks (all clean)

- **Generated file**: serve/ and engines/ untouched - `git diff --stat 03991d8..HEAD -- serve engines` is empty;
  serve/qfn_engine.py never engaged, the generator rule never needed.
- **Feature-OFF unchanged**: the diff is purely additive under tools/ (nothing outside tools/ imports
  agent_gaps; no existing file's behaviour changed) - byte-identical paths by construction.
- **Locks/threads/stdout**: single-threaded read-only CLI; no locks, no threads, no engine, no server; stdout
  report / stderr refusals are sequential, no interleaving surface; the tool opens only argv-given paths and
  never writes.
- **Tests really exercise the change**: the 24 tests cover both modes' pairing with pinned gap values, the
  refusal paths (rc 2 naming the turn records), the client-kind joins, the finish filter, the window, the
  percentile pin, the rounding, the pooling, the refused-input-beside-a-good-one rc 0, and --json. Re-run green.
- **Hygiene**: `git diff --check` clean; `py_compile` clean on the tool and the test module; `--help` rc 0; no
  secrets (no keys/tokens in the diff; the only absolute paths are the plan's own production-log path in docs
  and the report's manager commands, and the sanctioned venv python); commits are named-path with no
  Co-Authored-By / Claude-Session / Assisted-by lines (`git log --format=%B` over the range: grep count 0);
  PLAN stays untracked past the shared exclude, REPORT/REVIEW-RESULT/FIX-REPORT tracked past it (the house way).
- **Review lint**: tools/review_lint.py and plans/arch-next/SPEC-saguaro.md are not on this branch (verified
  absent), so the lint could not be run here; this review is written to satisfy its shape - verdict line first,
  findings by severity, the plan-conformance table with every item marked, the Rules checked line.

Rules checked: none touched

GPU tests left to the manager: **NONE** - REPORT §5 stands (a CPU-only, read-only log/records tool; no engine
build, no card run, no nvidia-smi load). The one deferred run is FIX-FIRST-1's production measurement: a CPU
read of a file outside the worktree, the manager's, exact commands in REPORT §3.

Process: REVIEW-RESULT.md the only file written and committed; no code edited, nothing else staged; no GPU, no
engine, no nvidia-smi; no sub-agents; no questions asked; relative paths only (the sanctioned venv python the
one absolute path); temp files under scratch/; no git stash, no git add -A; no attribution lines.