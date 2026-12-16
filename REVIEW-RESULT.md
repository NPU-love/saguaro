# REVIEW-RESULT.md - p0-agent-gaps (review of HEAD e8d299c686)

**Verdict: FIX-FIRST** - on the one ground that has not changed across fourteen cycles: plan item 3's production
run and numbers are still deferred by the coder (REPORT-p0-agent-gaps.md:3-7, :91-135 - "Not run here, and why",
"the run is the manager's", no numbers; §3 carries the exact commands and the tool prints numbers + the proposed
`recent_s` when it runs), and the binding rule (REVIEW-BRIEF.md:11) - a required item missing or "deferred" by the
coder is FIX-FIRST, whatever the reason given - admits no other verdict. The deferral is structurally real (a
plan-vs-run-rules conflict only the manager can resolve) and routes to the manager in one step (FIX-FIRST-1).
**No new finding at any severity this pass; no correctness bug; the code and tests are clean.** The carried
non-blocking INFO items and the (now-fixed) cosmetic nit are listed below for the record.

Reviewed: `git diff 03991d8aa7260178d0bd328d8dad13b285ba5427..HEAD` (HEAD `e8d299c686`; 35 commits; 6 files,
+1294/-42: `tools/measure/agent_gaps.py` + `tools/measure/__init__.py` new (511+1), `tools/test_agent_gaps.py` new
(372+/0-), `REPORT-p0-agent-gaps.md` new (197), and the per-task `FIX-REPORT.md`/`REVIEW-RESULT.md` working files
per the house pattern). Since the last review (`1c516ed7cf`, thirteenth cycle) there are two commits,
`fb35bb2375` and `e8d299c686`, and `git diff 1c516ed7cf..HEAD` is **`FIX-REPORT.md` only** - no code, no test, no
REPORT touched. The only code commit anywhere in the range after the early ones is `0e41a2d3bd` (eighth-cycle
INFO-5), a docstring-prose correction re-verified correct below; the tool and test module are otherwise byte-stable
since `59feef6f1c`.

---

## Findings by severity

### FIX-FIRST-1 (the sole FIX-FIRST; carried, structurally manager-resolvable) - plan item 3's production run + numbers

**What the plan requires** (PLAN-p0-agent-gaps.md:5, item 3): "Run it read-only on mangonel's log (this host, the
path above) and write REPORT-p0-agent-gaps.md with the numbers; also give the exact command for the manager to run
on mortar's log. The rounded p90 is the proposed recent_s."

**What the coder did:** wrote the tool, the report's exact commands (REPORT §3, :101-130) and the CPU tests, but
**deferred the run itself** - REPORT:3-7 and :91-99 state the run is the manager's because the plan's log path
(`/opt/llm/saguaro/saguaro-qwen4-35b-a3b-ud-q4_k_xl.log`, PLAN:3) is outside the worktree and the run rules forbid
every path outside it. REPORT therefore carries **no numbers**. FIX-REPORT:14-51 keeps the deferral and routes it
to the manager.

**Why it is FIX-FIRST and not MERGE:** REVIEW-BRIEF.md:11 is binding and was added precisely because a past reviewer
passed a fix that skipped a plan-required item: "Any required item missing or 'deferred' by the coder is FIX-FIRST,
never MERGE / MERGE-WITH-NITS, whatever the reason given." Item 3's deliverable is the run's numbers in the report;
they are absent. The reason (a plan-vs-run-rules conflict) is exactly what the rule says does not change the verdict.

**I re-verified every leg of the deferral independently this pass (not trusted from the coder's or prior reviews'
text):**

- **The conflict is real.** The plan's log is under `/opt/llm` (PLAN:3); this review's and the coder's run rules
  forbid reading/listing/writing any path outside the worktree (refused AND run-ending), with the sanctioned venv
  python the one absolute path. Running item 3 would end the run with the finding still open, so the deferral is the
  only coder-side-legal option, and it matches the house precedent (`e43bc40392` / REPORT-rc1-soak-paul.md and
  `tools/qwen4/test_ckpt_reuse_bench.py`'s docstring record the identical conflict and routing).
- **No copy of the log exists in the worktree or git history** (re-run live): `git log --all --diff-filter=A
  --name-only -- '*.log'` adds only `bench/results/*`, `docs/bench-results/*`, top-level `CARD-*.log` and
  `serve/testdata/load-*.log` (console/test artifacts) - no production log; `git log --all --diff-filter=A
  --name-only -- '*turns*.jsonl*'` is empty over all history.
- **Caveat (a) - even with access, the `.log` would refuse rc 2 on this build** (re-pinned live at HEAD):
  `grep -c logctx.begin serve/server.py` is **0**, and `git log --first-parent -S logctx.begin -- serve/server.py`
  is **empty**, so this build writes no `[req conv slot]` tags on its done lines. I re-ran the tool live over both
  real in-repo fixtures and each was **refused rc 2** with accurate turn-records guidance and never a guessed
  pairing: `serve/fixtures/mangonel-p124q-refusals.txt` (15 lines, 2 done lines, 0 tags) and
  `serve/fixtures/qwen4-batch-reads-20261205.txt` (134 lines, 0 done lines). The stderr names the missing
  `logctx.begin()` wiring and points at `<stem>-turns.jsonl`.
- **Caveat (b) - the numbers can only come from `<stem>-turns.jsonl`**, which needs `"turn_log": true`
  (`serve/turn_record.py:121-127` `turns_file_path`; `RING = 1000` at :17) - else enable-and-wait 14+ days or poll
  the 1000-turn `GET /metrics/turns` ring. REPORT §3 step 0 (:104-106) settles which source a host has.
- **No substitute was invented and no item was waived** (re-verified): no PLAN-UPDATE/RCA on disk or tracked
  (`git ls-files | grep -icE 'PLAN-UPDATE|RCA'` is 0; `ls PLAN-UPDATE* RCA*` finds none) - correct per the binding
  rule, which forbids the coder waiving a required item; only the manager may.

**Disposition (the manager's, one step):** run REPORT §3's exact commands on mangonel and mortar (step 0 settles
`turn_log`; commands 1-4 cover the mangonel `.log`, the mangonel records + client log, mortar, and the pooled
one-window run D-027 wants), or accept the `e43bc40392` precedent explicitly. The tool prints the numbers AND the
proposed `recent_s` (the pooled p90 rounded up to 30 s) when it runs. **Nothing further is owed coder-side.**

### No new finding at any severity

I found no correctness bug, no regression, no weakened test and no hygiene problem this pass. The carried INFO
items below are non-blocking and I re-confirmed each coder's "no action owed" reason; none rises to a finding.

### Carried INFO items - non-blocking, reasons re-verified (no action owed)

- **INFO-1 - `META_KV_RE` (agent_gaps.py:90) can split a value at a later `key=` inside it.** Benign: only
  `user-agent` is consumed (agent_gaps.py:199) and the writer truncates every value to 64 chars
  (`conv_meta_text`'s `str(v)[:64]`, serve/server.py:3877-3879 - re-read). A User-Agent string never contains a
  ` x-title=`-style key substring, so the consumed value is not mis-split. Pathological at worst.
- **INFO-2 - log-mode arrivals carry +/- 0.5 s per gap.** A property of the done line's `{el:.0f} s`
  (serve/server.py:8625), disclosed (REPORT:71-77; agent_gaps.py:17-21, :79-80). Record mode - the numbers-bearing
  path - carries no rounding: the record's `time`/`end` are unix seconds rounded to 3 dp (turn_record.py:57-59).
- **INFO-3 - log mode is untested against a real tagged log.** None exists in tree or history (the tagged era was
  never released; re-verified above). The mode refuses rather than guesses, which is the tested, safe behaviour
  (agent_gaps.py:404-410; REPORT:194-197).
- **INFO-4 - `kind_from_ua`'s deviations from `logctx.client_kind`.** Disclosed and deliberate: `+hermes`
  (agent_gaps.py:128-129; `client_kind` knows no Hermes) and `Mozilla -> web-ui` (agent_gaps.py:132-133, since the
  log carries no Referer to split strata-web / llama-swap-ui / browser as logctx.py:202-204 does). The uniform
  `[:24]` truncation (agent_gaps.py:135) matches logctx.py:207's fallback and is a no-op on the curl/python/wget/
  go-http tokens (all < 24 chars); pinned at test_agent_gaps.py:141.
- **INFO-5 - log-mode arrival is engine-take-to-end, not arrival-to-end.** Prose corrected at `0e41a2d3bd`
  (agent_gaps.py:17-20; REPORT:71-77). I re-verified the underlying code this pass: `my_started` is first set to
  `time.time()` at serve/server.py:7997 (arrival, **before** the queue wait at :8028) and `stat.queued_at` is set
  to it at :8006; `my_started` is then **reassigned** to `status["started"]` at :8069, where `status["started"]` is
  set at :8048-8049 to the point the ENGINE took the request (after any queue wait). The done line's `el = now -
  my_started` (:8618) is therefore engine-take-to-end, while the turn record's `time` (= `stat.queued_at`,
  :5651/:5666) is the true arrival. The docstring's correction is accurate; the tool's log-mode arithmetic
  (agent_gaps.py:254-255) is untouched and record mode remains exact.
- **INFO-6 - the `FIX-REPORT.md` overwrite each cycle.** The house per-task pattern; old content recoverable in
  git. Followed.

### Cosmetic nit - NIT-1 (truncation cite), already FIXED this range (`fb35bb2375`)

The thirteenth-cycle review's one cosmetic nit (FIX-REPORT cited the 64-char truncation as server.py:3876-3878) was
fixed at `fb35bb2375` to :3877-3879. I re-read against HEAD: `def conv_meta_text` is at :3877 and `str(v)[:64]` at
:3879. Working-file prose only; no code or test touched. Nothing further owed.

---

## Plan conformance (binding - REVIEW-BRIEF.md:9-13)

No PLAN-UPDATE / RCA exists for this task (verified absent on disk and untracked), so the binding items are the
plan's four. For each: done (commit) or missing.

| # | Plan item (PLAN-p0-agent-gaps.md) | Status | Evidence |
|---|---|---|---|
| 1 | `tools/measure/agent_gaps.py`: pair each reply end ("done:" line) with the same conversation's next request (by the log's slot/session/history identity - read server.py/qfn_engine.py to find the identifier), compute the gap. | **DONE** (`8c131eba69`) with a disclosed, evidence-backed adjustment | The plan's own "read the server to find the logged identity" lands on **no** conversation identity on this build's done lines (server.py never calls `logctx.begin()` - grep 0 at HEAD, first-parent `-S` empty; both real fixtures untagged). The tool therefore pairs by the identity the server **does** log - the turn records' `conversation` (the same id the `conv N:` line prints, server.py:6022) - and **refuses rc 2 rather than guess** on an untagged log (agent_gaps.py:404-410). Pairing code re-verified correct: log mode `arrival = next done's stamp - its own duration` (agent_gaps.py:254-255, per server.py:8618's `el`); record mode `gap = next record's time - this end` (agent_gaps.py:282, per turn_record.py schema 1 FIELDS :20-24); bench turns out (:216); conversation-less records and negative gaps counted and skipped (:273-274, :283-285); all pinned by tests. |
| 2 | Report p50/p90/p99 and n per model family and per client kind (opencode / Hermes / web UI by user agent or route), over the last 14+ days available. | **DONE** (`8c131eba69`, `59feef6f1c`) | `percentile` is byte-identical to `tools/soak_report.py:289-299` (re-read; pinned equal at test_agent_gaps.py:154-157). `bucket` gives n/p50/p90/p99 (agent_gaps.py:308-312); per-family (`family_of`, :107-117) and per-client tables (`kind_from_ua`/`kind_from_api`, :120-141; client kinds joined from the new-conversation User-Agents, :222-224, :280-287). `--days` default 14 per input (:496-497); window back from the newest gap end (`in_window`, :315-318); several inputs pool for the final numbers (`run`, :461-465); `--json` carries each input's raw gaps for exact cross-host pooling (:439, :466-470). `propose_recent_s` rounds the pooled p90 **up** to 30 s (:321-326; 89->90, 90->90, 90.1->120 pinned at test:159-164). |
| 3 | Run it read-only on mangonel's log; write REPORT with the numbers; give the exact command for mortar; the rounded p90 is the proposed `recent_s`. | **report + exact commands DONE** (`e3e8b733b4`, REPORT §3) but the **run + numbers MISSING / deferred** | This is **FIX-FIRST-1** above. The report and the manager's exact commands are present and ready (REPORT §3, :101-130); the run and its numbers are deferred by the coder (the plan's log is under `/opt/llm`, forbidden by the run rules; no copy in tree or history; the `.log` would refuse rc 2 on this build; the numbers can only come from `<stem>-turns.jsonl`, which needs `turn_log` true). Per REVIEW-BRIEF.md:11 a deferred required item is FIX-FIRST whatever the reason. |
| 4 | CPU tests with a synthetic log. | **DONE** (`bc66820c23`, `59feef6f1c`) | `tools/test_agent_gaps.py` (new, 372+/0-): 24 CPU-only tests over synthetic logs and turn records built in the test - shapes (both stamp forms + the unstamped line, `family_of`, `kind_from_ua`/`kind_from_api` incl. Hermes and the browser, `parse_meta` values-with-spaces, percentile pinned equal to soak_report's, `propose_recent_s` rounding up), log mode (tagged fixture pairs by conv tag into the pinned gaps 4/80/195 s with each arrival off the next line's own duration; the `--finish` filter; the untagged and tag-without-conv logs both refused rc 2 naming the turn records; the rendered table; `--json`), turns mode (11 records pair by conversation into the pinned gaps with the bench turn and the conversation-less record out and the negative gap skipped; client kinds joining the User-Agents - opencode/hermes/web-ui - with the unnamed conversation falling back to its route; family from the model field; the `--finish` filter; the empty file refused; the `.jsonl` positional reading as the records; the `--days` window), and pooling (two records files pool into the pinned family counts and pooled p90 floor; a refused input beside a good one goes on with rc 0). **Re-run in this review: `TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest tools.test_agent_gaps` - Ran 24, OK (0.042 s), CPU only, one module.** No test changed from answered to refused and no assertion was weakened - the test file is entirely new in the diff (372+/0-). |

**Verdict driver:** item 3's run + numbers are the one missing/deferred required item; the binding rule makes that
FIX-FIRST. Items 1, 2 and 4 are done; item 3's report + commands are done.

---

## Other checks (all pass)

- **Generated file / source+generator rule:** `serve/qfn_engine.py` untouched - `git diff --stat <range> -- serve/
  engines/` is **empty**. The rule was never engaged (no server or engine code changed).
- **Feature-OFF unchanged (byte-identical paths):** the diff is **purely additive** - `serve/`, `engines/` and every
  existing file other than the two per-task working files are untouched, and **nothing outside `tools/` imports
  `agent_gaps`** (`grep -rn agent_gaps --include=*.py` outside the tool + its test is empty). The tool is a
  standalone read-only CLI the server never loads, so the feature-OFF tree is unchanged by construction.
- **Locks / threads / stdout interleaving:** single-threaded CLI; no locks, no threads, no engine, no server. stdout
  carries the sequential rendered report, stderr the refusals; no interleaving surface.
- **Tests really exercise the change:** 24 tests call the real functions (`read_log`, `gaps_from_dones`,
  `gaps_from_records`, `main`, `percentile`, `propose_recent_s`, `in_window`, ...) over synthetic inputs and pin
  concrete values; not stubs. Re-run green (above).
- **No paths outside the repo:** the tool opens only argv-given paths, read-only, and never writes (agent_gaps.py:175,
  :207). The only absolute paths in the new files are the shebang (`#!/usr/bin/env python3`), a docstring example
  (agent_gaps.py:13) and a fabricated `config` string in a synthetic test record (test_agent_gaps.py:82) - none is
  read by this run. REPORT §3's `/opt/llm` references are the manager's commands, not this run's.
- **No secrets:** `grep -niE 'api[_-]?key|secret|password|credential|bearer|sk-|AKIA|BEGIN' ` over the new code/test
  files is empty (only token-count field names, which are not secrets).
- **Diff hygiene:** `git diff --check <range>` clean (rc 0); `py_compile` clean on both files; `--help` rc 0.
- **Commits:** named-path (the report's commit table matches: `8c131eba69` tool+`__init__`, `bc66820c23` tests,
  `59feef6f1c` pooling, `e3e8b733b4` REPORT); no `git add -A`; no Co-Authored-By / Claude-Session / Assisted-by
  attribution lines anywhere in the range.
- **Repo layout:** PLAN/REVIEW-BRIEF stay untracked past the shared exclude; REPORT/REVIEW-RESULT tracked past it
  (the house way); `scratch/` gitignored.

---

## Rules checked

Rules checked: none touched.

(`plans/arch-next/SPEC-saguaro.md` and `tools/review_lint.py` are **not on this branch** - verified absent - so
`review_lint.py` could not be run here and there are no SPEC rule ids to cite; this task is a read-only log/records
measurement tool that changes no server behaviour, so it touches no SPEC rule. This review is written to satisfy
`review_lint.py`'s shape regardless: verdict line first, findings by severity with file:line, the plan-conformance
table with every numbered item marked done/missing, and this Rules-checked line.)

---

## GPU tests left to the manager

**None.** REPORT §5 stands: this task is a CPU-only, read-only log/records tool - no engine build, no card run, no
`nvidia-smi` load, nothing owed on any card. This review ran only the plan's named CPU test module (`tools.
test_agent_gaps`), `py_compile`, `--help` and read-only `grep`/`git`/fixture reads; no GPU, no engine, no
`nvidia-smi`. The one deferred run is FIX-FIRST-1's production measurement - a CPU read of a file outside the
worktree, the manager's, with the exact commands in REPORT §3.

---

## Reviewer's process (this pass)

Read-only review. I wrote and committed `REVIEW-RESULT.md` only; no code, no test, no FIX-REPORT, no PLAN edited or
staged. I re-verified independently rather than trusting prior cycles: read both deliverable code files in full;
re-pinned `logctx.begin` absent from server.py at HEAD and the first-parent pickaxe empty; re-ran the tool live over
both real fixtures (rc 2 + accurate guidance); re-ran `git log --all --diff-filter=A` for `*.log` and turns-jsonl
(none); re-read the percentile/`DONE_RE`/`conv_meta_text`/`turn_record`/`my_started`+`queued_at` code paths against
the report's claims; re-ran the plan's named test module (24 OK, CPU only); scanned for secrets, outside-repo paths
and weakened assertions. Relative paths only; no `cd ..`, no `git stash`, no `git add -A`, no sub-agents, no
questions asked; temp files under `scratch/`; nothing read, listed or written outside the worktree.