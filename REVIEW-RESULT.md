# REVIEW-RESULT.md - p0-agent-gaps (fourth-cycle review)

**Verdict: FIX-FIRST** - on the one unchanged ground (fourth cycle): plan item 3's production run and numbers
are still deferred by the coder, and the binding rule - a required item missing or "deferred" by the coder is
FIX-FIRST, whatever the reason given - admits no other verdict. No new finding at any severity since the last
review; the deferral is structurally real and routes to the manager in one step (FIX-FIRST-1 below).

Reviewed: `git diff 03991d8aa7260178d0bd328d8dad13b285ba5427..HEAD` (HEAD c505f24844; 6 files, +1212/-41:
tools/measure/agent_gaps.py + tools/measure/__init__.py + tools/test_agent_gaps.py new, REPORT-p0-agent-gaps.md,
and the per-task FIX-REPORT.md / REVIEW-RESULT.md working files per the house pattern) against
PLAN-p0-agent-gaps.md and REPORT-p0-agent-gaps.md. Since the last review (521f561445) there is exactly one
commit, c505f24844: a FIX-REPORT.md rewrite, no code and no test touched - re-verified here.

## FIX-FIRST-1 (carried, fourth cycle): plan item 3's production run + numbers - deferred by the coder

REPORT-p0-agent-gaps.md:3-7 and :87-131 state it plainly: the mangonel run "is the manager's", the report
carries no numbers, and section 3 carries the exact commands (step 0 settles `turn_log`; commands 1-4: the
mangonel .log, the mangonel records + client log, mortar, the pooled one-window run D-027 wants). Every leg of
the deferral was re-verified in-worktree this pass, not just trusted:

- The plan (PLAN-p0-agent-gaps.md:5) names /opt/llm/saguaro/saguaro-qwen4-35b-a3b-ud-q4_k_xl.log; this task's
  run rules forbid any path outside the worktree (refused AND run-ending; the sanctioned venv python is the one
  absolute path). A direct plan-vs-rules conflict only the manager can resolve.
- No copy of that log exists in the worktree or its git history: no *.log at the tree root, and
  `git log --all --diff-filter=A --name-only -- *.log` adds only bench/results, docs/bench-results and
  testdata console logs - nothing production.
- Caveat (a) holds - even with access the .log would refuse rc 2: `grep -c logctx.begin serve/server.py` is 0
  at HEAD, `git log --first-parent -S logctx.begin -- serve/server.py` is empty (the wiring, 9ee849e940, never
  landed on this branch's first-parent lineage; 0fd9d1a05c's own tree still carries it - its server.py counts
  1), and every v1.3.0..v1.3.10-beta.2 tag's server.py counts 0. Both real fixtures re-run live through the
  tool this pass: serve/fixtures/mangonel-p124q-refusals.txt (15 lines, 2 untagged done lines) and
  serve/fixtures/qwen4-batch-reads-20261205.txt (134 lines, 0 done lines) - both refused rc 2 with the
  turn-records guidance (stderr re-read; the messages are accurate).
- Caveat (b): the numbers can only come from `<stem>-turns.jsonl`, which needs `"turn_log": true`
  (serve/turn_record.py's turns_file_path, :121), else enable-and-wait or the 1000-turn GET /metrics/turns
  ring (RING = 1000, serve/turn_record.py:17) - both spelled out in REPORT §3 and FIX-REPORT.md.
- No substitute was invented and no PLAN-UPDATE/RCA was created (verified: none on disk, none tracked) -
  correct per the binding rule. House precedent is real and says the same thing: e43bc40392 (REPORT-rc1-soak-
  paul.md, the same /opt/llm log, same handling) and tools/qwen4/test_ckpt_reuse_bench.py:2-6 (re-read).

Disposition (manager's, one step): run REPORT §3's exact commands on mangonel and mortar, or explicitly accept
the e43bc40392 precedent. The tool prints the numbers and the proposed recent_s when it runs; nothing further
is owed coder-side for this finding.

## Findings by severity

- **FIX-FIRST**: FIX-FIRST-1 above (the one).
- **Major / minor**: none.
- **Nits**: none (the prior cycles' cosmetic nit - the docstring reflow - was fixed at 952a30be16 and
  re-checked: agent_gaps.py:21-24 are now uniformly indented, whitespace-only).
- **INFO, carried, no action owed** (each re-checked this pass, reasons hold):
  - META_KV_RE (agent_gaps.py:88) splits a value at any later `key=` - pathological at worst; only
    user-agent is consumed and the writer truncates values to 64 chars (serve/server.py's conv_meta_text,
    :3877). No cheap fix disambiguates a client-controlled key vocabulary.
  - Log-mode arrival carries the done line's +/- 0.5 s whole-second rounding (agent_gaps.py:252, disclosed at
    REPORT:71-73); record mode is exact. Accepted.
  - Log mode is untested against a real tagged log - none exists in tree or history (the tagged era was never
    released); disclosed at REPORT:190-193, and the mode refuses rather than guesses on the real untagged
    excerpts (re-run live, above).
  - FIX-REPORT.md's per-cycle overwrite is the house pattern (old content recoverable in git history).

## Plan conformance (binding)

No PLAN-UPDATE or RCA exists (verified: none on disk, none tracked), so the binding items are the plan's four
(PLAN-p0-agent-gaps.md:3-6):

| # | Item | Status |
|---|---|---|
| 1 | tools/measure/agent_gaps.py: pair each reply end with the same conversation's next request, computing the gap | **DONE** (8c131eba69), with the disclosed, evidence-backed adjustment: reading serve/server.py + serve/logctx.py as the plan directs finds the current build logs no conversation identity on the done lines (no logctx.begin call, no release tag carries it, both fixtures untagged - all re-verified above), so the tool pairs by the identity the server does log (the turn records' `conversation`, the same id server.py:6022's conv line prints) and refuses rc 2 rather than guess with reused slot numbers. The pairing code itself is correct: log mode arrival = next done's stamp minus its own duration (server.py:8625's `el` is arrival-to-end); record mode gap = next record's `time` minus this record's `end` (turn_record.py schema 1 fields verified against FIELDS at :20-24); bench turns out, negative gaps counted and skipped, both pinned by tests |
| 2 | p50/p90/p99 and n per model family and per client kind, over the last 14+ days | **DONE** (8c131eba69 + 59feef6f1c): --days default 14 per input, per-family and per-client tables, multi-input pooling into one window (D-027's ask), --json raw gaps for cross-host pooling; percentile is tools/soak_report.py:289-299's rule verbatim (re-read identical; pinned equal by test_agent_gaps.py:154-157); propose_recent_s rounds the pooled p90 up to 30 s (89->90, 90->90, 90.1->120 pinned, test_agent_gaps.py:159-164) |
| 3 | Run it read-only on mangonel's log, write REPORT with the numbers, give the manager's exact mortar command; the rounded p90 is the proposed recent_s | Report + exact commands **DONE** (e3e8b733b4, REPORT §3, re-read ready); the run + numbers **MISSING - deferred by the coder** -> FIX-FIRST-1 above |
| 4 | CPU tests with a synthetic log | **DONE** (bc66820c23, 59feef6f1c): 24 tests over synthetic tagged/untagged logs, turn records and client logs built in the test; re-run in this review: `TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest tools.test_agent_gaps` - Ran 24, OK (0.044 s), CPU only, one module. No test changed from "answered" to "refused/fails" and no assertion weakened: the test file is entirely new in the diff (372+/0-), every test new |

## Other checks (all clean)

- **Generated file**: serve/qfn_engine.py untouched; the diff's 6 files are none of serve/, engines/ - the
  generated-file rule was never engaged. `git diff --stat` over serve/ + engines/ across the range: empty.
- **Feature OFF unchanged**: nothing outside tools/measure imports agent_gaps (grep over the tree clean); the
  diff adds files, edits no existing code path - byte-identical behaviour with the feature absent by
  construction.
- **Correctness spot-checks**: the done-line regex (agent_gaps.py:79-80) is byte-identical to
  tools/soak_report.py:67-68's DONE_RE and reads server.py:8625-8626's print incl. the expert-cache suffix and
  cancel=True/False; the conv tag is a prompt-history key (logctx.py's conv_key, :149), and the tool correctly
  refuses to join it with the records' conversation ids (the positional --client-log pairing,
  agent_gaps.py:446-449 + :502-504's count check, is sound); kind_from_ua's truncation to 24
  (agent_gaps.py:133) matches logctx.client_kind's (:196-208); the new-conversation line shape matches
  server.py:6022; the window is per input back from its newest gap end, pooling after windowing; rc 2 only
  when nothing was measured (a refused input beside a good one goes on with rc 0, pinned by
  test_agent_gaps.py:326-338).
- **Locks / threads / stdout**: single-threaded read-only CLI - no locks (so no nested-acquire surface), no
  threads, no engine, no server; stdout report / stderr refusals are sequential, no interleaving surface.
- **Paths / secrets**: the tool opens only argv-given paths and never writes; the only absolute paths in the
  diff are the plan's own production-log path (docstrings) and the manager commands; the sanctioned venv python
  is the only interpreter path. Secret scan over the two new modules: clean (the only hits are the word
  "tokens" in log-shape docs).
- **Hygiene**: `git diff --check` clean; py_compile clean on both files; `--help` rc 0 (re-run live); commits
  are named-path with no Co-Authored-By / Claude-Session / Assisted-by lines (grep over the range: 0);
  PLAN-p0-agent-gaps.md stays untracked past the shared info/exclude (house pattern), REPORT / REVIEW-RESULT
  tracked past it; scratch/ stays out.
- **Review lint**: tools/review_lint.py and plans/arch-next/SPEC-saguaro.md are not on this branch (verified
  absent), so the lint could not be run here; this review is written to satisfy its shape anyway - verdict line
  first, findings by severity, the plan-conformance table with every item marked, and the line below.

Rules checked: none touched.

GPU owed to the manager: **NONE** - REPORT §5 stands (CPU-only, read-only log/record tool; no engine build, no
card run, no nvidia-smi). The one deferred run is FIX-FIRST-1's production measurement: a CPU read outside the
worktree, the manager's, exact commands in REPORT §3.

REVIEW-RESULT.md is the only file written and committed; no code edited, nothing else staged. No GPU, no
engine, no nvidia-smi; no sub-agents; no questions asked; relative paths only (the sanctioned venv python the
one absolute path); scratch/ for temp files; no git stash, no git add -A; no attribution lines.