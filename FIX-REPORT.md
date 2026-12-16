# FIX-REPORT.md - p0-agent-gaps: the review's findings, mapped to what changed or why not

Input: REVIEW-RESULT.md (verdict FIX-FIRST, sixth cycle on the one unchanged ground) over `git diff
03991d8aa7..ca43c97879`; the only commit since the last review (7796e44ba8) is ca43c97879, a FIX-REPORT.md
rewrite - no code and no test touched, re-confirmed here (the working tree is clean at 79eee1138a and the tool
and the test module are byte-identical to what the review passed). This pass ran unattended inside the
worktree. The review found **no new finding at any severity** and **no nits** (its one carried cosmetic nit
was fixed at 952a30be16 and re-checked by the review itself), so **no code or test was edited in this pass**;
the work was re-verifying the one FIX-FIRST finding's every leg in-worktree and re-running the plan's named
test module (`TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest tools.test_agent_gaps`, Ran 24, OK,
0.042 s, CPU only, one module). No GPU, no engine build, no nvidia-smi; nothing read, listed or written
outside the worktree (the forbidden-path rule is absolute - refused AND run-ending - so the one finding that
needs an out-of-worktree read is documented, not worked around).

## FIX-FIRST-1 - plan item 3's production run and numbers: NOT CHANGED HERE, the deferral stands, the manager disposes it in one step

Why not: the finding's own basis was re-verified leg-by-leg in this pass, every leg holds, and the fix is
structurally impossible from inside the worktree. The review itself scoped the disposition to the manager
("only a manager can resolve it"; "the fix is the manager's in one step"; "nothing further is owed
coder-side for this finding"):

- The plan (PLAN-p0-agent-gaps.md item 3) names /opt/llm/saguaro/saguaro-qwen4-35b-a3b-ud-q4_k_xl.log. This
  task's run rules forbid reading, listing or writing any path outside the worktree (no /opt/llm - such a
  command is refused AND ends the run); the only sanctioned absolute path is the venv interpreter. The plan and
  the rules conflict directly; running the plan's step would end this run with the finding still open.
- No copy of the production log exists in the worktree or its git history - re-verified here, not just trusted:
  a tree-wide `**/*.log` glob lists only serve/testdata/load-*.log (the engine load-test logs) and the
  tools/card_tests testdata console logs; `git log --all --diff-filter=A --name-only -- "*.log"` adds only
  bench/results/*, docs/bench-results/* and those same testdata paths - nothing named
  saguaro-qwen4-35b-a3b-ud-q4_k_xl.log or any production server log. There is nothing to run against in-tree.
- Caveat (a) re-checked too: `grep -c "logctx.begin" serve/server.py` is 0 at HEAD and
  `git log --first-parent -S logctx.begin -- serve/server.py` is empty - the wiring (9ee849e940) never landed
  on this branch's first-parent lineage, so the current build writes no `[req conv slot]` tags and the .log
  itself would refuse rc 2 even with access; the numbers could only come from `<stem>-turns.jsonl`. (The full
  lineage pinning - 9ee849e940's tree counts 1, 0fd9d1a05c off the first-parent path but carrying the call,
  tag spot-checks v1.3.0/v1.3.4/v1.3.9/v1.3.10-beta.2 all 0 - was done in prior passes and stands; the tool
  and server.py are byte-identical since.)
- Caveat (b) re-read: serve/turn_record.py:17 (`RING = 1000`, the GET /metrics/turns ring) and turns_file_path
  (only `"turn_log": true` yields `<the engine log's stem>-turns.jsonl` beside it) - if turn_log is off on a
  host, the options are enable-and-wait 14+ days or the 1000-turn ring; REPORT §3 step 0 settles it.
- No substitute was invented, deliberately: the plan wants p50/p90/p99 over the last 14+ days of production
  traffic. The only real log excerpts in the tree cannot carry it - re-counted and re-run live through the
  tool this pass: serve/fixtures/mangonel-p124q-refusals.txt is 15 lines with 2 untagged done lines and 0 conv
  matches, serve/fixtures/qwen4-batch-reads-20261205.txt is 134 lines with 0 done lines; both refused rc 2
  with accurate turn-records guidance (stderr re-read, the guidance names the missing logctx.begin() wiring and
  the turn-records route). Printing numbers from those, or from synthetics, as "the run's numbers" would be
  false.
- No PLAN-UPDATE or RCA file was created either (verified this pass: none on disk, none tracked - `git ls-files`
  count 0): unilaterally waiving or restating a required plan item is exactly what the binding conformance
  rule forbids, and the review scoped the disposition to the manager.
- House precedent - the same conflict, the same handling (re-read in prior passes, unchanged): e43bc40392
  (REPORT-rc1-soak-paul.md: the same /opt/llm log, the run the manager's) and
  tools/qwen4/test_ckpt_reuse_bench.py:2-6's docstring (the plan names the production log, but the run rules
  keep this run inside the worktree and the log is in neither the worktree nor its git history).
- What the manager does (REPORT-p0-agent-gaps.md §3 carries the exact commands, re-read ready in this pass):
  step 0 settles whether `"turn_log"` is on; commands 1-4 cover the mangonel .log (expected rc 2 refusal), the
  mangonel turn records with the client log (the run that yields numbers), mortar, and the pooled one-window
  run D-027 wants. The tool prints the numbers AND the proposed recent_s (the pooled p90 rounded up to 30 s,
  agent_gaps.py:319-324) when it runs - demonstrated live in prior passes on the scratch/agent-gaps/ synthetics
  (tagged-log mode rc 0 with proposed recent_s 120 s; turns+client-log mode rc 0 with the per-family /
  per-client tables and proposed recent_s 360 s); the tool and its behavior are byte-identical since.

The coder-side deliverables (tool, report, exact commands) were complete and verified before this pass and
again confirmed ready here (tests green); this pass added nothing that could substitute for the run without
violating the run rules, so the finding routes to the manager exactly as the review scoped it.

## The review's carried INFO items - no action owed, nothing changed

The sixth-cycle review lists no new findings and no nits, and four carried INFO items, each explicitly
"no action owed; reasons re-checked, all stand"; all four left as they are:

- INFO-1 (META_KV_RE, agent_gaps.py:88): the review holds "no cheap fix disambiguates a client-controlled key
  vocabulary" (only user-agent is consumed; conv_meta_text truncates values to 64 chars at server.py:3877-3879;
  pathological at worst). Not changed - no cheap fix exists.
- INFO-2 (log-mode arrivals carry the +/- 0.5 s whole-second rounding of the done line's duration; disclosed at
  REPORT:71-73; record mode is exact): the review records it as carried, no action. Not changed - accepted as
  disclosed.
- INFO-3 (log mode untested against a real tagged log): none exists in tree or history (re-verified above via
  the glob/history sweeps - the tagged era was never released); the mode refuses rather than guesses on the
  real untagged excerpts (re-run live, above). Not addressable in-worktree.
- INFO-4 (the base FIX-REPORT.md is overwritten each cycle): the review calls it the house per-task pattern,
  "no action owed". This file's overwrite follows it; the old content stays recoverable in history.

## Tests run in this pass

One module, one at a time, CPU only, temp files under scratch/ via TMPDIR:

| Run | Result |
|---|---|
| `TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest tools.test_agent_gaps` | **Ran 24, OK** (0.042 s) |

Plus the live CLI checks above (both real fixtures refused rc 2 with the turn-records guidance). No code
changed, so no test changed and none was weakened. The in-worktree re-verifications behind FIX-FIRST-1 (the
glob, the `git log --all --diff-filter=A --name-only -- "*.log"` history sweep, the server.py grep and the
first-parent pickaxe, the fixture re-counts and live refusals, the turn_record.py re-read, the PLAN-UPDATE/RCA
absence check) are checks, not tests.

## GPU tests left to the manager

**None.** This task remains a CPU-only, read-only log/record tool: no engine build, no card run, no nvidia-smi
load, nothing owed on any card - REPORT §5 stands verbatim. The one deferred run is FIX-FIRST-1's production
measurement: a CPU read of files outside the worktree (the mangonel/mortar logs and turn records), the
manager's, with the exact commands in REPORT-p0-agent-gaps.md §3.

## Commits in this pass

| Commit | Files | What |
|---|---|---|
| (this) | FIX-REPORT.md | the finding -> what changed or why not map for the sixth-cycle review |

No code commit: the review owed none (no new finding at any severity, no nits; the one FIX-FIRST finding is the
manager's deferred production run, structurally impossible in-worktree as re-verified above).

House compliance: named-path commits (no git add -A), no git stash, no sub-agents, no questions asked, relative
paths only (the sanctioned venv python the one absolute path), scratch/ for temp files, no attribution lines,
nothing outside the worktree touched.