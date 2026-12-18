VERDICT: MERGE-WITH-NITS

# REVIEW-RESULT int-p3c - the wave C integration onto int-p3b, reviewed against PLAN-int-p3c.md and REPORT-int-p3c.md

Review of `git diff 90e6c055921b4fa4e485f9c1a789ec3f406d2f1b..HEAD` (53 files, +6263/-697: the six wave-C
`--no-ff` merges in the plan's order, the two round-3 re-merges, the two integration fixes, the report) in
this worktree. Read-only: this file is the only thing written. The verdict carries ONE HIGH process finding
(F1 - the grow-path merge stands under a claimed manager override that is recorded nowhere in version
control) that goes to the manager to ratify in version control or revert; the code itself is verified sound
and re-verified below. No required deliverable was skipped, no test was weakened, nothing answered -> refused
(the two integration fixes are a mis-pin corrected and a stale constant caught up - both verified against the
code they pin), so the brief's FIX-FIRST triggers do not fire; F1 is an addition under claimed authority,
disclosed and escalated by the coder, and the manager decides it.

## Findings, by severity

### F1 (HIGH, process - goes to the manager): the grow-path merge was taken at a FIX-FIRST tip under a manager override that is recorded nowhere in version control, and the merge commit itself does not disclose it

- The plan (PLAN-int-p3c.md:3-5) gates on `plans/q1/CARD-BATCHES.md` / `sup/events.log` "review passed" and
  orders: "A branch not yet passed: leave it out and list it in MERGE-STATUS.md." The gate sources are absent
  from the tree AND from history (`git log --all -- plans/q1/CARD-BATCHES.md sup/events.log`: empty; `plans/`
  and `sup/` do not exist here - verified). The coder substituted the branch-tip `REVIEW-RESULT.md` verdict,
  disclosed (REPORT-int-p3c.md:9-11; MERGE-STATUS.md:10-17, untracked).
- Under that substituted gate, five branches' tips carry MERGE-WITH-NITS (passed); `q1-p3-grow-path` carries
  **FIX-FIRST at every point**: the tip merged (`8a439a1ce8`, the re-review - merge `d1aaf1a24d`, parents
  `90e6c05592 8a439a1ce8`) and the current tip (`d146f994d3`). Both FIX-FIRST verdicts are about the same
  thing: the branch's own plan steps 2-4 (the ClaimBook + Broker rewiring) were deferred by the branch, not
  defects in the merged content.
- The coder merged `8a439a1ce8` anyway "under the disclosed manager override" (REPORT-int-p3c.md:24-25;
  MERGE-STATUS.md:23). **The override is not verifiable from this worktree**: there is no events record, no
  D-row, no plan amendment in version control, and the merge commit `d1aaf1a24d`'s message is a one-liner
  ("Merge saguaro/q1-p3-grow-path into saguaro/q1-int-p3c") with no disclosure. The only records are the
  coder's own report (committed after the fact) and the untracked MERGE-STATUS.md. The same gap applies to
  the force merge `4c1f9d2f27` (one-line message; see F2) - only the memory-modes merge `cbf6af4a92`
  discloses its override in the merge commit itself ("The manager closed the review's only ask ... one minute
  later via the p3-force branch's reconciliation dda06010ee").
- What the grow-path merge actually carries, verified first-hand: (a) the glue is INERT - `generate.cpp` has
  zero `ClaimBook`/`GrowPath`/`grow_path` references (grep count 0), `grow_path.hpp` is included only by its
  own test (`grow_path_test.cpp`), `claims.hpp`'s `book_grant` (+24) serves only that library; (b) step 1 is
  a real, intended behaviour change with no OFF switch: the memory-shortfall path in `slot_grow_or_end` went
  from ending the answer (`slot_end(b, ram/vram/length)`) to waiting - one `BWAIT <slot> memory` per wait,
  `return 2` (generate.cpp:19527-19545; the flag lifecycle: set once per wait :19534-19537, cleared on grow
  :19510 and on slot_end - the merge diff shows the `sl.bwait_mem = false` line) - the branch's reviewed
  Q13/CTX-1 fix, reviewed across two branch reviews with no correctness finding on step 1; (c) the
  composition with foreign-pressure's wait in the same function reads coherent: the pressure return-2 first
  (generate.cpp:19525-19526, heartbeat owned by `foreign_pressure_step` at 1 Hz), then grow-path's BWAIT
  memory fall-through (:19534-19545); (d) it is pinned: `grow_path_test` is ctest seat #12
  (CMakeLists.txt:397-401), 97/97 green in my re-run.
- The branch's current delta (steps 2-4, `generate.cpp` +412, 6 files +770/-472) IS left out and IS listed
  in MERGE-STATUS.md:23 - that half of the plan clause is done.
- Why this is not FIX-FIRST under the brief's triggers: no required deliverable is absent (all six branches
  are landed or listed; the five passed branches are landed at their passed states), no test flipped or
  weakened (verified below), and the deviation is an ADDITION under claimed manager authority - disclosed,
  escalated by the coder (REPORT-int-p3c.md open question 2) and the manager's to settle. The house precedent
  is the base itself: the int-p3b review (90e6c05592) took MERGE-WITH-NITS with a disclosed override of the
  plan's REPORT-tracking wording. But the override's absence from version control is a real gap: the
  integration line today carries code the plan says to keep out, on the strength of an instruction nobody
  outside the coder's run can check.
- **The ask:** the manager either (1) records the ratification in version control (a D-row or the events
  record the plan's own gate names), or (2) instructs the revert of `d1aaf1a24d` (the revert is clean: the
  glue is unwired and step 1's paths are local to `slot_grow_or_end` + `BSlot` + `slot_end`). Until then the
  deviation stands disclosed and flagged, not settled.

### F2 (LOW, documentation accuracy): the re-merge messages attribute disclosures to merge commits that carry none

- `758bb107d5`'s message says "the FIX-FIRST override disclosed in 4c1f9d2f27" - but `4c1f9d2f27` (the force
  merge) has NO body: one subject line (`git log -1 --format='%B' 4c1f9d2f27`). Same for `d1aaf1a24d`. The
  overrides were disclosed only later, in REPORT-int-p3c.md. The house pattern should put the override and
  its source in the merge commit at merge time (as `cbf6af4a92` does).
- No state impact: the force final state is compliant regardless - verified `git diff 12adde58af
  bc7aaa6cbb` is FIX-REPORT.md + REVIEW-RESULT.md only (zero code), and `758bb107d5`'s tree is identical to
  its first parent's (empty diff), so the code merged at `4c1f9d2f27` IS the code of the passed round-3 tip.
  Same check for memory-modes: the delta `4ea72a4ce1..4a0f1ec953` is one `generate.cpp` comment line + two
  doc files, and `7937b2eaa3` adds exactly that comment line.

### N1 (nit): the tree's REVIEW-RESULT.md is the grow-path re-review record, and this review's commit replaces it

- Provenance as disclosed (REPORT-int-p3c.md:77-84; MERGE-STATUS.md:60-66): the base carried the int-p3b
  record; the grow-path branch replaced it and that replacement entered through `d1aaf1a24d`'s clean
  auto-merge; every later merge kept it (`--ours`). Verified: REVIEW-RESULT.md:1-3 is the grow-path re-review
  (VERDICT: FIX-FIRST). `test_repo_tidy` flags it by name (tools/test_repo_tidy.py:22 - the pre-existing
  category; my tools-suite run's 6-name list matches the report's exactly: REPORT-int-14b.md,
  REPORT-int-p3a.md, REPORT-int-p3b.md, REPORT-int-p3c.md, REVIEW-RESULT.md, docs/REVIEW-LINT.md). This
  review follows the house pattern: the replaced records stay in git history.

### N2 (nit, carried from the branch reviews): the ungated stderr wait log

- generate.cpp:19541 logs "elastic slot %d waits at %lld tokens" to stderr on EVERY settle of a held slot -
  ungated (the grow-path re-review's N4, LOW; diagnostic only - the BWAIT the server reads is gated
  once-per-wait). Carried, not fixed here.

### Observations (non-blocking)

- O1: REPORT-int-p3c.md's open questions 1-9 stand as written; OQ2 (grow-path's unmerged delta - merged with
  F1 above) and OQ5 (REVIEW-RESULT.md provenance) are the manager's.
- O2: the report's open question 7 is accurate - `broker.hpp` genuinely gains a `queued_` counter and
  `has_queued()` (verified in the diff: lend/reclaim maintain it, the check is one integer compare), more
  than the step-overhead merge message's "comment + test-hook plumbing"; exercised by `step_overhead` and
  `lock_test`, both green. The merge message was under-describing; the history was not amended (disclosed).
- O3: my tools-suite re-run (below) did NOT reproduce the three load flakes the report lists
  (`test_p40_sweep_disk`, `test_setup_tui` x2) and DID reproduce the documented `test_setup_ling` sha256
  ZFS-mtime flake (SystemExit not raised; the test and the code under it carry zero diff from this
  integration - verified). Consistent with "documented flakes", listed not fixed.
- O4: the generated-file rule has no object in this tree, as the report says: `serve/qfn_engine.py` is the
  SOURCE here (its header; the generator route was deleted by ancestor 3b064de7d9 - `tools/saguaro/
  extract_qfn_engine.py` and `engines/qfn/serve/server.py` do not exist), and it is byte-identical to the
  base (empty diff - never touched). `serve/server.py` (hand-written, +39/-9, force's UPDATE 1 half) is the
  source, not a generated file.

## Verification this review re-ran (CPU-only, worktree-contained, relative paths, one module at a time)

Environment: `/opt/llm/saguaro/.venv/bin/python` (3.13.5), `TMPDIR=$PWD/scratch/review-int-p3c`,
`CUDA_VISIBLE_DEVICES=` for every run. No GPU, no engine inference build, no `nvidia-smi`.

- **Build:** `ninja -C scratch/build -n`: "no work to do" - the tree builds current (the only commit after
  the build is the doc-only report).
- **ctest: 97/97, 100%** (19.4 s), including the wave's four new seats: `lock_test` (#7), `grow_path_test`
  (#12), `step_overhead` (#86), `pressure_test` (#91) - registered at CMakeLists.txt:358-360, 397-401,
  2340-2347 (Release-only + CI step at .github/workflows/tests.yml:150-155), 2402-2405.
- **Engine tests, spot re-run** (`scratch/build-qfn`, current - "no work to do"): `memory_modes_test` 47
  checks OK rc 0, `vlen_loan_test` ok rc 0, `settings_file_test` ok rc 0 (the last prints the withdrawn
  force_config warning - the D-041 path live). The report's full 15-test run stands as the coder's record;
  every count I could re-check matches to the digit.
- **serve suite (full, plan-named):** `unittest discover -s serve -p "test_*.py" -t .` - **2138 tests, 0
  failures, 0 errors, skipped=24, rc 0** (935.7 s). The report's final-state claim (0 failures; the 2 errors
  the documented shutdown-timeout flakes) is beaten here: the two flakes did not fire at all in this run.
- **tools suite (full, plan-named):** `tools/run_tests.py` - **3188 tests, 5 failures + 2 errors + 33
  skipped** (695.4 s), every one the pre-existing set or a documented flake: the 2 ERRORs the `ref/`-absent
  importers (`test_glm_oracle`, `test_shards` - `ref/` is empty here, verified); `test_api_doc` and
  `test_rename_upstream` x2 pre-existing (verified no wave-C-added file is flagged); `test_repo_tidy` the
  six tracked integration records (list above, O1/N1); `test_setup_ling.test_model_step_checks_the_sha256`
  the documented ZFS-mtime flake (zero diff, O3). The three load flakes did not fire (O3). The two tests
  fixed by this integration are absent from the failure list. The `FAIL: the on arm's mean KL ...` line is
  the fake-data card-test parsing's own verdict output, as int-p3a/p3b recorded - not a test record.
- **The two integration fixes, module re-runs:** `serve.test_settings_load` 14 OK; `tools.test_settings_schema`
  37 OK - matching the fix commits' claims. The fixes verified against the code they pin:
  - `cc1c8297d2`: the pin now asserts the SERVER schema's own wording - `tools/settings_schema.py:234`
    emits `expected an int, got {_tn(value)}` (verified in the file); the engine's separate `expected an
    integer of at least 0` (`engines/qfn/include/strata/core/settings_file.hpp:154`) is untouched and is not
    what this test reaches. The old assertion pinned wording the tested code never emits (the test could not
    pass - it was a mis-pin, not a valid pin made weaker); the surrounding pins (`config_invalid: `,
    `settings.ram_cap_mib`, `CTX-3`) are unchanged, so the assertion is specific, not softened.
  - `e3001bddfc`: `oom_priority` added to `SEED_KEYS`/`EXPECTED_DEFAULTS` - a catch-up: the schema carries
    the key (`config/settings.toml:33-40`: choices `engine_first/neutral/engine_last`, default `neutral`),
    the engine knows it (`settings_file.hpp:56-59`, the 7 `kSettingsKeys`), only the test's constants lagged.
    Purely additive; no assertion touched.
- **Modules directly pinning the merged behaviour:** `serve.test_server` 252 OK (force's over-allocation
  facts: /metrics `saguaro_overallocated` / `saguaro_overallocation_shortfall_bytes{where}` /
  `saguaro_pin_failed` at serve/server.py:7199-7223, /health `overallocated`/`pin_failed` at
  serve/server.py:10755-10768 - the old `over_allocated` /health key has no consumer left in serve/web/,
  serve/models.py or docs/, verified); `serve.test_paul_kv_180k` 18 OK (the force branch shipped it unrun -
  its generate.cpp string pins verified against the merged tree: `kValid && !r.pin_failed` at
  generate.cpp:8332, `runs_shared(r.pin_failed, ...)` at :8351); `tools.gate.test_gate_run` 49 OK and
  `tools.gate.test_gate_fold` 37 OK (the gate's `overallocated_health_refusal` reads the renamed keys -
  tools/gate/run.py:160-172, 351-352; force_config handling gone, per D-041).
- **Merge integrity:** every merge is a real two-parent commit (`git log --format='%h %p'`), first-parent
  order = the plan's order. Merge-tree parity re-checked on the densest merge (`459e8381e7`, foreign-pressure):
  a fresh `git merge-tree --write-tree` of its parents differs from the commit's tree in EXACTLY the eight
  named files - the 5 hand-resolved (`layer.hpp`, `settings_file.hpp`, `generate.cpp`,
  `settings_file_test.cpp`, `serve/test_settings_load.py`), the kept-HEAD `REVIEW-RESULT.md`, and the two
  dropped agent files (`FIX-REPORT.md`, `REPORT-p3-foreign-pressure.md`). The 4 `generate.cpp` conflict
  hunks read verified in the final tree: `fp_shared = !dedicated_run` (generate.cpp:18636 - outcome-based;
  `dedicated_run` is set only on a successful pin, :8500, and a failed pin continues shared with the loud
  WARNING + `INFO memory_mode=shared pin_failed=1 ...`, :8487-8498 - D-041's shape to the letter);
  `layer.hpp` keeps both declarations (:492, :497-498) with all three defined in `layer.cpp` (:1327,
  :1342-1343); `settings_file.hpp`'s `kSettingsKeys` is the 7 keys (:56-59) with `force_config` asserted NOT
  known (plus `force`/`FORCE_CONFIG`/`` - `settings_file_test.cpp:74-83`, a strengthening);
  `settings.toml`'s force_config block gone, `oom_priority` added. No conflict marker survives anywhere
  (`git grep -nE '^(<{7}|={7}|>{7})( |$)'`: rc 1, empty).
- **Feature-OFF / quiescent paths:** dedicated never starts the pressure thread (`fp_shared = !dedicated_run`
  + `PressureMonitor::start()` returns false when not shared - pressure.hpp:280-281; the engine's dedicated
  step is inside `memory_mode == dedicated`, default shared); the vision loan is additive and gated on
  VLEND/VOVER arriving (the branch review's byte-identity argument, the diff being +0 deletions in
  `vlen_loan.hpp`'s consumers); force is reporting-only (a valid plan's JSON byte-identical - the branch
  review's independent proof, carried); grow-path's backed path (`generate.cpp:19488` return 0) and busy-card
  path (`:19515` return 2) unchanged, step 1 firing only where the old code ended (the branch re-review's
  argument, re-read here).
- **Locks / threads / stdout:** the new "lock library" (`runtime/platform/src/lock.cpp`, `lock.hpp`) is
  memory locking (mlock/DMA registration), not synchronisation - it carries no mutex at all (grep empty).
  The new sync surfaces: `fp_mu` guards only the request queue (the pressure thread posts under it,
  generate.cpp:18782-18785; the serve loop drains - no nested acquire; the Broker is lock-free by rule);
  `PressureMonitor`'s `mu_`/`cv_` are thread-local (wait inside the beat loop, pressure.hpp:283-292;
  `stop()` = flag + notify + join, :294-298 - no lock taken by the storer, no nesting); the engine sets NO
  log sink on `fmonitor` (only the post callback - the pressure thread writes no stdout/stderr); `bwait_mem`
  and the press flags are serve-thread-only, `fp_active`/`fp_host_active` atomic; the BWAIT/INFO lines ride
  `protocol_printf`'s one lock-free write(2) (the branch reviews' ARGUMENT, protocol_out.hpp). The stdin
  reader only sets atomics. No nested acquire of a non-reentrant lock found; no stdout interleaving change.
- **Generated files / checks:** `serve/qfn_engine.py` byte-identical to the base (empty diff). Re-ran:
  `tools/check_env_ban.py` rc 0 (3116 reads, all allowlisted, 2263 pairs - the two stale pairs of the
  removed opt-outs are gone with the reads: `SAGUARO_RAM_PRESSURE`, `SAGUARO_VRAM_GIVEWAY`, verified in the
  allowlist diff); `tools/gen_env_switch_table.py --check` rc 0; `tools/gen_tuning_table.py --check` rc 0;
  `tools/lint/raw_alloc.py` rc 0. The generators' write-mode zero-diff stands as the coder's record (the
  --check runs above are the same invariant).
- **Secrets / outside-repo paths:** the full diff scanned - no credentials, no absolute paths outside the
  worktree (the only pattern hits are the report's own claims and ordinary docs text). `serve/env_switches.py`
  -2 lines (the two removed opt-out classifications). The tracked task-file set grew by exactly one name
  (`REPORT-int-p3c.md`, disclosed - the report's open question 1); no merge introduced another tracked task
  file (verified by `git diff --name-status` over the tidy patterns).
- **Merge-STATUS.md untracked:** yes (`git status`: `.merge-rc` + `MERGE-STATUS.md` untracked; the plan's
  item 5).

## Plan conformance (PLAN-int-p3c.md - the plan names no PLAN-UPDATE / RCA as binding)

| # | Plan item (as written) | Status |
|---|------------------------|--------|
| 1 | "Merge, as real merge commits, the wave C branches WHOSE REVIEW PASSED ... p3-force, p3-memory-modes, p3-vision-loan-engine, p3-foreign-pressure, p3-step-overhead" (the five whose tips carry passed verdicts; the gate sources being absent, the branch-tip REVIEW-RESULT.md verdict substituted - disclosed) | done: force `4c1f9d2f27` + re-merge `758bb107d5` at the passed round-3 tip `bc7aaa6cbb` (docs-only delta, tree identical to first parent - verified); memory-modes `cbf6af4a92` + re-merge `7937b2eaa3` at `4a0f1ec953` (one comment line - verified); vision-loan-engine `126b527898` at `ad7bffa0b9`; foreign-pressure `459e8381e7` at `a1c4f6aec3`; step-overhead `61b5004afb` at `da89287527` - all real two-parent `--no-ff` merges, the plan's order, merge-tree parity verified |
| 2 | "A branch not yet passed: leave it out and list it in MERGE-STATUS.md" (p3-grow-path: FIX-FIRST at the merged tip `8a439a1ce8` AND at the current tip `d146f994d3`) | done for the current delta: steps 2-4 (`generate.cpp` +412) NOT merged, listed in MERGE-STATUS.md:23. Deviation recorded - finding F1: the older tip `8a439a1ce8` was merged anyway under a claimed manager override that is recorded nowhere in version control and is not disclosed in the merge commit itself; the manager to ratify it in version control or instruct the revert |
| 3 | "Generated files regenerated with their tools" | done: nothing to regenerate - `serve/qfn_engine.py` byte-identical to the base (empty diff; the generator route is absent by design in this tree - 3b064de7d9, O4); the generators' write-mode re-runs zero-diff (coder's record) and my re-run of all four checks (check_env_ban / env-switch --check / tuning --check / raw_alloc) rc 0 |
| 4 | "Full CPU verification: build + ctest + serve + tools suites; known flaky serve tests rerun once" | done (the coder's record) and re-verified here: build current, ctest 97/97, serve 2138 (0F/0E/24S - the two shutdown-timeout flakes green in isolation per the report and absent from my full re-run), tools 3188 (pre-existing set + documented flakes only, O3), the two integration-fix modules re-run 14 + 37 OK |
| 5 | "MERGE-STATUS.md untracked" | done: untracked in `git status`, with `.merge-rc` (the report's open question 8's treatment, the int-p3b precedent) |

Nothing in the table is a skipped deliverable; the one deviation is row 2's, and it is F1 - a process gap on
an addition under claimed authority, not a required item the coder left undone. That is why the verdict is
MERGE-WITH-NITS and not FIX-FIRST under the brief's triggers - and F1 goes to the manager either way.

Rules checked: none touched (the brief's `plans/arch-next/SPEC-saguaro.md` is absent from this worktree -
verified; `ref/` is empty here, verified). The branch reviews' rule ids (MEM-9/10/11/12/13, CTX-1/2/7,
SCHED-11, ERR-12, VER-4/6, D-008/020/038/039/041, PERF-9, ARCH 2.1/5.7) are taken at face value from the
branch records - each branch's code-level claims were re-verified against the merged tree above, not against
the absent spec text.

## GPU work owed to the manager

Carried from REPORT-int-p3c.md:186-208 (nothing run here - no GPU, no engine, no `nvidia-smi`): the merged
tree's full CUDA + HIP gfx906 and Mac Metal engine builds; force's gate refusal on a real card, the
OVER-ALLOCATED load line and the shortfall gauges against a real over-allocated plan, a real dedicated-pin
run including the failure path; memory-modes' real-mlock load and the CB2 steps reworked for D-041;
vision-loan's loan wiring builds and the loan path on a real card; foreign-pressure's mortar CB2 steps 1-7,
a multi-card box's per-card accounting, `test_park_budget.py`'s serve-side gauge and the real dedicated run;
step-overhead's constants against measured loads on real hardware; the integration's full serve suite on a
card box. Plus F1's two outcomes (ratify in version control, or revert `d1aaf1a24d`).

---

Read-only review: this file is the only thing written and committed (named-path add, never `git add -A`); no
code edited; no GPU, no engine, no `nvidia-smi`; relative paths only (the one `/opt/llm/saguaro/.venv/bin/python`
is the brief's documented venv python); `scratch/review-int-p3c/` for the logs; no sub-agents; no questions
asked; no `cd`, no `git stash`, no `pkill -f`/`pgrep -f`; no `Co-Authored-By` / `Claude-Session` /
`Assisted-by` lines.