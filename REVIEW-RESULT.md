# REVIEW-RESULT.md - review of p3-memory-modes (diff 90e6c05592..HEAD) against PLAN-p3-memory-modes.md / REPORT-p3-memory-modes.md / FIX-REPORT.md

VERDICT: MERGE-WITH-NITS

Round 3. Reviewed `git diff 90e6c055921b4fa4e485f9c1a789ec3f406d2f1b..HEAD` (the four delivered steps +
the report + the two reviews + the five round-1 fixes + the round-2 F3 fix + FIX-REPORT) against
`PLAN-p3-memory-modes.md` (incl. its closing UPDATE, Ken 12-17, D-041), `REPORT-p3-memory-modes.md` and
`FIX-REPORT.md`. Every claim re-verified first-hand this round; the plan's three test modules re-run one
at a time, CPU only. **No blocking finding.** The code is correct, complete and conforms to the plan and
its binding UPDATE; the round-2 doc-consistency gate is met by the ratified text in version control. The
nits below are report-accuracy and comment staleness - none changes the merge content (a code-only diff).

## What was checked, and how

- **The diff** (14 files, +2660/-137): `runtime/platform/{include/saguaro/platform/lock.hpp,
  src/lock.cpp, tests/lock_test.cpp}`, `engines/qfn/include/strata/core/{memory_modes.hpp, layer.hpp}`,
  `engines/qfn/src/core/{memory_modes_test.cpp, layer.cpp}`, `engines/qfn/src/program/generate.cpp`, the
  three `CMakeLists.txt`, and the three reports. `serve/` is **out of the diff** (0 files) -
  `serve/qfn_engine.py` and `serve/server.py` untouched; the engine's new INFO lines ride the server's
  existing generic key=value ingestion (`serve/server.py:1886-1891`, spread `serve/server.py:7026`;
  `serve/qfn_engine.py:1209-1212/1421-1430` carries the same generic reader), so the generated driver
  needed no change and none was made.
- **The UPDATE (D-041) is implemented** - verified, not taken on trust:
  - `force_config` is **not read** anywhere on the pin path (`grep` for `.force_config`/`settings.force_config`
    in `generate.cpp`: 0 hits; the only mentions are comments). The settings schema still parses the key
    (`settings_file.hpp:114-119`, pre-existing - p3-force's hook), but the dedicated step never reads it.
  - A failed dedicated pin **continues SHARED**: `memory_modes.hpp:110-121` (`dedicated_verdict` has no
    force parameter and no stop arm; `ModeVerdict{mode, pin_failed, short_by, short_where}`);
    `generate.cpp:8386-8399` (the loud `WARNING` line via `pin_failed_line` + `INFO memory_mode=shared
    pin_failed=1 short_by=... short_where=...`; `dedicated_run` stays false so shared's give-way gates stand;
    the locked/backed bytes stand - nothing silently given back).
  - `/metrics saguaro_pin_failed` is **p3-force's** per the UPDATE's parenthetical: this branch delivers the
    source fact (the INFO `pin_failed=1`); p3-force's `1bbced4f98` implements the named counter from it
    (verified present: `saguaro_pin_failed 1` from `einfo.get("pin_failed")`, `/health pin_failed`). Building
    the counter here would duplicate a committed surface - the division is correct.
- **Feature-OFF (shared) is behaviour-unchanged** - the dedicated step is inside
  `if (o.settings.memory_mode == "dedicated")` (`generate.cpp:8288`, default shared); the three give-way
  gates reduce to the base condition when `dedicated_run` is false (`generate.cpp:18567` vs base `:18341`,
  `:16907` vs base `:16687`, `:24488` vs base `:24263` - compared against the base file directly);
  `host_arena_on()`'s dedicated arm is false in shared (`layer.cpp:828-834`); `host_arena()`'s
  check-then-create was restored to `std::call_once` (`layer.cpp:1297-1318`, the round-1 F2 fix - the
  C++11 magic-static guarantee); `probe_ttm_pinned_limit` is a behaviour-preserving extraction of
  `probe_host_facts`'s TTM loop (`generate.cpp:3400-3408`, `:3426` - same two paths, same fallback, the
  field's default is 0). No new thread, no new env read in the diff.
- **Locks / threads / stdout**: no new thread anywhere in the diff (the pressure-thread gate only prevents
  a start). `LockArena` has no internal locking (documented load-time single-threaded contract,
  `lock.hpp:200-202`, `lock.cpp:257-259/302-304`); `Ledger::retag` takes the Ledger mutex once
  (`ledger.hpp:156-169`, no production caller yet - `retag_give` is the entry point, p3-grow-path wires it);
  `HostArena::ensure_all` takes the arena mutex (`host_arena.hpp:153-156`, pre-existing). No nested acquire
  of a non-reentrant lock introduced. The new output is load-time, single-threaded, before READY - no stdout
  interleaving change.
- **Correctness**: the dedicated step's device loop restores the primary CUDA device (`generate.cpp:8335`,
  the round-1 F5 fix); `routed_cudaMalloc`/`Scope`/`alloc_host`/`retag` signatures all exist
  (`mem_route.hpp:117/261/301`, `backend.hpp:40-43`, `ledger.hpp:156`); `NodeLine.guarantee` is `uint64_t`
  (`planner.hpp:117`); `rocm_lock_ops` refuses an ask past TTM, never truncates (`lock.cpp:361-367`, pinned
  by `lock_test`). A refusal leaves what stands and the check reports it (fails safe); unknown figures read
  as 0 and fail the check (`lock.cpp:76-110`, `pin_check`).
- **Tests really exercise the change; nothing weakened**: the round-1 F1 test rework removed only checks
  that pinned the deleted stop/force/`ForceState` API and added stronger ones (the no-FORCED check, the
  numbers); the round-1 F4 addition is +2 checks (`git diff fcce94edbb..HEAD` on both test files: additive
  only). Nothing flipped answered->refused.
- **No secrets, no outside-repo paths** in the diff (the only filesystem reads are the engine's own
  `/proc/self/status`, `/sys/module/...`, `/sys/devices/...` - standard for this codebase; the test writes
  its fake status under `temp_directory_path()`, run with `TMPDIR` under `scratch/`).

## Findings by severity

### Blocking

None.

### Nits (no code rework required; the manager should be aware)

- **N1 - FIX-REPORT's working-tree "byte-identical" claim is no longer true on disk.**
  `FIX-REPORT.md:12/:59-61/:75` states this worktree's `ref/` trio (`SPEC-saguaro.md`, `DECISIONS.md`,
  `ARCH-saguaro.md`) is "byte-identical to `dda06010ee`'s (hash-verified)" and "the on-disk docs are the
  ratified ones". **Verified false now**: `git hash-object` of all three differs from `git rev-parse
  dda06010ee:ref/<file>`, and their content is the **pre-ratification** text - `ref/SPEC-saguaro.md:42`
  still reads CTX-7 "Force ... `force_config: true` ... the only way past a failed dedicated pin", `:59`
  still reads MEM-11 "A failed pin stops the load ... `force_config` is the only way past", and
  `ref/DECISIONS.md` has **no D-041 row**. All five `ref/*.md` carry mtime `21:19:11`, **after** the
  report commit `020e935ad3` at `20:08:20` - the shared `ref/` directory was re-synced after the commit.
  Whether the alignment was reverted externally or never landed cannot be told from the worktree alone.
  **Merge impact: none** - `ref/` is untracked and on the shared `info/exclude` here, the diff is
  code-only, and the ratification the gate needed exists in version control (`dda06010ee`, Ken-signed,
  reachable from `saguaro/q1-int-p3c`; `saguaro/q1-p3-force`'s tip tracks the trio byte-identical). The
  merge touches no `ref/` file. **Action:** read the ratified docs from `dda06010ee` /
  `saguaro/q1-p3-force:ref/`, not from this worktree's `ref/`; the on-disk copies here contradict both the
  code and the report and should be re-synced (or simply ignored - the integration keeps `ref/` out).
- **N2 - residual pre-UPDATE comment wording** (comment-only; behaviour and the ratified docs are
  consistent). The F3 round fixed `generate.cpp:69`; these spots still describe the withdrawn stop/forced
  behaviour: `runtime/platform/include/saguaro/platform/lock.hpp:124` ("D-020: the load stops with the
  numbers and the fix"), `runtime/platform/src/lock.cpp:389` ("D-020 stops the load"),
  `runtime/platform/tests/lock_test.cpp:7` ("the glue's stop/forced decision"), `CMakeLists.txt:299`
  ("D-020's stop with the numbers and the fix") and `:352` ("the partial-lock stop's numbers and fix"),
  `engines/qfn/src/program/generate.cpp:16906`, `:18563-18564`, `:24488` ("a forced load runs shared" -
  there is no forced load any more; a failed pin continues shared). Each is a stale gloss on correct code.

### Observations (informational, no action owed by the coder)

- **O1 - `parse_status_field_kb` overflow edge** (`lock.cpp:63-69`): the guard `kb > max/10` lets a value
  whose first 19 digits equal `max/10` and whose 20th digit is 6-9 wrap (e.g. `18446744073709551616` kB
  reads as 0 instead of "absurd"). It **fails safe** - a wrapped figure reads as ~0, which fails the pin
  check for any real want, exactly as "unknown" does - and no real kernel emits a ~1.8e19 kB status value.
  Not a correctness bug in practice; noted for completeness.
- **O2 - the load line's exact wording vs the ratified docs' illustrative shape.** The ratified MEM-11
  names the line "PIN FAILED: ... running shared"; the engine emits "the dedicated pin failed: <pin_line>
  - short <X> GiB <where>; the load continues SHARED" (`memory_modes.hpp:136-141`). The facts are the same
  (the pin's numbers, the fix, continuing shared, the `pin_failed=1` fact that feeds `saguaro_pin_failed`),
  and the engine's wording is pinned by `memory_modes_test`. FIX-REPORT discloses this (`:163-166`). The
  functional contract is met.
- **O3 - the three residual stale spots inside the ratified docs themselves** (disclosed by FIX-REPORT
  `:82-92`, verified present in `dda06010ee`): `ref/SPEC-saguaro.md:183` (ERR-12 row still lists "MEM-11
  pin failure (unless forced)" among the load-stops), `:307` (the historical "stops" test list), and
  `ref/ARCH-saguaro.md:645` (5.7's table cell still ends "else stop"). These are the canonical text's own
  pre-existing spots; amending them on this branch would re-diverge from `dda06010ee`. The manager's next
  doc reconciliation is the right place.
- **O4 - integration state**: `saguaro/q1-int-p3c` carries this branch through `c648ac8669` (verified
  ancestor); it does **not** carry the round-2 review (`4ea72a4ce1`), the F3 fix (`ceba819978`) or the
  round-2 FIX-REPORT (`020e935ad3`) - a re-merge of this branch is owed (FIX-REPORT `:178-181` says the
  same; the re-merge is `ref/`-clean by construction).

## Plan conformance

Every numbered item the PLAN requires, plus its closing UPDATE (binding, Ken 12-17, D-041). Each marked
done with the commit that delivers it.

| # | PLAN item | state | commit / evidence |
|---|-----------|-------|-------------------|
| 1 | Platform lock library `lock.hpp`/`.cpp`: Linux mlock of 2 MiB-aligned arenas + DMA registration via the Ledger backend; ROCm `hipHostMalloc` within TTM (lock counted only when `VmPin` shows it); Windows `SetProcessWorkingSetSizeEx`+`VirtualLock` (compile-only); macOS wired-limit check + the P10 note | done | `66ea8542b4` (`lock.hpp`, `lock.cpp`, CMake `saguaro_platform_lock`) |
| 2 | `memory_mode: dedicated` (settings): lock the guarantee's host share + expert RAM tier (HostArena all-at-load), back the device share into the Ledger pool, then CHECK `VmLck` AND `VmPin` >= plan (ROCm: `VmPin`), VRAM backed == plan; failure reported with the ERR-12 numbers and the fix | done | `21f9e856ee` (glue + the engine's dedicated step), reworked for the UPDATE in `b9b29c71b8` |
| 3 | Dedicated: the foreign-pressure thread is not started; own give-way uses `Ledger::retag`, never unpin; shared stays the default | done | `855e681e83` (the qe4 give-way + pressure-thread gates on `!dedicated_run`; `retag_give` over `Ledger::retag`) |
| 4 | Tests: lock success, partial lock -> numbers, forced -> shared (reworked: failed pin -> shared), ROCm `VmPin` rule, retag-only give; run ONLY the new tests + `mem_ledger_test` | done | `fcce94edbb` (`lock_test`, `memory_modes_test`), reworked in `b9b29c71b8`; this review re-ran all three (below) |
| 5 | `REPORT-p3-memory-modes.md` with "Rules checked" + CB2's mangonel test-config steps | done | `dfc0cf26d2`; carried and reworked for D-041 in FIX-REPORT |
| UPDATE | D-041 (binding): there is NO `force_config`; a failed dedicated pin continues on SHARED with a loud load line + `/metrics saguaro_pin_failed` (p3-force does the reporting); do not add or read `force_config` here | done | `b9b29c71b8` (verified above: no `force_config` read, continues shared, the source fact delivered; the named counter is p3-force's `1bbced4f98`) |
| - | PLAN's "Don't": change setup's OS preparation (P11) | honoured | setup untouched (no `setup/` file in the diff) |

No item is absent and none was deferred by the coder. The round-2 gate ("do not merge until the plan/SPEC
and the code agree on one behaviour") is met: the PLAN's UPDATE, the ratified SPEC/DECISIONS/ARCH in
version control (`dda06010ee`) and this branch's code all say one thing - a failed dedicated pin is
reported loudly and the load continues shared, never dedicated, and there is no `force_config`. (The
on-disk `ref/` copies in this worktree are stale - N1 - but they are untracked, excluded, outside the
diff, and not the version-control state the gate refers to.)

Rules checked: MEM-9, MEM-11, CTX-7, ERR-12 (ref/SPEC-saguaro.md, the ratified text per dda06010ee); D-008, D-020, D-039, D-041 per the plan's refs.

## Tests run (CPU only, the plan's three and nothing else, one at a time)

Rebuilt from the current tree first (the three test binaries deleted and relinked; every object verified
newer than its source), then run with `CUDA_VISIBLE_DEVICES=` and `TMPDIR` under `scratch/`:

- `lock_test` (`scratch/build`): **Passed, `lock_test: 67 checks OK`** (the real-mlock arm ran - this
  box's rlimit is over 2 MiB; no skip line).
- `mem_ledger_test` (`scratch/build`): **Passed, `mem_ledger_test: 150 checks OK`** (file unchanged; the
  plan names it beside the new tests).
- `memory_modes_test` (`scratch/build-qfn`): **Passed, `memory_modes_test: 47 checks OK`**.

The counts match FIX-REPORT's. No test module beyond the plan's three ran. No GPU, no engine build, no
`nvidia-smi`.

## GPU work owed to the manager (carried - none run here)

The engine's CUDA build (`strata` with `lock.cpp` + the dedicated wiring) and its ctest under a GPU
toolkit; the HIP build (the ROCm arm of `engine_lock_ops`, the `VmPin`-only check, the TTM refusal, the
HostArena's dedicated all-at-load on the TTM-capped backend, the bounce-ring interaction); the Metal build
(the wired-limit check arm + the P10 note); the Windows build (the `VirtualLock`/`SetProcessWorkingSetSizeEx`
arm - compile-only on this tree); the real-mlock load on a box with `LimitMEMLOCK=infinity` and a real
registration refusal; and the CB2 mangonel steps (FIX-REPORT `:157-177`, the expectations now the ratified
D-041 ones - a failed pin continues shared, it does not stop).

## Run discipline (this review)

No GPU anywhere (no CUDA/HIP test binary, no engine build, no `nvidia-smi`); stayed inside the worktree
(relative paths only); temp files and this review's scratch under `scratch/` (`scratch/dda-spec.md`,
`scratch/dda-decisions.md`, `scratch/base-generate.cpp`); ran ONLY the plan's three test modules, one at
a time, CPU only; `serve/qfn_engine.py` and `serve/server.py` never touched (out of the diff); no `cd`,
no `git stash`, no `pkill -f`/`pgrep -f`; no sub-agents; no questions asked; REVIEW-RESULT.md the only
file written and committed (named path, never `git add -A`); no code edited; no Co-Authored-By /
Claude-Session / Assisted-by lines.