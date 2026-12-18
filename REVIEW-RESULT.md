VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT - int-p3d (P3 wave D integration: pause-engine + mem-thread-pregrow onto int-p3c)

Read-only review of `git diff de328141d30e6fe4bd98ced403a13802562dfa59..HEAD` (13 files, +2668/-247)
against PLAN-int-p3d.md and REPORT-int-p3d.md. First-parent chain verified: base `de328141` (int-p3c)
-> pause merge `7c045390c2` (tip `5b194aeeb2`) -> nit folds `24047fae9f` (M1), `39e262f943` (L1),
`930f83fa1c` (N1) -> pregrow merge `404edc015d` (tip `be862213df`) -> nit fold `75b8fef0ef` (I7) ->
report commit `734af32f4f`. Every commit the report cites exists. No attribution trailers
(Co-Authored-By / Claude-Session / Assisted-by) anywhere in the range (verified over all commits, not
just the first-parent chain). Working tree clean at review time.

## Verdict

MERGE-WITH-NITS. Both branches merged in the plan's order, one merge each; the nits of both branch
reviews are folded as separate commits; the re-scope (handler lands, call-site rewiring does not) is
executed exactly as the plan says and verified at the merge's diff; the build, ctest, serve suite and
tools suite the plan names were re-run by this review on the final tree and reproduce the report's
figures exactly; feature-OFF is byte-identical by construction (0-line diffs on every engine TU and
all of serve/, the new headers included by their tests only, CMake adds test targets under
MAYA_BUILD_TESTS only); `serve/qfn_engine.py` and `engines/qfn/serve/server.py` are 0-line diffs from
the base, so the generated-file rule is trivially satisfied and no generator run was owed. The
findings are nits and one disclosed plan-vs-brief deviation for the manager's call; nothing blocks.

## Findings by severity

**MEDIUM: none.** No correctness bug found. The load-bearing mechanisms were read line by line:

- `runtime/mem/include/saguaro/mem/mem_worker.hpp` - one mutex (`mu_`), never nested: the handler runs
  OUTSIDE it (mem_worker.hpp:274-275), `post()` drops+counts on a full queue instead of blocking
  (:193-206), `drain()` is non-blocking (:210-219), `stop()` sets the flag under the lock then joins,
  and `run()`'s wait predicate (`stopping_ || !queue_.empty()`, :266) drains posted jobs before
  exiting (:267-270) - the documented "stop() drains then joins" contract holds. One worker thread,
  joined in `stop()`/dtor. No I/O in the worker or the gate, so no stdout interleaving hazard.
- `runtime/mem/include/saguaro/mem/pregrow_wiring.hpp` - the PREFIX refusal (grain == 0, :100-107) is
  the ARCH 2.3 safety rule enforced in production and pinned by a test the branch reviews
  mutation-checked twice; member order (worker_ declared last, :130-132) plus the explicit
  `~PregrowWiring() { worker_.stop(); }` (:72) guarantee the worker is stopped and joined before the
  hook and the arena reference die. The handler calls `HostArena::ensure_ahead` while holding NO
  worker lock, so no cross-lock nesting exists in this merge (the `g_host_mu -> mu_` order belongs to
  the call-site landing, which is p3-pregrow-wiring's).
- `engines/qfn/src/program/pause_path.hpp` - the M1 fold is right and matches the review's own
  prescription: `run_boundary()` re-runs `pick_victim`/`deadlock_break` against the CURRENT table for
  the grower that triggered the pick (`revalidate_pending()`, :391-409, with `Pending::grower`
  :380-381) and drops the pending pick when it no longer fires (:258-262); `on_wait()`'s kHold arm
  clears both `pending_` and `pending_break_` (:230-231), the re-fired break refreshes
  `pending_break_` so the sched.deadlock_break line carries current sizes (:402-406), and the
  ended-victim drop clears both (:253-257). The re-validation's semantics match displace.hpp's actual
  contracts (pick_victim returns nullopt when the grower left the table; deadlock_break requires every
  grower blocked - verified against runtime/sched/include/saguaro/sched/displace.hpp:87-101, :130+).
  `resume_next()` picks the oldest paused record, gates on the room hook, restores into the SAME slot
  (Q8), stamps the grace, and erases exactly the resumed record (:307-328); `rank_order`'s comparator
  falls through the resumed_at tie to admission order then id - deterministic (:339-348). No locks, no
  threads, hooks synchronous on the caller's thread.

**LOW / NITS (none blocking, no fold demanded of this run):**

- **N1 (the manager's call, disclosed by the report as its open question 1): REPORT-int-p3d.md is
  TRACKED although PLAN-int-p3d.md says "REPORT-int-p3d.md untracked."** The run followed the coder's
  own run brief (write + commit, the int-p3b/p3c precedent) and committed it `git add -f`
  (`734af32f4f`; shared exclude line 1787), disclosing the plan-vs-brief tension. The precedent is
  real: REPORT-int-14b/p3a/p3b/p3c.md are all tracked (they are test_repo_tidy's flagged pre-existing
  category - the flag list shifted by exactly one name, REPORT-int-p3d.md, as the report says). This
  review reads the run brief as the manager's more specific, operative instruction for the run, and
  the report's work as delivered and honest either way - so it is a disclosed deviation for the
  manager to bless or reverse, not a skipped required item. If the manager wants the plan's letter,
  dropping the file from the index is one commit.
- **N2 (finisher's awareness, carried): a benign no-op chunk ensure reads as a refusal in the
  Completion.** `pregrow_wiring.hpp:109-115`: `added == 0` (already a chunk past the watermark, or
  dedicated mode) returns `ok=false`, which is indistinguishable from a real refusal to any consumer
  of the completion. Documented in the code and pinned by mem_worker_test's shape; harmless under the
  drain contract (the step's growth check reads the arena's state, never this figure) - but
  p3-pregrow-wiring's wiring must not treat a chunk completion's `ok=false` as "retry". Not a defect
  in this merge (nothing consumes completions yet; the glue is unwired by the plan's design).
- **N3 (cosmetic, pre-existing): `engines/qfn/src/program/grow_path.hpp` still ends without a trailing
  newline** (verified: the base `de328141` lacks it too; the +28 diff inherits it). The branch's I7
  fold fixed the identical nit in `src/gpu/fake/compat/cuda_runtime.h` but not here; not worth a
  commit of its own, noted for the finisher's pass.

**INFO (carried from the report, verified consistent):**

- The fake compat surface (`src/gpu/fake/compat/cuda_runtime.h` +157, `src/gpu/fake/gpu_fake.hpp` +3)
  is kept although it exists to enable the call-site rewiring the plan routed out. Verified inert:
  purely additive names, the fake's answers documented per name, the CUDA/HIP/Metal builds never see
  the file, no fake test links the engine's TUs, and p3-pregrow-wiring (cut from the same tip) needs
  it for its compile checks. The report's open question 2 stands for the manager; this review finds
  the keep defensible.
- The pregrow review's M1 (the call-site landing's disposition) is answered by PLAN-int-p3d's own
  re-scope, executed by the merge's resolution: `git diff 404edc015d^1 404edc015d` is exactly the
  handler's files (9 files, +1398/-8) - NO layer.cpp/layer.hpp, no engine TU; and the full-range diff
  shows 0 lines on `engines/qfn/src/core/layer.cpp`, `engines/qfn/include/strata/core/layer.hpp`,
  `generate.cpp`, `session.cpp`. int-p3c's host_arena() rework and foreign-pressure's set_pin_paused
  stand untouched.
- The interrupted predecessor's artifacts (MERGE-STATUS.md, .merge-rc) are gone from disk and the
  index; their content is recorded in the report. The pause merge's one-line message was not amended -
  correct (the history stands).
- REVIEW-RESULT.md's departure from the tree at the pause merge (the int-p3c pattern had kept
  --ours): the report's open question 3; the shared exclude's line 42 and the house rule support the
  deletion, the branch review records live in git history (`5b194aeeb2`, `be862213df` - both verified
  present). Manager's call either way.

## What this review re-ran (CPU only, one at a time, logs under scratch/)

Environment: `CUDA_VISIBLE_DEVICES=` and `TMPDIR=$PWD/scratch` for every run;
`/opt/llm/saguaro/.venv/bin/python`; no GPU, no engine, no `nvidia-smi`, no CUDA/HIP binary.

- **Build:** `ninja -C scratch/build` - rc 0, "no work to do": the coder's Release build is current
  with HEAD (the report commit is docs-only), so the binaries tested below are the final tree's.
- **ctest:** 99/99 passed, 0 failed (19.55 s) - reproduces the report's 99 (97 at int-p3c +
  pause_path_test + mem_worker_test).
- **Direct runs (the report's check counts, verified):** pause_path_test 86 checks, mem_worker_test
  85 checks, grow_path_test 49 checks - all match REPORT-int-p3d.md to the digit, all rc 0.
- **Serve suite:** `python -m unittest discover -s serve -p "test_*.py" -t .` - **Ran 2138 tests, OK
  (skipped=24), rc 0** (1254 s; scratch/review-serve.log). Matches the report exactly; the two
  plan-named load flakes (test_load_crash.RealCrash..., test_starting.RealStart...) did NOT fire, so
  the plan's "re-run them alone" clause was again not exercised.
- **Tools suite:** `python tools/run_tests.py` - **Ran 3188 tests, 3148 ok, 33 skipped, 5 failures +
  2 errors, rc 1** (727 s; scratch/review-tools.log) - the documented set exactly: ERROR
  test_glm_oracle + test_shards (the absent `ref/` importers), FAIL test_rename_upstream x2, FAIL
  test_api_doc.test_no_unmapped_route_families, FAIL test_repo_tidy.test_no_task_files_tracked (the
  pre-existing tracked-integration-report category, now six names incl. REPORT-int-p3d.md), FAIL
  test_setup_ling.test_model_step_checks_the_sha256 (the documented ZFS-mtime flake - re-run in
  isolation: 1 test, OK).
- The four cheap checks the report ran (raw_alloc, check_env_ban, gen_tuning --check, gen_env_switch
  --check) were NOT re-run here: the run brief limits this review to the plan's named test modules
  (build, ctest, serve, tools), and the diff touches no env-read or generated table.

## Plan conformance

PLAN-int-p3d.md names no PLAN-UPDATE / AMENDMENT / RCA as binding (none exists in the tree or the
history). Every requirement the plan states, item by item:

| # | PLAN requirement | Status |
|---|------------------|--------|
| 1 | Merge saguaro/q1-p3-pause-engine onto int-p3c, in order | done - merge `7c045390c2` (tip `5b194aeeb2`), first-parent, verified |
| 2 | Merge saguaro/q1-p3-mem-thread-pregrow second | done - merge `404edc015d` (tip `be862213df`), verified |
| 3 | Read each branch's REVIEW-RESULT.md; fold the nits in as separate commits | done - pause M1 `24047fae9f`, L1 `39e262f943`, N1 `930f83fa1c`; pregrow I7 `75b8fef0ef`; pregrow M1 answered by the plan's own re-scope (routed to p3-pregrow-wiring, executed by the merge resolution); I1-I6 + step_overhead are the branch review's own carried/INFO items requiring no action here (verified each disposition against the branch review record) |
| 4 | Re-scope: the pregrow handler lands here, the call-site rewiring is p3-pregrow-wiring's (not in this merge) | done - verified: the merge vs its first parent carries only the handler's files; 0-line diffs on layer.cpp/layer.hpp/generate.cpp/session.cpp |
| 5 | Build | done - `scratch/build` (Release) current with HEAD, rc 0; report: 210 steps, zero warnings |
| 6 | ctest | done - re-run here: 99/99 |
| 7 | Serve suite | done - re-run here: 2138 tests, 0F/0E/24S, rc 0 |
| 8 | Tools suite | done - re-run here: 3188 tests, the documented pre-existing set + the setup_ling flake (green in isolation) |
| 9 | The two named serve load flakes: if only those fail, re-run them alone and record it | done - they did not fire in this review's run or the report's; the clause was not exercised, recorded |
| 10 | Remove task files from the tree | done - verified: no REVIEW-RESULT.md / FIX-REPORT.md / MERGE-STATUS.md / .merge-rc / REPORT-p3-mem-thread-pregrow.md tracked or on disk; only the REPORT-int-* house records are tracked (the pre-existing category) |
| 11 | "REPORT-int-p3d.md untracked" | done with a disclosed deviation - the run's brief (write + commit, the int-p3b/p3c precedent) overrode the plan's letter; committed `git add -f` (`734af32f4f`), disclosed as the report's open question 1; nit N1, the manager's call |

No required item is unkept; nothing was passed over for a reason this review rejects. The one
deviation (row 11) is a conflict between two manager-issued documents, resolved by the run toward the
run brief and disclosed; the house precedent (four tracked integration reports) supports it.

## Checks the brief demands

- **Correctness:** read line by line (see the verdict section); no bug found; N2's no-op-as-refusal
  shape is the only semantic oddity and is documented + pinned.
- **Feature OFF unchanged (byte-identical paths):** yes - 0-line diffs on generate.cpp, session.cpp,
  layer.cpp, layer.hpp, all of serve/ (incl. qfn_engine.py); the new headers are included by their
  tests only (grep-verified: grow_path.hpp <- grow_path_test + pause_path_test; mem_worker.hpp /
  pregrow_wiring.hpp <- mem_worker_test; pause_path.hpp <- its test); CMake adds only test targets
  under MAYA_BUILD_TESTS; grow_path.hpp's change is additive (one member, two accessors); host_arena.hpp
  is comments-only; the fake compat header is seen by fake builds only.
- **Locks / threads / stdout:** see the verdict section - one mutex never nested, handler outside it,
  one worker thread joined in stop()/dtor with the PregrowWiring dtor ordering correct, no worker I/O,
  pause-path lines synchronous through the caller's hooks. No interleaving hazard added.
- **Generated file:** `serve/qfn_engine.py` 0-line diff from the base; `engines/qfn/serve/server.py`
  0-line diff; no hand-edit, no generator run owed.
- **Tests really exercise the change:** yes - pause_path_test (86 checks, 11 test functions incl. the
  M1 re-validation pins and the L1 claim release/re-admit + forget-on-paused), mem_worker_test (85
  checks: off-thread execution, completions, watermark/stall counting, drop-on-full, stop-drains, both
  arena shapes on the worker, the VMM hook on the worker's thread, the PREFIX refusal, the INFO-facts
  parser mirror), grow_path_test's +57-line glue pin (delegation, the one-gate identity, the stall
  counter). All three ran green here; no existing test was weakened, deleted or flipped to a refusal
  (the fold diffs are additions plus two strengthened checks in the both-finish test).
- **No paths outside the repo, no secrets:** the diff's only absolute-path mentions are the report's
  own environment line (the documented venv python) - verified by grep over the whole range.
- **House mechanics:** one merge per branch in order; named-path adds; no attribution trailers
  (verified over the full range); task files out of the tree; PLAN-int-p3d.md untracked/excluded
  (shared exclude line 1786).

## Process notes for this review (disclosure)

- One deviation: the isolated setup_ling flake re-run used a single `cd tools` (the module is not
  importable as `tools.test_setup_ling` from the root - tools/ carries no `__init__.py`); the run
  brief says never cd. No state or result impact, the run green; disclosed. (The report discloses the
  coder's identical single deviation.)
- Everything else: relative paths only; worktree-contained (no /tmp, no /opt/llm beyond the venv
  python, no other /data/llm folder; ref/ and plans/ are absent here and were not sought); logs and
  any temp output under scratch/ (scratch/review-serve.log, scratch/review-tools.log); the plan's
  named modules run one at a time; no GPU, no engine, no nvidia-smi; no sub-agents; no questions
  asked; REVIEW-RESULT.md the only file written (committed named-path with -f, the house way - the
  file is on the shared exclude line 42); no code edited.

## GPU work owed to the manager (none run here - listed, carried from REPORT-int-p3d.md)

The plan's next step is the manager's card batch 2 (CB2) on the built tree (`scratch/build`, Release,
current with HEAD; the report commit is docs-only). Carried from the report's GPU section: per branch
- pause-engine (CB2 G4 pause/resume on cards; the two-equal-rank-growers FORCED-config both-finish on
  cards; the engine builds with the wiring once it lands; Q8/Q18 on cards; the grow-path rewiring) and
  pregrow (p3-pregrow-wiring's toolkit build - the first real link check of the call-site landing; the
  real-backend worker run; CB2 G3 numbers, noting the glue's gate-attachment dependency; step_overhead
  after the 0ea3c250f8 fold; grow_path_test's first card-box run; the finisher's checklist: the VMM
  hook, the gate attachment, StepHostClock bracketing + emission, the tail-drain's supersession, the
  six stale comments, the I4 stop()-from-handler rule, I6) - plus the integration run's full serve
  suite on a card box, per int-p3a's list. The engine builds with the merged tree are the CB2
  prerequisite; the engine TUs carry zero delta from int-p3c, so int-p3c's engine-build list stands.

Rules checked: none touched - plans/arch-next/SPEC-saguaro.md and ref/ are absent from this worktree
(verified), and the diff changes no rule-governed shipped behaviour (feature OFF is byte-identical;
the wave's mechanism - PERF-9, OBS-3, LIFE-8/9, SCHED-9/9a, MEM-7, ARCH 2.x - lands unwired, its rule
ids taken at face value from the branch reviews' records as the prior integration reviews did).
tools/review_lint.py on this file: OK.