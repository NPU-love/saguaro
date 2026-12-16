# REPORT-p0-spec-trace - 1.4 migration P0 item 1 (PLAN-p0-spec-trace.md)

Coder run on branch `saguaro/q1-p0-spec-trace` (base `saguaro/q1-int-1310d` lineage, HEAD at start
`03991d8aa7`). Unattended, one agent, CPU only - no GPU, no engine, no nvidia-smi load; nothing in
this job owes a card run. Relative paths only; temp files under scratch/ (gitignored).

## Steps 1-5 mapped to commits

| Plan item | Commit | What landed |
|---|---|---|
| 1. tools/spec/trace.py | `a6b4f0772a` | The trace tool: parses SPEC's rule tables and DECISIONS.md, scans the tree's test files for `@rule` tags, reports per rule which tests carry it. `--check` is the CI mode. |
| 2. spec.lock | `292f1757d7` | One line per DECIDED rule (129 lines): 16 pinned test ids (growing with step 3/5), 107 `pending: Pn`, 6 `process`. |
| 3. @rule tags on existing tests | `e5b5fa10b4` | 12 test files tagged, comment lines only, no test logic changes. |
| 4. CI hook | `49e99098d5` | `.github/workflows/tests.yml`'s python job: "Spec trace - rule coverage and spec.lock (CPU only)" runs `tools/spec/trace.py --check`. |
| 5. CPU tests for trace.py | `65decd787f` | `tools/test_spec_trace.py`, 17 tests OK; with it a check strengthening in trace.py (a pinned test must itself carry the rule's tag; the report warns on tags no SPEC rule defines). |

## What changed, file by file

- **tools/spec/trace.py** (new, 404 lines). Parses `ref/SPEC-saguaro.md`'s rule tables (129 rules:
  the CTX/MEM/LIFE/SCHED/DRAFT/DET/ERR/PERS/OBS/PERF/PLAT/CFG/BLD/AUTH/VER rows; the ERR table takes
  its status from the section's `Status:` line; the LIFE invariants are list items, markers on
  continuation lines included) - all 129 DECIDED in round 4, none PROPOSED. Parses
  `ref/DECISIONS.md` (D-001..D-039), expanding the rule shorthands it uses (`LIFE-8/9`,
  `MEM-1/3/11/12`, `SCHED-4..10`, `LIFE-I5/I6`). Scans every test file in the tree
  (`test_*.py`, `*_test.py`, `*_test.cpp/.cu/...`) for `@rule <ID>` / `@rule("<ID>")` tags.
  `--check` fails only on: a DECIDED rule with no spec.lock line; a rule whose lock line says
  `pending` while tests now carry it (the pending list must shrink by landing tests); a pin no test
  carries; a pinned test that vanished or whose file lacks the tag; a lock line for a non-DECIDED
  rule; and against the previous spec.lock in git (`--against`, default HEAD): a pending line gone
  without tests, a pending that became `process`, a pin dropped / weakened / moved. Report mode
  prints every rule with status, verify markers, decisions, tags and lock line, plus the coverage
  and pending summary.
- **spec.lock** (new, repo root). Header documents the three line shapes. 129 lines, one per DECIDED
  rule. Pinned (16 rules): CTX-1, CTX-2, LIFE-10/11/12/15/16, LIFE-I5, MEM-7, MEM-9, MEM-12,
  PERS-1/3/4, VER-1, VER-3. `process` (6): DET-3, OBS-1, PERF-5, AUTH-3, VER-2, VER-5 - their verify
  is process/review, so no test or gate step applies (a third line shape beyond the plan's two; see
  open questions). The other 107 carry `pending: Pn`.
- **Tagged tests** (step 3, comments only):
  - `serve/test_batch_admit_fallback.py` - `# @rule CTX-1` on the wait-and-retry test.
  - `serve/test_room_wait_bound.py` - `# @rule CTX-2` on the two `TooLarge` tests.
  - `engines/qfn/src/core/park_policy_test.cpp` - LIFE-10, LIFE-11.
  - `engines/qfn/src/core/park_release_test.cpp` - LIFE-11.
  - `engines/qfn/src/core/giveback_policy_test.cpp` - MEM-7, LIFE-11.
  - `engines/qfn/src/core/vram_giveway_test.cpp` - MEM-9.
  - `engines/qfn/tests/program/loan_room_test.cpp` - MEM-12.
  - `engines/qfn/src/program/admit_reuse_test.cpp` - LIFE-I5.
  - `engines/qfn/tests/core/device_error_test.cpp` - LIFE-16.
  - `tests/session_cap_test.cpp` - PERS-3, LIFE-12.
  - `tests/restore_test.cpp` - PERS-1.
  - `tests/exit_save_test.cpp` - PERS-4, LIFE-15.
- **.github/workflows/tests.yml** - one step + its comment, after the venv step.
- **tools/test_spec_trace.py** (new, 274 lines) - carries `# @rule VER-1` and `# @rule VER-3`, the
  tags spec.lock pins it with.

## serve/test_paul_kv_giveway.py - not in this tree (deviation, disclosed)

The plan's step 3 names it, but it does not exist here: it lives on the in-flight branch
`saguaro/q1-paul-kv-giveway-164k-2` (unmerged; its tests ride on that branch's `serve/qfn_engine.py`
changes - the NO_ROOM_WAIT_S wait - which are not in this tree, so copying the file over would land
failing tests). Its rules stay `pending` in spec.lock until the branch merges. When it merges, add
these tags (comment lines only) and move the lock lines from pending to pinned:

- `serve/test_paul_kv_giveway.py` (file-level): `# @rule CTX-1` (the 164K conversation completes,
  never refused while the engine can give), `# @rule MEM-5` (no permanent refusal while memory is
  coming back), `# @rule MEM-7` (the give-way's tail in the refusal text; the setup prices the
  give-way room), `# @rule ERR-8` (the memory refusal is gone from the wait path - with
  `test_batch_admit_fallback.py`'s rewritten pair), and the item-E class `# @rule VER-4`-adjacent
  source pins (DS4/GLM give before any refusal; no single SPEC rule - leave VER-4 pending P0 for the
  GM gate itself).
- Then PLAN-migration P0 item 4's replacement of
  `test_a_refusal_with_nothing_running_fails_the_request_honestly` lands, and the CTX-1 pin's test id
  (`...waits_and_tries_a_slot_again`) survives it - the pin does not break.

## Tests run and results (CPU only, one module at a time)

| Run | Result |
|---|---|
| `python -m unittest serve.test_batch_admit_fallback -v` | 12 tests, OK (7.1 s) |
| `python -m unittest serve.test_room_wait_bound -v` | 6 tests, OK (11.2 s) |
| `python -m unittest tools.test_spec_trace -v` | 17 tests, OK (0.1 s) |
| `tools/spec/trace.py --check` on the final tree | ok, rc 0 - 129 DECIDED rules: 16 carried by a test, 107 pending, 6 process |
| `yaml.safe_load` of tests.yml | ok |

The C++ tag changes are comment lines at the top of each file; no compile owed (the tagged binaries
- park_policy_test, park_release_test, giveback_policy_test, vram_giveway_test, loan_room_test,
admit_reuse_test, device_error_test, session_cap_test, restore_test, exit_save_test - are the CI's
existing CPU registrations, unchanged in behaviour).

## GPU tests left to the manager

None. This job builds and runs nothing that touches a card: the trace tool, the lock and the tags
are pure text/CPU work. (For the record, the pinned C++ tests run in the existing CI `cpu-ctest`
job and the tagged serve tests in the existing `python` job - both already wired.)

## Open questions (for the manager)

1. **The pending phases are the coder's reading of PLAN-migration's phase table** (107 lines: P0 for
   the harness/gate rules VER-4, VER-6, PERF-3, PERF-6, PERF-8, BLD-2, BLD-3; P1 for the build/CI
   rules; P2 for the ledger/planner/config rules; P3 for the claims/displacement/vision rules; P5
   for the wire/rank/error rules; P6 for the configuration rules; P7 for the per-engine exactness;
   P8 for the one sampler). Adjust any line you read differently - the lock is data; a corrected
   phase is a one-line edit, and the tool only enforces that pending lines shrink and pins hold.
2. **The third line shape `process`** (DET-3, OBS-1, PERF-5, AUTH-3, VER-2, VER-5 - the rules whose
   verify is "process"/"review"/"-"): the plan's step 2 names two shapes (pinned ids, `pending: Pn`);
   a pending line for a rule no phase will ever test would be a lie and would pollute the shrink
   check, so these six carry `process`. Say the word if you want them pinned to something else.
3. **The CTX-1 pin is partial by design**: it pins the wait-and-retry test only; the honest-failure
   test beside it is the one PLAN-migration P0 item 4 replaces. CTX-1's full [P][G] verification
   lands with item 4 / the paul branch (above); until then CTX-1 is "carried by a test" in VER-1's
   sense (a test names it) but not fully enforced - the report's coverage line says "carried", not
   "enforced", for that reason.
4. **VER-3's weakening check is mechanical**: a pinned test may not be dropped, moved, or lose its
   tag, and a pin may not become pending/process. It cannot see an assertion weakened inside a still
   present, still tagged test - that stays VER-6's review conformance table's job (P0 item 5).
5. **The `--against` comparison in CI**: on a PR the workflow's checkout makes HEAD the branch tip,
   so the previous-lock comparison is against the merge base only when the runner fetches it. The
   always-on half of the check (every DECIDED rule has a line; every pin exists and carries its tag)
   runs regardless. If you want the shrink check live on PRs, the step can grow a
   `git fetch origin ${{ github.base_ref }}` and `--against FETCH_HEAD`.
6. **ref/ is slated for deletion in P1** (PLAN-migration P1 item 1). When that happens, trace.py's
   `--spec`/`--decisions` defaults must move with the files (the tool takes both as options already);
   noted so the P1 job does not break the CI step silently.