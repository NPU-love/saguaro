# REVIEW-RESULT.md - pass 10 review of p1-behaviour-tests-a

FIX-FIRST (plan conformance only; the same manager decision the second through ninth passes owed, unchanged).
No code defect stands between this job and MERGE. Read-only re-review of
`git diff 03991d8aa7260178d0bd328d8dad13b285ba5427..HEAD` (36 commits: the original job, the fix pass, and the
review/fix-report passes between them; HEAD = 6dec536421, the coder's pass-11 fix report) against
PLAN-p1-behaviour-tests-a.md, REPORT-p1-behaviour-tests-a.md and FIX-REPORT.md.

Since the pass-9 review (159f8f1a57) exactly two commits touch the tree - 91a016e8e7 (N6 fix: REPORT section 3's
results table folded from 12 rows to 11, the duplicated tools.test_engine_env_names row merged into its
existing one, verified: the table now carries 11 rows, one per module, counts unchanged) and 6dec536421
(FIX-REPORT.md rewritten) - both docs only. The product tree is byte-identical (0-line diff for
serve/qfn_engine.py, serve/server.py, saguaro.py, tools/maya_bench.py; empty diff for serve/web/, include/,
engines/, src/, configs/, docs/, tools/saguaro/; the generated serve/qfn_engine.py untouched, no generator run
due).

## Verdict

**FIX-FIRST** - on plan item 2 alone, per the brief's binding clause: the coder deferred rows 45-47 (the
bench-orchestrator getsource pins in tools/) and the five lints-by-design without the Ken-signed PLAN-UPDATE
the second-pass review's FIX-FIRST required, and no PLAN-UPDATE or DECISIONS entry exists anywhere in the
tree (re-checked this pass: `git ls-files` and a glob both zero matches for PLAN-UPDATE; ref/DECISIONS.md
re-read - its latest entry is D-039, 2026-12-15, the unrelated round-4 sign-off). Every other checked item is
done.

## Plan conformance (binding)

| PLAN item | Status | Evidence |
|---|---|---|
| 1. List every source-text test (expect ~45) | done | `ea9287a376` (step 1), completed by the fix passes: REPORT section 1, 56 rows / 62 methods counted literally, 53 pure once the 4 host-compile hybrids and the 5 lints-by-design are set aside. N4 (b047b3ca68), N5 (dc7e23a5ab) and N6 (91a016e8e7) count/consistency fixes all verified present. |
| 2. Convert the first half (serve/ and tools/) into behaviour tests; keep @rule tags | **MISSING (deferred by the coder) - FIX-FIRST** | Every serve/ and tools/ test that can run today without an engine is converted (REPORT section 2; each conversion spot-verified below to run real code). But rows 45-47 - tools/test_bench.py:1114 and :1176 over `maya.bench_compare`/`maya.bench`, tools/test_maya_bench_compare.py:74 (`maya` is saguaro.py per the `import saguaro as maya` at tools/test_bench.py:17 and tools/test_maya_bench_compare.py:18, both re-read) - and the five lints-by-design (rows 3, 34, 35, 49, 53) remain deferred, with no PLAN-UPDATE or DECISIONS entry accepting the split. The @rule-tag half is vacuous: no @rule markers, no spec.lock, no tools/spec/ anywhere in the tree (re-checked: `git ls-files` zero matches for each). |
| 3. Delete a source-text test only when its behaviour test exists | done | The diff removes exactly six `def test_` lines (counted in code only): two outright deletions (serve/test_read_heartbeat.py's driver and server pins) covered by DriverReadLive (:63, drives the real QfnEngine._rhb over fake RHB lines, solo vs per-slot) and LiveEverySecond (:241, drives the real Service.metrics() over fake beats, asserts read_states and the row's read_stage/read_done/read_new/read_reused) - both re-read this pass and confirmed to cover what the deleted pins stood for; four in-place conversions, each renamed test present and running the real code (serve/test_read_rate.py:613 pump-through-view with the saw_view assertion and :660 the positional hook, tools/card_tests/test_page_load.py:453, tools/test_direct_read.py:176, tools/test_update_cli.py:1088), plus one new test (serve/test_dashboard.py:2047). No source-text test deleted without a behaviour test; no assertion weakened; nothing went answered -> refused. |
| 4. REPORT: full list, converted, remaining for -b, "Rules checked" | done | REPORT sections 1-6, updated through the fix passes; section 4 carries "Rules checked"; section 3's table now one row per module (N6). |

A required item deferred by the coder is FIX-FIRST whatever the reason (brief, plan conformance clause). The
reason here is a manager decision, not coder work - see F1' below - but the deferral stands, so the verdict is
FIX-FIRST until the manager records the decision.

## Findings by severity

### F1' (FIX-FIRST, unchanged from passes 2-9, re-verified from the tree this pass): the deferral needs a manager decision

The three getsource pins stand (tools/test_bench.py:1114, :1176; tools/test_maya_bench_compare.py:74 - each
line re-read this pass). The coder's FIX-REPORT (HEAD) correctly classifies the fix as a manager decision:

- A Ken PLAN-UPDATE cannot be issued or faked by an unattended run, and none exists (re-checked); VER-5
  (ref/SPEC-saguaro.md:292, "The manager records, Ken alone signs; agents and the designer may propose") makes
  an unsigned proposal no entry, and ref/DECISIONS.md carries none for this job.
- The alternative - a bench-pipeline harness - is a real risk on this card-serving box, and the coder's line
  citations re-verified this pass: saguaro.py is 15,455 lines; bench() (:7656) and bench_compare() (:7886) call
  MB.machine_quiet (:7711), S.amd_gpus()/S.intel_gpus()/S.gpus() (:7745, second intel path :7750),
  MB.run_session (:7765/:7936), MB.LearnedState (:7916), MB.summarize (:7769/:7957) - a missed mock among the
  ~15 is a real GPU probe on this box, which this run is barred from. Rows 45-47's subject (saguaro.py at the
  repo root, neither serve/ nor tools/) is scope-unsettled without the PLAN-UPDATE, and
  tools.test_maya_bench_compare is not among the eleven modules this job may run, so a converted row 47 could
  not be verified under this run's constraints.
- The five lints-by-design are a category error REPORT section 6 item 2 itself moves to the P1 items 9/11 lint
  machinery, accepted by the second-pass review only "provided Ken's PLAN-UPDATE says so" - which does not
  exist.

**What would make this MERGE (one manager act, either path):** (a) a Ken-signed PLAN-UPDATE (or DECISIONS.md
entry) accepting rows 45-47 and the five lints as they stand for -b / the lint machinery, with the serve/ vs
tools/ split confirmed; or (b) an explicit harness green-light with every card-touching path in bench() /
bench_compare() mocked, plus the scope ruling for row 47's module. No coder work is owed; the tree is otherwise
complete, clean and green.

### Nits / observations

- N2 (carried, waived, no action owed): three new harnesses use the OS tempdir instead of scratch/ - standard
  repo-wide practice (589 bare TemporaryDirectory() uses against 26 with dir=), self-removing tiny files;
  changing dir= would touch three test files and force re-running 128 tests for a waived note.
- N3 (carried, waived, no action owed): tools/test_update_cli.py:1088's started-server test borrows
  build/MAYA-BUILD.json as a stale-stamp fixture - verified saved/restored/unlinked in a finally block, build/
  rmdir'd if made; build/ absent after this pass's run of the module (re-checked).
- N4 FIXED (b047b3ca68): REPORT's tools/ count and method arithmetic made literal - verified.
- N5 FIXED (dc7e23a5ab): section 6 item 2's lint count four -> five - verified.
- N6 FIXED (91a016e8e7): section 3's results table 12 rows -> 11, the duplicated tools.test_engine_env_names
  row folded - verified (11 rows, one per module, counts unchanged).

## Tests run this pass (CPU only, one module at a time, /opt/llm/saguaro/.venv/bin/python)

| Module | Result | REPORT section 3 |
|---|---|---|
| serve.test_read_heartbeat | 17 OK | 17 - match |
| serve.test_dashboard | 103 OK | 103 - match |
| serve.test_read_rate | 35 OK | 35 - match |
| tools.test_engine_env_names | 8 OK | 8 - match |
| tools.test_setup_clangcl | 29 OK | 29 - match |
| tools.test_tuning_doc | 3 OK | 3 - match |
| tools.test_bench | 80 OK | 80 - match |
| tools.test_direct_read | 6 OK | 6 - match |
| tools.test_page_check | 13 OK | 13 - match |
| tools.card_tests.test_page_load | 35 OK (1 skipped: the pre-existing sandboxed-browser RealStaticPage skip) | 35 + 1 skip - match |
| tools.test_update_cli | 53 OK | 53 - match |

Tree clean and build/ absent after the runs (re-checked). Conversions spot-verified to run real code this pass:
serve/test_read_rate.py:610-655 (the pump thread puts through eng.slot_q[3] while the _ReadCounted view
stands, saw_view asserted, count 5000, queue restored), serve/test_dashboard.py:2047 (the page's own
compact() figures + the Prefill slot's "-" off live.read_states), tools/test_engine_env_names.py:48 (five
names looped), plus the earlier passes' verified rows 28/43/50/55.

## Other brief checks

- Behaviour with the feature OFF: unchanged trivially - the diff is test-only (3 docs + 11 test files, zero
  product code; the product diff over the range is empty, re-checked).
- Locks/threads/stdout: the one added thread (serve/test_read_rate.py's pump) joins with a timeout in a
  finally block; no nested acquire of a non-reentrant lock anywhere in the added lines; no interleaving
  concerns (test-local captures).
- Generated file: serve/qfn_engine.py 0-line diff over the whole range; tools/saguaro/extract_qfn_engine.py
  absent, the file's header states it is the source edited directly - no generator run due.
- Secrets / paths outside the repo: none in the diff (only the sanctioned venv python named in docstrings);
  scratch/ is gitignored; nothing outside the worktree was read, listed or written this pass.
- tests really exercise the change: yes - see the plan-conformance item 3 evidence and the spot checks above.

## GPU tests owed to the manager

None from this job: it adds no GPU test and runs none. The engine-side pins listed "remains for -b" (REPORT
section 1, rows 1-2, 6-17, 23-26, 33, 39-41, 48, 51, 52, 54) need a runnable engine (P1 item 8's gpu::fake /
saguaro-fake) or a card; if the bench harness of F1' path (b) is green-lit, it must mock every card-touching
path (the ten cited call sites above) before running on this box.

Rules checked: none touched (test-only diff; VER-3 checked - no weakening, nothing answered -> refused;
VER-5/VER-6 plan conformance carried out by this file).