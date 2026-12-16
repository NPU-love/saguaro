# REVIEW-RESULT.md - pass 9 review of p1-behaviour-tests-a

FIX-FIRST (plan conformance only; the same manager decision the second through eighth passes owed, unchanged).
No code defect stands between this job and MERGE. Read-only re-review of
`git diff 03991d8aa7260178d0bd328d8dad13b285ba5427..HEAD` (35 commits: the original job, the fix pass, and
the review/fix-report passes between them; HEAD = 640bc762cb, the coder's pass-10 fix report) against
PLAN-p1-behaviour-tests-a.md, REPORT-p1-behaviour-tests-a.md and FIX-REPORT.md.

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
| 1. List every source-text test (expect ~45) | done | `ea9287a376` (step 1), completed by the fix passes: REPORT section 1, 56 rows / 62 methods counted literally, 53 pure once the 4 host-compile hybrids and the 5 lints-by-design are set aside. The N5 count fix (dc7e23a5ab) verified: section 6 item 2 (REPORT:268) now names all five lints (rows 3, 34, 35, 49, 53), matching the Count paragraph (:87), section 2 (:203) and section 4 (:240). |
| 2. Convert the first half (serve/ and tools/) into behaviour tests; keep @rule tags | **MISSING (deferred by the coder) - FIX-FIRST** | Every serve/ and tools/ test that can run today without an engine is converted (REPORT section 2; each conversion spot-verified below to run real code). But rows 45-47 - tools/test_bench.py:1114 and :1176 over `maya.bench_compare`/`maya.bench`, tools/test_maya_bench_compare.py:74 (`maya` is saguaro.py per the `import saguaro as maya` at tools/test_bench.py:17 and tools/test_maya_bench_compare.py:18, both re-read) - and the five lints-by-design (rows 3, 34, 35, 49, 53) remain deferred, with no PLAN-UPDATE or DECISIONS entry accepting the split. The @rule-tag half is vacuous: no @rule markers, no spec.lock, no tools/spec/ anywhere in the tree (re-checked: `git ls-files` zero matches for each). |
| 3. Delete a source-text test only when its behaviour test exists | done | The diff removes exactly six `def test_` lines (counted in code only): two outright deletions (serve/test_read_heartbeat.py's driver and server pins) covered by DriverReadLive (:63, drives the real QfnEngine._pump/_rhb over fake RHB lines, solo vs per-slot) and LiveEverySecond (:241, drives the real Service.metrics() over fake beats, asserts read_states and the row's read_stage/read_done/read_new/read_reused) - both re-read this pass and confirmed to cover what the deleted pins stood for; four in-place conversions, each renamed test present and running the real code (serve/test_read_rate.py:660, tools/card_tests/test_page_load.py:453, tools/test_direct_read.py:176, tools/test_update_cli.py:1088). No source-text test deleted without a behaviour test. |
| 4. REPORT: full list, converted, remaining for -b, "Rules checked" | done | REPORT sections 1-6, updated through the fix passes; section 4 carries "Rules checked". |

A required item deferred by the coder is FIX-FIRST whatever the reason (brief, plan conformance clause). The
reason here is a manager decision, not coder work - see F1' below - but the deferral stands, so the verdict is
FIX-FIRST until the manager records the decision.

## Findings by severity

### F1' (FIX-FIRST, unchanged from passes 2-8, re-verified from the tree this pass): the deferral needs a manager decision

The three getsource pins stand (tools/test_bench.py:1114, :1176; tools/test_maya_bench_compare.py:74 - each
line re-read this pass). The coder's FIX-REPORT (HEAD) correctly classifies the fix as a manager decision:

- A Ken PLAN-UPDATE cannot be issued or faked by an unattended run, and none exists (re-checked); VER-5
  (ref/SPEC-saguaro.md:292) makes Ken the sole signer ("The manager records, Ken alone signs; agents and the
  designer may propose"), and ref/DECISIONS.md carries no entry for this job.
- The bench-pipeline harness alternative carries a real risk on this card-serving box: saguaro.py is 15,455
  lines (wc -l re-checked) and `bench()` (:7656) / `bench_compare()` (:7886) call `MB.machine_quiet` (:7711),
  `S.amd_gpus()/S.intel_gpus()/S.gpus()` (:7745, second intel path :7750), `MB.run_session` (:7765/:7936),
  `MB.LearnedState` (:7916), `MB.summarize` (:7769/:7957) - every cited line re-read this pass and shown to
  carry the cited call. A missed mock among the ~15 is a real GPU probe on a box this job must not touch.
- Rows 45-47's scope (saguaro.py at the repo root, neither serve/ nor tools/) and the lints-by-design
  category (REPORT section 6 item 2 moves them to the P1 items 9/11 machinery, ref/PLAN-migration.md:134/138)
  are unsettled without the PLAN-UPDATE.

The fix is one manager decision, with two paths: (a) Ken signs a PLAN-UPDATE accepting the deferral (rows
45-47 and the five lints remain as accepted pins with reasons, confirming item 2's subject reading) - then
this job is MERGE, no code defect stands between; or (b) the manager green-lights the bench harness as its
own job, with every card-touching path mocked before it runs on this box. The coder cannot issue either;
faking one would be exactly what the prior passes refused.

### No new findings

The product tree is byte-identical to the pass-8 review's: since 14d3c799f9 exactly one commit touches the
tree - 640bc762cb (FIX-REPORT.md rewritten), docs only. Over the whole range the diff touches no product code
(0-line diff for serve/qfn_engine.py, serve/server.py, saguaro.py, tools/maya_bench.py; empty diff for
serve/web/, include/, engines/, src/, configs/, docs/ - re-checked this pass) - the generated serve/qfn_engine.py
is untouched, so no source + generator run is due (tools/saguaro/extract_qfn_engine.py does not exist in this
tree; the file's own header states it is the source, edited directly - re-read). The pass-10 FIX-REPORT's
ground facts were all re-verified independently this pass (the pins, the imports, no PLAN-UPDATE, DECISIONS,
VER-5/VER-6 at ref/SPEC-saguaro.md:292-293, saguaro.py's ten cited call sites) and all 11 named modules were
re-run at this HEAD with counts matching REPORT section 3 exactly (table below). Prior nits: N4 fixed
(b047b3ca68), N5 fixed (dc7e23a5ab); N2/N3 carried as waived observations, no action owed.

## Checks carried out this pass (all independently re-verified, not taken on report)

- **Conversions run real code** (spot-verified by reading each): serve/test_read_rate.py:613 (the real
  `QfnEngine._admission_wait`; a pump thread puts through `eng.slot_q[3]` WHILE the `_ReadCounted` view
  stands and `saw_view` fails loudly if the timing breaks; the real queue is back after, `assertIs`);
  serve/test_read_rate.py:660 (the real Service request path, the engine-side positional hook call lands
  prov/read_ms on the request's stat); serve/test_read_rate.py:705 (the real driver over canned lines via
  qfn_harness); serve/test_dashboard.py:2047 (MonitorPage rendered under Node; the row's own compact()
  figures and the Prefill slot's "-" off `live.read_states` - the F4 tautology gone);
  tools/test_engine_env_names.py:48 (fixture TU host-compiled against the real saguaro_env.hpp with -Werror,
  looping five names across both families plus one unset name); tools/test_direct_read.py:176 (host-compiled
  DirectGgufReader over a real 1 MiB file, exact spans, both refusal paths - open-time and mid-read);
  tools/test_setup_clangcl.py:432 (the real main() --check flow, PC check faked, SAGUARO_SH set);
  tools/test_tuning_doc.py:52 (the real `saguaro.py --help` subprocess);
  tools/test_bench.py:976 (the real MB.start_command, cmd/env compared against SV.engine_args /
  SV.engine_environment); tools/test_page_check.py:213 (each PAGES view rendered under Node over the real
  preact, the real app.js route() driven over the PAGES addresses);
  tools/card_tests/test_page_load.py:453 (the real ChatPage and Sidebar rendered under Node, the check's own
  missing_panels must be empty); tools/test_update_cli.py:1088 (the real mock server started,
  SAGUARO_SUPERVISOR set, over a stale-stamp fixture saved/restored/unlinked in `finally`, build/ rmdir'd if
  made).
- **No weakening** (brief; VER-3): the diff's six removed `def test_` lines are the two covered deletions
  plus four renames/conversions; no test went answered -> refused/failing; every conversion runs strictly
  more code than the pin it replaces. No spec.lock or @rule tags exist, so no pinned outcome moved.
- **Locks/threads/stdout**: the new pump thread joins with a timeout (10 s) in a `finally` and asserts its
  ordering precondition; no lock acquire appears in any added line (scanned); the setup/heartbeat conversions
  capture stdout via StringIO rather than interleaving it; the started-server test logs the server to a file
  it unlinks. No nested acquire of a non-reentrant lock anywhere in the new code.
- **Fixture hygiene**: build/ does not exist after test_update_cli (re-checked post-run); the fixture's temp
  files live under scratch/ (gitignored, `git check-ignore` re-checked); `git status` clean after all runs.
- **No paths outside the repo, no secrets**: added code lines scanned for out-of-repo absolute paths and
  credential-shaped strings - zero hits in serve/ and tools/ (the only /opt mention anywhere in added lines
  is the sanctioned venv python named in docs/test docstrings, which this run's constraints sanction); no
  secrets.
- **Feature-OFF behaviour**: not engaged - the diff is test-only, no product code and no feature flag
  changed, so the unchanged-behaviour clause is trivially satisfied.

## Tests re-run (CPU only, one module at a time, /opt/llm/saguaro/.venv/bin/python)

| Module | Result (matches REPORT section 3) |
|---|---|
| serve.test_read_heartbeat | 17 OK |
| serve.test_dashboard | 103 OK |
| serve.test_read_rate | 35 OK |
| tools.test_engine_env_names | 8 OK (fixture compiled and ran, not skipped) |
| tools.test_setup_clangcl | 29 OK |
| tools.test_tuning_doc | 3 OK |
| tools.test_bench | 80 OK |
| tools.test_direct_read | 6 OK (host compile ran, not skipped) |
| tools.test_page_check | 13 OK |
| tools.card_tests.test_page_load | 35 OK, 1 skipped (the pre-existing sandboxed-browser RealStaticPage skip, environment-dependent; the new panels test ran) |
| tools.test_update_cli | 53 OK |

No GPU, no CUDA/HIP build, no engine, no nvidia-smi; the host C++ compiler was used only by the CPU-only
fixture TUs inside the tests above.

Rules checked: none touched (test-only diff; the brief's plans/arch-next/SPEC-saguaro.md and
tools/review_lint.py do not exist in this tree - the spec is ref/SPEC-saguaro.md, VER-1..VER-6 at :288-293;
VER-3 checked: no test weakened, none answered -> refused; VER-5/VER-6 carried out by this file's conformance
table and F1'; no @rule tags or spec.lock exist, P0 item 1 not landed).

## GPU tests owed to the manager

None from this job or pass: nothing was added, built or run with CUDA/HIP, no engine run, no nvidia-smi. The
engine-side pins listed "remains for -b" (REPORT section 1/2) are the ones needing a runnable engine (P1 item
8's gpu::fake / saguaro-fake); if the bench harness is green-lit (path b above), it must mock every
card-touching path (saguaro.py:7711, 7745, 7750 above) before running on this box.

## What would make this MERGE

One manager act, either path of F1': a Ken-signed PLAN-UPDATE accepting the deferral of rows 45-47 and the
five lints-by-design, or a recorded green-light of the bench harness as its own job. No coder work is owed;
the tree is otherwise complete and clean.