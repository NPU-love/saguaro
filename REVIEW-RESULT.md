# REVIEW-RESULT - p1-behaviour-tests-a (seventh pass, over the pass-7 fix report)

Verdict: FIX-FIRST

Scope reviewed: `git diff 03991d8aa7260178d0bd328d8dad13b285ba5427..HEAD` (28 commits, ea9287a376..4b5a2f1765 -
the original job, the fix pass, the six review passes and the fix reports between them) against
PLAN-p1-behaviour-tests-a.md, REPORT-p1-behaviour-tests-a.md and FIX-REPORT.md. Since the sixth-pass review
(e9a1547f03) exactly one commit touches the tree - 4b5a2f1765, FIX-REPORT.md rewritten (104+/91-), docs only;
no test, tool or product code changed, and I re-verified the product tree is byte-identical (empty diff for
serve/qfn_engine.py, serve/server.py, saguaro.py, tools/maya_bench.py, serve/web/, include/, engines/, src/,
configs/, docs/; serve/qfn_engine.py's diff over the whole range is 0 lines, so the generated-file rule - changed
only via its source + generator - holds vacuously and no extract_qfn_engine.py run is due). The whole diff
touches 11 test files and the agent reports only; the feature-OFF path is unchanged by construction (no product
code, byte-identical paths).

The sixth-pass verdict was FIX-FIRST on plan conformance alone, classified there as a manager decision, not
coder work: the Ken PLAN-UPDATE that VER-6 requires for a deferral (ref/SPEC-saguaro.md:293), or a green-light of
the bench-pipeline harness. Neither has landed since - no PLAN-UPDATE file exists anywhere in the tree (git
ls-files re-searched this pass), ref/DECISIONS.md carries no entry for this job (its latest, D-039, is the
unrelated round-4 sign-off), and the coder's pass-7 FIX-REPORT (4b5a2f1765) re-states both decision paths for the
manager without faking either or building the harness un-green-lit, which is correct. Per the brief's binding
clause - and VER-6 itself - a required item missing or "deferred" is FIX-FIRST whatever the reason given, so the
verdict carries: FIX-FIRST. This pass re-verified the fix report's ground facts independently (below), re-ran all
11 named modules at this HEAD, and found no new finding of any severity. Everything an unattended coder run can
do is done and re-verified; the remaining gap is exactly the manager decision, restated in "What the fix needs".

Rules checked: none touched

(The diff is test-only; no SPEC product rule's behaviour changes - VER-1/VER-3 are not engaged: re-verified no
@rule markers, no spec.lock and no tools/spec/ anywhere in the tree (P0 item 1 not landed), no test changed from
"answered" to "refused/fails", no assertion weakened. The brief's plans/arch-next/SPEC-saguaro.md and
tools/review_lint.py do not exist in this tree; the spec's process rules live in ref/SPEC-saguaro.md, where VER-6
(:293) is the binding clause applied in this review's conformance table below.)

## Plan conformance

The plan (PLAN-p1-behaviour-tests-a.md:1) names no PLAN-UPDATE or RCA as binding; it cites ref/PLAN-migration.md
P1 item 7 (ref/PLAN-migration.md:134, "The ~45 source-text tests become behaviour tests (M x2)" - the -a/-b split
this job is the first half of). Item 2's parenthetical "(the serve/ and tools/ ones)" reads on the SUBJECT code
the pin guards (every listed test file already lives under serve/ or tools/, so a file-location reading would
leave -b nothing to do): -a converts pins over serve/ and tools/ code, -b takes the engine-side pins, which item
8's gpu::fake/saguaro-fake is what makes convertible. I review under that reading, as the second- through
sixth-pass reviews did; if the manager meant otherwise, every engine-side row of REPORT section 1 becomes an
item-2 obligation and the gap widens, not narrows.

| Plan item | Status | Evidence |
|---|---|---|
| 1. List every test that asserts on SOURCE TEXT (greps/regexes over .py/.cpp/.cu files instead of running code); expect ~45 | DONE (ea9287a376; counts corrected by 5b7f91aa1e, b047b3ca68) | REPORT section 1: 56 rows / 62 test methods counted literally (28 serve/ + 28 tools/; row 26 carries two, row 52 six), 53 pure source-text methods once the hybrids (4, rows 29-32) and the lints by design (5, rows 3/34/35/49/53) are set aside - against the plan's ~45 estimate, the excess being the engine-side family. Counts re-derived in earlier passes from the tree (row 26's two at serve/test_turbo.py, row 52's six at tools/test_crash_trace_page_parity.py); the tree is unchanged since. |
| 2. Convert the first half (the serve/ and tools/ ones) into behaviour tests that run the code with fakes; each converted test keeps its @rule tag | PARTIAL - the deferred part is FIX-FIRST | Done and re-run green this pass: 14 conversions/deletions - serve/test_read_heartbeat.py (2 pins deleted, covered - item 3), serve/test_read_rate.py (3: real _admission_wait counting view with the pump putting through it while it stands, :610-655 with the saw_view assertion; real Service request path over the positional hook; real driver over canned lines), serve/test_dashboard.py (new Node render of MonitorPage asserting the page's own compact() figures and the Prefill slot's "-" off live.read_states, :2047), tools/test_engine_env_names.py (host-compiled TU against the real saguaro_env.hpp looping five names - DS4_READ_HELP, DS4_BORROW, HY4_HOT, HY4_SLOT_GB, GLM_SPLIT - plus an unset name, :48), tools/test_setup_clangcl.py (real --check flow, PC check faked), tools/test_tuning_doc.py (real --help parser), tools/test_bench.py (real maya_bench.start_command), tools/test_direct_read.py (host-compiled real DirectGgufReader over a real file, both refusal paths), tools/test_page_check.py (Node render + the real app.js route()), tools/card_tests/test_page_load.py (Node render + the check's own missing_panels), tools/test_update_cli.py (the real mock server started over a saved/restored stale-stamp fixture). The @rule-tag clause is vacuous: no @rule markers, no spec.lock, no tools/spec/ exist in this tree (P0 item 1 not landed - re-verified this pass); docstrings and conversion notes carry the history. MISSING/DEFERRED: rows 45-47 - the three bench-orchestrator getsource pins over saguaro.py's bench()/bench_compare() (tools/test_bench.py:1114, tools/test_bench.py:1176, tools/test_maya_bench_compare.py:74; "maya" is saguaro.py per tools/test_bench.py:17 and tools/test_maya_bench_compare.py:18) - and the lints by design (rows 3/34/35/49/53: the network scan, the w4a8 config scan, the bare-env-name scan, the port-pin scan, the switch-classification audit). The coder deferred both, with reasons; per the brief's binding clause a deferred required item is FIX-FIRST whatever the reason. |
| 3. Delete a source-text test only when its behaviour test exists | DONE (03042be156) | Re-verified this pass from the diff: it removes exactly six `def test_` lines - two outright deletions, both covered by named behaviour tests (DriverReadLive, serve/test_read_heartbeat.py:63, runs the real QfnEngine._rhb over fake lines; LiveEverySecond, :241, runs the real Service.metrics() over fake beats; the monitor.js half by serve/test_dashboard.py:2047) - and four in-place conversions to stronger behaviour tests (the old pin names replaced, not removed: serve/test_read_rate.py, tools/card_tests/test_page_load.py, tools/test_direct_read.py, tools/test_update_cli.py). No other source-text test was deleted. |
| 4. REPORT-p1-behaviour-tests-a.md: the full list, which were converted, which remain for -b, "Rules checked" | DONE | REPORT sections 1-6: the full list (section 1, with dispositions and the -b worklist), the conversions with commits (section 2), the run results (section 3), "Rules checked" (section 4), GPU-tests-owed (section 5: none - nothing CUDA/HIP-built, no engine, no nvidia-smi), open questions for the manager (section 6). The pass-7 FIX-REPORT (4b5a2f1765) maps every sixth-pass finding to what changed or why not, and I verified its ground facts (below). |

No PLAN-UPDATE or RCA is named by the plan as binding, and none exists in the tree (re-verified: glob and
git ls-files, zero matches; ref/DECISIONS.md's latest entry D-039 is the unrelated round-4 sign-off).

## Findings

### FIX-FIRST

F1' (carried, unchanged from passes 2-6; ground facts re-verified this pass): plan item 2's deferred part.
Rows 45-47 (tools/test_bench.py:1114, tools/test_bench.py:1176, tools/test_maya_bench_compare.py:74 - three
inspect.getsource pins over saguaro.py's bench_compare/bench orchestrators) and the five lints by design remain
source-text tests in serve/'s and tools/'s scope without a PLAN-UPDATE recording the deferral or a green-light
of the harness alternative. The harness alternative's risk is real on this box, as the coder states and I
re-verified: bench() (saguaro.py:7656) and bench_compare() (:7886) in the 15,455-line file call MB.machine_quiet
(:7711), S.amd_gpus()/S.intel_gpus()/S.gpus() (:7745, a second intel path :7750), MB.run_session (:7765/:7936),
MB.LearnedState (:7916), MB.summarize (:7769/:7957) - a missed mock among the ~15 is a real GPU probe on this
card-serving box, which this job is barred from; the lints are repo-wide scans whose job IS reading source text
(REPORT section 6 item 2 itself moves them to the P1 items 9/11 machinery). What the fix needs is below - a
manager decision, not coder work. The pass-7 FIX-REPORT additionally notes two blockers that would make an
un-green-lit harness unverifiable within a coder run even if green-lit informally: rows 45-47's subject
(saguaro.py) sits at the repo root, so its scope is unsettled without the PLAN-UPDATE, and
tools.test_maya_bench_compare is not among the eleven named modules this job may run.

### Nits / observations (waived, no action owed - carried)

N2 (waived again): three new harnesses use the OS tempdir (tempfile.TemporaryDirectory() without dir=) instead
of scratch/ - standard repo-wide practice (the pass-7 fix report counts 589 bare uses against 26 with dir=
repo-wide), self-removing tiny files; changing dir= would touch three test files and force re-running 128 tests
for a waived consistency note.
N3 (waived again): the started-server test borrows build/MAYA-BUILD.json as its stale-stamp fixture - re-verified
this pass: the fixture is saved and restored in a finally block, the test removes it, and build/ does not exist
after my run of tools.test_update_cli.
N4: fixed (b047b3ca68) - the REPORT's counts are literal and self-consistent (56 rows = 62 methods, 53 pure);
nothing owed.

## This pass's verification (all independent, this HEAD)

- Since the sixth-pass review exactly one commit (4b5a2f1765) and it is docs only; product tree byte-identical
  (0-line diff for every product path listed above; serve/qfn_engine.py untouched over the whole range).
- All 11 named modules re-run one at a time, CPU only, with /opt/llm/saguaro/.venv/bin/python; counts match
  REPORT section 3 exactly: serve.test_read_heartbeat 17 OK, serve.test_dashboard 103 OK, serve.test_read_rate
  35 OK, tools.test_engine_env_names 8 OK, tools.test_setup_clangcl 29 OK, tools.test_tuning_doc 3 OK,
  tools.test_bench 80 OK, tools.test_direct_read 6 OK, tools.test_page_check 13 OK, tools.card_tests.test_page_load
  35 OK (1 skipped - the pre-existing sandboxed-browser RealStaticPage skip, environment-dependent),
  tools.test_update_cli 53 OK. build/ gone after test_update_cli; the tree is clean after the runs; scratch/ holds
  nothing but is available and gitignored.
- FIX-REPORT ground facts re-verified from the tree, not taken on trust: the three getsource pins stand at the
  cited lines (read in place); no PLAN-UPDATE anywhere (git ls-files); DECISIONS' latest is D-039 (unrelated);
  saguaro.py 15,455 lines with bench():7656 / bench_compare():7886 and the eight cited card-touching call sites
  (:7711, :7745, :7750, :7765, :7769, :7916, :7936, :7957) all re-read at the lines cited.
- Conversions spot-verified to run real code, not text: serve/test_read_rate.py:610-655 (the pump thread puts
  through eng.slot_q[slot] WHILE the _ReadCounted view stands - saw_view asserts it, fails loudly if the timing
  breaks - then the 5000 count and the queue-restoration assertions); serve/test_dashboard.py:2047 (the page's
  own compact() figures rendered under Node over the real preact, and the Prefill slot's "-" off live.read_states
  with a prefill_tok_s present, so it can only come from the read_states consumption); tools/test_engine_env_names.py:48
  (the host-compiled fixture loops the prefixed-answers/bare-never-answers guarantee over five names and checks an
  unset name answers nothing); the two deletions covered by DriverReadLive (:63) and LiveEverySecond (:241), both
  re-checked to stand.
- No weakening (VER-3): every conversion runs strictly more code than the pin it replaces; no test changed from
  "answered" to "refused/fails"; the two deletions are covered (item 3 above).
- No locks introduced (test-only diff; the pump-thread test uses a thread and an Event, no nested acquire of a
  non-reentrant lock); no stdout line interleaving introduced (the new tests' subprocess output is captured, not
  interleaved into a shared stdout); no paths outside the repo (the stale-stamp fixture is build/ inside the
  worktree, gitignored, removed with the test); no secrets.
- No GPU: nothing built with CUDA/HIP, no engine run, no nvidia-smi; the host C++ compiler and Node only.

## What the fix needs

A manager decision, not coder work - unchanged from the second, third, fourth, fifth and sixth passes. Either:

1. Ken's PLAN-UPDATE (VER-6, ref/SPEC-saguaro.md:293) recording the deferral - rows 45-47 and the lints by
   design re-scoped out of item 2's "first half" (the bench-orchestrator pins' subject, saguaro.py at the repo
   root, is arguably neither serve/ nor tools/ code in the sense the parenthetical reads, and the lints are the
   P1 items 9/11 machinery's future property); with that recorded, the job is MERGE. Or:
2. A green-light of the bench-pipeline harness as its own job: ~15 module-level mocks over saguaro.py's bench()/
   bench_compare() with EVERY card-touching path (S.gpus()/amd/intel, MB.machine_quiet, the run_session/LearnedState/
   summarize pipeline) mocked before any run on this card-serving box, and tools.test_maya_bench_compare added to
   the runnable set (it is not among the 11 modules this job runs).

The coder cannot issue either: an unattended run cannot obtain a Ken sign-off, cannot fake a PLAN-UPDATE, and
must not build or run the harness un-green-lit on this box. The pass-7 FIX-REPORT (4b5a2f1765) states both paths
accurately for the manager. With either recorded, no code defect stands between this job and MERGE.

## GPU tests owed to the manager

None from this job or pass: nothing was added, built or run with CUDA/HIP; no engine was run; no nvidia-smi was
invoked. The engine-side pins listed "remains for -b" in REPORT section 1 (rows 1, 2, 6-17, 23-26, 33, 39-41,
48, 51, 52, 54) are the ones that need a runnable engine (P1 item 8's gpu::fake / models/fake / saguaro-fake) or
a card; they were not touched and are -b's share. If the bench harness is green-lit, it must mock every
card-touching path before running on this box.

Rules checked: none touched