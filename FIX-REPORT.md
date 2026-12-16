# FIX-REPORT.md - p0-agent-gaps: the review's findings, mapped to what changed or why not

Input: REVIEW-RESULT.md (verdict FIX-FIRST, ninth cycle, review of HEAD 31ca6c3ce9; the review's own commit is
af43965bef) over `git diff 03991d8aa7260178d0bd328d8dad13b285ba5427..HEAD`. This pass ran unattended inside the
worktree. The review found ONE FIX-FIRST (the carried, structurally manager-resolvable FIX-FIRST-1 - plan item 3's
production run + numbers, deferred by the coder), NO new finding at any severity (the prior pass's INFO-5 is
fixed at 0e41a2d3bd and verified by the review), and the carried INFO-1/2/3/4/6 each explicitly "no action owed"
with reasons re-checked by the review. This pass therefore changed no code and no test: it re-verified FIX-FIRST-1's
every leg in-worktree (several live, below), re-ran the plan's named test module, and routes FIX-FIRST-1 to the
manager exactly as the review scoped it ("Disposition is the manager's in one step"; "Nothing further is owed
coder-side"). FIX-FIRST-1 is not changeable coder-side: the run it requires is a read of a path the run rules
forbid (refused AND run-ending), and the review agrees the conflict is only the manager's to resolve. No GPU, no
engine build, no nvidia-smi; nothing read, listed or written outside the worktree; temp files under scratch/.

## FIX-FIRST-1 - plan item 3's production run and numbers: NOT CHANGED HERE, the deferral stands, the manager disposes it in one step

Why not: every leg re-verified in this pass, live, and every leg holds; the fix is structurally impossible from
inside the worktree:

- The plan (PLAN-p0-agent-gaps.md item 3) names /opt/llm/saguaro/saguaro-qwen4-35b-a3b-ud-q4_k_xl.log. This
  task's run rules forbid reading, listing or writing any path outside the worktree (no /opt/llm - such a command
  is refused AND ends the run); the only sanctioned absolute path is the venv interpreter. The plan and the rules
  conflict directly; running the plan's step would end this run with the finding still open.
- No copy of the production log exists in the worktree or its git history - re-verified here, not trusted from
  the review: `git log --all --diff-filter=A --name-only -- "*.log"` (run this pass) adds only bench/results/*,
  docs/bench-results/*, ref/card-*.log, two top-level CARD-*.log, serve/testdata/load-*.log and the tools/card_tests
  testdata console logs - no production server log. A tree-wide `**/*turns*.jsonl*` glob (this pass) finds no
  turn-records file either; `**/*.log` in the tree finds only the testdata/console logs above. Nothing to run
  against in-tree.
- Caveat (a) re-pinned live at HEAD: `grep -c logctx.begin serve/server.py` is 0 and
  `git log --first-parent -S logctx.begin -- serve/server.py` is empty (both run this pass), so the current build
  writes no `[req conv slot]` tags and the .log itself would refuse rc 2 even with access; the numbers could only
  come from `<stem>-turns.jsonl`. Both real fixtures re-counted and re-run live through the tool this pass:
  serve/fixtures/mangonel-p124q-refusals.txt (15 lines, 2 done lines, 0 conv-tag matches) and
  serve/fixtures/qwen4-batch-reads-20261205.txt (134 lines, 0 done lines) - the tool refused each rc 2 with the
  accurate turn-records guidance (stderr naming the missing logctx.begin() wiring and pointing at
  `<stem>-turns.jsonl`), never a guessed pairing.
- Caveat (b) re-read: serve/turn_record.py:17 (`RING = 1000`, the GET /metrics/turns ring) and turns_file_path
  (:121-133: only `"turn_log": true` yields `<the engine log's stem>-turns.jsonl` beside it) - if turn_log is off
  on a host, the options are enable-and-wait 14+ days or the 1000-turn ring; REPORT §3 step 0 settles it.
- No substitute was invented, deliberately: the plan wants p50/p90/p99 over the last 14+ days of production
  traffic. Printing fixture or synthetic numbers as "the run's numbers" would be false.
- No PLAN-UPDATE or RCA file was created (verified this pass: none on disk - both globs empty - and none tracked,
  `git ls-files` count 0): unilaterally waiving or restating a required plan item is what the binding conformance
  rule forbids, and the review scoped the disposition to the manager.
- House precedent stands (recorded by the review, unchanged): e43bc40392 (REPORT-rc1-soak-paul.md - the same
  /opt/llm log, the run the manager's) and tools/qwen4/test_ckpt_reuse_bench.py's docstring (the same conflict,
  the same handling).
- What the manager does, in one step (REPORT-p0-agent-gaps.md §3 carries the exact commands, ready): step 0
  settles whether `"turn_log"` is on; commands 1-4 cover the mangonel .log (expected rc 2 refusal), the mangonel
  turn records with the client log (the run that yields numbers), mortar, and the pooled one-window run D-027
  wants. The tool prints the numbers AND the proposed recent_s (the pooled p90 rounded up to 30 s) when it runs.

The coder-side deliverables (tool, report, exact commands) were complete and verified before this pass and again
confirmed ready here (tests green, `--help` rc 0, py_compile clean, both fixtures refusing rc 2 with accurate
guidance); this pass added nothing that could substitute for the run without violating the run rules.

## The review's other items - no action owed, nothing changed

- INFO-5 (prior pass): already FIXED at 0e41a2d3bd and verified by the review this pass; re-confirmed here
  against serve/server.py (:8048-8049 sets status["started"] = time.time() where the engine took the request,
  :8069 reassigns my_started to it) - the tightened prose in tools/measure/agent_gaps.py's docstring and REPORT
  §2 says exactly that. Nothing further owed.
- INFO-1 (META_KV_RE can split a value at a later `key=`): pathological at worst - only `user-agent` is consumed
  and conv_meta_text truncates every value to 64 chars (server.py:3876-3878); no cheap fix disambiguates a
  client-controlled key vocabulary. Not changed.
- INFO-2 (log-mode arrivals carry +/- 0.5 s per gap: the done line's `{el:.0f} s`, server.py:8625): disclosed
  (REPORT §2, agent_gaps.py's docstring); a formatting property of the log line, not fixable in the reader;
  record mode carries no rounding. Not changed.
- INFO-3 (log mode untested against a real tagged log): none exists in tree or history (re-verified this pass by
  the history sweep above - the tagged era was never released); the mode refuses rather than guesses (REPORT §6
  item 7). Not addressable in-worktree.
- INFO-4 (kind_from_ua's deviations from logctx.client_kind: +hermes, Mozilla -> web-ui, uniform `[:24]`): the
  plan's ask, disclosed; the `[:24]` matches logctx.py's truncation (pinned at test:141). Not changed - the
  deviation is the point.
- INFO-6 (the FIX-REPORT.md overwrite each cycle): the house per-task pattern, "no action owed"; this file's
  overwrite follows it and the prior content stays recoverable in git history.

## Tests run in this pass

One module, one at a time, CPU only, temp files under scratch/ via TMPDIR:

| Run | Result |
|---|---|
| `TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest tools.test_agent_gaps` (at HEAD af43965bef, no code changed) | **Ran 24, OK** (0.045 s) |

Plus `py_compile` clean on tools/measure/agent_gaps.py, tools/measure/__init__.py and tools/test_agent_gaps.py,
`--help` rc 0, and the two real fixtures re-run through the tool (both refused rc 2, stderrs accurate - above).
The in-worktree re-verifications behind FIX-FIRST-1 (the `git log --all --diff-filter=A` history sweep, the
`**/*turns*.jsonl*` and `**/*.log` globs, the server.py logctx.begin grep and first-parent pickaxe, the fixture
re-counts, the turn_record.py and server.py re-reads, the PLAN-UPDATE/RCA absence check) are checks, not tests.
No test changed and none was weakened (no code changed this pass).

## GPU tests left to the manager

**None.** This task remains a CPU-only, read-only log/record tool: no engine build, no card run, no nvidia-smi
load, nothing owed on any card - REPORT §5 stands verbatim. The one deferred run is FIX-FIRST-1's production
measurement: a CPU read of files outside the worktree (the mangonel/mortar logs and turn records), the manager's,
with the exact commands in REPORT-p0-agent-gaps.md §3.

## Commits in this pass

| Commit | Files | What |
|---|---|---|
| (this) | FIX-REPORT.md | the finding -> what changed or why not map for the ninth-cycle review |

No other commit: FIX-FIRST-1 owed none coder-side (the manager's deferred production run, structurally impossible
in-worktree as re-verified above), and every remaining INFO item is explicitly no-action with reasons re-checked.

House compliance: named-path commits (no git add -A), no git stash, no sub-agents, no questions asked, relative
paths only (the sanctioned venv python the one absolute path), scratch/ for temp files, no attribution lines,
nothing outside the worktree touched.