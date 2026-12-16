# REVIEW-RESULT.md - p0-agent-gaps (review of HEAD c5cfd1e55a, twentieth cycle)

**Verdict: FIX-FIRST** - on the one ground unchanged across twenty cycles: plan item 3's production run and
numbers are still deferred by the coder (REPORT-p0-agent-gaps.md:3-7, :91-99 - "Not run here, and why", "the run
is the manager's", no numbers; §3 :101-130 carries the exact commands and the tool prints the numbers plus the
proposed `recent_s` when it runs; the latest fix pass c5cfd1e55a explicitly keeps the deferral), and the binding
rule (REVIEW-BRIEF.md:11) - a required item missing or "deferred" by the coder is FIX-FIRST, whatever the reason
given - admits no other verdict. The deferral is structurally real (a plan-vs-run-rules conflict only the manager
can resolve) and routes to the manager in one step (FIX-FIRST-1 below). **No new finding at any severity this
pass; no correctness bug; the code and tests are clean.** The carried non-blocking INFO items are listed for the
record, each re-checked live this pass.

What this pass reviewed: `git diff 03991d8aa7..HEAD` (47 commits, 6 files: tools/measure/agent_gaps.py +
tools/measure/__init__.py new, tools/test_agent_gaps.py new, REPORT-p0-agent-gaps.md new, and the per-task
FIX-REPORT/REVIEW-RESULT working files per the house pattern), against PLAN/REPORT-p0-agent-gaps.md. Since the
third-cycle review (521f561445) the only code change is 0e41a2d3bd - the INFO-5 prose fix (the docstring and
REPORT §2 now say the done line's T is engine-take-to-end, not arrival-to-end); verified accurate against
serve/server.py:8048-8049 (`started=time.time()` at engine-take), :8069 (`my_started = self.status["started"]`),
:8618 (`el = now - my_started`), :5651/:5667 (the record's `time` = `stat.queued_at`, the true arrival) - the
tool's log-mode arithmetic is untouched and record mode is exact. Every other commit in the range since is a
FIX-REPORT/REVIEW-RESULT rewrite. Every leg below was re-verified live in-worktree this pass, not trusted from
the messages.

## Findings

### FIX-FIRST-1 (blocking; the manager's, one step): plan item 3's production run + numbers deferred

PLAN-p0-agent-gaps.md:5 requires: "Run it read-only on mangonel's log (this host, the path above) and write
REPORT-p0-agent-gaps.md with the numbers; also give the exact command for the manager to run on mortar's log."
The report carries the commands (REPORT §3, re-read ready) but not the run or the numbers, and the deferral is
kept every fix pass. Per REVIEW-BRIEF.md:11 this is FIX-FIRST whatever the reason. The reason is a genuine
plan-vs-rules conflict, and each leg re-verified this pass:

- The plan's log is /opt/llm/saguaro/saguaro-qwen4-35b-a3b-ud-q4_k_xl.log (PLAN:3) - outside the worktree.
  Both the coder's and this review's run rules forbid reading outside it (refused AND run-ending; the sanctioned
  venv python is the one absolute path, for running Python only). Only the manager can resolve it.
- No copy exists in the worktree or git history: `find` inside the tree adds only serve/testdata/load-*.log,
  the tools/card_tests console logs and this task's gitignored scratch/ synthetics; `git log --all
  --diff-filter=A --name-only -- '*.log' '*turns*.jsonl*'` adds only bench/results and docs/bench-results
  artifacts. The only real excerpts are the two fixtures.
- Caveat (a), re-pinned: even with access the .log would refuse rc 2 - serve/server.py carries no
  `logctx.begin()` at HEAD (the only logctx refs are the import :86, `key_print` :10743, `stamp` :12141), so
  this build writes no `[req conv slot]` tags; both real fixtures are untagged (mangonel-p124q-refusals.txt:
  15 lines, 2 done lines, 0 `[req ` matches; qwen4-batch-reads-20261205.txt: 134 lines, 0 done lines) and both
  were re-run live through the tool this pass and refused rc 2 with accurate turn-records guidance, never a
  guessed pairing.
- Caveat (b), re-read: the numbers can only come from `<stem>-turns.jsonl`, which needs `"turn_log": true`
  (turn_record.py:121-133 `turns_file_path`; docs/SETTINGS.md:2645 default false; RING=1000 at :17), else
  enable-and-wait 14+ days or poll the 1000-turn `GET /metrics/turns` ring. REPORT §3 step 0 settles it;
  commands 1-4 (mangonel .log, mangonel records + client log, mortar, the pooled one-window run D-027 wants)
  are exact and match the tool's CLI.
- No waiver invented: no PLAN-UPDATE/RCA exists on disk or tracked (re-verified: `git ls-files` count 0, none
  on disk), so the binding items are the plan's four - correct per the binding rule. House precedent re-read:
  e43bc40392 (REPORT-rc1-soak-paul.md) and tools/qwen4/test_ckpt_reuse_bench.py:1-8 record the identical
  conflict and routing.

Disposition (manager, one step): run REPORT §3's commands on mangonel and mortar, or accept the e43bc40392
precedent explicitly. Nothing further is owed coder-side; no substitute (fixture or synthetic numbers as the
run's) would be true.

### INFO (non-blocking, carried; each re-checked this pass, no action owed)

1. META_KV_RE (agent_gaps.py:90) splits a value at any later `key=` - pathological at worst: only
   `user-agent` is consumed (:199) and the writer truncates values to 64 chars (server.py's conv_meta_text,
   re-read). No cheap fix disambiguates a client-controlled key vocabulary.
2. Log-mode arrival carries +/- 0.5 s (the done line's duration is whole seconds, agent_gaps.py:79-80) and is
   engine-take, late by a queue wait (agent_gaps.py:17-20, REPORT:71-77) - disclosed; record mode is exact at
   3 dp (turn_record.py:57-59, re-read).
3. Log mode is untested against a real tagged log - none exists in tree or history (the tagged era was never
   released); the mode refuses rather than guesses (agent_gaps.py:404-410, live-verified on both fixtures).
4. kind_from_ua (agent_gaps.py:120-135) deviates from logctx.client_kind (logctx.py:196-208, re-read):
   +hermes, Mozilla -> one web-ui kind (the log carries no Referer, so the page's route is not told), uniform
   `[:24]` matching logctx.py:207 - all disclosed, and the split the plan asks for (opencode / Hermes / web UI).
5. The log's conv tag is a prompt-history hash (logctx.conv_key, logctx.py:149-159, sha1[:6]), not the
   conversation id - the tool correctly refuses to join it with the client-log ids and pairs `--client-log`
   positionally with the .jsonl inputs only (agent_gaps.py:448-451, validated :504-506). Sound.
6. FIX-REPORT.md / REVIEW-RESULT.md are overwritten each cycle - the house per-task pattern (prior content
   recoverable in history).

## Plan conformance (binding)

No PLAN-UPDATE/RCA exists (verified), so the binding items are the plan's four:

| # | Item (PLAN-p0-agent-gaps.md) | Status |
|---|---|---|
| 1 | tools/measure/agent_gaps.py: pair each reply end with the same conversation's next request, compute the gap | DONE (8c131eba69; prose accuracy 0e41a2d3bd). The disclosed adjustment stands and is evidence-backed: the plan's own "read serve/qfn_engine.py and server.py to find the identifier logged" lands on no identity on this build's done lines (no `logctx.begin()` in serve/server.py - verified; both fixtures untagged), so the tool pairs by the identity the server does log - the turn records' `conversation` (server.py:5667-5669, the same id the `conv N:` line prints at :6022, ints from :4176/:6017) - and refuses rc 2 rather than guess with reused slots. Pairing code hand-traced this pass: record gap = next record's `time` minus this `end` (agent_gaps.py:282), log arrival = next done's stamp minus its own duration (:254), bench turns out (:216), conversation-less counted and skipped (:273-275), negatives counted and skipped (:256-258/:283-285), `--finish` narrows both modes (:244/:270), window anchored on the newest gap's end (:428-429) - all pinned by the tests. |
| 2 | Report p50/p90/p99 and n per model family and per client kind, over the last 14+ days | DONE (8c131eba69 + 59feef6f1c pooling). Percentile byte-identical to soak_report.py:289-299 (re-read side by side; pinned equal by test:154-157); done-line regex byte-identical to soak_report.py:67-68 and matching server.py:8625-8626's print incl. the expert-cache suffix and cancel=True/False (agent_gaps.py:81-82 vs server.py:8625-8626); kinds from the records' route + the log's User-Agents where it shows them; `--days` default 14 per input; `--json` raw gaps for cross-host pooling; `propose_recent_s` rounds the pooled p90 UP to 30 s (:321-326; 89->90 / 90->90 / 90.1->120 pinned test:159-164). |
| 3 | Run it on mangonel's log, write REPORT with the numbers; exact command for the manager's mortar run | Report + exact commands DONE (e3e8b733b4, REPORT §3 re-read ready); **its run + numbers MISSING/deferred** - FIX-FIRST-1 above. |
| 4 | CPU tests with a synthetic log | DONE (bc66820c23: 22 tests; 59feef6f1c: 24; the added pin 29b9acfa6c). Re-run in this review: `TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest tools.test_agent_gaps` - Ran 24, OK (0.043 s), CPU only, one module, one at a time. No test changed from answered to refused, no weakened assertion (REVIEW-BRIEF.md:12): the module is entirely new in the diff (372+/0-) and untouched since its first review beyond the one added pin. |

## Other checks (all clean)

- serve/, engines/ and serve/qfn_engine.py untouched across the range (the diff's 6 files are all tools/ or
  working files) - the generated-file rule never engaged; nothing outside tools/ references agent_gaps (grep
  this pass), so feature-OFF behaviour is byte-identical by construction and the diff is purely additive.
- Single-threaded read-only CLI: no locks, no threads, no engine, no server; the tool's only `open()` calls are
  the two argv-path reads (agent_gaps.py:175/:207), never writes; stdout report / stderr refusals, sequential -
  no interleaving surface.
- `git diff --check` clean over the range; `py_compile` clean on all three tool files; `--help` rc 0; both real
  fixtures re-run live and refused rc 2 with accurate guidance (stderr re-read).
- No secrets: pattern scan over the new files and the REPORT clean; the only absolute paths in the added code
  are a docstring example (agent_gaps.py:13) and a fabricated test config string (test_agent_gaps.py:82),
  neither opened; REPORT §3's /opt/llm paths are the manager's commands, not reads.
- 47 commits, named-path, 0 attribution lines (grep over the range's messages: 0); PLAN/REVIEW-BRIEF stay
  untracked past the shared exclude, REPORT/FIX-REPORT/REVIEW-RESULT tracked past it (the house way); scratch/
  gitignored.
- Review lint: tools/review_lint.py and plans/arch-next/SPEC-saguaro.md are not on this branch (verified absent
  - `plans/` does not exist at HEAD), so the lint could not be run here; this review is written to satisfy its
  shape - verdict line first, findings by severity with file:line, the plan-conformance table with every item
  marked, the Rules checked line.

Rules checked: none touched.

GPU owed to the manager: NONE - REPORT §5 stands; this is a CPU-only read-only log/record tool (no engine
build, no card run, no nvidia-smi). The one deferred run is FIX-FIRST-1's production measurement - a CPU read
outside the worktree, the manager's, exact commands in REPORT §3.

REVIEW-RESULT.md the only file written and committed; no code edited, nothing else staged; no GPU, no engine,
no nvidia-smi; no sub-agents; no questions asked; relative paths only (the sanctioned venv python the one
absolute path); scratch/ for temp files; no cd .., no git stash, no git add -A; no attribution lines.