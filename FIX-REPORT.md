# FIX-REPORT.md - p0-agent-gaps: the nineteenth-cycle review's findings mapped to what changed or why not

Input: REVIEW-RESULT.md (FIX-FIRST, nineteenth cycle, review of HEAD e352d766c2, review commit 9786f2e66d).
The review found **no new finding at any severity** ("No new finding at any severity this pass; no
correctness bug; the code and tests are clean"), **no nit**, and every carried INFO-1/2/3/4/5/6 explicitly
no-action with reasons re-checked and standing. This pass's one tree change is this rewrite of FIX-REPORT.md
(the house per-task pattern, INFO-6): nothing in tools/, serve/, engines/ or REPORT-p0-agent-gaps.md changed
(`git status` clean; `git diff --stat 9786f2e66d..HEAD -- tools/ serve/ engines/ REPORT-p0-agent-gaps.md`
empty - the tool and test module are byte-identical to the review's re-verified state).

## FIX-FIRST-1 (carried) - plan item 3's production run + numbers: NOT CHANGED HERE; the deferral stands

**Why not changed**: the run is structurally impossible inside this task's run rules, and the review itself
scopes the disposition to the manager ("Nothing further is owed coder-side"; "the disposition is the manager's
in one step"). Every leg re-verified live in-worktree this pass, not trusted from the messages:

1. **The plan's log is outside the worktree**: PLAN-p0-agent-gaps.md:3 names
   `/opt/llm/saguaro/saguaro-qwen4-35b-a3b-ud-q4_k_xl.log`; the run rules forbid reading, listing or writing
   any path outside the worktree (refused AND run-ending; the sanctioned venv python is the one absolute
   path, for running Python only). A plan-vs-rules conflict only the manager can resolve.
2. **No copy in the worktree or git history** (re-verified this pass): `git log --all --diff-filter=A --
   '*turns*.jsonl*'` is empty over all history; `git log --all --diff-filter=A -- '*.log'` adds only
   bench/results, docs/bench-results, ref/card-*, serve/testdata/load-*.log and card_tests console artifacts
   - no production log; the on-disk find inside the worktree matches (same artifacts plus this task's
   gitignored scratch/ synthetics). The only real excerpts in the tree are the two fixtures
   (serve/fixtures/mangonel-p124q-refusals.txt, serve/fixtures/qwen4-batch-reads-20261205.txt).
3. **Caveat (a) re-pinned live at HEAD**: `grep -c logctx.begin serve/server.py` is 0 and
   `git log --first-parent -S logctx.begin -- serve/server.py` is empty (the only logctx refs: the import
   :86, `key_print` :10743, `stamp` :12141), so this build writes no `[req ... conv ...]` tags - even with
   access the .log refuses. Both real fixtures were re-run live through the tool this pass and refused rc 2
   with accurate turn-records guidance (mangonel-p124q-refusals.txt: "2 done line(s), none carrying a
   conversation identity"; qwen4-batch-reads-20261205.txt: "0 done line(s)"; stderr in both naming the
   missing `logctx.begin()` wiring and pointing at `<stem>-turns.jsonl`); the tool never guesses a pairing.
4. **Caveat (b) re-read**: the numbers can only come from `<stem>-turns.jsonl`, which needs `"turn_log": true`
   (serve/turn_record.py's `turns_file_path` - unset/false returns None; RING = 1000 at :17), else
   enable-and-wait 14+ days or the 1000-turn `GET /metrics/turns` ring - REPORT section 3 step 0 settles
   which.

**No substitute invented**: fixture or synthetic numbers presented as the run's would be false. **No waiver
invented**: no PLAN-UPDATE/RCA created or exists (re-verified this pass: `git ls-files` grep count 0, none on
disk either) - correct per the binding rule, which forbids the coder waiving a required item. **House
precedent**: e43bc40392 (REPORT-rc1-soak-paul.md) records the identical conflict and routing.

**The manager's one step**: run REPORT-p0-agent-gaps.md section 3's exact commands on mangonel and mortar
(step 0 settles whether `turn_log` is on; commands 1-4: the mangonel .log, the mangonel turn records +
client log, mortar, and the pooled one-window run D-027 wants), or accept the e43bc40392 precedent
explicitly. The tool prints the numbers AND the proposed `recent_s` (the pooled p90 rounded up to 30 s) when
it runs.

## New findings this pass - none; nits - none

None to fix. The review found no new finding at any severity and no nit; the tool
(tools/measure/agent_gaps.py + tools/measure/__init__.py) and the test module (tools/test_agent_gaps.py) are
byte-identical to the review's re-verified state.

## Carried INFO items - no action owed; reasons standing (re-checked, not re-litigated)

- **INFO-1** (`META_KV_RE` can split a value at a later `key=` inside it): benign - only `user-agent` is
  consumed (agent_gaps.py:199) and the writer truncates every value to 64 chars (`str(v)[:64]`,
  serve/server.py:3877-3879); the key set matches `CLIENT_META_HEADERS` (:3845-3848).
- **INFO-2** (log-mode arrivals carry +/- 0.5 s per gap and measure engine-take-to-end, not arrival-to-end):
  a property of the done line's `{el:.0f} s` (serve/server.py:8625); disclosed (agent_gaps.py:17-21,
  REPORT:71-77). The numbers-bearing path (record mode) carries no rounding (`time`/`end` are unix seconds
  rounded 3 dp, serve/turn_record.py:57-59) and `time` is the true arrival (`stat.queued_at`,
  serve/server.py:5651).
- **INFO-3** (log mode untested against a real tagged log): none exists in tree or history (the tagged era
  was never released); the mode refuses rather than guesses (agent_gaps.py:404-410; both fixtures refused
  rc 2 live this pass, above).
- **INFO-4** (`kind_from_ua`'s deviations from `logctx.client_kind`): the `+hermes` and Mozilla->`web-ui`
  deviations are the plan's ask (client_kind knows no Hermes; the log carries no Referer, so the
  strata-web/llama-swap-ui/browser split is not told); the fallback truncation matches logctx.py:207's
  `[:24]` exactly (agent_gaps.py:135, fixed at 29b9acfa6c, pinned by test_agent_gaps.py:141).
- **INFO-5** (the log's conv tag is a prompt-history key, not a conversation id): hence `--client-log` pairs
  positionally with .jsonl inputs only (agent_gaps.py:446-451, :504-506) - sound and disclosed
  (agent_gaps.py:40-43).
- **INFO-6** (the FIX-REPORT.md overwrite each cycle): followed - this file overwrites the previous cycle's
  per-task FIX-REPORT per the house pattern; old content recoverable in git.

## Plan conformance after this pass

1. **The tool** (PLAN:3): DONE (8c131eba69), unchanged - the disclosed adjustment stands (the plan's "read
   the server to find the logged identity" lands on no conversation identity on this build's done lines; the
   tool pairs by the turn records' `conversation` and refuses rc 2 on an untagged log rather than guessing
   with reused slot numbers; re-wiring `logctx.begin()` is a server change beyond this plan, REPORT section 6
   item 1).
2. **The report shape** (PLAN:4): DONE (8c131eba69 + 59feef6f1c), unchanged - p50/p90/p99 and n per model
   family and per client kind, `--days` default 14 per input, pooling for D-027's one window, `--json` raw
   gaps; the percentile is soak_report.py's rule pinned byte-identical (test:154-157); `propose_recent_s`
   rounds the pooled p90 up to 30 s (pinned test:159-164).
3. **The mangonel run + numbers + the manager's mortar command** (PLAN:5): the report and the exact commands
   DONE (e3e8b733b4, REPORT section 3, re-read ready); the run and the numbers remain deferred to the manager
   - FIX-FIRST-1 above, unchanged, every leg re-verified this pass.
4. **CPU tests with a synthetic log** (PLAN:6): DONE (bc66820c23 + 59feef6f1c; 24 tests), re-run this pass at
   the current HEAD with no code changed: `TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest
   tools.test_agent_gaps` - Ran 24, OK (0.042 s), CPU only, one module, one at a time. No test changed or
   weakened.

## GPU tests left to the manager

**None.** REPORT section 5 stands: this task is a CPU-only, read-only log/records tool - no engine build, no
card run, no nvidia-smi load, nothing owed on any card. The one deferred run is FIX-FIRST-1's production
measurement - a CPU read of a file outside the worktree, the manager's, exact commands in REPORT section 3.

## This pass's rules

FIX-REPORT.md the only file written and committed; no code edited, nothing else staged. No GPU, no engine, no
nvidia-smi, no CUDA/HIP binaries. No sub-agents; no questions asked. Relative paths only (the sanctioned venv
python the one absolute path); scratch/ for temp files (scratch/fix19/); nothing read, listed or written
outside the worktree; no cd/cd .., no git stash, no git add -A; named-path commit; no Co-Authored-By /
Claude-Session / Assisted-by lines.