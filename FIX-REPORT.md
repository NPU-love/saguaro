# FIX-REPORT - p1-behaviour-tests-a (pass 2, over the second-pass REVIEW-RESULT)

The pass-2 review (19ad962f3d, verdict FIX-FIRST) verified every pass-1 fix as FIXED (F1's convertible rows 28/50/43/55,
F2, F3, F4, F5 - all re-run and confirmed) and found no code defect in the diff: "With either decision recorded, this
job is MERGE: there is no code defect left in the diff." The FIX-FIRST verdict rests on plan conformance alone - one
finding (F1') whose fix the review itself classifies as a manager decision, not coder work. This report maps every
pass-2 finding to what changed or why not, one commit per fix. The previous FIX-REPORT (pass 1) is in git history at
f350a8ba9a; this file replaces it for the current review.

Commits this pass: `5b7f91aa1e` (N1 - the REPORT row), and this FIX-REPORT itself.

## F1' (major, the FIX-FIRST driver) - deferred rows lack the required PLAN-UPDATE: NOT FIXED by this pass; a manager decision, as the review itself states

The review: "The fix this verdict needs is a manager decision (PLAN-UPDATE, or green-lighting the bench-pipeline
harness as its own job), not another coder pass - the coder has exhausted what an unattended run can do."
Neither path is available to an unattended coder run, and the review's own reasoning is accepted here:

- **A Ken PLAN-UPDATE is a manager act.** VER-6 (ref/SPEC-saguaro.md:293) makes a deferred required item FIX-FIRST
  whatever the reason; the required deferral record is Ken's PLAN-UPDATE. An unattended run cannot issue one and must
  not fake one (pass-1 FIX-REPORT made the same call and the review accepted it). The PLAN-UPDATE must settle:
  rows 45-47 (the three bench-orchestrator getsource pins over saguaro.py's bench()/bench_compare() -
  tools/test_bench.py:1114, tools/test_bench.py:1176, tools/test_maya_bench_compare.py:74 - and their scope:
  saguaro.py sits at the repo root, neither serve/ nor tools/), the lints-by-design (rows 3, 34, 35, 49, 53 - onto
  the P1 items 9/11 lint machinery), and the engine-side pins (rows 1, 2, 6-17, 23-26, 33, 39-41, 48, 51-52, 54 -
  onto -b / P1 item 8), which also confirms the subject reading of item 2's "(the serve/ and tools/ ones)".
- **The bench-pipeline harness is a green-light decision, and the risk it would run on this box is real.** It needs
  ~15 module-level mocks over saguaro.py's ~15k lines, and the quiet-check / card-enumeration paths (S.gpus(),
  MB.machine_quiet) read this machine's card state - the cards serve other work, and this job is barred from GPU
  load, so a missed mock is a real GPU probe. Building it un-green-lit, on a box where a missed mock probes a card,
  is exactly the risk the review calls "genuine, not convenience".
- What this pass could cheaply do around it was done instead: the REPORT's dispositions and open questions 2-3
  already carry both paths for the manager, and the pass-2 nit (N1) is fixed below.

**For the manager:** record either (1) the PLAN-UPDATE moving rows 45-47 (with their scope), the lints and the
engine-side pins explicitly, or (2) the green-light of the bench-pipeline harness as its own job. With either
decision recorded, the review's own verdict is MERGE.

## N1 (nit) - the CSS pin the list does not carry: FIXED, `5b7f91aa1e`

- What changed: REPORT-p1-behaviour-tests-a.md section 1 gains row 56 -
  serve/test_conv_titles_ui.py::ConvTitleStyles::test_the_group_styles_carry_both_themes (reads
  serve/web/monitor.css and tokens.css, asserts selector / per-theme token counts), disposition "remains (asset
  check)", listed for -b's worklist completeness beside the comparable web-asset checks rows 3-5, with a note that
  .css is outside the criterion's extensions (so it was never a miss against the plan or the report, and no
  conversion is owed - the review: "No conversion owed; the verdict does not turn on it"). Counts updated:
  serve/ table 27 -> 28; 55 rows / 57 methods / 47 pure -> 56 rows / 58 methods / 48 pure; section 4's stale
  item-1 counts (53/55/45, pre-F2) brought in line with section 1.
- Tests: none owed - the change is REPORT text only; no test or product code was touched.

## N2 (observation) - three harnesses write temp files to the OS tempdir: NOT CHANGED; the review owes no action and calls it standard practice

The review labels this an observation "noted only for consistency's sake", notes it is standard repo-wide practice
the first review already accepted, and states in "What the fix needs" that "N2/N3 are observations, no action
owed". The three sites (tools/test_page_check.py:227, tools/card_tests/test_page_load.py:460,
tools/test_bench.py:976's test) use tempfile.TemporaryDirectory() without dir=scratch; the files are tiny and
self-removing. Changing dir= would touch three test files for a consistency note the review explicitly waives, and
would oblige re-running three named modules (13 + 35 + 80 tests) to verify a no-op - risk without benefit. Left as
the two reviews left it.

## N3 (observation) - the started-server test borrows build/MAYA-BUILD.json: NOT CHANGED; verified acceptable by the review itself

The review verified the fixture is saved and restored and removed in a finally block (build/ does not exist after
the run) and calls it "acceptable for a test that must run where no build exists"; only a SIGKILL between write and
restore could leave a stale stamp. No action owed, none taken.

## Test runs in this pass

None: the only code-adjacent change is REPORT text (N1); no test or product code was touched, so no module run is
owed. (The review re-ran all 11 named modules itself this pass, CPU only, with exactly the counts REPORT section 3
claims - 17/103/35/8/29/3/80/6/13/35+1skip/53 OK - and those counts stand.)

## GPU tests owed to the manager

None from this job and none from this pass: no GPU test was added or run, nothing was built with CUDA/HIP, no
engine was run, no nvidia-smi was touched. The engine-side pins listed "remains for -b" in REPORT section 1 (rows
1, 2, 6-17, 23-26, 33, 39-41, 48, 51-52, 54) are the ones that need P1 item 8's gpu::fake / saguaro-fake or a
card; they are listed there for -b and are untouched. The bench-pipeline harness (rows 45-47), if green-lit, would
need every card-touching path mocked (S.gpus(), MB.machine_quiet) before it may run on this box.