VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT.md - p3-force third review (base int-p3b 90e6c05592..HEAD e90317cd8a)

Review of `git diff 90e6c055921b4fa4e485f9c1a789ec3f406d2f1b..HEAD` - 21 commits: the original force_config
implementation (d0f74f265d/89b80198fa/6b31c8df39/02bad61366 + the step-1 fix 82caa07b3b + the report
b8e9382f02), the first review's six fixes (93c169c017/b3fea4bc9d/ddc2f5b1ce/5c1860d49f/9fe40ea5c5/c081e2dded +
FIX-REPORT 25d76d91cc), and the UPDATE 1 rework that answers the second round's FIX-FIRST (a9d8075f3b,
d737601194, 1bbced4f98, 87c161b56d, 2da64ba750, 4eb8c2001a, dda06010ee, 12adde58af, FIX-REPORT e90317cd8a)
against PLAN-p3-force.md (incl. its UPDATE 1, Ken 12-17, the binding override of items 1, 2, 4, 5),
REPORT-p3-force.md and FIX-REPORT.md. 30 files, +2916/-242. Read-only review: no code edited, nothing
committed but this file; every test module the plan names was re-run by me, one at a time, CPU-only, and all
pass (Verification below). GPU work left to the manager (owed list at the end).

The branch now implements UPDATE 1: NO force_config setting, over-allocation REPORTING only. The second
round's single FIX-FIRST subject - the UPDATE 1 conformance gap - is reworked: the planner carries
configured/guaranteed/short_by/pin_failed (runtime/mem/include/saguaro/mem/planner.hpp:186-195), the engine
loads an over-allocated or pin-failed plan with the one loud foot line and the INFO facts
(engines/qfn/src/program/generate.cpp:8198-8245), the server exports saguaro_overallocated /
saguaro_overallocation_shortfall_bytes{where} / saguaro_pin_failed and /health overallocated/pin_failed
(serve/server.py:7199-7223, 10748-10768), the gate refuses on the running engine's /health and carries no
force_config handling (tools/gate/run.py:147-181, 347-354), and force_config is deleted from the settings
layer (engines/qfn/include/strata/core/settings_file.hpp:115-125's warn-and-ignore), the schema
(tools/settings_schema.py:52's REMOVED_KEYS), the tools (saguaro.py:4665-4668's keep) and the docs; D-041
exists (ref/DECISIONS.md:55 at HEAD) and SPEC CTX-7/CTX-8 + ARCH 5.2a are amended to match. I verified each
of these in the committed diff and re-ran the plan's tests; findings below are nits, all but one disclosed
by the reports themselves.

## Findings (by severity)

Blocking: none. Major: none.

- **N1 (the worktree is dirty with a REVERT of the ref trio - act before merging; not a code finding).**
  The working tree carries UNCOMMITTED changes to ref/ARCH-saguaro.md, ref/DECISIONS.md and
  ref/SPEC-saguaro.md (I read ref/SPEC-saguaro.md and ref/ARCH-saguaro.md via git show HEAD: - the worktree
  copies are stale) that undo exactly dda06010ee's reconciliation: they delete D-041, restore the
  force_config halves of D-019/D-020/D-033, revert CTX-7/CTX-8 to the withdrawn force design and ARCH 5.2a
  back to "Force". REVIEW-RESULT.md's worktree copy is likewise a previous round's text. Whatever produced
  them (an interrupted run?), committing them would revert the docs half of UPDATE 1 item 5. The review
  covers the COMMITTED state, which is coherent; the manager should restore the three files
  (git restore ref/ARCH-saguaro.md ref/DECISIONS.md ref/SPEC-saguaro.md) or explain them before merging.
  I touched none of them (the brief allows me to write this file only).
- **N2 (the gate's health parameter has no production caller - carried, disclosed).**
  `overallocated_health_refusal` runs only when a caller passes `health=` to `gs_checks`/`run_gate`
  (tools/gate/run.py:299, 347-354); release_gate.py still reads /health for readiness only (FIX-REPORT
  owed 5, the previous round's owed 5, unchanged by the rework). UPDATE 1 item 4 names tools/gate/run.py -
  which is done and tested (the pure decision, pinned end to end with a fake health) - so this is not a
  plan-item gap, but the refusal is dead code in production until some flow reads the live /health and
  passes it. The manager owns the wiring.
- **N3 (the rewritten test_paul_kv_180k.py pins are not run - disclosed; verify on the manager's list).**
  serve/test_paul_kv_180k.py's guarantee-point and /health pins were rewritten to the new engine/server
  shape (serve/test_paul_kv_180k.py:366-385, 415-423); the module is not in the plan's Run-ONLY list, so
  it was compiled-pinned by inspection only (I grepped each pinned string against the new generate.cpp and
  server.py - all present, the `return 1;`-absent pin intact). Not a weakening: the assertions track the
  shape UPDATE 1 orders. The manager should run the module (owed list below).
- **N4 (runtime/sched/tests/displace_test.cpp keeps its "FORCED" labels - disclosed, cosmetic).**
  Lines 493-539's check labels still say FORCED; FIX-REPORT discloses them as another plan's self-contained
  CPU test with no force_config code and no planner API. Renaming would be churn outside UPDATE 1's scope;
  agreed, left.
- **N5 (strata::core::over_allocated_line is now unused by the engine - disclosed, kept on purpose).**
  The engine prints the planner's table + foot line instead of the header's WARNING
  (engines/qfn/src/program/generate.cpp:8210); the function stays in load_plan.hpp:138-141 with its own
  tested surface (engines/qfn/src/core/load_plan_test.cpp:96-99, qualified by 12adde58af after the
  ambiguity the rework introduced). Disclosed in FIX-REPORT; retiring it is a p3-plan-at-load follow-up.
- **N6 (the /health key rename over_allocated -> overallocated - disclosed; verified nothing in-tree
  reads the old key).** UPDATE 1 names the new key; I grepped serve/web/, tools/ and serve/ - no in-tree
  reader of the old /health key remains (the gate reads `overallocated`), so the rename is safe in-tree;
  any out-of-tree consumer would notice, which is the manager's call to announce.

Carry-overs from the first review, re-verified under the rework: M1's one-line shape holds (the single
loud line rides to_string's foot, planner.hpp:694-696; no standalone print anywhere in generate.cpp);
N3's feature-off rule holds and I PROVED it independently (below); N4's unified-pool summing is untouched
inside the new gate (planner.hpp:481-490); N5's runs_shared is still CALLED by the engine
(generate.cpp:8213-8217); N6's skip-list order is kept and pinned (tools/gate/run.py:333-339,
tools/gate/test_gate_run.py:121-131); N7 unchanged, agreed (the PIN FAILED machinery is p3-memory-modes').
M2 is moot - the env block went with the feature it tested.

## Plan conformance

UPDATE 1 (Ken 12-17) overrides items 1, 2, 4, 5; the table lists UPDATE 1's items (the binding form), the
plan's item 3, and the plan's Run-ONLY/report clauses. Every row verified against the committed diff and
the test runs below.

| Item | Requirement | Status |
|---|---|---|
| UPDATE 1 item 1 | planner: guaranteed/configured/short_by per device/node/kind + pin_failed; NO forced field, NO setting | done (a9d8075f3b) - planner.hpp:141-152, 186-195, 467-501; PlanConfig.force_config and the fixture-parser key gone; the fixture parser now rejects force_config as an unknown key (tests/mem_planner_test.cpp:551-560) |
| UPDATE 1 item 2 | engine: over-allocated or pin-failed LOADS (failed pin on SHARED, never dedicated), the one loud line OVER-ALLOCATED:/PIN FAILED: ... running shared; INFO facts -> /metrics saguaro_overallocated 1, saguaro_overallocation_shortfall_bytes{where}, saguaro_pin_failed 1; /health overallocated/pin_failed; the web UI shows nothing extra | done (d737601194 engine, 1bbced4f98 server) - generate.cpp:8198-8245 (the load goes on, the downgrade note on runs_shared(r.pin_failed,...), the INFO facts); planner.hpp:628-655 (the two lines); server.py:7199-7223 (/metrics), 10755-10768 (/health); serve/web/ 0-line diff; the generic INFO parser carries the facts with no driver change (serve/qfn_engine.py 0-line diff - verified) |
| UPDATE 1 item 3 | request time unchanged | done (no code change; re-verified in the rework) - over_allocated/pin_failed appear in generate.cpp only at the load's plan points (the guarantee point's branches and comments); the request path never reads them; a valid plan's engine output is byte-unchanged (the valid branch's condition only gains `&& !r.pin_failed`, and nothing sets pin_failed in this tree) |
| UPDATE 1 item 4 | gate: refuse when /health says overallocated or pin_failed; remove ANY force_config handling it has; test it | done (87c161b56d) - tools/gate/run.py:160-181 (overallocated_health_refusal, both facts, each naming its fix), 147-158 (config_refusal's force_config reads removed entirely - the P0 top-level read with them), 347-354 (the check between config and gpu claim); tests tools/gate/test_gate_run.py:174-199, 357-410 (the passes-pin, both facts, the order/count pins, the end-to-end run_gate refusal); N2's production wiring is the disclosed carry-over above |
| UPDATE 1 item 5 | force_config deleted wherever it exists (settings, docs, tests); an old config naming it gets one warning and is otherwise ignored | done (2da64ba750 settings layer + warning path, 4eb8c2001a tools/docs, dda06010ee ref docs + D-041) - settings_file.hpp:115-125 (the one stderr warning, the value not even read, every other unknown key still stops); config/settings.toml's block removed; settings_schema.py:52, 160-182 (REMOVED_KEYS: validate skips, resolve drops, removed_keys_found names); saguaro.py's offer choice (2) becomes keep (4638-4668) and config_is_forced is gone; the docs follow; D-041 added, SPEC CTX-7/CTX-8 + ARCH amended (verified at HEAD); I grepped the tree: the only remaining force_config mentions are the withdrawn-key tests/comments and the disclosed displace_test labels |
| plan item 3 (unchanged by UPDATE 1) | nothing within max_context is refused; the shortfall uses the wait/pause path | done - the load GOES ON on every path (generate.cpp's guarantee point has no return; the paul-kv pin `return 1;`-absent assertion stands, serve/test_paul_kv_180k.py:383-385); the pause path proper is p3-pause-engine's (disclosed) |
| plan: Run ONLY the named test modules | planner tests, the server metrics/health test, the tools/gate tests | done - the coder ran exactly those four (plus compile-only checks of the rest, disclosed); I re-ran all four myself (below), nothing else beyond read-only greps and the scratch identity check |
| plan: REPORT with Rules checked (CTX-7, OBS-3, OBS-4, VER-4) | the report | done (b8e9382f02's REPORT-p3-force.md + FIX-REPORT.md's carry-over table; both name the rules; FIX-REPORT's Rules-checked line covers CTX-7-as-amended/OBS-3/OBS-4/VER-4) |
| UPDATE 1's own reference ("see DECISIONS.md, the newest D- row") | the D- row must exist | done (dda06010ee) - D-041 is the newest row (ref/DECISIONS.md:55 at HEAD), recording Ken 12-17's withdrawal; D-019/D-020/D-033 carry superseded-in-place notes (the log-as-record pattern) |

No required item is missing or deferred by the coder. The only deferrals are the manager-owed runs and GPU
work, all listed in FIX-REPORT and re-listed below - none is a plan item.

Test-direction check (the brief's rule): no test changed from "answered" to "refused/fails"; the two
refusal->passes changes (the gate's force_config refusal, tools/gate/test_gate_run.py:174-181; the setup's
"already forced is left alone", tools/test_setup_plan.py:214-223) are the direct consequence of UPDATE 1
items 4-5 ordering the handling removed, and each is pinned with assertions at least as strong (the gate
pin covers top-level AND block AND False/None shapes; the setup pin asserts the rewrite and the config's
args). No weakened assertion found anywhere in the diff; the planner test GREW (229 -> 234 checks).

## Verification (this review - CPU-only, worktree-contained; scratch under scratch/review3/)

- **The plan's four test modules, re-run by me, one at a time:**
  - tests/mem_planner_test.cpp, fresh compile `-std=c++17 -Wall -Wextra -I runtime/mem/include`:
    **234 checks OK, rc 0** (matches the report).
  - serve/test_server.py: **252 tests OK, rc 0** (75 s; includes the 4 OverAllocationFacts tests).
  - tools/gate/test_gate_run.py: **49 tests OK, rc 0**.
  - tools/gate/test_gate_fold.py: **37 tests OK, rc 0**.
- **The feature-off byte-identity (the brief's rule), proved independently:** a scratch program
  (scratch/review3/json_identity.cpp) compiled against the BASE planner header (90e6c05, extracted to
  scratch/review3/base/) and against the current one, over all four production fixtures: the three VALID
  plans' --plan --json bytes AND table are **byte-identical** (diff empty); mac (invalid) is noted only -
  its new report fields are the feature. This is N3's rule with "off" now meaning a valid plan.
- **The engine's INFO facts reach the server as the code assumes:** serve/qfn_engine.py's generic INFO
  parser stores numerics as int (serve/qfn_engine.py:1209-1212), so `over_allocated=0` is falsy and the
  valid load exports nothing - the /metrics truthiness logic (server.py:7205, 10755) is correct against
  the real parser, not just the tests' fake infos.
- **force_config / FORCED residue:** grepped the tree - the planner/engine/server/gate carry no forced
  field, no saguaro_forced series, no FORCED line; the remaining mentions are the withdrawn-key tests and
  comments, the disclosed displace_test labels (N4), and historical docs.
- **Generated files:** serve/qfn_engine.py and serve/web/ 0-line diffs (verified against the base); this
  tree has no tools/saguaro/extract_qfn_engine.py and no engines/qfn/serve/ - serve/server.py IS the
  source, so there is nothing to regenerate (verified by listing).
- **Locks/threads/stdout:** no lock, thread or stdout-path change in the diff; the new engine prints are
  single-threaded at the load's plan points (fprintf stderr + the protocol's protocol_printf, the file's
  existing pattern); the server's /metrics and /health additions are read-only over the engine's info dict.
- **No paths outside the repo, no secrets:** the diff adds no absolute host paths (the gate's /tmp/gpu-status
  reference pre-exists) and no credential-shaped strings (grepped); the only URL is the tests' own
  127.0.0.1.
- **Commit hygiene:** one commit per numbered step plus the disclosed follow-ups; no Co-Authored-By /
  Claude-Session / Assisted-by lines in any commit body (grepped); the ref trio's force-add follows the
  house pattern (4928e72ec7's precedent, verified); no git add -A evidence (each commit's file list is
  topic-named).
- **The docs at HEAD are coherent with the code:** SPEC CTX-7/CTX-8/OBS-3/OBS-4/VER-4/MEM-5/MEM-11/SCHED-9a
  and ARCH 5.2a/5.2b/pin-failure/settings-key-list/metrics-list (read via git show HEAD: - the worktree
  copies are stale, N1) all carry the over-allocation names the implementation uses.

## GPU / owed to the manager (none run here - no GPU, no engine, no nvidia-smi)

1. The engine's full builds (CUDA/HIP/Metal) carrying generate.cpp - only -fsyntax-only happened in-tree.
2. The CPU test modules the plan does not name but the branch touched (FIX-REPORT owed 6): ctest -R
   settings_file_test, serve/test_settings_load.py, tools/test_settings_schema.py,
   tools/test_update_check.py, tools/test_setup_plan.py, tools/test_release_gate.py, and
   serve/test_paul_kv_180k.py (its rewritten pins - N3 above).
3. CB2's over-allocated smoke on a GPU box (P3-BREAKDOWN item 9's acceptance): ONE `OVER-ALLOCATED: ...`
   foot line, the INFO facts, /metrics' three series, /health's overallocated, and the gate's refusal over
   a live /health.
4. The gate's production wiring of `health=` (N2).
5. p3-memory-modes' pin check will SET pin_failed - the planner field, the PIN FAILED line, the shared
   downgrade note, the /metrics + /health facts and the gate's refusal are all in place and ready for it.
6. N1's worktree restoration before merging.

Rules checked: CTX-7 (as amended Ken 12-17, D-041: report, never refuse), OBS-3, OBS-4, VER-4.