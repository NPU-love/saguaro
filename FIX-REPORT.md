# FIX-REPORT.md - p0-agent-gaps: the review's findings, mapped to what changed or why not

Input: REVIEW-RESULT.md (verdict FIX-FIRST, third cycle on the one unchanged ground) over `git diff
03991d8aa7..2aed7cbf47`. This pass ran unattended inside the worktree. The review found no new finding at any
severity - the previous cycle's one cosmetic nit was already fixed (952a30be16) - so **no code was edited in this
pass**; the work was re-verifying the one FIX-FIRST finding's every leg in-worktree, re-running the plan's named
test module (`TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest tools.test_agent_gaps`, Ran 24, OK,
0.050 s, CPU only, one module), py_compile clean on both files, `--help` rc 0, and this report. No GPU, no engine
build, no nvidia-smi; nothing read, listed or written outside the worktree (the forbidden-path rule is absolute -
refused AND run-ending - so the one finding that needs an out-of-worktree read is documented, not worked around).

## FIX-FIRST-1 - plan item 3's production run and numbers: NOT CHANGED HERE, the deferral stands, the manager disposes it in one step

Why not: the finding's own basis was re-verified leg-by-leg in this pass, every leg holds, and the fix is
structurally impossible from inside the worktree:

- The plan (PLAN-p0-agent-gaps.md item 3) names /opt/llm/saguaro/saguaro-qwen4-35b-a3b-ud-q4_k_xl.log. This
  task's run rules forbid reading, listing or writing any path outside the worktree (no /opt/llm - such a command
  is refused AND ends the run); the only sanctioned absolute path is the venv interpreter. The plan and the rules
  conflict directly, and the review itself ruled this a manager disposition three cycles running ("only the
  manager can resolve it"; "the disposition is the manager's, in one step").
- No copy of the production log exists in the worktree or its git history - re-verified here, not just trusted:
  `find . -name "*.log"` lists only serve/testdata/load-*.log, the tools/card_tests testdata console logs and
  this task's own scratch/agent-gaps synthetics; `git log --all --diff-filter=A --name-only -- "*.log"` adds only
  bench/results, docs/bench-results, ref/card-*.log and those same testdata paths - nothing named
  saguaro-qwen4-35b-a3b-ud-q4_k_xl.log or any production server log. There is nothing to run against in-tree.
- The server-side fact behind caveat (a) re-checked too: `grep -c "logctx.begin" serve/server.py` is 0 at HEAD
  (the only logctx.begin in the tree is serve/test_qfn_logctx.py's own test) - the production build writes no
  request tags, so even with access the .log itself would refuse rc 2 and the numbers could only come from
  `<stem>-turns.jsonl`.
- No substitute was invented, deliberately: the plan wants p50/p90/p99 over the last 14+ days of production
  traffic. The only real log excerpts in the tree cannot carry it - re-counted here:
  serve/fixtures/mangonel-p124q-refusals.txt is 15 lines with 2 done lines and 0 "conv" matches (untagged),
  serve/fixtures/qwen4-batch-reads-20261205.txt is 134 lines with 0 done lines; printing numbers from those, or
  from synthetics, as "the run's numbers" would be false. The tool prints the real numbers and the proposed
  recent_s when the manager runs it - that is the deliverable that remains.
- No PLAN-UPDATE or RCA file was created either (verified: none on disk, none tracked): unilaterally waiving or
  restating a required plan item is exactly what the binding conformance rule forbids, and the review scoped the
  disposition to the manager.
- House precedent - the same conflict, the same handling, three times recorded: e43bc40392 (REPORT-rc1-soak-paul.md:
  same /opt/llm log, "the production soak run is the manager's ... the report gives the exact command"),
  tools/qwen4/test_ckpt_reuse_bench.py:2-6's docstring ("the plan names the production log, but the run rules keep
  this run inside the worktree and the log is in neither the worktree nor its git history"), and 9e106f1650 /
  68cdf7df81's commit records.
- What the manager does (REPORT-p0-agent-gaps.md §3 carries the exact commands, re-read ready in this pass):
  step 0 settles whether `"turn_log"` is on; commands 1-4 cover the mangonel .log, the mangonel turn records
  with the client log, mortar, and the pooled one-window run D-027 wants. Two structural caveats stand:
  (a) the .log itself will refuse rc 2 - the production build writes no request tags - so the numbers can only
  come from `<stem>-turns.jsonl`; (b) those records exist only with `"turn_log": true` (docs/SETTINGS.md's
  `"turn_log"` row; serve/turn_record.py's turns_file_path) - if off, the options are enable-and-wait 14+ days
  or the 1000-turn GET /metrics/turns ring (RING = 1000, serve/turn_record.py:17). The tool prints the numbers
  and the proposed recent_s when it runs.

The coder-side deliverables (tool, report, exact commands) were complete and verified before this pass and again
confirmed ready here (tests green, py_compile clean, --help rc 0); this pass added nothing that could substitute
for the run without violating the run rules, so the finding routes to the manager exactly as the review scoped
it.

## The review's carried-forward notes - no action owed, nothing changed

The third-cycle review lists "None new at any severity" and four carried-forward items, each explicitly no-action;
all four re-checked against the review's own reasons and left as they are:

- INFO (META_KV_RE, agent_gaps.py:88): the review holds "no cheap fix disambiguates" (only user-agent is
  consumed; conv_meta_text truncates values to 64 chars; the metadata key vocabulary is client-controlled).
  Pathological only. Not changed - no cheap fix exists.
- INFO (log mode's arrivals carry the +/- 0.5 s rounding of the done line's `{el:.0f} s`): the review records
  it as "disclosed, accepted"; record mode is exact. Not changed - accepted as disclosed.
- INFO (log mode untested against a real tagged log): none exists in tree or history (re-verified above via the
  find/history checks - the tagged era was never released). Not addressable in-worktree.
- Note (FIX-REPORT/REVIEW-RESULT overwrite): the review calls it the house per-task pattern, "no action". This
  file's overwrite follows it; the old content stays recoverable in history.

The review's cosmetic nit (the docstring's ragged continuation lines) was fixed in the previous fix pass
(952a30be16, :21-24 re-indented 10 -> 14 spaces) and the third-cycle review confirms it ("the previous review's
one cosmetic nit, fixed"); nothing nit-shaped remained to do in this pass.

## Tests run in this pass

One module, one at a time, CPU only, temp files under scratch/ via TMPDIR:

| Run | Result |
|---|---|
| `TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest tools.test_agent_gaps` | **Ran 24, OK** (0.050 s) |

Plus py_compile clean on tools/measure/agent_gaps.py and tools/test_agent_gaps.py, and `--help` rc 0. No code
changed, so no test changed and none was weakened. The in-worktree re-verifications behind FIX-FIRST-1 (the find,
the `git log --all --diff-filter=A --name-only -- "*.log"` history sweep, the server.py grep, the fixture
re-counts, the PLAN-UPDATE/RCA absence check) are checks, not tests.

## GPU tests left to the manager

**None.** This task remains a CPU-only, read-only log/record tool: no engine build, no card run, no nvidia-smi
load, nothing owed on any card - REPORT §5 stands verbatim. The one deferred run is FIX-FIRST-1's production
measurement: a CPU read of files outside the worktree (the mangonel/mortar logs and turn records), the
manager's, with the exact commands in REPORT-p0-agent-gaps.md §3.

## Commits in this pass

| Commit | Files | What |
|---|---|---|
| (this) | FIX-REPORT.md | the finding -> what changed or why not map for the third-cycle review |

No code commit: the review owed none (no new finding at any severity; the one FIX-FIRST finding is the
manager's deferred production run, structurally impossible in-worktree as re-verified above).

House compliance: named-path commits (no git add -A), no git stash, no sub-agents, no questions asked, relative
paths only (the sanctioned venv python the one absolute path), scratch/ for temp files, no attribution lines,
nothing outside the worktree touched.