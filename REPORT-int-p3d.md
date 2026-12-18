# REPORT-int-p3d - P3 integration d: the wave D branches (pause-engine + mem-thread-pregrow) onto int-p3c

## Summary

- **Base:** `saguaro/q1-int-p3c` at `de328141d3`. **Merged: 2 branches** (the ones PLAN-int-p3d lists),
  one merge each, in the plan's order: `saguaro/q1-p3-pause-engine` (merge `7c045390c2`, branch tip
  `5b194aeeb2`) and `saguaro/q1-p3-mem-thread-pregrow` (merge `404edc015d`, branch tip `be862213df`).
- **The run resumed an interrupted predecessor.** The tree carried that run's state: the pause-engine
  merge committed (`7c045390c2`, a one-liner), the mem-thread-pregrow merge started and stopped at
  conflicts (`MERGE-STATUS.md`: CMakeLists.txt, layer.hpp, layer.cpp; `.merge-rc` 3), no merge in
  progress. This run verified the pause merge, then re-ran the pregrow merge fresh and resolved it per
  the plan (below). The two artifact files were removed at the end (working files, not product; their
  content is recorded here and in the merge commit).
- **Both branches passed review with nits** (the branch-tip REVIEW-RESULT.md verdicts, read from git -
  the files themselves stay out of the tree, the house pattern): MERGE-WITH-NITS each. **The nits are
  folded in as separate commits**, per the plan: pause-engine M1 `24047fae9f`, L1 `39e262f943`, N1
  `930f83fa1c`; mem-thread-pregrow I7 `75b8fef0ef`, and its M1 (the call-site landing's disposition)
  answered by the plan's own re-scope - executed by the merge's resolution (below), not a code commit.
- **mem-thread-pregrow is re-scoped, as the plan says:** its handler lands here (mem_worker.hpp,
  pregrow_wiring.hpp, the glue's growth()/pregrow() + pin, mem_worker_test + its seat); **the call-site
  rewiring (dded2cf010's layer.cpp/layer.hpp landing) is kept out** - it is p3-pregrow-wiring's
  (separate, not in this merge). The fake's compat surface (285322aecb) is KEPT - it is not the
  call-site rewiring, it is inert (the review verified every fake-dependent target rebuilds clean with
  it; the CUDA/HIP/Metal builds never see the file) and p3-pregrow-wiring needs it for its own
  compile checks (open question 2).
- **Task files: none tracked in the final tree.** REVIEW-RESULT.md (deleted by the pause merge, kept
  deleted here), FIX-REPORT.md and REPORT-p3-mem-thread-pregrow.md (branch-tracked, shared-exclude
  lines 42/43/1731) stay out; PLAN-int-p3d.md is untracked/excluded (left on disk for the manager);
  MERGE-STATUS.md and .merge-rc removed. Verified: `git ls-files` matches no task-file name.
- **Zero engine-TU delta:** generate.cpp, session.cpp, layer.cpp, layer.hpp are 0-line diffs from the
  base; the only engine files that changed are the two test-only headers (pause_path.hpp new,
  grow_path.hpp +28) and their tests. The engine's standalone CPU tests therefore carry int-p3c's
  results unchanged and were not re-run (not plan-named; the plan names build, ctest, serve, tools).
- **Final tree, CPU-only (`75b8fef0ef` + the report commit):** full CPU build rc 0 (210 steps, zero
  warnings, zero errors) + the 11 EXCLUDE_FROM_ALL targets by name rc 0; **ctest 99/99** (97 at int-p3c
  + pause_path_test + mem_worker_test); **serve 2138 tests, 0 failures, 0 errors, 24 skipped** (the two
  load flakes did NOT fire - the plan's re-run clause was not exercised); **tools 3188 tests, 5F+2E+33S**
  - every one the pre-existing set or the documented setup_ling ZFS-mtime flake (green in isolation);
  checks all rc 0 (raw_alloc, check_env_ban 3116 reads/2263 pairs, gen_tuning --check,
  gen_env_switch --check). `serve/qfn_engine.py` and `engines/qfn/serve/server.py` byte-identical to
  the base (0-line diffs - the generated-file rule trivially satisfied, no generator run owed).
- **No GPU anywhere:** no CUDA/HIP test binary, no engine, no `nvidia-smi`; CPU-only builds and tests
  throughout; the GPU work is listed for the manager below. The built tree (`scratch/build`, Release)
  is left in place for the manager's card batch 2 (CB2), per the plan.

## Merged per branch (order, merge commit, branch tip, conflicts)

### 1. saguaro/q1-p3-pause-engine - merge `7c045390c2`, tip `5b194aeeb2` (review: MERGE-WITH-NITS)

The predecessor run's merge, verified by this run: 4 files - CMakeLists.txt +16 (the pause_path_test
seat), REVIEW-RESULT.md deleted (the modify/modify conflict resolved to the deletion - the shared
exclude's line 42, the FIX-REPORT.md "agent working files stay out of the tree" rule; see open
question 3), engines/qfn/src/program/pause_path.hpp new (404 lines at the merge),
engines/qfn/tests/core/pause_path_test.cpp new (395 lines, 64 checks). The branch's five commits
(c0005d3c05 the pause mechanism, 8241e68c56 the resume, 8324be9d8b the position mirror, ce0d0e8360
the glue test, eefc5c438b the report) and its review record (5b194aeeb2) are in the history.

The nits, folded as separate commits (details in the next section): M1 `24047fae9f`, L1
`39e262f943`, N1 `930f83fa1c`. The glue stays UNWIRED (pause_path.hpp is included by its test only;
the hooks' folding into park_body/protocol_printf/the broker's room view is the engine wiring's - the
branch's own boundary, and this plan's scope is the mechanism + the folds).

### 2. saguaro/q1-p3-mem-thread-pregrow - merge `404edc015d`, tip `be862213df` (review: MERGE-WITH-NITS, the sixth)

**Landed (the re-scoped handler + its pin + tests + the inert fake compat):**

- `runtime/mem/include/saguaro/mem/mem_worker.hpp` (NEW, 467 lines): the mem worker - one thread, a
  bounded job queue (back/unback/remap/arena ensure_ahead chunk+range), completions posted back to the
  serve loop, `Job` carrying no stream at all (the structural form of ARCH 2.1/2.3's rule); post()
  drops+counts on a full queue instead of blocking the step, the handler runs outside the mutex,
  stop() drains then joins; StepHostClock's INFO facts under the SPEC names
  (saguaro_step_host_seconds_decode/_prefill, saguaro_grow_stall_total - the /metrics contract met by
  name; server.py spreads the info keys verbatim).
- `runtime/mem/include/saguaro/mem/pregrow_wiring.hpp` (NEW, 135 lines): the engine's ONE handler -
  arena_ensure range/PIECES (grain > 0) run HostArena::ensure_ahead on the worker's thread; the
  PREFIX shape (grain == 0) is REFUSED (a cycle can MOVE the device aliases and needs the pool's gate
  with the device quiet - ARCH 2.3; pinned and mutation-checked twice per the reviews);
  back/unback/remap run the engine's injected VMM hook or are refused, not lost.
- `runtime/mem/tests/mem_worker_test.cpp` (NEW, 533 lines, 85 checks) + its top-level CMake seat.
- `engines/qfn/src/program/grow_path.hpp` +28 / `engines/qfn/tests/core/grow_path_test.cpp` +57: the
  glue's own surface - GrowPath::growth() (the per-row watermark compare) + pregrow() (the PregrowGate,
  null worker until attached) + their pin (12 checks; grow_path_test now 49 checks). Still unwired into
  generate.cpp (the inherited unwired-glue class the p3-grow-path and pregrow reviews both accepted;
  the live attachment is the finisher's - I2).
- `runtime/mem/include/saguaro/mem/host_arena.hpp`: the threading comments made true (comments only;
  auto-merged clean beside foreign-pressure's set_pin_paused).
- `src/gpu/fake/compat/cuda_runtime.h` +157 / `src/gpu/fake/gpu_fake.hpp` +3 (285322aecb): the fake's
  compat surface - kept (above; open question 2).

**Kept out, per PLAN-int-p3d's re-scope ("its handler lands here, the call-site rewiring is
p3-pregrow-wiring (separate, not in this merge)"):** dded2cf010's engine landing - the
pregrow_wiring() function-local static over host_arena() and qsa_host_arena_ensure's pieces-tail
post/fallback/drain. The branch's ENTIRE layer.cpp/layer.hpp diff IS that rewiring, so the
modify/modify conflicts on both files resolved by keeping HEAD's side entirely: int-p3c's own
host_arena() call_once/dedicated rework (memory-modes) and foreign-pressure's set_pin_paused stand
untouched, and the engine build carries zero delta from the base (verified: 0-line diffs). The review's
M1 left the disposition to the manager ("accept the landing here or route it to the follow-up") and
this plan routes it: p3-pregrow-wiring carries the call-site moves where the manager runs the CUDA
build. The handler lands unwired exactly as grow_path.hpp landed unwired at int-p3c; feature-OFF is
byte-identical by construction (nothing in the engine build includes the new headers - grow_path.hpp
is included by its two tests only, both top-level seats; grep-verified).

**Conflicts resolved:** CMakeLists.txt - the UNION of both sides' seats (the branch's mem_worker_test
beside int-p3c's pressure_test); layer.hpp / layer.cpp - HEAD's side (above); REVIEW-RESULT.md and
FIX-REPORT.md - modify/delete, resolved to the deletion (the house pattern, the pause merge's
precedent); REPORT-p3-mem-thread-pregrow.md - branch-added, resolved out of the tree (shared exclude
line 1731; the pause merge kept REPORT-p3-pause-engine.md out the same way). The review record and the
fix report live in the branch's history (`be862213df`, `99a1a0eb43`).

## The nit folds (the plan: "read each REVIEW-RESULT.md and fold the nits in as separate commits")

**p3-pause-engine (verdict MERGE-WITH-NITS; findings M1, L1, N1 - all three folded):**

- **M1 `24047fae9f`** (MEDIUM - the deferred pick was not re-validated at the boundary): the review's
  own prescription ("re-run pick_victim/deadlock_break inside run_boundary and drop the pending pick
  when it no longer fires"). pause_path.hpp: run_boundary() now re-runs the decision against the
  CURRENT table before parking - the same table-first order as on_wait (SCHED-9's pick, then SCHED-9a's
  break), for the grower that triggered the pick (Pending now carries it) - and drops the pending pick
  when it no longer fires (a dissolved deadlock does not park with a false 'deadlock_break' cause; the
  grower keeps waiting, BWAIT memory, and the next on_wait re-decides). A re-fired break refreshes
  pending_break_ so the sched.deadlock_break line carries the current sizes. on_wait(): a kHold answer
  now clears the pending pick AND pending_break_ (the latest decision is the authority - a pause needs
  a current sanction; the review's "a fix should clear both"), and the kMemory pick arm clears a stale
  pending_break_; the ended-victim drop clears both too. Test: test_boundary_revalidates_the_pick
  (13 checks - the dissolved deadlock + the re-decision, the kHold clear, the grower-gone drop).
  Pin-compatible as required: the 64 existing checks pass unchanged (77 total); the folds' check counts
  below are all direct-run counts at -Wall -Wextra -Werror.
- **L1 `39e262f943`** (LOW - the both-finish test did not model the pause-time claim release): the
  both-finish test now releases B's claim at the pause (claims.release(2) - LIFE-8 "Release on IDLE or
  PAUSED"; pinned: not admitted, 15 cells charged) and re-admits B at the resume (glue.admit - LIFE-9,
  the claim re-books charged-once per MEM-6, the target backs; pinned); B then grows and finishes
  exactly as before (the claim arithmetic traced: 30 charged -> 15 at the pause -> A books to 55 and
  ends -> 0 -> B re-books 15 -> books to 55 and ends - no pinned decision changes). New
  test_forget_a_paused_conversation (6 checks): a paused conversation whose turn ends leaves for good
  (record, table, grace all go; produced_of reads -1; no BRESUME ever counts - qfn_engine.py's rule).
  86 checks total. No production code changed (the finding is the test's fidelity; the branch report's
  open question 1 - release/re-admit is the wiring's - stands).
- **N1 `930f83fa1c`** (NIT - comment only): test_resume_order_and_front_of_rank's comment said "in
  resume order"; both resumes share one clock tick, so resumed_at ties and the resumed pair's visible
  order is admission order (the comparator's tie-break, pause_path.hpp). The comment now says what the
  test pins. 86 checks, rc 0.

**p3-mem-thread-pregrow (verdict MERGE-WITH-NITS; findings M1 + I1..I7 + the step_overhead note):**

- **M1** (the call-site landing's disposition - the manager's single call): ANSWERED by PLAN-int-p3d's
  re-scope - routed to p3-pregrow-wiring, kept out of this merge (the merge commit's layer.cpp /
  layer.hpp resolution above). Not a code commit; the fold is the merge's scoping, disclosed there.
- **I7 `75b8fef0ef`** (trivial - the fake compat header's missing trailing newline): one byte, the
  file now ends with a newline. Zero code, zero check changes.
- **I1-I6 + step_overhead:** the review's own carried/INFO items, none requiring action here - I1
  (non-atomic counters) correctly not actioned; I2 (grow_path unwired) the inherited glue class, the
  finisher's; I3 (six stale comments) the finisher's; I4 (stop()-from-handler) the observation, no
  caller in the tree; I5 (literal Prometheus rows) /metrics met by name; I6 (the plan's arch-next/
  reference paths absent from this worktree) the plan/tree mismatch class; step_overhead stays
  unsatisfiable until 0ea3c250f8 folds (tests/perf absent from this tree - carried as in the six prior
  reviews).

## Test results (final tree `75b8fef0ef` + the report commit)

Environment: 40 cores, `/opt/llm/saguaro/.venv/bin/python` (3.13.5), `TMPDIR=$PWD/scratch` (absolute -
the int-p3a trap), `CUDA_VISIBLE_DEVICES=` for every test run. No GPU, no engine, no `nvidia-smi`.

- **cmake configure:** rc 0 - `scratch/build`, `-G Ninja -DCMAKE_BUILD_TYPE=Release
  -DMAYA_BUILD_TESTS=ON -DMAYA_NATIVE_EXPERTS=OFF` (the int-p3a/b/c flags).
- **Full CPU ninja build:** rc 0 - 210 steps ([210/210]; 206 at int-p3c, +4 from the wave D's two
  seats - compile + link each), zero warnings, zero errors. The 11 `EXCLUDE_FROM_ALL` non-GPU targets
  built by name (the house way, [23/23] rc 0): `ds4_engram_reader_test ds4_multi_attn_plan_test
  ds4_prompt_mem_test ds4_cpu_prepare_rows_test ds4_cpu_prepare_stub_test hipblaslt_table_list_test
  env_report_test env_switch_test idle_gate_test glm_live_pf_test granule_arena_test`.
- **ctest:** **99/99 pass, 100%** (21.42 s) - up from 97 at int-p3c: `+pause_path_test` (#13),
  `+mem_worker_test` (#93). Direct runs: **mem_worker_test 85 checks** (the branch's count, matching
  to the digit), **pause_path_test 86 checks** (64 at the branch + the 22 from the nit folds),
  **grow_path_test 49 checks** - the branch's +57-line pin (GrowPath::growth()/pregrow(), 12 checks)
  RAN here for the first time (the branch's Run-ONLY list had it built-not-run); green.
- **Engine CPU tests:** NOT re-run - zero engine-TU delta from the base (generate.cpp, session.cpp,
  layer.cpp, layer.hpp all 0-line; the only engine files changed are the two test-only headers and
  their tests, compiled by the top-level ctest seats above), so int-p3c's 15-module results carry over
  unchanged; the plan does not name them (its four: build, ctest, serve suite, tools suite).
- **serve suite:** `python -m unittest discover -s serve -p "test_*.py" -t .` - **2138 tests, 0
  failures, 0 errors, 24 skipped**, rc 0 (1325.2 s). The two load-flaky tests the plan names
  (`test_load_crash.RealCrash.test_a_direct_start_stands_with_the_crash_page`,
  `test_starting.RealStart.test_a_failed_load_stands_with_the_error_and_offers_the_last_config`) did
  NOT fire in this run - the plan's "if only those fail, re-run them alone" clause was not exercised.
  The count matches int-p3c exactly (both branches carry 0-line serve/ diffs).
- **tools suite:** `tools/run_tests.py` - **3188 tests, 3148 ok, 33 skipped, 7 failed (5F + 2E)**,
  rc nonzero by design on the known set (688.5 s). Breakdown:
  - **The pre-existing set (5):** `test_glm_oracle` + `test_shards` (ERRORs - `ref/` is absent from
    this worktree, the documented importers), `test_api_doc.test_no_unmapped_route_families`
    (documented pre-existing), `test_rename_upstream` x2 (the stale-name check).
  - **`test_repo_tidy.test_no_task_files_tracked`:** the pre-existing category (flags the tracked
    integration records). Its list shifted by one name from int-p3c's run, as expected:
    `REPORT-int-14b.md, REPORT-int-p3a.md, REPORT-int-p3b.md, REPORT-int-p3c.md, docs/REVIEW-LINT.md`
    - REVIEW-RESULT.md left the tree at the pause merge, REPORT-int-p3c.md has been tracked since
    int-p3c's report commit. This report's commit adds REPORT-int-p3d.md (a sixth name - open question
    1; int-p3a's open question 1 stands).
  - **The documented flake (1):** `test_setup_ling.test_model_step_checks_the_sha256` (the ZFS-mtime
    flake, "SystemExit not raised") - **green in isolation on the final tree** (1 test, OK; int-p3c
    saw the same pattern - failed twice in the full run, green on the third). int-p3c's other tools
    flakes (test_p40_sweep_disk, test_setup_tui x2) did NOT fire here.
- **Checks:** `tools/lint/raw_alloc.py` rc 0; `tools/check_env_ban.py` rc 0 (**3116 reads, all in the
  allowlist, 2263 pairs** - identical to int-p3c's figures); `tools/gen_tuning_table.py --check` rc 0;
  `tools/gen_env_switch_table.py --check` rc 0.
- **Generated files:** `serve/qfn_engine.py` and `engines/qfn/serve/server.py` 0-line diffs from the
  base (byte-identical; the generated-file rule trivially satisfied - no hand-edit, no generator run
  owed; `tools/saguaro/extract_qfn_engine.py` not needed).
- **Task files:** none tracked (verified by `git ls-files` against every task-file name); the
  interrupted run's MERGE-STATUS.md and .merge-rc removed from the worktree; PLAN-int-p3d.md left on
  disk, untracked/excluded (the manager's input).

## GPU work owed to the manager (none run here - no GPU, no engine, no `nvidia-smi`)

The plan's next step is the manager's card batch 2 (CB2) on the built tree (`scratch/build`, Release,
at `75b8fef0ef`; the report commit is docs-only). Per branch, from their reviews and reports:

- **p3-pause-engine** (its review's list, carried): CB2 G4 pause/resume on cards; CB2 G4 two
  equal-rank growers into a FORCED TEST config both finish; the engine builds (CUDA/HIP/Metal) with
  the wiring once the engine wiring lands (the glue stays unwired here - M1's fold fixed the mechanism
  at the glue level; L1's claim release/re-admit remains the wiring's, the branch report's open
  question 1); Q8/Q18 on cards (the serve-side QE-replay half exists, serve/test_line_pause.py,
  pre-existing); the grow-path rewiring itself (the branch FIX-REPORT's F1).
- **p3-mem-thread-pregrow** (its sixth review's list, carried; item 1 answered by this plan): the
  p3-pregrow-wiring landing's toolkit build (CUDA/HIP - the first real link check of the rewiring; the
  landing was compile-verified but not link-verified nor run on the branch); the real-backend worker
  run (pieces-mode registration observed off the step, the refusal fallback, the drain); CB2 G3 numbers
  (grow_stall 0, step host seconds - noting its dependency on the glue's gate attachment, I2);
  step_overhead after the 0ea3c250f8 fold (tests/perf absent from this tree); grow_path_test's first
  card-box run + the M1/N1/wiring pins re-run with the finisher's wiring; the finisher's checklist
  (the VMM hook at pregrow_wiring()'s construction line - pregrow_wiring() itself lands with
  p3-pregrow-wiring, not here; the gate attachment, StepHostClock bracketing + emission, the
  tail-drain's supersession, the six comments I3, the I4 stop()-from-handler rule, I6).
- **The engine builds** with the merged tree are the manager's CB2 prerequisite - the engine TUs carry
  zero delta from int-p3c, so int-p3c's engine-build list stands; the wave's additions are test-only
  (the two top-level seats, both green in ctest above).
- The integration run's full serve suite on a card box, per int-p3a's list (carried).

## Rules checked

- **No GPU** anywhere: no CUDA/HIP test binary, no engine, no `nvidia-smi`; CPU-only builds and tests
  (cmake/ninja/ctest/g++/python only).
- **Worktree containment:** every read and write stayed inside this worktree. No `/tmp`, no `/opt/llm`
  (except the documented venv python), no other `/data/llm` folder. `ref/` and `plans/` are absent
  here and were not sought; the branch reviews' rule ids were taken at face value from their records
  (as int-p3c's run did).
- **Relative paths only**; temp files, build output and every log under `scratch/`. One process
  deviation, disclosed: the isolated setup_ling flake re-run used a single `cd tools` (the module is
  not importable as `tools.test_setup_ling` from the root - tools/ carries no `__init__.py`); no
  state or result impact, the run green.
- **Committed after each step;** `git add` named paths only - never `git add -A` (the report itself
  goes in with `git add -f`, the house way for the excluded integration reports - shared exclude line
  1787; the int-p3b/p3c precedent). No `Co-Authored-By`, `Claude-Session` or `Assisted-by` lines.
- **`serve/qfn_engine.py` never edited by hand** - byte-identical to the base (0-line diff; the
  generator route was not needed).
- **No test weakened** to pass: the nit folds ADDED checks (pause_path_test 64 -> 86; grow_path_test's
  new pins ran green); nothing deleted, nothing skipped to reach a green; the flakes were re-run, not
  edited.
- **No sub-agents, no questions asked** (unattended). **No `git stash`, no `pkill -f` / `pgrep -f`,
  no `cd ..`** (the one `cd tools` above is the sole exception, disclosed).
- **House merge conventions:** one merge per branch in the plan's order; agent working files kept out
  of the tree (REVIEW-RESULT.md, FIX-REPORT.md, REPORT-p3-mem-thread-pregrow.md); conflicts resolved
  per the plan (the call-site rewiring kept out - the re-scope; CMakeLists the union of both sides'
  seats); named-path operations throughout.
- **The plan's test clause honoured:** the plan names build, ctest, serve suite, tools suite - exactly
  those were run (plus the house's four cheap checks and the isolated flake re-run); the engine's
  standalone modules were not (zero engine-TU delta, their int-p3c results carry; open question 5).

## Open questions for the manager

1. **The plan says "REPORT-int-p3d.md untracked"; the run brief says write it and commit it.** This
   run follows the brief and the int-p3b/p3c precedent (the report is committed with `-f`; it is on
   the shared exclude, line 1787). Committing it adds `REPORT-int-p3d.md` to `test_repo_tidy`'s
   flagged set (a sixth name - the same pre-existing category as int-p3c's open question 1). Say the
   word if it should come out.
2. **The fake compat surface (285322aecb) is landed although it exists to enable the call-site
   rewiring the plan routed out.** It is inert (the review verified every fake-dependent target
   rebuilds clean with it; no fake test links the engine's TUs; the CUDA/HIP/Metal builds never see
   the file) and p3-pregrow-wiring - cut from the same tip `be862213df` - carries it regardless. If
   the manager prefers the merge to carry only the handler's files, it is a one-commit revert; the
   review's M1 routing question named dded2cf010 alone, which is the part kept out.
3. **REVIEW-RESULT.md's departure from the tree.** The predecessor's pause merge deleted it (the
   int-p3c pattern had kept HEAD's side --ours across the wave-C merges); this run kept it deleted
   for the pregrow merge (the shared exclude's line 42 + the FIX-REPORT.md "agent working files stay
   out of the tree" rule are the consistent reading). The branch review records live in git history
   (`5b194aeeb2`, `be862213df`). If the integration record should live in the tree, that is the
   manager's decision (test_repo_tidy flags it by name either way - int-p3a's open question 1).
4. **The flakes.** The two serve load flakes did not fire (the plan's re-run clause unexercised); the
   tools setup_ling ZFS-mtime flake fired (green in isolation - int-p3c's open question 5's
   `(size, mtime_ns)` cache-key knob stands); int-p3c's p40_sweep_disk/setup_tui flakes did not fire.
   All listed, none fixed - the waits' timeouts and the cache key are outside this plan.
5. **The engine standalone CPU tests were not re-run** (not plan-named; zero engine-TU delta - the
   int-p3c 15-module results carry unchanged). If the manager wants them re-run against the final tree
   anyway, they are cheap (int-p3c's list and commands stand in its report).
6. **p3-pregrow-wiring has not diverged yet** - it points at the same tip as mem-thread-pregrow
   (`be862213df`). The call-site landing (dded2cf010), the VMM hook, the gate attachment, the
   StepHostClock emission and the finisher's checklist are its work; the manager's CB2 pregrow
   behaviour depends on that merge. The plan's re-scope ("separate, not in this merge") is recorded
   in the merge commit `404edc015d`.
7. **The interrupted predecessor's artifacts.** MERGE-STATUS.md and .merge-rc are removed (working
   files, not product; their content - the base ref, the merged branch, the three conflicted files -
   is recorded in this report and the merge commit). PLAN-int-p3d.md is left on disk, untracked and
   excluded (the manager's input). The predecessor's pause-engine merge (7c045390c2) carried a
   one-line message; this run did not amend it (the history stands as the predecessor left it).