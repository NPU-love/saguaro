# FIX-REPORT.md - p0-agent-gaps: the twenty-second-cycle review's findings mapped to what changed or why not

Input: REVIEW-RESULT.md (FIX-FIRST, twenty-second cycle, review of HEAD f7431debe3, review commit 1df1991f33).
The review's one FIX-FIRST is the carried plan-item-3 production run + numbers (FIX-FIRST-1); it found no new
finding at any severity and every carried INFO-2..7 is explicitly no-action. **This pass changes no code**:
FIX-FIRST-1 is resolved by the manager's PLAN-UPDATE-1 (below), and there are no nits to fix. The one tree change
is this FIX-REPORT.md rewrite (the house per-task pattern, INFO-7). Every leg below was re-verified live
in-worktree this pass, not trusted from the messages.

## FIX-FIRST-1 (carried) - plan item 3's production run + numbers: RESOLVED BY THE MANAGER'S PLAN-UPDATE-1; nothing owed coder-side, nothing changed here

**What resolved it**: `PLAN-UPDATE-1-p0-agent-gaps.md` (manager, 12-16 03:5x PST - today, written after the
review verified "none on disk, none tracked"; untracked per the house `PLAN-*.md` shared exclude, the same way
PLAN-p0-agent-gaps.md and REVIEW-BRIEF.md are). The manager ran item 3 on mangonel's production log
(/opt/llm/saguaro/saguaro-qwen4-35b-a3b-ud-q4_k_xl.log, 65,551 done lines): **the tool refuses correctly** - no
line carries a conversation identity, and no turn-records file exists (`turn_log` is off in production). The
numbers cannot exist yet; the measurement waits for a production build that logs request/conversation ids
(SPEC OBS-5, 1.4) or for `turn_log` on in production (a later manager step). Item 3 for THIS task = the tool +
its exact commands + its refusal on today's logs, all present; a reviewer must not FIX-FIRST on the missing
numbers; D-027's `recent_s` is set later from the real run.

**Why nothing was changed coder-side** (each leg re-verified live this pass):

1. **The deferral the review pinned is now the manager's executed result, not an open gap.** The review's
   binding-rule ground ("a required item missing or deferred by the coder is FIX-FIRST") is discharged by the
   PLAN-UPDATE: the run happened, on the manager's side, and its outcome is the tool's correct rc 2 refusal.
   The review itself scoped the disposition to the manager ("the disposition is the manager's in one step";
   "Nothing further is owed coder-side").
2. **The refusal behavior the PLAN-UPDATE relies on is re-verified live here**: both real in-tree fixtures run
   through the tool refuse rc 2 with the exact guidance (scratch/fx24-mangonel.err: "2 done line(s), none
   carrying a conversation identity ... the build in this tree writes none, serve/logctx.py's tags() waits on a
   logctx.begin() serve/server.py does not call"; scratch/fx24-qwen4.err: "0 done line(s)"), naming the
   `<stem>-turns.jsonl` / `"turn_log": true` path. Caveat (a) re-pinned: `grep -c logctx.begin serve/server.py`
   is 0 at HEAD (rc 1), so today's production build writes no `[req conv slot]` tags - the refusal on the
   mangonel .log is the tool behaving as designed, not a defect.
3. **No substitute invented, and none needed**: the PLAN-UPDATE settles item 3's disposition, so no fixture or
   synthetic numbers were presented as the run's, and no waiver was invented beyond the manager's own
   PLAN-UPDATE (which is the sanctioned form).
4. **Scope unchanged**: `git diff --name-only 03991d8aa7..HEAD` is the same six files (tools/measure/agent_gaps.py,
   tools/measure/__init__.py, tools/test_agent_gaps.py, REPORT-p0-agent-gaps.md, and the two per-task working
   files); serve/, engines/ and serve/qfn_engine.py untouched - the generated-file rule was never engaged, and
   the PLAN-UPDATE names no server change (re-wiring `logctx.begin()` stays REPORT open question 1's, the
   manager's/Ken's call, beyond this plan).

**Remaining manager steps (recorded, not owed here)**: a production build that logs the request/conversation
identity (SPEC OBS-5) or `"turn_log": true` in production; then REPORT section 3's commands 2/4 yield the
numbers and the proposed `recent_s` (pooled p90 rounded up to 30 s).

## New findings this cycle: none

The review found no correctness bug and no new finding; nothing to fix.

## INFO-2..7 (carried) - no action owed; the review re-checked and confirmed no-action this cycle

- **INFO-2** (`META_KV_RE` can split a value at a later `key=` inside it): the review's own conclusion - "no
  cheap fix disambiguates a client-controlled key vocabulary" - only `user-agent` is consumed
  (agent_gaps.py:197), values are truncated to 64 chars by the writer, pathological at worst. Not changed.
- **INFO-3** (log-mode arrivals carry +/- 0.5 s and are engine-take, late by a queue wait): a property of the
  done line's whole-second `{el:.0f} s`; disclosed (agent_gaps.py:17-20, :79-80; REPORT:71-77) and the cites
  re-verified by the review live (server.py:8618, :8069, :8048-8049, :5651). The numbers-bearing path (record
  mode) is exact. Not changed.
- **INFO-4** (log mode untested against a real tagged log): none exists in tree or history; the mode refuses
  rather than guesses (agent_gaps.py:402-408; both fixtures refused rc 2 live again this pass, above). Not changed.
- **INFO-5** (`kind_from_ua` deviations from `logctx.client_kind`: +hermes, Mozilla -> one web-ui kind, uniform
  `[:24]`): all disclosed, the opencode / Hermes / web-UI split is the plan's ask (PLAN:4), the truncation is a
  no-op on the real tokens. Not changed.
- **INFO-6** (the log's conv tag is a prompt-history hash, not the conversation id): sound - the tool refuses
  to join it with the client-log ids and pairs `--client-log` positionally with the .jsonl inputs only
  (agent_gaps.py:444-447, validated :500-502). Not changed.
- **INFO-7** (FIX-REPORT.md / REVIEW-RESULT.md overwritten each cycle): the house per-task pattern; followed -
  this file overwrites the previous cycle's per-task FIX-REPORT, old content recoverable in git.

## Verification run this pass (in-worktree, CPU only)

- `TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest tools.test_agent_gaps` - **Ran 24, OK (0.044 s)**,
  the plan's one named module, one at a time, CPU only; no test changed or weakened.
- Both real fixtures re-run through the tool: refused rc 2 with the guidance above (scratch/fx24-*).
- `py_compile` clean on all three tool files; `git diff --check` clean over the range; diff scope the same six
  files, serve/ and engines/ untouched.

## Plan conformance after this pass

1. **The tool** (PLAN:3): DONE (8c131eba69 + fix passes; 2128e677f7's deletion no-behaviour-change). The
   disclosed adjustment stands and the PLAN-UPDATE confirms it against production: the plan's "read the server
   to find the identifier logged" lands on no identity on this build's done lines (no `logctx.begin()` in
   serve/server.py, re-pinned rc 1 this pass), so the tool pairs by the identity the server does log - the turn
   records' `conversation` - and refuses rc 2 rather than guess.
2. **The report shape** (PLAN:4): DONE (8c131eba69 + 59feef6f1c), unchanged - p50/p90/p99 and n per model
   family and per client kind, `--days` default 14 per input, pooling, `--json` raw gaps, `propose_recent_s`
   rounding the pooled p90 up to 30 s.
3. **The mangonel run + numbers + the manager's mortar command** (PLAN:5): the report and the exact commands
   DONE (e3e8b733b4, REPORT section 3); the run DONE BY THE MANAGER per PLAN-UPDATE-1 - the tool refuses
   correctly on today's production logs (no identity, `turn_log` off), the numbers wait for a tagged build or
   `turn_log` on, and the PLAN-UPDATE directs that this no longer blocks the task.
4. **CPU tests with a synthetic log** (PLAN:6): DONE (24 tests), re-run this pass: Ran 24, OK.

## GPU tests left to the manager

**None.** REPORT section 5 stands: this task is a CPU-only, read-only log/records tool - no engine build, no
card run, no nvidia-smi load, nothing owed on any card. The production measurement FIX-FIRST-1 deferred is now
the manager's executed result (PLAN-UPDATE-1); no GPU work exists or is owed.

## This pass's rules

One commit, named path: this FIX-REPORT.md rewrite; no code changed, nothing else staged, no git add -A, no
git stash. No GPU, no engine, no nvidia-smi, no CUDA/HIP binaries. No sub-agents; no questions asked. Relative
paths only (the sanctioned venv python the one absolute path); scratch/ for temp files (scratch/fx24-*); nothing
read, listed or written outside the worktree; no cd/cd ..; no attribution lines.