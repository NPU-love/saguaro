# FIX-REPORT.md - p0-agent-gaps: the review's findings, mapped to what changed or why not

Input: REVIEW-RESULT.md (verdict FIX-FIRST, thirteenth cycle, review of HEAD fbac0d8c4d; the review's own commit is
1c516ed7cf) over `git diff 03991d8aa7260178d0bd328d8dad13b285ba5427..HEAD`. This pass ran unattended inside the
worktree. The review found ONE FIX-FIRST (the carried, structurally manager-resolvable FIX-FIRST-1 - plan item 3's
production run + numbers, deferred by the coder), NO new finding at any severity, one cosmetic nit (NIT-1, a
working-file cite only), and the carried INFO-1/2/3/4/6 each explicitly "no action owed, reasons standing". This
pass changed exactly one thing in the tree - the NIT-1 cite fix (fb35bb2375) - re-verified FIX-FIRST-1's every leg
in-worktree (several live, below), and re-ran the plan's named test module green. No code and no test changed:
FIX-FIRST-1 is not changeable coder-side, the review agrees the conflict is only the manager's to resolve ("Nothing
further is owed coder-side"). No GPU, no engine build, no nvidia-smi; nothing read, listed or written outside the
worktree; temp files under scratch/.

## FIX-FIRST-1 - plan item 3's production run and numbers: NOT CHANGED HERE, the deferral stands, the manager disposes it in one step

What the finding requires: run tools/measure/agent_gaps.py read-only on mangonel's
/opt/llm/saguaro/saguaro-qwen4-35b-a3b-ud-q4_k_xl.log and put the numbers in REPORT-p0-agent-gaps.md (PLAN:3,5).
What stands in the way - every leg re-verified live in this pass, not trusted from the review's text:

- **The plan-vs-run-rules conflict.** The plan's log path is under /opt/llm; this task's run rules forbid every
  path outside the worktree (refused AND run-ending; the sanctioned venv python is the one absolute path). The
  review re-confirmed the same: "a plan-vs-run-rules conflict only the manager can resolve - running the plan's
  step would end this run with the finding still open." Running plan item 3 would end this run with the finding
  still open, so the deferral is the only coder-side-legal option, and it is the house precedent's too:
  e43bc40392 (REPORT-rc1-soak-paul.md) and tools/qwen4/test_ckpt_reuse_bench.py's docstring record the identical
  conflict and the identical routing.
- **No copy of the log in the worktree or git history** (re-run this pass): `git log --all --diff-filter=A
  --name-only -- '*.log'` adds only bench/results/*, docs/bench-results/*, ref/card-*.log, two top-level
  CARD-*.log, serve/testdata/load-*.log and the tools/card_tests console logs - no production log;
  `git log --all --diff-filter=A --name-only -- '*turns*.jsonl*'` is empty over all history; an on-disk glob over
  the tree finds only the testdata/console logs (plus this task's own scratch/ synthetics, test artifacts,
  gitignored).
- **Caveat (a): even with access, the .log would refuse rc 2 on this build** (re-pinned live at HEAD):
  `grep -c logctx.begin serve/server.py` is 0 (re-run this pass) and `git log --first-parent -S logctx.begin --
  serve/server.py` is empty, so this build writes no `[req conv slot]` tags. Both real fixtures re-run through
  the tool this pass, each refused rc 2 with accurate turn-records guidance and never a guessed pairing:
  serve/fixtures/mangonel-p124q-refusals.txt (2 done lines, 0 conv matches) and
  serve/fixtures/qwen4-batch-reads-20261205.txt (0 done lines); stderr names the missing logctx.begin() wiring
  and points at `<stem>-turns.jsonl`.
- **Caveat (b): the numbers can only come from `<stem>-turns.jsonl`**, which needs `"turn_log": true`
  (serve/turn_record.py's turns_file_path; RING = 1000) - else enable-and-wait 14+ days or the 1000-turn
  `GET /metrics/turns` ring. REPORT §3 step 0 settles which source a host has.

What is owed and where it sits: the manager's disposition is one step - run REPORT §3's exact commands on
mangonel and mortar (step 0 settles turn_log; commands 1-4 cover the mangonel .log, the mangonel records +
client log, mortar, and the pooled one-window run D-027 wants), or accept the house precedent explicitly. The
tool prints the numbers AND the proposed recent_s (the pooled p90 rounded up to 30 s) when it runs. Nothing
further is owed coder-side (the review says so verbatim), no substitute was invented (fixture or synthetic
numbers as the run's would be false), and no PLAN-UPDATE/RCA was created to waive the item (re-verified this
pass: `git ls-files | grep -icE 'PLAN-UPDATE|RCA'` is 0, none on disk either) - correct per the binding rule
(REVIEW-BRIEF.md:11).

## NIT-1 - FIX-REPORT.md's truncation cite was one line off: FIXED (fb35bb2375)

The old file cited the 64-char value truncation as serve/server.py:3876-3878; the actual `str(v)[:64]` is at
:3879 and `def conv_meta_text` at :3877 (both re-read against HEAD this pass). Corrected to :3877-3879 at both
occurrences (the INFO-1 bullet and the spot-check list). Prose in a working file only - no code or test touched;
this rewrite supersedes the file per the house pattern (INFO-6), old content recoverable in git.

## Carried INFO items - no action owed, per the review; nothing cheap to change, reasons standing

- **INFO-1** (META_KV_RE can split a value at a later `key=` inside it): no fix made - the review itself rules
  "no cheap fix disambiguates"; only `user-agent` is consumed (agent_gaps.py:199) and the writer truncates every
  value to 64 chars (conv_meta_text's str(v)[:64], serve/server.py:3877-3879 - re-read this pass). Pathological
  at worst; the key set the regex covers matches every name client_identity() writes (CLIENT_META_HEADERS
  server.py:3845-3847, plus prompt_cache_key/user/metadata.*).
- **INFO-2** (log-mode arrivals carry +/- 0.5 s per gap): no fix made - a property of the done line's
  `{el:.0f} s` (serve/server.py:8625 - re-read this pass), disclosed (REPORT:71-77, agent_gaps.py:17-21, :79-80);
  record mode carries no rounding and is the numbers-bearing path (the record's `time` is the true arrival,
  `end` is time.time(), both unix seconds rounded 3 dp - the tool's seconds arithmetic matches the schema).
- **INFO-3** (log mode untested against a real tagged log): no fix made - none exists in tree or history (the
  tagged era was never released, re-verified above); the mode refuses rather than guesses, which is the tested,
  safe behaviour (REPORT:194-197).
- **INFO-4** (kind_from_ua's deviations from logctx.client_kind): no fix made - the review rules them "the
  plan's ask and disclosed" (+hermes; Mozilla -> web-ui since the log carries no Referer), and the uniform
  `[:24]` matches logctx.py's truncation (serve/logctx.py:207 - re-read this pass), pinned at test:141.
- **INFO-6** (the FIX-REPORT.md overwrite each cycle): followed - this file overwrites the thirteenth-cycle
  version, the house per-task pattern; old content recoverable in git.

## What this pass changed

One commit besides this FIX-REPORT.md rewrite:

- **fb35bb2375** - NIT-1: the truncation cite corrected to serve/server.py:3877-3879 at both occurrences
  (verified against HEAD: def conv_meta_text at :3877, str(v)[:64] at :3879). The only file change in the pass.

And, with no further tree changes:

- Re-verified every leg of FIX-FIRST-1 live in-worktree (commands above): logctx.begin absent from
  serve/server.py at HEAD (count 0), first-parent pickaxe empty, no production *.log and no turns jsonl in
  history, only testdata/console logs on disk, both real fixtures refused rc 2 with the turn-records guidance
  (stderr naming the missing logctx.begin() wiring, pointing at <stem>-turns.jsonl), no PLAN-UPDATE/RCA on disk
  or tracked.
- Re-ran the plan's one named test module, one at a time, CPU only, temp files under scratch/:
  `TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest tools.test_agent_gaps` - Ran 24, OK (0.041 s).
- No test changed or weakened; serve/ and engines/ untouched, so serve/qfn_engine.py (the generated file) was
  never engaged and the feature-OFF tree is byte-identical by construction.

## GPU tests left to the manager

**None.** REPORT §5 stands: this task is a CPU-only, read-only log/records tool; no engine build, no card run,
no nvidia-smi load, nothing owed on any card. The one deferred run is FIX-FIRST-1's production measurement - a
CPU read of a file outside the worktree, the manager's, exact commands in REPORT §3.