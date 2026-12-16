# FIX-REPORT.md - p0-agent-gaps: the review's findings, mapped to what changed or why not

Input: REVIEW-RESULT.md (verdict FIX-FIRST, fourth cycle on the one unchanged ground) over `git diff
03991d8aa7..48634ccd65`; the only commit since the last review (521f561445) is c505f24844, a FIX-REPORT.md
rewrite - no code and no test touched, re-confirmed here. This pass ran unattended inside the worktree. The
review found **no new finding at any severity** and **no nits** (the prior cycle's cosmetic nit was fixed at
952a30be16 and re-checked by the review), so **no code or test was edited in this pass**; the work was
re-verifying the one FIX-FIRST finding's every leg in-worktree, re-running the plan's named test module
(`TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest tools.test_agent_gaps`, Ran 24, OK, 0.045 s,
CPU only, one module), py_compile clean on both files, `--help` rc 0, and live CLI smoke runs (both modes rc 0
with numbers; both real fixtures refused rc 2 - details below). No GPU, no engine build, no nvidia-smi;
nothing read, listed or written outside the worktree (the forbidden-path rule is absolute - refused AND
run-ending - so the one finding that needs an out-of-worktree read is documented, not worked around).

## FIX-FIRST-1 - plan item 3's production run and numbers: NOT CHANGED HERE, the deferral stands, the manager disposes it in one step

Why not: the finding's own basis was re-verified leg-by-leg in this pass, every leg holds, and the fix is
structurally impossible from inside the worktree. The review itself scoped the disposition to the manager
("only the manager can resolve it"; "the disposition is the manager's, one step"; "nothing further is owed
coder-side for this finding"):

- The plan (PLAN-p0-agent-gaps.md item 3) names /opt/llm/saguaro/saguaro-qwen4-35b-a3b-ud-q4_k_xl.log. This
  task's run rules forbid reading, listing or writing any path outside the worktree (no /opt/llm - such a
  command is refused AND ends the run); the only sanctioned absolute path is the venv interpreter. The plan and
  the rules conflict directly.
- No copy of the production log exists in the worktree or its git history - re-verified here, not just trusted:
  a tree-wide `**/*.log` glob lists only serve/testdata/load-*.log (six engine load-test logs) and the
  tools/card_tests testdata console logs; `git log --all --diff-filter=A --name-only -- "*.log"` adds only
  bench/results/*, docs/bench-results/* (CARD-engine/CARD-setup) and those same testdata paths - nothing named
  saguaro-qwen4-35b-a3b-ud-q4_k_xl.log or any production server log. There is nothing to run against in-tree.
- Caveat (a) re-checked too: `grep -c "logctx.begin" serve/server.py` is 0 at HEAD. The lineage is pinned
  exactly this pass: 9ee849e940 ("serve: logging for several conversations at once", the +79-line server.py
  change) added the call - its own tree counts 1 and `git log --full-history -S logctx.begin -- serve/server.py`
  finds it; the default pickaxe comes back empty because the call never survived on this branch's first-parent
  lineage (the merge that carries the dev line resolves server.py without it, so the dev-line side is pruned by
  simplification) - `git log --first-parent -S logctx.begin -- serve/server.py` is empty, 0fd9d1a05c is an
  ancestor of HEAD but not on its first-parent path (`git rev-list --first-parent HEAD` does not contain it)
  and its own tree still carries the call at its server.py:5656 (`logctx.begin(request_id[:4], conv)`); tag
  spot-checks v1.3.0, v1.3.4, v1.3.9 and v1.3.10-beta.2 each count 0. So even with access the .log itself would
  refuse rc 2 and the numbers could only come from `<stem>-turns.jsonl`.
- Caveat (b) re-read: serve/turn_record.py:17 (`RING = 1000`, the GET /metrics/turns ring) and :121-124
  (turns_file_path: only `"turn_log": true` yields `<the engine log's stem>-turns.jsonl` beside it) - if
  turn_log is off on a host, the options are enable-and-wait 14+ days or the 1000-turn ring; REPORT §3 step 0
  settles it.
- No substitute was invented, deliberately: the plan wants p50/p90/p99 over the last 14+ days of production
  traffic. The only real log excerpts in the tree cannot carry it - re-counted here:
  serve/fixtures/mangonel-p124q-refusals.txt is 15 lines with 2 done lines and 0 "conv" matches (untagged),
  serve/fixtures/qwen4-batch-reads-20261205.txt is 134 lines with 0 done lines. Both were re-run live through
  the tool this pass and both refused rc 2 with accurate turn-records guidance (stderr re-read). Printing
  numbers from those, or from synthetics, as "the run's numbers" would be false.
- No PLAN-UPDATE or RCA file was created either (verified: none on disk, none tracked - `git ls-files` count 0):
  unilaterally waiving or restating a required plan item is exactly what the binding conformance rule forbids,
  and the review scoped the disposition to the manager.
- House precedent - the same conflict, the same handling, re-read this pass: e43bc40392 (REPORT-rc1-soak-paul.md:
  the same /opt/llm log, the run the manager's) and tools/qwen4/test_ckpt_reuse_bench.py:2-6's docstring ("The
  plan names the production log, but the run rules keep this run inside the worktree and the log is in neither
  the worktree nor its git history (the same finding the rc1-soak runs recorded: e43bc40392, 5147313c03)").
- What the manager does (REPORT-p0-agent-gaps.md §3 carries the exact commands, re-read ready in this pass):
  step 0 settles whether `"turn_log"` is on; commands 1-4 cover the mangonel .log (expected rc 2 refusal), the
  mangonel turn records with the client log (the run that yields numbers), mortar, and the pooled one-window
  run D-027 wants. The tool prints the numbers AND the proposed recent_s (the pooled p90 rounded up to 30 s)
  when it runs - demonstrated live this pass on the scratch/agent-gaps/ synthetics: the tagged-log mode rc 0
  (pooled p90 95.0 -> proposed recent_s 120 s) and the turns+client-log mode rc 0 (per-family qwen4/deepseek
  and per-client opencode/web-ui/api-anthropic tables, pooled p90 331.0 -> proposed recent_s 360 s).

The coder-side deliverables (tool, report, exact commands) were complete and verified before this pass and
again confirmed ready here (tests green, py_compile clean, --help rc 0, both CLI modes live); this pass added
nothing that could substitute for the run without violating the run rules, so the finding routes to the
manager exactly as the review scoped it.

## The review's carried-forward INFO items - no action owed, nothing changed

The fourth-cycle review lists "Nits: none" and four carried-forward INFO items, each explicitly no-action with
its reason re-checked; all four left as they are:

- INFO (META_KV_RE, agent_gaps.py:88): the review holds "no cheap fix disambiguates a client-controlled key
  vocabulary" (only user-agent is consumed; conv_meta_text truncates values to 64 chars at server.py:3877;
  pathological at worst). Not changed - no cheap fix exists.
- INFO (log mode's arrivals carry the +/- 0.5 s whole-second rounding of the done line's duration,
  agent_gaps.py:252, disclosed at REPORT:71-73): the review records it as "Accepted"; record mode is exact.
  Not changed - accepted as disclosed.
- INFO (log mode untested against a real tagged log): none exists in tree or history (re-verified above via
  the glob/history sweeps - the tagged era was never released); the mode refuses rather than guesses on the
  real untagged excerpts (re-run live, above). Not addressable in-worktree.
- Note (FIX-REPORT/REVIEW-RESULT per-cycle overwrite): the review calls it the house pattern, "no action".
  This file's overwrite follows it; the old content stays recoverable in history.

## Tests run in this pass

One module, one at a time, CPU only, temp files under scratch/ via TMPDIR:

| Run | Result |
|---|---|
| `TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest tools.test_agent_gaps` | **Ran 24, OK** (0.045 s) |

Plus py_compile clean on tools/measure/agent_gaps.py and tools/test_agent_gaps.py, `--help` rc 0, and the live
CLI checks above (synthetic tagged log rc 0 with the proposed recent_s; synthetic turns + client log rc 0 with
the per-family / per-client tables and the pooled proposal; both real fixtures refused rc 2). No code changed,
so no test changed and none was weakened. The in-worktree re-verifications behind FIX-FIRST-1 (the glob, the
`git log --all --diff-filter=A --name-only -- "*.log"` history sweep, the server.py grep and the pickaxe/
lineage checks, the tag spot-checks, the fixture re-counts and live refusals, the turn_record.py re-read, the
PLAN-UPDATE/RCA absence check, the precedent re-reads) are checks, not tests.

## GPU tests left to the manager

**None.** This task remains a CPU-only, read-only log/record tool: no engine build, no card run, no nvidia-smi
load, nothing owed on any card - REPORT §5 stands verbatim. The one deferred run is FIX-FIRST-1's production
measurement: a CPU read of files outside the worktree (the mangonel/mortar logs and turn records), the
manager's, with the exact commands in REPORT-p0-agent-gaps.md §3.

## Commits in this pass

| Commit | Files | What |
|---|---|---|
| (this) | FIX-REPORT.md | the finding -> what changed or why not map for the fourth-cycle review |

No code commit: the review owed none (no new finding at any severity, no nits; the one FIX-FIRST finding is the
manager's deferred production run, structurally impossible in-worktree as re-verified above).

House compliance: named-path commits (no git add -A), no git stash, no sub-agents, no questions asked, relative
paths only (the sanctioned venv python the one absolute path), scratch/ for temp files, no attribution lines,
nothing outside the worktree touched.