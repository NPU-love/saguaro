# FIX-REPORT.md - p0-agent-gaps: the review's findings, mapped to what changed or why not

Input: REVIEW-RESULT.md (verdict FIX-FIRST, second cycle on one unchanged ground) over `git diff
03991d8aa7..943a817e19`. This pass ran unattended inside the worktree: one fix commit (952a30be16, the review's
one cosmetic nit), the plan's one named test module re-run after the fix (`TMPDIR=scratch /opt/llm/saguaro/.venv/
bin/python -m unittest tools.test_agent_gaps`, 24 OK, CPU only, one module), py_compile clean, and this report.
No GPU, no engine build, no nvidia-smi; nothing read, listed or written outside the worktree (the forbidden-path
rule is absolute - refused AND run-ending - so the one finding that needs an out-of-worktree read is documented,
not worked around).

## FIX-FIRST-1 - plan item 3's production run and numbers: NOT CHANGED HERE, the deferral stands, the manager disposes it in one step

Why not: the finding's own basis was re-verified in this pass, every leg holds, and the fix is structurally
impossible from inside the worktree:

- The plan (PLAN-p0-agent-gaps.md item 3) names /opt/llm/saguaro/saguaro-qwen4-35b-a3b-ud-q4_k_xl.log. This
  task's run rules forbid reading, listing or writing any path outside the worktree (no /opt/llm - such a command
  is refused AND ends the run); the only sanctioned absolute path is the venv interpreter. The plan and the rules
  conflict directly, and the review itself ruled this a manager disposition twice, not a worktree fix ("only the
  manager can resolve it"; "the disposition ... routes to the manager").
- No copy of the production log exists in the worktree or its git history - re-verified here, not just trusted:
  `find . -name "*.log"` lists only serve/testdata/load-*.log, the tools/card_tests testdata console logs, the
  bench/results engine logs and this task's own scratch/agent-gaps synthetics; `git log --all --diff-filter=A --
  "*.log"` adds only those; `git log --all -S "saguaro-qwen4-35b-a3b-ud-q4_k_xl.log"` finds only report-text
  references (this task's own commit messages). There is nothing to run against in-tree.
- The server-side facts behind caveat (a) were re-checked too: `grep -c "logctx.begin" serve/server.py` is 0 at
  HEAD - the production build writes no request tags, so even with access the .log itself would refuse rc 2 and
  the numbers could only come from `<stem>-turns.jsonl`.
- No substitute was invented, deliberately: the plan wants p50/p90/p99 over the last 14+ days of production
  traffic. The only real log excerpts in the tree cannot carry it - serve/fixtures/mangonel-p124q-refusals.txt
  is 15 lines with 2 untagged done lines, serve/fixtures/qwen4-batch-reads-20261205.txt is 134 lines with 0 done
  lines (both re-counted here); printing numbers from those, or from synthetics, as "the run's numbers" would be
  false. The tool prints the real numbers and the proposed recent_s when the manager runs it - that is the
  deliverable that remains.
- No PLAN-UPDATE or RCA file was created either (verified: none on disk, none tracked): unilaterally waiving or
  restating a required plan item is exactly what the binding conformance rule forbids, and the review scoped the
  disposition to the manager.
- House precedent - the same conflict, the same handling, three times recorded: e43bc40392 (REPORT-rc1-soak-paul.md:
  same /opt/llm log, "the production soak run is the manager's ... the report gives the exact command"),
  tools/qwen4/test_ckpt_reuse_bench.py:2-6's docstring ("the plan names the production log, but the run rules keep
  this run inside the worktree and the log is in neither the worktree nor its git history"), and 9e106f1650 /
  68cdf7df81's commit records.
- What the manager does (REPORT-p0-agent-gaps.md §3 carries the exact commands, unchanged and re-read ready in
  this pass): step 0 settles whether `"turn_log"` is on; commands 1-4 cover the mangonel .log, the mangonel turn
  records with the client log, mortar, and the pooled one-window run D-027 wants. Two structural caveats stand:
  (a) the .log itself will refuse rc 2 - the production build writes no request tags - so the numbers can only
  come from `<stem>-turns.jsonl`; (b) those records exist only with `"turn_log": true` (docs/SETTINGS.md:2645's
  row; serve/turn_record.py's turns_file_path) - if off, the options are enable-and-wait 14+ days or the
  1000-turn GET /metrics/turns ring (RING = 1000, serve/turn_record.py:17). The tool prints the numbers and the
  proposed recent_s when it runs.

The coder-side deliverables (tool, report, exact commands) were complete and verified before this pass and again
confirmed ready here; this pass added nothing that could substitute for the run without violating the run rules,
so the finding routes to the manager exactly as the review scoped it.

## The review's cosmetic nit - ragged docstring indent: FIXED (952a30be16)

The review flagged "the docstring's continuation lines at agent_gaps.py:21-22 sit at 10-space indent where the
surrounding block uses 14 - the reflow left them ragged; prose only". Verified: the ragged block is actually
four lines (:21-24, the logctx.begin NOTE's continuation), all at 10 spaces while every other continuation line
in the same docstring block (:14-20, :27-32, :35-41) sits at 14. All four re-indented to 14 - whitespace inside
the module docstring only, no behaviour change, the lines' facts untouched. Cheap, as the review said, so fixed
rather than noted. tools.test_agent_gaps re-run after the fix: 24 OK; py_compile clean on both files.

## The review's other notes - no action owed, nothing changed

- The INFO-1/INFO-2 fixes (617f4d1497, 29b9acfa6c) were re-verified accurate by this review ("every fact
  re-verified here"); no further action.
- The uniform `tok[:24]` truncating the curl/python/wget/go-http tokens client_kind leaves whole: the review
  "Accepted" it; stays as disclosed in the prior FIX-REPORT (superseded content recoverable in history at
  fdf8ae843e/943a817e19).
- The FIX-REPORT overwrite: the review noted it as the house per-task pattern, "no action".

## Tests run in this pass

One module, one at a time, CPU only, temp files under scratch/ via TMPDIR:

| Run | Result |
|---|---|
| `TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest tools.test_agent_gaps` (after 952a30be16, the docstring indent fix) | **24 OK** (0.043 s) |

Plus py_compile clean on tools/measure/agent_gaps.py and tools/test_agent_gaps.py. No test changed, none
weakened. The in-worktree re-verifications behind FIX-FIRST-1 (find, `git log --all --diff-filter=A -- "*.log"`,
`-S` over the log's name, the server.py grep, the e43bc40392 precedent read) are checks, not tests.

## GPU tests left to the manager

**None.** This task remains a CPU-only, read-only log/record tool: no engine build, no card run, no nvidia-smi
load, nothing owed on any card - REPORT §5 stands verbatim. The one deferred run is FIX-FIRST-1's production
measurement: a CPU read of files outside the worktree (the mangonel/mortar logs and turn records), the
manager's, with the exact commands in REPORT-p0-agent-gaps.md §3.

## Commits in this pass

| Commit | Files | What |
|---|---|---|
| 952a30be16 | tools/measure/agent_gaps.py | the review's nit: docstring continuation lines :21-24 re-indented 10 -> 14 spaces |
| (this) | FIX-REPORT.md | the finding -> what changed or why not map |

House compliance: named-path commits (no git add -A), no git stash, no sub-agents, no questions asked, relative
paths only (the sanctioned venv python the one absolute path), scratch/ for temp files, no attribution lines,
nothing outside the worktree touched.