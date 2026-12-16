# FIX-REPORT.md - p0-agent-gaps: the review's findings, mapped to what changed or why not

Input: REVIEW-RESULT.md (verdict FIX-FIRST, sixteenth cycle, review of HEAD 94cd06a182; the review's own commit is
e03244ef48) over `git diff 03991d8aa7260178d0bd328d8dad13b285ba5427..HEAD`. This pass ran unattended inside the
worktree. The review found ONE FIX-FIRST (the carried, structurally manager-resolvable FIX-FIRST-1 - plan item 3's
production run + numbers, deferred by the coder), NO new finding at any severity ("no correctness bug; the code and
tests are clean"), and the carried INFO-1/2/3/4/5/6 each explicitly "no-action; reasons re-checked and standing".
This pass therefore changed nothing in the tree except this FIX-REPORT.md rewrite: every leg of FIX-FIRST-1 was
re-verified live in-worktree (commands below), the plan's named test module was re-run green, and no code or test
needed any change - the review says so verbatim ("Nothing further is owed coder-side"; "the disposition is the
manager's in one step"). No GPU, no engine build, no nvidia-smi; nothing read, listed or written outside the
worktree; temp files under scratch/.

## FIX-FIRST-1 - plan item 3's production run and numbers: NOT CHANGED HERE, the deferral stands, the manager disposes it in one step

What the finding requires: run tools/measure/agent_gaps.py read-only on mangonel's
/opt/llm/saguaro/saguaro-qwen4-35b-a3b-ud-q4_k_xl.log and put the numbers in REPORT-p0-agent-gaps.md (PLAN:3,5).
What stands in the way - every leg re-verified live in this pass, not trusted from the review's text:

- **The plan-vs-run-rules conflict.** The plan's log path is under /opt/llm; this task's run rules forbid every
  path outside the worktree (such a command is refused AND ends the run; the sanctioned venv python is the one
  absolute path). The review re-confirmed the same conflict stands and is "only the manager [to] resolve". It is
  the house precedent's too: e43bc40392 (REPORT-rc1-soak-paul.md, re-read this pass via git) records the
  identical conflict and routing - "The production soak run is the manager's: the plan names the log at
  /opt/llm/... and the run rules keep this run inside the worktree (no /opt/llm)".
- **No copy of the log in the worktree or git history** (re-swept this pass):
  `git log --all --diff-filter=A --name-only -- '*.log'` adds only bench/results/*, docs/bench-results and
  similar console/test artifacts - no production log; `git log --all --diff-filter=A --name-only --
  '*turns*.jsonl*'` is empty over all history; the on-disk find shows only serve/testdata/load-*.log, the
  tools/card_tests console logs and this task's own gitignored scratch/ synthetics.
- **Caveat (a): even with access, the .log would refuse rc 2 on this build** (re-pinned live at HEAD):
  `grep -c logctx.begin serve/server.py` is 0 and `git log --first-parent -S logctx.begin -- serve/server.py`
  is empty, so this build writes no `[req ... conv ...]` tags. Both real fixtures re-run through the tool this
  pass, each refused rc 2 with accurate turn-records guidance and never a guessed pairing:
  serve/fixtures/mangonel-p124q-refusals.txt (2 done lines, 0 conv-tagged) and
  serve/fixtures/qwen4-batch-reads-20261205.txt (0 done lines); stderr names the missing logctx.begin() wiring
  and points at `<stem>-turns.jsonl`.
- **Caveat (b): the numbers can only come from `<stem>-turns.jsonl`**, which needs `"turn_log": true`
  (serve/turn_record.py's turns_file_path :121-127; RING = 1000 at :17) - else enable-and-wait 14+ days or the
  1000-turn `GET /metrics/turns` ring. REPORT §3 step 0 settles which source a host has.

What is owed and where it sits: the manager's disposition is one step - run REPORT §3's exact commands on
mangonel and mortar (step 0 settles turn_log; commands 1-4 cover the mangonel .log, the mangonel records +
client log, mortar, and the pooled one-window run D-027 wants), or accept the e43bc40392 precedent explicitly.
The tool prints the numbers AND the proposed recent_s (the pooled p90 rounded up to 30 s) when it runs. Nothing
further is owed coder-side (the review says so verbatim), no substitute was invented (fixture or synthetic
numbers as the run's would be false), and no PLAN-UPDATE/RCA was created to waive the item (re-verified this
pass: `git ls-files | grep -icE 'PLAN-UPDATE|RCA'` is 0, none on disk either) - correct per the binding rule
(REVIEW-BRIEF.md:11), which forbids the coder waiving a required item and which the review itself applies to
keep the verdict FIX-FIRST whatever the reason.

## New findings this pass - none

The review found no new finding at any severity, and this pass touched no code or test, so there is nothing new
to report.

## Carried INFO items - no action owed, per the review; nothing cheap to change, reasons standing

- **INFO-1** (META_KV_RE can split a value at a later `key=` inside it): no fix made - the review rules it
  benign: only `user-agent` is consumed (agent_gaps.py:199, re-read) and the writer truncates every value to 64
  chars (`str(v)[:64]` at serve/server.py:3879 inside `conv_meta_text` :3877-3879, re-read this pass; the key
  set matches CLIENT_META_HEADERS :3845-3847). A consumed value is not mis-split in practice.
- **INFO-2** (log-mode arrivals carry +/- 0.5 s per gap and measure engine-take-to-end): no fix made - a
  property of the done line's `{el:.0f} s` (serve/server.py:8625, re-read), disclosed (agent_gaps.py:17-21,
  REPORT:71-77); record mode - the numbers-bearing path - carries no rounding (the record's `time`/`end` are
  unix seconds rounded 3 dp, turn_record.py:57-59, re-read).
- **INFO-3** (log mode untested against a real tagged log): no fix made - none exists in tree or history (the
  tagged era was never released, re-verified above); the mode refuses rather than guesses, which is the tested,
  safe behaviour (agent_gaps.py:404-410, re-read; verified live on both fixtures this pass).
- **INFO-4** (kind_from_ua's deviations from logctx.client_kind): no fix made - the review rules them the plan's
  ask and deliberate (+hermes; Mozilla -> web-ui since the log carries no Referer), and the uniform `[:24]`
  matches logctx.py:207's fallback (re-read), a no-op on the curl/python/wget/go-http tokens.
- **INFO-5** (the log's conv tag is a prompt-content key, not a conversation id): no fix needed - hence
  `--client-log` pairs positionally with .jsonl inputs only (agent_gaps.py:446-451, :504-506); sound, disclosed
  at agent_gaps.py:40-43.
- **INFO-6** (the FIX-REPORT.md overwrite each cycle): followed - this file overwrites the fifteenth-cycle
  version, the house per-task pattern; old content recoverable in git.

## What this pass changed

Nothing in the tree except this FIX-REPORT.md rewrite - no code, no test, no other working file:

- The review found no new finding at any severity and every INFO item is explicitly no-action.
- FIX-FIRST-1 is not changeable coder-side: the only coder-side action that could "fix" it (reading the
  /opt/llm log) is forbidden by the run rules and would end this run with the finding still open; inventing
  substitute numbers would be false; waiving the item is forbidden (only the manager may). The review's own
  disposition is the manager's one step, with REPORT §3's commands ready.

And, with no further tree changes:

- Re-verified every leg of FIX-FIRST-1 live in-worktree (commands above): logctx.begin absent from
  serve/server.py at HEAD (count 0), first-parent pickaxe empty, no production *.log and no turns jsonl in
  tree or history, both real fixtures refused rc 2 with the turn-records guidance (stderr naming the missing
  logctx.begin() wiring, pointing at <stem>-turns.jsonl), no PLAN-UPDATE/RCA on disk or tracked, house
  precedent e43bc40392 re-read via git.
- Re-ran the plan's one named test module, one at a time, CPU only, temp files under scratch/:
  `TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest tools.test_agent_gaps` - Ran 24, OK (0.043 s).
  Also `py_compile` clean on tools/measure/agent_gaps.py, tools/measure/__init__.py and tools/test_agent_gaps.py;
  `--help` rc 0.
- No test changed or weakened; serve/ and engines/ untouched, so serve/qfn_engine.py (the generated file) was
  never engaged and the feature-OFF tree is byte-identical by construction.

## GPU tests left to the manager

**None.** REPORT §5 stands: this task is a CPU-only, read-only log/records tool; no engine build, no card run,
no nvidia-smi load, nothing owed on any card. The one deferred run is FIX-FIRST-1's production measurement - a
CPU read of a file outside the worktree, the manager's, exact commands in REPORT §3.