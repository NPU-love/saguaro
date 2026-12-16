# REVIEW-RESULT.md - p0-agent-gaps (review of HEAD fbac0d8c4d)

**Verdict: FIX-FIRST** - on the one ground that has not changed across thirteen cycles: plan item 3's production
run and numbers are still deferred by the coder (REPORT-p0-agent-gaps.md:3-7, :93-99 - "Not run here, and why",
"the run is the manager's", no numbers; §3 carries the exact commands and the tool computes numbers + the proposed
recent_s when it runs), and the binding rule (REVIEW-BRIEF.md:11) - a required item missing or "deferred" by the
coder is FIX-FIRST, whatever the reason given - admits no other verdict. The deferral is structurally real (a
plan-vs-run-rules conflict only the manager can resolve) and routes to the manager in one step (FIX-FIRST-1).
No new finding at any severity this pass; one cosmetic nit (NIT-1, working-file cite only) and the carried
non-blocking INFO items are listed below.

Reviewed: `git diff 03991d8aa7260178d0bd328d8dad13b285ba5427..HEAD` (HEAD fbac0d8c4d; 32 commits; 6 files,
+1284/-43: tools/measure/agent_gaps.py + tools/measure/__init__.py new (511+1), tools/test_agent_gaps.py new
(372+/0-), REPORT-p0-agent-gaps.md new (197), and the per-task FIX-REPORT/REVIEW-RESULT working files per the
house pattern). Since the last review (206d0ab4c1, twelfth cycle) there is exactly one commit: fbac0d8c4d, a
FIX-REPORT.md rewrite - `git diff --name-status 206d0ab4c1..HEAD` shows FIX-REPORT.md only and `git diff
206d0ab4c1..HEAD -- tools/` is empty, so the tool and test module are byte-identical to the prior cycles'
hand-traced state. Every leg below was re-verified in-worktree this pass, not trusted from the messages.

## Findings

### FIX-FIRST-1 (the only blocking finding, carried) - plan item 3's production run + numbers are deferred by the coder

What the plan requires (PLAN-p0-agent-gaps.md:5): "Run it read-only on mangonel's log (this host, the path
above) and write REPORT-p0-agent-gaps.md with the numbers; also give the exact command for the manager to run on
mortar's log. The rounded p90 is the proposed recent_s." The report half + the exact commands are done (e3e8b733b4,
REPORT §3:91-135: step 0 settles `turn_log`, commands 1-4 cover the mangonel .log, the mangonel records + client
log, mortar, and the pooled one-window run D-027 wants). The run + numbers are not in the report: REPORT:93-99
says so plainly. The deferral is structurally real, every leg re-verified live this pass:

- **The plan-vs-run-rules conflict.** The plan's log is /opt/llm/saguaro/saguaro-qwen4-35b-a3b-ud-q4_k_xl.log
  (PLAN:3); this task's run rules forbid every path outside the worktree (refused AND run-ending; the sanctioned
  venv python the one absolute path). Running the plan's step would end this run with the finding still open -
  only the manager can resolve it. The house precedent records the identical conflict and handling: e43bc40392
  (REPORT-rc1-soak-paul.md, re-read: "the production soak run is the manager's ... the log is in neither the
  worktree nor git history") and tools/qwen4/test_ckpt_reuse_bench.py:2-8 (re-read).
- **No copy of the log in the worktree or git history.** `git log --all --diff-filter=A --name-only -- "*.log"`
  adds only bench/results/*, docs/bench-results/*, ref/card-*, top-level CARD-*.log, serve/testdata/load-*.log
  and the tools/card_tests console logs; `git log --all --diff-filter=A --name-only -- "*turns*.jsonl*"` is empty
  over all history; the on-disk tree holds only the testdata/console logs plus this task's own gitignored
  scratch/agent-gaps/ synthetics.
- **Caveat (a): even with access, the .log would refuse rc 2 on this build.** `grep -c logctx.begin
  serve/server.py` is 0 at HEAD and `git log --first-parent -S logctx.begin -- serve/server.py` is empty (the
  wiring - 9ee849e940, +73/-6 in its server.py change - never landed on this branch's first-parent lineage;
  0fd9d1a05c's own tree carries the call, count 1 re-verified, but is off that lineage). Both real fixtures were
  re-run live through the tool this pass and each refused rc 2 with accurate turn-records guidance, never a
  guessed pairing: serve/fixtures/mangonel-p124q-refusals.txt (15 lines, 2 done, 0 conv-tag matches) and
  serve/fixtures/qwen4-batch-reads-20261205.txt (134 lines, 0 done); stderr names the missing logctx.begin()
  wiring and points at `<stem>-turns.jsonl`.
- **Caveat (b): the numbers can only come from `<stem>-turns.jsonl`**, which needs `"turn_log": true`
  (serve/turn_record.py's turns_file_path :121-124; RING = 1000 at :17) - else enable-and-wait 14+ days or the
  1000-turn `GET /metrics/turns` ring. REPORT §3 step 0 settles which source a host has.

Disposition is the manager's in one step: run REPORT §3's commands on mangonel and mortar, or accept the
e43bc40392 precedent explicitly. Nothing further is owed coder-side; no substitute was invented (fixture or
synthetic numbers as the run's would be false); no PLAN-UPDATE/RCA was created to waive the item (re-verified
this pass: none on disk, `git ls-files` count 0) - correct per the binding rule.

### NIT-1 (cosmetic, working file only, verdict unchanged) - FIX-REPORT.md:58 cites the truncation one line off

FIX-REPORT.md:58 says "the writer truncates every value to 64 chars (conv_meta_text, serve/server.py:3876-3878
- re-read this pass)"; the actual `str(v)[:64]` is at serve/server.py:3879 (def conv_meta_text at :3877). Prior
cycles cited :3877-3879 correctly. Prose in a working file, no code or test touched; cheapest to fix next time
the file is rewritten.

### Carried INFO items - no action owed, reasons re-checked and standing this pass

- **INFO-1** (META_KV_RE, agent_gaps.py:90, can split a value at a later `key=` inside it): pathological at
  worst - only `user-agent` is consumed (agent_gaps.py:199), the writer truncates every value to 64 chars
  (server.py:3879), and the key vocabulary is client-controlled (metadata.*), so no cheap fix disambiguates.
  The key set the regex covers matches every name client_identity() writes (CLIENT_META_HEADERS server.py:3845-3847,
  all lower-case; plus prompt_cache_key/user/metadata.*).
- **INFO-2** (log-mode arrivals carry +/- 0.5 s per gap and read engine-take, not arrival): disclosed at
  agent_gaps.py:17-21,:79-80 and REPORT:71-77; the done line's T is `{el:.0f} s` (server.py:8625) with
  `el = now - my_started` (:8618) and my_started reassigned at :8069 to status["started"] (set :8048-8049 at
  engine-take, after any queue wait) - all re-verified. Record mode (the numbers-bearing path) is exact: the
  record's `time` is the true arrival (stat.queued_at, server.py:8006 = time.time() at :7997, passed at :5651/:5667)
  and `end` is time.time() (:8599/:8636); both unix seconds, rounded 3 dp by turn_record.record - the tool's
  seconds arithmetic (agent_gaps.py:282) matches the schema.
- **INFO-3** (log mode untested against a real tagged log): none exists in tree or history (the tagged era was
  never released - caveat (a) above); the mode refuses rather than guesses, which is the tested, safe behaviour
  (REPORT:194-197).
- **INFO-4** (kind_from_ua's deviations from logctx.client_kind): the plan's ask and disclosed - +hermes
  (client_kind knows no Hermes) and Mozilla -> one web-ui kind (the log carries no Referer, so logctx's
  referer-based strata-web/llama-swap-ui/browser split cannot be reproduced); the uniform `[:24]` (agent_gaps.py:135)
  matches logctx.py:207 and is a no-op on the curl/python/wget/go-http tokens (all < 24 chars, which client_kind
  does not truncate); pinned at test:141.
- **INFO-6** (the FIX-REPORT.md overwrite each cycle): the house per-task pattern; old content recoverable in git.

## Plan conformance (binding; no PLAN-UPDATE/RCA exists, so the items are the plan's four)

| Item | Status | Evidence |
|---|---|---|
| 1. The tool: pair each reply end with the same conversation's next request, computing the gap | **DONE** (8c131eba69) | With the disclosed, evidence-backed adjustment: the plan's own "read serve/qfn_engine.py and server.py to find the identifier logged" lands on NO conversation identity on the done lines in this build (server.py never calls logctx.begin(); the two real fixtures are untagged - re-verified live). The tool pairs by the identity the server does log - the turn records' `conversation` (server.py:5666-5667 passes conv.id, the same number the conv line prints at :6022) - and refuses rc 2 rather than guess with reused slot numbers. Pairing code re-traced: record gap = next record's `time` minus this `end` (agent_gaps.py:278-287, :282), log arrival = next done's stamp minus its own duration (:254), bench turns out (:216), conversation-less counted and skipped (:273-275), negatives counted and skipped (:256-258,:283-285), --finish narrows both modes (:244,:270). All pinned by tests. |
| 2. p50/p90/p99 + n per model family and per client kind, over the last 14+ days | **DONE** | Percentile body byte-identical to soak_report.py:289-299 (diff-verified: only the docstring differs; pinned equal by test:154-157); `--days` default 14 per input (agent_gaps.py:496-497, window back from the newest gap's end :428-431); per-family from the record's `model` / the log stem (family_of :107-117), per-kind from the User-Agents or the route (kind_from_ua :120-135, kind_from_api :138-141); several inputs pool (59feef6f1c); `--json` carries each input's raw gaps for cross-host pooling (:439,:467-470). |
| 3. Run it read-only on mangonel's log, write the report with the numbers, give the manager's exact mortar command; rounded p90 = proposed recent_s | **Report + commands DONE** (e3e8b733b4, REPORT §3) / **run + numbers MISSING - deferred by the coder** | FIX-FIRST-1 above. The proposed-recent_s rule itself is implemented and pinned: the POOLED p90 rounded UP to 30 s (propose_recent_s :321-326, `math.ceil`; 89->90, 90->90, 90.1->120 pinned test:159-164). |
| 4. CPU tests with a synthetic log | **DONE** (bc66820c23, 59feef6f1c) | Re-run green in this review: `TMPDIR=scratch /opt/llm/saguaro/.venv/bin/python -m unittest tools.test_agent_gaps` - Ran 24, OK (0.049 s), CPU only, one module. The module is entirely new in the diff (372+/0-): no test changed from "answered" to "refused/fails", no weakened assertion (REVIEW-BRIEF.md:12) - the only assertion change over the range is the one added pin (test:141, INFO-2's truncation). Hand-traced this pass: the tagged fixture's gaps 4/80/195 s and the records fixture's 7/32/90/95 s are arithmetically right against the fixtures as written; the window, pooling and refusal tests pin the shapes. |

## Other checks (all clean)

- **Generated file / server / engine untouched**: `git diff --stat 03991d8..HEAD -- serve/ engines/` is empty;
  serve/qfn_engine.py never engaged (no server code changed); the diff is purely additive over tools/ + the
  task's working files.
- **Feature OFF unchanged**: nothing outside tools/measure/agent_gaps.py, tools/measure/__init__.py and
  tools/test_agent_gaps.py imports or names the tool (grep over serve/ engines/ tools/: no other hits) - the
  byte-identical-paths requirement holds by construction.
- **Locks / threads / stdout**: single-threaded read-only CLI - no threading import, no locks, no engine, no
  server; opens only argv-given paths, `"r"` mode, never writes (agent_gaps.py:175,:207); stdout report and
  stderr refusals are sequential prints, no interleaving surface.
- **The shapes it reads match the writers**: DONE_RE byte-identical to soak_report.py:67-68 and matching
  server.py:8625-8626's print (incl. the expert-cache suffix and cancel=True/False); TAG_RE matches logctx.tags()'s
  output shape (logctx.py:64-75); NEWCONV_RE matches server.py:6022's line; STAMP_RE matches logctx.stamp's
  format (logctx.py:29-33, ms optional); the conv tag is a prompt-history key (logctx.py:149), not the
  conversation id, and the tool correctly refuses to join it with the client-log ids - the positional
  `--client-log` pairing (i-th with the i-th .jsonl, :448-451, validated :504-506) is sound.
- **Hygiene**: `git diff --check` clean over the range; py_compile clean on all three tool files; `--help` rc 0;
  no secrets (scan's only hits would be the word tokens in log-shape docs); the added code's only absolute-looking
  strings are a docstring example (agent_gaps.py:13) and a synthetic record field (test_agent_gaps.py:82), neither
  opened; 32 commits all named-path, no attribution lines (grep over the range's messages: 0); PLAN stays
  untracked past the shared exclude, REPORT/FIX-REPORT/REVIEW-RESULT tracked past it (the house way); scratch/
  gitignored.
- **Tests really exercise the change**: the 24 tests run the tool's own main()/readers/pairing over synthetic
  logs and records (both stamp forms, family, kinds incl. Hermes/browser, meta values-with-spaces, the pinned
  percentile and rounding, log-mode pairing + refusals + table + --json, turns-mode pairing + kinds join +
  filters + refusals + window, pooling, the refused-input-beside-a-good-one rc 0 path) - matching REPORT §4.

## GPU tests left to the manager

**None.** REPORT §5 stands: this task is a CPU-only, read-only log/records tool - no engine build, no card run,
no nvidia-smi load, nothing owed on any card. The one deferred run is FIX-FIRST-1's production measurement - a
CPU read of a file outside the worktree, the manager's, exact commands in REPORT §3.

## Review lint

tools/review_lint.py and plans/arch-next/SPEC-saguaro.md are not on this branch (verified absent this pass), so
the lint could not be run here; this review is written to satisfy its shape - verdict line first, findings by
severity, the plan-conformance table with every item marked, the Rules checked line.

Rules checked: none touched.