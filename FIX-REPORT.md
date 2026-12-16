# FIX-REPORT.md - p0-agent-gaps: the twentieth-cycle review's findings mapped to what changed or why not

Input: REVIEW-RESULT.md (FIX-FIRST, twentieth cycle, review of HEAD c5cfd1e55a, review commit 08c8cb1893).
The review found **no new finding at any severity** ("No new finding at any severity this pass; no correctness
bug; the code and tests are clean"), **no nit**, and every carried INFO-1/2/3/4/5/6 explicitly no-action with
reasons re-checked and standing. This pass's one tree change is this rewrite of FIX-REPORT.md (the house
per-task pattern, INFO-6); tools/, serve/, engines/ and REPORT-p0-agent-gaps.md are byte-identical to the
review's re-verified state (`git diff --stat c5cfd1e55a..08c8cb1893` is REVIEW-RESULT.md only; `git status`
clean at the pass start). Every leg below was re-verified live in-worktree this pass, not trusted from the
messages.

## FIX-FIRST-1 (carried) - plan item 3's production run + numbers: NOT CHANGED HERE; the deferral stands and routes to the manager

**Why not changed**: the run is structurally impossible inside this task's run rules, and the review itself
scopes the disposition to the manager ("Nothing further is owed coder-side"; "the disposition is the manager's
in one step"). Every leg re-verified live this pass:

1. **The plan's log is outside the worktree**: PLAN-p0-agent-gaps.md:3 names
   `/opt/llm/saguaro/saguaro-qwen4-35b-a3b-ud-q4_k_xl.log`; this run's rules forbid reading, listing or
   writing any path outside the worktree (refused AND run-ending; the sanctioned venv python is the one
   absolute path, for running Python only). A plan-vs-rules conflict only the manager can resolve.
2. **No copy in the worktree or git history** (re-verified this pass): the on-tree find adds only
   serve/testdata/load-*.log (load-test artifacts - load-qfn.log carries 0 done lines), the tools/card_tests
   console logs, ref/card-* logs, the bench/results and docs/bench-results artifacts and this task's gitignored
   scratch/ synthetics; `git log --all --diff-filter=A --name-only -- '*.log' '*.jsonl' '*turns*'` over ALL
   refs adds no production *.log and no *-turns.jsonl. And nothing in the tree is pairable at all:
   `grep -l '\[req '` over every in-tree log and fixture is empty. The only real excerpts are the two fixtures
   (serve/fixtures/mangonel-p124q-refusals.txt, serve/fixtures/qwen4-batch-reads-20261205.txt).
3. **Caveat (a) re-pinned live at HEAD**: `grep -c 'logctx.begin' serve/server.py` is 0 (the only logctx refs:
   the import :86, `key_print` :10743, `stamp` :12141) and `git log --first-parent -S logctx.begin --
   serve/server.py` is empty - this build writes no `[req ... conv ...]` tags, so even with access the .log
   would refuse rc 2. Both real fixtures were re-run live through the tool this pass and refused rc 2 with
   accurate turn-records guidance (mangonel-p124q-refusals.txt: "2 done line(s), none carrying a conversation
   identity"; qwen4-batch-reads-20261205.txt: "0 done line(s)"; stderr in both naming the missing
   `logctx.begin()` wiring and pointing at `<stem>-turns.jsonl`; outputs in scratch/fix20/) - never a guessed
   pairing.
4. **Caveat (b) re-read**: the numbers can only come from `<stem>-turns.jsonl`, which needs `"turn_log": true`
   (serve/turn_record.py's `turns_file_path` :121-133 - unset/false returns None; RING = 1000 at :17), else
   enable-and-wait 14+ days or poll the 1000-turn `GET /metrics/turns` ring. REPORT section 3 step 0 settles
   which.

**No substitute invented**: fixture or synthetic numbers presented as the run's would be false. **No waiver
invented**: no PLAN-UPDATE/RCA created or exists (re-verified this pass: `git ls-files` grep count 0, none on
disk either) - correct per the binding rule, which forbids the coder waiving a required item. **House
precedent**: e43bc40392 (REPORT-rc1-soak-paul.md) records the identical conflict and routing - re-read via git
this pass ("The production soak run is the manager's: the plan names the log at /opt/llm/saguaro/... and the
run rules keep this run inside the worktree").

**The manager's one step**: run REPORT-p0-agent-gaps.md section 3's exact commands on mangonel and mortar
(step 0 settles whether `turn_log` is on; commands 1-4: the mangonel .log, the mangonel turn records + client
log, mortar, and the pooled one-window run D-027 wants), or accept the e43bc40392 precedent explicitly. The
tool prints the numbers AND the proposed `recent_s` (the pooled p90 rounded up to 30 s) when it runs. The CLI
was re-checked this pass: `--help` rc 0, and section 3's flags (positional paths, `--days`, `--client-log`)
match the tool's argparse (agent_gaps.py:488-502).

## New findings this pass - none; nits - none

None to fix. The review found no new finding at any severity and no nit; the tool
(tools/measure/agent_gaps.py + tools/measure/__init__.py) and the test module (tools/test_agent_gaps.py) are
byte-identical to the review's re-verified state.

## Carried INFO items - no action owed; reasons re-checked live this pass

- **INFO-1** (`META_KV_RE` can split a value at a later `key=` inside it): benign - only `user-agent` is
  consumed (agent_gaps.py:199) and the writer truncates every value to 64 chars (`str(v)[:64]`,
  serve/server.py:3877-3879 conv_meta_text); the key set matches `CLIENT_META_HEADERS` (:3845-3847); no cheap
  fix disambiguates a client-controlled key vocabulary. Not changed.
- **INFO-2** (log-mode arrivals carry +/- 0.5 s per gap and measure engine-take-to-end, not arrival-to-end):
  a property of the done line's `{el:.0f} s` (serve/server.py:8618 `el = now - my_started`, :8625's print,
  re-read); disclosed (agent_gaps.py:17-20, :79-80; REPORT:71-77). The numbers-bearing path (record mode)
  carries no rounding and `time` is the true arrival (`stat.queued_at`, serve/server.py:5651; the record's
  `time`/`end`/`conversation`, :5667-5669). Not changed.
- **INFO-3** (log mode untested against a real tagged log): none exists in tree or history - re-verified this
  pass: no in-tree log or fixture carries a single `[req ` tag; the mode refuses rather than guesses
  (agent_gaps.py:404-410; both fixtures refused rc 2 live this pass, above). Not changed.
- **INFO-4** (`kind_from_ua`'s deviations from `logctx.client_kind`): the `+hermes` and Mozilla->`web-ui`
  deviations are the plan's ask (client_kind knows no Hermes; the log carries no Referer, so the page's route
  is not told); the fallback truncation matches logctx.py:207's `[:24]` (agent_gaps.py:135, pinned by
  test_agent_gaps.py:141). Not changed.
- **INFO-5** (the log's conv tag is a prompt-history key, not a conversation id): hence `--client-log` pairs
  positionally with .jsonl inputs only (agent_gaps.py:448-451, validated :504-506) - sound and disclosed
  (agent_gaps.py:40-43). Not changed.
- **INFO-6** (the FIX-REPORT.md overwrite each cycle): followed - this file overwrites the previous cycle's
  per-task FIX-REPORT per the house pattern; old content recoverable in git.

## Plan conformance after this pass

1. **The tool** (PLAN:3): DONE (8c131eba69), unchanged - the disclosed adjustment stands (the plan's "read
   serve/qfn_engine.py and server.py to find the identifier logged" lands on no conversation identity on this
   build's done lines - serve/server.py carries no `logctx.begin()` at HEAD, re-verified; the tool pairs by the
   turn records' `conversation` (serve/server.py:5667-5669, the same id the `conv N:` line prints) and refuses
   rc 2 rather than guess with reused slot numbers; re-wiring `logctx.begin()` is a server change beyond this
   plan, REPORT section 6 item 1).
2. **The report shape** (PLAN:4): DONE (8c131eba69 + 59feef6f1c), unchanged - p50/p90/p99 and n per model
   family and per client kind, `--days` default 14 per input, pooling for D-027's one window, `--json` raw
   gaps; the percentile is soak_report.py's rule pinned equal (test:154-157); `propose_recent_s` rounds the
   pooled p90 up to 30 s (pinned test:159-164: 89->90, 90->90, 90.1->120).
3. **The mangonel run + numbers + the manager's mortar command** (PLAN:5): the report and the exact commands
   DONE (e3e8b733b4, REPORT section 3, re-read ready); the run and the numbers remain deferred to the manager
   - FIX-FIRST-1 above, unchanged, every leg re-verified live this pass.
4. **CPU tests with a synthetic log** (PLAN:6): DONE (bc66820c23 + 59feef6f1c; 24 tests), re-run this pass at
   the current HEAD with no code changed: `TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest
   tools.test_agent_gaps` - Ran 24, OK (0.041 s), CPU only, one module, one at a time. No test changed or
   weakened.

## GPU tests left to the manager

**None.** REPORT section 5 stands: this task is a CPU-only, read-only log/records tool - no engine build, no
card run, no nvidia-smi load, nothing owed on any card. The one deferred run is FIX-FIRST-1's production
measurement - a CPU read of a file outside the worktree, the manager's, exact commands in REPORT section 3.

## This pass's rules

FIX-REPORT.md the only file written and committed; no code edited, nothing else staged. No GPU, no engine, no
nvidia-smi, no CUDA/HIP binaries. No sub-agents; no questions asked. Relative paths only (the sanctioned venv
python the one absolute path); scratch/ for temp files (scratch/fix20/: the two fixture refusals' stderr and
the --help output); nothing read, listed or written outside the worktree; no cd/cd .., no git stash, no git
add -A; named-path commit; no Co-Authored-By / Claude-Session / Assisted-by lines.