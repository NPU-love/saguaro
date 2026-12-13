# REVIEW-RESULT - port-session-ladder (Strata #4306+#4307 session ladder + unload, the 1.3.8 shortlist-138 §3 port)

**Verdict: MERGE-WITH-NITS.**

Scope: REVIEW-BRIEF.md:2 names `git diff cde67168cba1de508992100b75664a22f5af2f84..HEAD` - one commit,
`2178b985c6` (the REPORT, 1 file, +84; named-path commit, no attribution trailers).  Read-only against
PLAN-port-session-ladder.md and REPORT-port-session-ladder.md.  The task landed no code: the coder applied the
plan's audit gate ("audit our tree at the cited file:line first; if it does not apply, say so in the report and
stop") and the audit holds under independent re-verification - every serve-side anchor both PRs modify or assume
is absent from this tree, the diffs' context does not exist here, and the PR's own test trio cannot even import
against `serve.server` as it stands.  **No correctness bug** (nothing was changed to break); the report is
accurate where it matters and the plan's stop branch is the correct outcome.  One NIT (an over-broad "only
parser" claim, REPORT-port-session-ladder.md:21 - the scoped conclusion unaffected) and four INFO observations;
nothing blocks.

## 1. The range

`git diff --stat cde67168..HEAD` = REPORT-port-session-ladder.md only (+84).  `serve/qfn_engine.py` untouched
(the generated-file rule moot and honoured, §4).  The base `cde67168cb` is the slot-picture-saves REVIEW-RESULT
commit, carrying the pair `2b2a634c54`/`b32b7327ae` and its review, as REPORT:3 says; VERSION reads 1.3.7-rc1;
serve/server.py is 12,914 lines (REPORT:17).  The precedents the report cites all exist as commits: `0036660daa`
(port-start-total-ngram, the report-only outcome), `71196241f8`/`99299d98a6` (the batch-window-slots audits on
this same base), `3b064de7d9` (the generator-pair deletion behind the qfn_engine.py-is-the-source finding).

## 2. The audit re-verified - the absences

Re-ran the greps over serve/ + tools/ myself; every absence the report claims is real:

- **No `ConvCacheLog` class, no `drain_events`, no `request_trace`, no `slot_save_path`, no `ensure_loaded`, no
  `encode_prompt`, no `begin_request`, no `restore_after_load`** - 0 hits in any serve/*.py or tools/*.py.  The
  only hits for ConvCacheLog are the comment references the report names and cites exactly:
  serve/server.py:1683, :1695 and serve/engine_stats.py:147 ("as ConvCacheLog").
- **No `serve/server_parts/` package**; our `SessionRefused` lives only at serve/qfn_engine.py:393 (the class the
  PR's `register_refused_class` would have registered).
- **No `engines/qfn/serve/`, no `tools/saguaro/extract_qfn_engine.py`** - the brief's generated-file rule has no
  generator pair in this tree; serve/qfn_engine.py:3 declares "This file is the source: edit it directly"
  (same finding the int-137a/b reviews recorded, via `3b064de7d9`).
- **No `docs/DETAILS.md`** (docs/ carries the diverged set); **no `serve/test_monitor.py`, no
  `serve/test_session_save_retry.py`, no `serve/test_session_ladder*.py`** - the PR's test fixtures and the PR's
  own trio are all absent (ls fails on each).
- **No bare `POST /unload` endpoint** - ours are `/models/unload` (serve/server.py:10315, llama.cpp-style) and
  the Ollama `keep_alive=0` path calling `svc.unload()` (serve/server.py:9774); no `/v1/unload` either.
- The cited structures on our side all resolve at their lines: `ensure_engine` serve/server.py:4514, `unload`
  :4714, `start_idle_unload` :4754, `metrics` :6476, `CLIENT_META_HEADERS` :3820, `client_session()` :3869-3875
  (the sid chain `x-session-id` -> `x-session-affinity` -> `prompt_cache_key` at :3874, parent
  `x-parent-session-id`), the engine's `--session-dir` folder comment :6111 + the file-cache panel read :6222,
  `_tls`/`embeddings` at :1792/:4130/:12125 (no `request_trace` twin).  Engine-side: `session_file()`
  serve/qfn_engine.py:3246 (the SAVE/RESTORE actor the ladder's `_engine_save`/`_engine_restore` would drive),
  `clean_stale_session_tmp` :245-253, the generic INFO parse into `engine.info` at :1092/:1194/:1405-1412, the
  `sess_json=`/`sess_event=`/`ctx_source=` stdout notes :1518-1558/:1538-1546; generate.cpp:1247 (the
  `--conversation-cache-mib` help), :3623-3631 (parsing, `auto` = shared pool), the `conversation cache:` event
  lines :13361-13596 (skip parking :13361, dropped :13370, retained-K/V :13394), :23403, :25055, and the
  `conversation_cache_mib=` INFO emission at generate.cpp:15552.
- The report's narrow claim that our serve parses none of the engine's `conversation cache:` stderr lines holds:
  a tree-wide grep finds the parsers only under tools/ (see NIT-1 for the full list) - serve/server.py's
  "conversation cache" mentions are comments or the DONE-line's reused field (_parse_done, serve/server.py:2341),
  not the stderr event lines; the `sess_event=` notes qfn_engine.py does consume (:1556, humanised by
  `session_event_text` :836-889) are the --session-dir channel, which the report lists separately (§3) and which
  is not the ladder's intake.
- serve/web/monitor.js:1-10 is the Preact app (imports preact.js/state.js/lib.js) - not the PR's vanilla-JS
  control() context; serve/test_server.py:26 imports the different-suite symbols and its unload test is
  `test_unload_waits_for_a_running_request` (:3124).

## 3. The PR diffs re-verified (scratch/, git-ignored via .gitignore:22)

The fetched diffs match the report's descriptions exactly:

- `scratch/pr4306.diff`: 7 files as listed (docs/DETAILS.md, terminal/serve/server.py,
  server_parts/engines.py, session_ladder.py new, the three test files new); +2908/-3 after the 7 file headers
  (raw +2915/-10); server.py +216/-3 (raw 217/4); session_ladder.py `@@ -0,0 +1,888 @@` (888 lines); the tests
  795/512/474 lines.
- `scratch/pr4307.diff`: 10 files - the 7 above plus test_monitor.py, test_server.py, web/monitor.js; +3656/-17
  after headers (raw 3666/27).
- Every upstream line citation in REPORT §2 resolves against the hunk headers: server.py hunks at 4633
  (__init__), 5450 (ensure_loaded), 5596 (unload), 5830 (metrics), 5982 (encode_prompt), 6596/6703/7081 (the
  _run hooks), 8492 (_post), 10422 (main()); test_monitor.py `@@ -226,6 +226,21 @@`; the POST /unload ?wait=
  409-with-message/503-on-EngineDied behaviour and the monitor.js controlLabel//unload?wait=240 hunks are in
  pr4307 (DETAILS hunk, test_monitor.py:1594-1604, test_server.py self.req("/unload?wait=1") hunks).
- The import-failure claim holds: test_session_ladder.py does `from serve.server import ConvCacheLog` and
  `ladder_config_of`; test_session_ladder_lifecycle.py does `from serve.server import ByteTokenizer, Service` plus
  `svc.restore_after_load` semantics and imports from test_session_ladder_wiring; test_session_ladder_wiring.py
  does `from serve.server import ..., SessionRefused, serve` and drives "the serve(svc, port=0) fixture of
  serve/test_monitor.py" and "the recording-mock engine idiom of serve/test_session_save_retry.py" (diff lines
  1823/1858/2021/2130/2132/2518/2628-2631/2651).  None of those symbols or fixture files exist here - the trio
  fails at import against our tree, so a module-only port could not ship green either.
- `register_refused_class(SessionRefused)` is in the engines.py hunk (diff :389-397); the `restore_after_load`
  warm-resume hooks and the `conversation_cache_mib()` spawn-args park-budget reader (diff :141-161) are as
  described - the engine arg and INFO key they read are already ours (§2).
- The x-opencode-session-id subagent fix lives entirely inside the PR's session_ladder.py (SESSION_HEADERS at
  diff :452-458, inside the 407-1300 section) - REPORT:79's "no server-side hunk to port" is correct; our
  client_session's order is verified at serve/server.py:3874.

## 4. The brief's checklist

- **Correctness bugs:** none - the range is the report alone; the audit's reasoning (anchors gone, diffs cannot
  apply, re-anchoring would be a redesign, the standalone module would be dead code with un-importable tests)
  re-verifies at every step (§2-§3).  The plan's "port only what applies" reaches nothing; the stop branch fired
  correctly.
- **Feature OFF unchanged:** trivially - no code path was touched, so every path is byte-identical; no
  output-changing surface, so no default-off switch is owed (REPORT:63).
- **Locks / threads / stdout interleaving:** moot - no code, no new lock, thread or output line.
- **Generated file:** serve/qfn_engine.py untouched (diff stat = the report only); the brief's rule names
  engines/qfn/serve/server.py + tools/saguaro/extract_qfn_engine.py, neither of which exists in this tree;
  qfn_engine.py:3 declares itself the source - the report discloses the rule as moot and honours it (REPORT:57),
  consistent with the int-137a/b precedent.
- **Tests that really exercise the change:** vacuous (no change); the plan's off-card clause names
  tools/check_non_linux.py, which I re-ran (§6) - green, reproducing REPORT:68 exactly; nvcc/hipcc
  -fsyntax-only moot (no GPU code changed).  The strongest available check - that the PR's own tests cannot load
  against our tree - is verified (§3).
- **No paths outside the repo, no secrets:** the committed report greps clean (no /tmp, /opt, /data paths); the
  scratch PR diffs are git-ignored; PLAN-port-session-ladder.md and REVIEW-BRIEF.md are untracked and named by
  the shared info/exclude (:1190 and :41, verified with git check-ignore -v); the report's force-add claim
  verifies - info/exclude names REPORT-*.md at :28 and REVIEW-RESULT.md at :42 (both confirmed with
  --no-index probes).  No credential-shaped content anywhere in the range.

## 5. Findings

**NIT-1** (report accuracy, no conclusion changes): REPORT:21's "the tree's only parser of those lines is the
standalone tool tools/qwen4/restore_check.py:192-193 (`PARKED_LINE`/`RESTORED_LINE`)" is over-broad.  A
tree-wide grep finds a second parser of the same `conversation cache:` line family - tools/soak_report.py:98
(`REUSE_RE`, the "retained K/V reused for X of its Y tokens" lines generate.cpp:13394 writes) with its fixture
tools/test_soak_report.py:32 - plus the shell consumer tools/card_tests/park.sh, and restore_check.py carries a
third pattern at :194 (`BUDGET_LINE`) beyond the cited :192-193.  All are standalone tools/tests, never serve
intake, so the scoped claim (our serve parses none of them; the ladder's `drain_events` intake has no source
here) is unaffected - but the "only parser" phrasing should read "the parsers are standalone tools
(restore_check, soak_report), never serve-side".  Same class as the batch-window-slots review's NIT-2 (safe but
unnamed sites).

**INFO-1** (citation convention): REPORT:40-41's "(diff lines 523/558)" and "(diff line 721)" count from the
section's `diff --git` header line; the new file's own line numbers are 517/552/715 (extracted and counted from
scratch/pr4306.diff).  Internally consistent under the report's stated convention, substance verified - recorded
so the next reader does not hunt six lines.

**INFO-2** (unverifiable detail): PLAN:3 says the branch is "16+11 commits"; REPORT:10 says #4306 is 17 commits.
Commit counts and head shas are gh-api metadata, not present in the stored diffs, so neither number is locally
checkable; harmless either way.

**INFO-3** (estimate drift): REPORT:21's "class ConvCacheLog (~:670)" vs the hunk header `@@ -697,6 +702,14 @@
class ConvCacheLog:` (scratch/pr4306.diff:52) - the "~" estimate resolves to the touched region, and every other
upstream line citation in §2 matches its hunk header exactly (§3), so the audit's anchoring is sound.

**INFO-4** (the report's own manager observations stand): REPORT:78-80 are verified and correctly scoped - the
"adaptation, not a port" framing for a future ladder (new serve-side intake over the engine's cache lines;
engine-side dependencies already ours), the client_session() labelling observation (serve/server.py:3874,
no server-side hunk in the PRs), and the upstream test_lifeline.py noise (not locally checkable, disclosed).

## 6. Runs (this review)

The plan names tools/check_non_linux.py off-card; I ran it once, CPU-only, nothing executed, no GPU touched:

- `python3 tools/check_non_linux.py` - **rc 0**: "30 of 31 source(s) checked (the Linux and non-Linux worlds
  compile and define the same strata:: symbols), 1 skipped"; the skip is the tool's own named one
  (engines/qfn/src/core/mtp.cpp: includes ggml.h, no llama.cpp checkout - third_party/llama.cpp confirmed
  absent).  Reproduces REPORT:68 exactly; log at scratch/review-check-non-linux.log.

No test module was run beyond it: the plan's "the touched module's tests" is vacuous (no module touched) and
the upstream ladder trio cannot import here (§3).  nvcc/hipcc -fsyntax-only moot (no GPU code changed).  No GPU
of any kind: no engine run, no CUDA/HIP test binaries, no nvidia-smi.

## 7. Card list for the manager

**Nothing owed** - no code changed, no engine behaviour changed, so no card run follows from this task; the
report's §6 position ("nothing new owed", with tools/card_tests/save_restore.py as the unchanged baseline a
manager may run for the resume goal's current state) verifies sensible - the file exists as named.  The engine's
own session save/restore paths were last exercised on the slot-picture-saves task's card list, which this range
does not touch.

## 8. Hygiene

This review ran read-only in the worktree: relative paths only, no cd, no git stash, no git add -A, no
sub-agents, no questions asked, no GPU.  The only execution was the plan-named CPU check (§6).  REVIEW-RESULT.md
is the only file written and committed - it is tracked (it names this task's review on top of the
slot-picture-saves one, whose content stays in history at cde67168cb), the shared info/exclude naming it at :42
verified with a --no-index probe, the house way; nothing else edited or committed; no attribution trailers.
Scratch files (the fetched PR diffs, this review's check log) live under git-ignored scratch/.  No out-of-repo
path read, listed or written; no secrets.
